#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include "deadlock.h"
#include "metrics.h"
#include "utils.h"

#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* Bloke olmuş thread tespiti için bekleme süresi eşiği (milisaniye). */
#define DL_BLOCK_THRESHOLD_MS 500.0

/* Varsayılan izleyici tarama aralığı (milisaniye). */
#define DL_DEFAULT_INTERVAL_MS 100

/* Döngü yolu / imzası için dahili karakter tamponu boyutu. */
#define DL_CYCLE_BUF_SIZE 1024

/* 3 renkli DFS düğüm durumları. */
enum {
    DFS_UNVISITED = 0,
    DFS_VISITING  = 1,
    DFS_VISITED   = 2
};

/* Kilidi bıraktıktan sonra raporlanacak bloke thread kaydı. */
typedef struct {
    int tid;
    int res_id;
    double wait_ms;
} BlockedEntry;

/* Kanonik döngü imzası kaydı. */
typedef struct {
    char sig[DL_CYCLE_BUF_SIZE];
} CycleSig;

/*
 * Kilit hiyerarşisi: dl_lifecycle_mutex -> dl_mutex.
 * - dl_lifecycle_mutex yalnızca dl_init, dl_start_monitor, dl_stop_monitor
 *   ve dl_destroy çağrılarını serileştirir.
 * - Monitor thread'i ASLA dl_lifecycle_mutex almaz; yalnızca dl_mutex alır.
 * - Worker kanca fonksiyonları (dl_request/acquire/release) yalnızca
 *   dl_mutex alır.
 * Her iki mutex bilinçli olarak hiç destroy edilmez; böylece dl_init öncesi
 * veya dl_destroy sonrası gelen çağrılar güvenli no-op olarak döner.
 */
static pthread_mutex_t dl_lifecycle_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t dl_mutex = PTHREAD_MUTEX_INITIALIZER;

/* İzleyici thread'i erken uyandırmak için kullanılan koşul değişkeni. */
static pthread_cond_t dl_stop_cond;
static int dl_cond_initialized = 0;
static int dl_cond_uses_monotonic = 0;

/* Çizge boyutları ve başlatılma durumu. */
static int dl_initialized = 0;
static int dl_num_threads = 0;
static int dl_num_resources = 0;

/* Kaynak ve bekleme durumu dizileri. */
static int *resource_owner = NULL;        /* [res_id]: kaynağı tutan tid veya -1 */
static int *thread_waiting_for = NULL;    /* [tid]: beklenen res_id veya -1 */
static double *thread_wait_start_ms = NULL; /* [tid]: now_ms() veya -1.0 */
static long *res_contention_count = NULL; /* [res_id]: çekişme (dolu kaynağa talep) sayısı */
static int *res_waiter_count = NULL;      /* [res_id]: anlık bekleyen thread sayısı */
static int *res_max_waiters = NULL;       /* [res_id]: gözlenen maks. eşzamanlı bekleyen */

/* İzleyici thread kontrol alanları. */
static pthread_t dl_monitor_tid;
static int dl_monitor_running = 0;
static int dl_monitor_started = 0;
static int dl_monitor_stop_req = 0;
static int dl_monitor_interval_ms = DL_DEFAULT_INTERVAL_MS;
static int dl_summary_printed = 0;

/* Döngü tekilleştirme durumu (önceki taramadaki aktif imzalar) ve sayaçlar. */
static CycleSig *prev_active_sigs = NULL;
static int prev_active_count = 0;
static int prev_active_cap = 0;
static long dl_unique_cycle_count = 0;
static long dl_total_cycle_detections = 0;
static long dl_blocked_warning_count = 0;

/**
 * Verilen thread ve kaynak kimliklerinin geçerli aralıkta olup olmadığını
 * kontrol eder (çağıranın dl_mutex kilidini tutması gerekir).
 */
static int dl_valid_ids_locked(int tid, int res_id) {
    if (!dl_initialized) {
        return 0;
    }
    if (tid < 0 || tid >= dl_num_threads) {
        return 0;
    }
    if (res_id < 0 || res_id >= dl_num_resources) {
        return 0;
    }
    return 1;
}

/**
 * Döngüdeki thread sırasını en küçük tid başa gelecek şekilde döndürerek
 * okunaklı ve kanonik "T0 -> R0 -> T1 -> R1 -> T0" dizgesine çevirir.
 * Böylece aynı döngü farklı başlangıç düğümlerinden keşfedilse bile aynı
 * imzayı üretir (çağıranın dl_mutex kilidini tutması gerekir).
 */
static void dl_format_canonical_cycle_locked(const int *cycle_tids,
                                             int cycle_len,
                                             char *out_buf,
                                             size_t out_size) {
    int i;
    int min_pos = 0;
    size_t pos = 0;

    if (out_size == 0) {
        return;
    }
    out_buf[0] = '\0';

    if (cycle_len <= 0) {
        return;
    }

    /* Kanonik sıra için en küçük thread kimliğinin indeksini bul. */
    for (i = 1; i < cycle_len; i++) {
        if (cycle_tids[i] < cycle_tids[min_pos]) {
            min_pos = i;
        }
    }

    for (i = 0; i < cycle_len; i++) {
        int t = cycle_tids[(min_pos + i) % cycle_len];
        int r = thread_waiting_for[t];
        int written;

        if (pos >= out_size) {
            break;
        }
        written = snprintf(out_buf + pos, out_size - pos, "T%d -> R%d -> ", t, r);
        if (written < 0) {
            break;
        }
        if ((size_t)written >= out_size - pos) {
            pos = out_size - 1;
            break;
        }
        pos += (size_t)written;
    }

    if (pos < out_size) {
        int first_t = cycle_tids[min_pos];
        snprintf(out_buf + pos, out_size - pos, "T%d", first_t);
    }
    out_buf[out_size - 1] = '\0';
}

/**
 * Verilen döngü imzasının liste içinde bulunup bulunmadığını kontrol eder.
 */
static int dl_sig_in_list(const CycleSig *list, int count, const char *sig) {
    int i;

    for (i = 0; i < count; i++) {
        if (strcmp(list[i].sig, sig) == 0) {
            return 1;
        }
    }
    return 0;
}

/**
 * Wait-For Graph üzerinde 3 renkli iteratif DFS ile tüm düğüm-ayrık
 * döngüleri arar (her thread en fazla 1 kaynak beklediğinden out-degree <= 1
 * ve tüm yönlendirilmiş döngüler düğüm-ayrıktır).
 * Kenar tanımı: u -> resource_owner[thread_waiting_for[u]].
 * Bulunan kanonik döngü imzalarını out_cycles içine yazar (en fazla max_cycles)
 * ve bulunan döngü sayısını döndürür (çağıranın dl_mutex kilidini tutması gerekir).
 */
static int dl_detect_cycles_locked(CycleSig *out_cycles, int max_cycles) {
    int *color;
    int *parent;
    int *cycle_tids;
    int found_count = 0;
    int start;

    if (!dl_initialized || dl_num_threads <= 0 || !out_cycles || max_cycles <= 0) {
        return 0;
    }

    color = (int *)calloc((size_t)dl_num_threads, sizeof(int));
    parent = (int *)malloc((size_t)dl_num_threads * sizeof(int));
    cycle_tids = (int *)malloc((size_t)dl_num_threads * sizeof(int));
    if (!color || !parent || !cycle_tids) {
        free(color);
        free(parent);
        free(cycle_tids);
        return 0;
    }

    for (start = 0; start < dl_num_threads; start++) {
        parent[start] = -1;
    }

    for (start = 0; start < dl_num_threads; start++) {
        int cur;
        int prev = -1;

        if (color[start] != DFS_UNVISITED) {
            continue;
        }

        /* Her düğümün en fazla bir giden WFG kenarı olduğundan iteratif yürüyüş
         * yığın taşması olmadan tüm yolu izler. */
        cur = start;
        while (cur >= 0 && cur < dl_num_threads) {
            int waited_res;
            int owner;

            if (color[cur] == DFS_VISITING) {
                /* Döngü bulundu: cur düğümüne geri dönene kadar ebeveynleri topla. */
                int count = 0;
                int node = prev;
                int left;
                int right;

                while (node != -1 && count < dl_num_threads) {
                    cycle_tids[count++] = node;
                    if (node == cur) {
                        break;
                    }
                    node = parent[node];
                }

                /* Ebeveyn zinciri ters sırada geldiği için diziyi ters çevir. */
                left = 0;
                right = count - 1;
                while (left < right) {
                    int tmp = cycle_tids[left];
                    cycle_tids[left] = cycle_tids[right];
                    cycle_tids[right] = tmp;
                    left++;
                    right--;
                }

                if (found_count < max_cycles) {
                    dl_format_canonical_cycle_locked(cycle_tids,
                                                     count,
                                                     out_cycles[found_count].sig,
                                                     sizeof(out_cycles[found_count].sig));
                    found_count++;
                }
                break;
            }

            if (color[cur] == DFS_VISITED) {
                break;
            }

            color[cur] = DFS_VISITING;
            parent[cur] = prev;
            prev = cur;

            waited_res = thread_waiting_for[cur];
            if (waited_res < 0 || waited_res >= dl_num_resources) {
                break;
            }
            owner = resource_owner[waited_res];
            if (owner < 0 || owner >= dl_num_threads) {
                break;
            }

            cur = owner;
        }

        /* Yürüyüşte ziyaret edilen tüm aktif düğümleri VISITED olarak işaretle. */
        {
            int node = prev;
            while (node != -1) {
                int p = parent[node];
                color[node] = DFS_VISITED;
                node = p;
            }
        }
    }

    free(color);
    free(parent);
    free(cycle_tids);
    return found_count;
}

/**
 * Verilen milisaniye sonrası için koşul değişkeni zaman aşımı zamanını hesaplar.
 */
static void dl_calc_abstime(int interval_ms, struct timespec *out_ts) {
#ifdef CLOCK_MONOTONIC
    clockid_t clk = dl_cond_uses_monotonic ? CLOCK_MONOTONIC : CLOCK_REALTIME;
#else
    clockid_t clk = CLOCK_REALTIME;
    (void)dl_cond_uses_monotonic;
#endif

    clock_gettime(clk, out_ts);
    out_ts->tv_sec += interval_ms / 1000;
    out_ts->tv_nsec += (long)(interval_ms % 1000) * 1000000L;
    if (out_ts->tv_nsec >= 1000000000L) {
        out_ts->tv_sec += out_ts->tv_nsec / 1000000000L;
        out_ts->tv_nsec %= 1000000000L;
    }
}

/**
 * Arka planda periyodik olarak WFG döngü taraması ve bloke thread kontrolü
 * yapan izleyici thread fonksiyonu.
 *
 * Monitor thread'i ASLA dl_lifecycle_mutex almaz; kendi kendine deadlock
 * önlemek için dl_mutex kilitliyken hiçbir zaman printf/fprintf veya
 * metrics_record_deadlock() çağrısı yapılmaz.
 */
static void *dl_monitor_thread(void *arg) {
    int interval_ms;
    int n_threads;
    CycleSig *found_cycles = NULL;
    CycleSig *new_cycles = NULL;
    BlockedEntry *blocked_list = NULL;

    (void)arg;

    pthread_mutex_lock(&dl_mutex);
    interval_ms = dl_monitor_interval_ms;
    n_threads = dl_num_threads;
    pthread_mutex_unlock(&dl_mutex);

    if (n_threads > 0) {
        found_cycles = (CycleSig *)malloc((size_t)n_threads * sizeof(CycleSig));
        new_cycles = (CycleSig *)malloc((size_t)n_threads * sizeof(CycleSig));
        blocked_list = (BlockedEntry *)malloc((size_t)n_threads * sizeof(BlockedEntry));
    }

    pthread_mutex_lock(&dl_mutex);

    while (!dl_monitor_stop_req && dl_initialized) {
        struct timespec abstime;
        int wait_rc;
        int found_count = 0;
        int new_count = 0;
        int blocked_count = 0;
        int copy_count = 0;
        int i;

        /* Bekleme süresini pthread_cond_timedwait ile uygula; stop sinyali
         * geldiğinde tam interval_ms beklemeden hemen uyan. */
        dl_calc_abstime(interval_ms, &abstime);
        wait_rc = 0;
        while (!dl_monitor_stop_req && wait_rc == 0) {
            wait_rc = pthread_cond_timedwait(&dl_stop_cond, &dl_mutex, &abstime);
            if (wait_rc == ETIMEDOUT) {
                break;
            }
        }

        if (dl_monitor_stop_req || !dl_initialized) {
            break;
        }

        /* 1. Kriter: Tüm düğüm-ayrık döngüsel beklemelerin (Circular Wait) taraması. */
        if (found_cycles && new_cycles && n_threads > 0) {
            found_count = dl_detect_cycles_locked(found_cycles, n_threads);
            for (i = 0; i < found_count; i++) {
                dl_total_cycle_detections++;
                if (!dl_sig_in_list(prev_active_sigs, prev_active_count, found_cycles[i].sig)) {
                    dl_unique_cycle_count++;
                    new_cycles[new_count++] = found_cycles[i];
                }
            }

            /* Önceki tarama aktif listesini mevcut taramadaki imzalarla güncelle. */
            if (prev_active_sigs) {
                copy_count = (found_count <= prev_active_cap) ? found_count : prev_active_cap;
                for (i = 0; i < copy_count; i++) {
                    prev_active_sigs[i] = found_cycles[i];
                }
                prev_active_count = copy_count;
            }
        }

        /* 2. Kriter: 500 ms eşiğinden uzun süredir bloke olan thread'ler. */
        if (blocked_list && dl_num_threads > 0) {
            double now = now_ms();
            for (i = 0; i < dl_num_threads && blocked_count < n_threads; i++) {
                if (thread_waiting_for[i] != -1 && thread_wait_start_ms[i] >= 0.0) {
                    double waited = now - thread_wait_start_ms[i];
                    if (waited >= DL_BLOCK_THRESHOLD_MS) {
                        blocked_list[blocked_count].tid = i;
                        blocked_list[blocked_count].res_id = thread_waiting_for[i];
                        blocked_list[blocked_count].wait_ms = waited;
                        blocked_count++;
                        dl_blocked_warning_count++;
                    }
                }
            }
        }

        /* Kilidi bırak; I/O ve dış modül çağrıları yalnızca kilit dışındadır. */
        pthread_mutex_unlock(&dl_mutex);

        for (i = 0; i < new_count; i++) {
            metrics_record_deadlock();
            printf("[DEADLOCK] Dongusel bekleme tespit edildi: %s\n", new_cycles[i].sig);
        }
        if (new_count > 0) {
            fflush(stdout);
        }

        for (i = 0; i < blocked_count; i++) {
            printf("[DEADLOCK][UYARI] Bloke thread: T%d, kaynak R%d icin %.1f ms'dir bekliyor (esik: %.1f ms)\n",
                   blocked_list[i].tid,
                   blocked_list[i].res_id,
                   blocked_list[i].wait_ms,
                   DL_BLOCK_THRESHOLD_MS);
        }
        if (blocked_count > 0) {
            fflush(stdout);
        }

        pthread_mutex_lock(&dl_mutex);
    }

    pthread_mutex_unlock(&dl_mutex);

    free(found_cycles);
    free(new_cycles);
    free(blocked_list);
    return NULL;
}

/**
 * İzleyici thread'ini durdurup bir kez özet raporu basar.
 * Çağıranın dl_lifecycle_mutex kilidini tutması gerekir.
 */
static void dl_stop_monitor_locked(void) {
    int need_join = 0;
    pthread_t tid_to_join;
    int print_summary = 0;
    int n_res = 0;
    long unique_cycles = 0;
    long total_detections = 0;
    long blocked_warnings = 0;
    long *contention_copy = NULL;
    int *max_waiters_copy = NULL;
    int i;

    pthread_mutex_lock(&dl_mutex);
    if (dl_monitor_running) {
        dl_monitor_stop_req = 1;
        dl_monitor_running = 0;
        tid_to_join = dl_monitor_tid;
        need_join = 1;
        if (dl_cond_initialized) {
            pthread_cond_broadcast(&dl_stop_cond);
        }
    }
    pthread_mutex_unlock(&dl_mutex);

    /* dl_lifecycle_mutex hâlâ tutuluyorken join yap; monitor ASLA
     * dl_lifecycle_mutex almadığından deadlock oluşmaz, eşzamanlı
     * start/destroy çağrıları ise join tamamlanana kadar bloklanır. */
    if (need_join) {
        pthread_join(tid_to_join, NULL);
    }

    /* Özet verilerini kilit altında yerel belleğe kopyala. */
    pthread_mutex_lock(&dl_mutex);
    if (dl_initialized && dl_monitor_started && !dl_summary_printed) {
        print_summary = 1;
        dl_summary_printed = 1;
        n_res = dl_num_resources;
        unique_cycles = dl_unique_cycle_count;
        total_detections = dl_total_cycle_detections;
        blocked_warnings = dl_blocked_warning_count;

        if (n_res > 0) {
            contention_copy = (long *)malloc((size_t)n_res * sizeof(long));
            max_waiters_copy = (int *)malloc((size_t)n_res * sizeof(int));
            if (contention_copy && max_waiters_copy) {
                memcpy(contention_copy, res_contention_count, (size_t)n_res * sizeof(long));
                memcpy(max_waiters_copy, res_max_waiters, (size_t)n_res * sizeof(int));
            } else {
                free(contention_copy);
                free(max_waiters_copy);
                contention_copy = NULL;
                max_waiters_copy = NULL;
            }
        }
    }
    pthread_mutex_unlock(&dl_mutex);

    /* Özet raporunu dl_mutex dışında yazdır. */
    if (print_summary) {
        printf("\n=== Deadlock Izleyici Ozeti ===\n");
        printf("Benzersiz dongu sayisi       : %ld\n", unique_cycles);
        printf("Toplam dongu tarama tespiti  : %ld\n", total_detections);
        printf("Bloke thread uyari sayisi    : %ld\n", blocked_warnings);
        if (contention_copy && max_waiters_copy) {
            printf("Kaynak cekismesi / Maks. bekleyen:\n");
            for (i = 0; i < n_res; i++) {
                printf("  R%d -> cekisme: %ld, maks. eszamanli bekleyen: %d\n",
                       i, contention_copy[i], max_waiters_copy[i]);
            }
        }
        printf("===============================\n");
        fflush(stdout);
    }

    free(contention_copy);
    free(max_waiters_copy);
}

/**
 * İzleyiciyi durdurur ve deadlock modülüne ait tüm kaynakları serbest bırakır.
 * Çağıranın dl_lifecycle_mutex kilidini tutması gerekir.
 */
static void dl_destroy_locked(void) {
    dl_stop_monitor_locked();

    pthread_mutex_lock(&dl_mutex);
    if (dl_initialized) {
        free(resource_owner);
        free(thread_waiting_for);
        free(thread_wait_start_ms);
        free(res_contention_count);
        free(res_waiter_count);
        free(res_max_waiters);
        free(prev_active_sigs);

        resource_owner = NULL;
        thread_waiting_for = NULL;
        thread_wait_start_ms = NULL;
        res_contention_count = NULL;
        res_waiter_count = NULL;
        res_max_waiters = NULL;
        prev_active_sigs = NULL;

        if (dl_cond_initialized) {
            pthread_cond_destroy(&dl_stop_cond);
            dl_cond_initialized = 0;
            dl_cond_uses_monotonic = 0;
        }

        dl_num_threads = 0;
        dl_num_resources = 0;
        dl_monitor_running = 0;
        dl_monitor_started = 0;
        dl_monitor_stop_req = 0;
        dl_summary_printed = 0;
        prev_active_count = 0;
        prev_active_cap = 0;
        dl_unique_cycle_count = 0;
        dl_total_cycle_detections = 0;
        dl_blocked_warning_count = 0;
        dl_initialized = 0;
    }
    pthread_mutex_unlock(&dl_mutex);
}

/**
 * Kaynak tahsis/bekleme çizgesi ve deadlock izleme modülünü başlatır.
 */
int dl_init(int num_threads, int num_resources) {
    int i;

    if (num_threads <= 0 || num_resources <= 0) {
        return -1;
    }

    pthread_mutex_lock(&dl_lifecycle_mutex);

    /* Önceki bir oturum açıksa güvenli biçimde temizle. */
    dl_destroy_locked();

    pthread_mutex_lock(&dl_mutex);

    resource_owner = (int *)malloc((size_t)num_resources * sizeof(int));
    thread_waiting_for = (int *)malloc((size_t)num_threads * sizeof(int));
    thread_wait_start_ms = (double *)malloc((size_t)num_threads * sizeof(double));
    res_contention_count = (long *)calloc((size_t)num_resources, sizeof(long));
    res_waiter_count = (int *)calloc((size_t)num_resources, sizeof(int));
    res_max_waiters = (int *)calloc((size_t)num_resources, sizeof(int));
    prev_active_sigs = (CycleSig *)calloc((size_t)num_threads, sizeof(CycleSig));

    if (!resource_owner || !thread_waiting_for || !thread_wait_start_ms ||
        !res_contention_count || !res_waiter_count || !res_max_waiters ||
        !prev_active_sigs) {
        free(resource_owner);
        free(thread_waiting_for);
        free(thread_wait_start_ms);
        free(res_contention_count);
        free(res_waiter_count);
        free(res_max_waiters);
        free(prev_active_sigs);
        resource_owner = NULL;
        thread_waiting_for = NULL;
        thread_wait_start_ms = NULL;
        res_contention_count = NULL;
        res_waiter_count = NULL;
        res_max_waiters = NULL;
        prev_active_sigs = NULL;
        pthread_mutex_unlock(&dl_mutex);
        pthread_mutex_unlock(&dl_lifecycle_mutex);
        return -1;
    }

    /*
     * Mümkünse CLOCK_MONOTONIC tabanlı koşul değişkeni oluştur.
     * macOS (Darwin) pthread_condattr_setclock işlevini desteklemediği için
     * __APPLE__ altında varsayılan CLOCK_REALTIME saati kullanılır.
     */
    dl_cond_uses_monotonic = 0;
#if !defined(__APPLE__) && defined(CLOCK_MONOTONIC)
    {
        pthread_condattr_t cond_attr;
        int rc = pthread_condattr_init(&cond_attr);
        if (rc == 0) {
            if (pthread_condattr_setclock(&cond_attr, CLOCK_MONOTONIC) == 0 &&
                pthread_cond_init(&dl_stop_cond, &cond_attr) == 0) {
                dl_cond_initialized = 1;
                dl_cond_uses_monotonic = 1;
            }
            pthread_condattr_destroy(&cond_attr);
        }
    }
#endif
    if (!dl_cond_initialized) {
        if (pthread_cond_init(&dl_stop_cond, NULL) == 0) {
            dl_cond_initialized = 1;
            dl_cond_uses_monotonic = 0;
        } else {
            free(resource_owner);
            free(thread_waiting_for);
            free(thread_wait_start_ms);
            free(res_contention_count);
            free(res_waiter_count);
            free(res_max_waiters);
            free(prev_active_sigs);
            resource_owner = NULL;
            thread_waiting_for = NULL;
            thread_wait_start_ms = NULL;
            res_contention_count = NULL;
            res_waiter_count = NULL;
            res_max_waiters = NULL;
            prev_active_sigs = NULL;
            pthread_mutex_unlock(&dl_mutex);
            pthread_mutex_unlock(&dl_lifecycle_mutex);
            return -1;
        }
    }

    for (i = 0; i < num_resources; i++) {
        resource_owner[i] = -1;
    }
    for (i = 0; i < num_threads; i++) {
        thread_waiting_for[i] = -1;
        thread_wait_start_ms[i] = -1.0;
    }

    dl_num_threads = num_threads;
    dl_num_resources = num_resources;
    dl_monitor_running = 0;
    dl_monitor_started = 0;
    dl_monitor_stop_req = 0;
    dl_monitor_interval_ms = DL_DEFAULT_INTERVAL_MS;
    dl_summary_printed = 0;
    prev_active_count = 0;
    prev_active_cap = num_threads;
    dl_unique_cycle_count = 0;
    dl_total_cycle_detections = 0;
    dl_blocked_warning_count = 0;
    dl_initialized = 1;

    pthread_mutex_unlock(&dl_mutex);
    pthread_mutex_unlock(&dl_lifecycle_mutex);
    return 0;
}

/**
 * Deadlock izleyici thread'ini belirtilen tarama aralığıyla (ms) başlatır.
 * İzleyici zaten çalışıyorsa çift thread açmadan 0 döndürür.
 */
int dl_start_monitor(int interval_ms) {
    int rc;

    if (interval_ms <= 0) {
        interval_ms = DL_DEFAULT_INTERVAL_MS;
    }

    pthread_mutex_lock(&dl_lifecycle_mutex);
    pthread_mutex_lock(&dl_mutex);
    if (!dl_initialized) {
        pthread_mutex_unlock(&dl_mutex);
        pthread_mutex_unlock(&dl_lifecycle_mutex);
        return -1;
    }
    if (dl_monitor_running) {
        pthread_mutex_unlock(&dl_mutex);
        pthread_mutex_unlock(&dl_lifecycle_mutex);
        return 0;
    }

    dl_monitor_interval_ms = interval_ms;
    dl_monitor_stop_req = 0;

    rc = pthread_create(&dl_monitor_tid, NULL, dl_monitor_thread, NULL);
    if (rc != 0) {
        pthread_mutex_unlock(&dl_mutex);
        pthread_mutex_unlock(&dl_lifecycle_mutex);
        return -1;
    }

    dl_monitor_running = 1;
    dl_monitor_started = 1;
    dl_summary_printed = 0;

    pthread_mutex_unlock(&dl_mutex);
    pthread_mutex_unlock(&dl_lifecycle_mutex);
    return 0;
}

/**
 * İzleyici thread'ini hemen uyandırıp sonlandırır ve bir kez özet raporu basar.
 */
void dl_stop_monitor(void) {
    pthread_mutex_lock(&dl_lifecycle_mutex);
    dl_stop_monitor_locked();
    pthread_mutex_unlock(&dl_lifecycle_mutex);
}

/**
 * Bir thread'in belirli bir kaynağı talep ettiğini (beklemeye geçtiğini) kaydeder.
 */
void dl_request_resource(int tid, int res_id) {
    pthread_mutex_lock(&dl_mutex);
    if (!dl_valid_ids_locked(tid, res_id)) {
        pthread_mutex_unlock(&dl_mutex);
        return;
    }

    /* Thread zaten başka bir kaynağı bekliyorsa önceki bekleyen sayacını düşür. */
    if (thread_waiting_for[tid] != -1) {
        int prev_res = thread_waiting_for[tid];
        if (prev_res >= 0 && prev_res < dl_num_resources && res_waiter_count[prev_res] > 0) {
            res_waiter_count[prev_res]--;
        }
    }

    thread_waiting_for[tid] = res_id;
    thread_wait_start_ms[tid] = now_ms();

    /* Kaynak başka bir thread'in elindeyse çekişme sayacını artır. */
    if (resource_owner[res_id] != -1 && resource_owner[res_id] != tid) {
        res_contention_count[res_id]++;
    }

    res_waiter_count[res_id]++;
    if (res_waiter_count[res_id] > res_max_waiters[res_id]) {
        res_max_waiters[res_id] = res_waiter_count[res_id];
    }

    pthread_mutex_unlock(&dl_mutex);
}

/**
 * Bir thread'in belirli bir kaynağı başarıyla elde ettiğini kaydeder.
 */
void dl_acquire_resource(int tid, int res_id) {
    pthread_mutex_lock(&dl_mutex);
    if (!dl_valid_ids_locked(tid, res_id)) {
        pthread_mutex_unlock(&dl_mutex);
        return;
    }

    /* Thread bir kaynağı bekliyorsa ilgili kaynağın bekleyen sayacını güvenli azalt. */
    if (thread_waiting_for[tid] != -1) {
        int waited_res = thread_waiting_for[tid];
        if (waited_res >= 0 && waited_res < dl_num_resources && res_waiter_count[waited_res] > 0) {
            res_waiter_count[waited_res]--;
        }
    }

    thread_waiting_for[tid] = -1;
    thread_wait_start_ms[tid] = -1.0;
    resource_owner[res_id] = tid;

    pthread_mutex_unlock(&dl_mutex);
}

/**
 * Bir thread'in tuttuğu kaynağı serbest bıraktığını kaydeder.
 * Yalnızca gerçekten kaynağın sahibi olan thread sahipliği temizleyebilir.
 */
void dl_release_resource(int tid, int res_id) {
    pthread_mutex_lock(&dl_mutex);
    if (!dl_valid_ids_locked(tid, res_id)) {
        pthread_mutex_unlock(&dl_mutex);
        return;
    }

    if (resource_owner[res_id] == tid) {
        resource_owner[res_id] = -1;
    }

    pthread_mutex_unlock(&dl_mutex);
}

/**
 * İzleyiciyi durdurur ve deadlock modülüne ait tüm kaynakları serbest bırakır.
 * Çift çağrıya ve dl_init yapılmamış duruma karşı güvenlidir.
 */
void dl_destroy(void) {
    pthread_mutex_lock(&dl_lifecycle_mutex);
    dl_destroy_locked();
    pthread_mutex_unlock(&dl_lifecycle_mutex);
}
