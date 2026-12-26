#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include "metrics.h"

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/stat.h>

/* CSV dosyası başlık satırı (dosya yoksa veya 0 byte ise yazılır). */
#define METRICS_CSV_HEADER \
    "experiment,elapsed_sec,produced,consumed,throughput_prod_s," \
    "throughput_cons_s,avg_prod_wait_ms,avg_cons_wait_ms,avg_block_ms," \
    "total_block_ms,deadlocks,deadlocks_per_min,cpu_user_s,cpu_sys_s,cpu_pct"

/*
 * Tüm metrik sayaçlarını ve süre toplamlarını koruyan dahili kilit.
 * Bilinçli olarak destroy edilmez; init öncesi / destroy sonrası çağrılar
 * yarış durumu olmadan güvenli no-op olarak döner.
 */
static pthread_mutex_t metrics_mutex = PTHREAD_MUTEX_INITIALIZER;

/*
 * CSV dosya I/O (varlık/boyut kontrolü, başlık ve satır yazma) işlemlerini
 * serileştiren ayrı kilit; metrics_mutex ile aynı anda tutulmaz.
 */
static pthread_mutex_t csv_mutex = PTHREAD_MUTEX_INITIALIZER;

static int m_initialized = 0;
static int m_num_threads = 0;

/* Thread bazlı metrik dizileri. */
static long *t_produced = NULL;
static double *t_prod_wait_ms = NULL;
static long *t_consumed = NULL;
static double *t_cons_wait_ms = NULL;
static double *t_block_ms = NULL;

/* Toplam metrik sayaçları. */
static long total_produced = 0;
static double total_prod_wait_ms = 0.0;
static long total_consumed = 0;
static double total_cons_wait_ms = 0.0;
static double total_block_ms = 0.0;
static long total_deadlocks = 0;

/* Hesaplanmış anlık rapor değerlerini tutan yardımcı yapı. */
typedef struct {
    long produced;
    long consumed;
    double throughput_prod_s;
    double throughput_cons_s;
    double throughput_total_s;
    double avg_prod_wait_ms;
    double avg_cons_wait_ms;
    double avg_block_ms;
    double total_block_ms;
    long deadlocks;
    double deadlocks_per_min;
    double cpu_user_s;
    double cpu_sys_s;
    double cpu_pct;
} MetricsSnapshot;

/**
 * getrusage(RUSAGE_SELF, ...) çıktısından saniye cinsinden timeval dönüştürür.
 */
static double tv_to_sec(const struct timeval *tv) {
    return (double)tv->tv_sec + (double)tv->tv_usec / 1000000.0;
}

/**
 * Toplam sayaçlardan ve süreç CPU kullanımından türetilmiş metrikleri hesaplar.
 */
static void metrics_compute_snapshot(long produced,
                                     double prod_wait_sum,
                                     long consumed,
                                     double cons_wait_sum,
                                     double block_sum,
                                     long deadlocks,
                                     double elapsed_sec,
                                     MetricsSnapshot *out) {
    struct rusage ru;

    memset(out, 0, sizeof(*out));
    out->produced = produced;
    out->consumed = consumed;
    out->total_block_ms = block_sum;
    out->deadlocks = deadlocks;

    if (produced > 0) {
        out->avg_prod_wait_ms = prod_wait_sum / (double)produced;
    }
    if (consumed > 0) {
        out->avg_cons_wait_ms = cons_wait_sum / (double)consumed;
        out->avg_block_ms = block_sum / (double)consumed;
    }

    if (getrusage(RUSAGE_SELF, &ru) == 0) {
        out->cpu_user_s = tv_to_sec(&ru.ru_utime);
        out->cpu_sys_s = tv_to_sec(&ru.ru_stime);
    }

    if (elapsed_sec > 0.0) {
        out->throughput_prod_s = (double)produced / elapsed_sec;
        out->throughput_cons_s = (double)consumed / elapsed_sec;
        out->throughput_total_s = (double)(produced + consumed) / elapsed_sec;
        out->deadlocks_per_min = ((double)deadlocks / elapsed_sec) * 60.0;
        out->cpu_pct = ((out->cpu_user_s + out->cpu_sys_s) / elapsed_sec) * 100.0;
    }
}

/**
 * Performans ve deadlock metrik toplama modülünü başlatır.
 */
int metrics_init(int num_threads) {
    if (num_threads <= 0) {
        return -1;
    }

    pthread_mutex_lock(&metrics_mutex);

    /* Önceden başlatılmışsa eski bellekleri temizle. */
    free(t_produced);
    free(t_prod_wait_ms);
    free(t_consumed);
    free(t_cons_wait_ms);
    free(t_block_ms);

    t_produced = (long *)calloc((size_t)num_threads, sizeof(long));
    t_prod_wait_ms = (double *)calloc((size_t)num_threads, sizeof(double));
    t_consumed = (long *)calloc((size_t)num_threads, sizeof(long));
    t_cons_wait_ms = (double *)calloc((size_t)num_threads, sizeof(double));
    t_block_ms = (double *)calloc((size_t)num_threads, sizeof(double));

    if (!t_produced || !t_prod_wait_ms || !t_consumed ||
        !t_cons_wait_ms || !t_block_ms) {
        free(t_produced);
        free(t_prod_wait_ms);
        free(t_consumed);
        free(t_cons_wait_ms);
        free(t_block_ms);
        t_produced = NULL;
        t_prod_wait_ms = NULL;
        t_consumed = NULL;
        t_cons_wait_ms = NULL;
        t_block_ms = NULL;
        m_num_threads = 0;
        m_initialized = 0;
        pthread_mutex_unlock(&metrics_mutex);
        return -1;
    }

    m_num_threads = num_threads;
    total_produced = 0;
    total_prod_wait_ms = 0.0;
    total_consumed = 0;
    total_cons_wait_ms = 0.0;
    total_block_ms = 0.0;
    total_deadlocks = 0;
    m_initialized = 1;

    pthread_mutex_unlock(&metrics_mutex);
    return 0;
}

/**
 * Bir üretici işlemini ve tamponda yer bekleyerek geçen süreyi kaydeder.
 */
void metrics_record_produce(int tid, double wait_ms) {
    if (wait_ms < 0.0) {
        wait_ms = 0.0;
    }

    pthread_mutex_lock(&metrics_mutex);
    if (!m_initialized || tid < 0 || tid >= m_num_threads) {
        pthread_mutex_unlock(&metrics_mutex);
        return;
    }

    t_produced[tid]++;
    t_prod_wait_ms[tid] += wait_ms;
    total_produced++;
    total_prod_wait_ms += wait_ms;
    pthread_mutex_unlock(&metrics_mutex);
}

/**
 * Bir tüketici işlemini, veri bekleme süresini ve bloklanma süresini kaydeder.
 */
void metrics_record_consume(int tid, double wait_ms, double block_ms) {
    if (wait_ms < 0.0) {
        wait_ms = 0.0;
    }
    if (block_ms < 0.0) {
        block_ms = 0.0;
    }

    pthread_mutex_lock(&metrics_mutex);
    if (!m_initialized || tid < 0 || tid >= m_num_threads) {
        pthread_mutex_unlock(&metrics_mutex);
        return;
    }

    t_consumed[tid]++;
    t_cons_wait_ms[tid] += wait_ms;
    t_block_ms[tid] += block_ms;
    total_consumed++;
    total_cons_wait_ms += wait_ms;
    total_block_ms += block_ms;
    pthread_mutex_unlock(&metrics_mutex);
}

/**
 * Deadlock izleyici tarafından tespit edilen bir kilitlenme olayını sayar.
 */
void metrics_record_deadlock(void) {
    pthread_mutex_lock(&metrics_mutex);
    if (m_initialized) {
        total_deadlocks++;
    }
    pthread_mutex_unlock(&metrics_mutex);
}

/**
 * Toplanan performans ve deadlock metriklerini hizalı Türkçe tablo hâlinde
 * standart çıktıya yazdırır.
 */
void metrics_print_summary(double elapsed_sec) {
    int n_threads;
    long produced;
    double prod_wait_sum;
    long consumed;
    double cons_wait_sum;
    double block_sum;
    long deadlocks;
    long *p_copy = NULL;
    double *pw_copy = NULL;
    long *c_copy = NULL;
    double *cw_copy = NULL;
    double *bl_copy = NULL;
    MetricsSnapshot snap;
    int i;

    pthread_mutex_lock(&metrics_mutex);
    if (!m_initialized) {
        pthread_mutex_unlock(&metrics_mutex);
        printf("[METRIK] Metrik modulu baslatilmamis.\n");
        return;
    }

    n_threads = m_num_threads;
    produced = total_produced;
    prod_wait_sum = total_prod_wait_ms;
    consumed = total_consumed;
    cons_wait_sum = total_cons_wait_ms;
    block_sum = total_block_ms;
    deadlocks = total_deadlocks;

    if (n_threads > 0) {
        p_copy = (long *)malloc((size_t)n_threads * sizeof(long));
        pw_copy = (double *)malloc((size_t)n_threads * sizeof(double));
        c_copy = (long *)malloc((size_t)n_threads * sizeof(long));
        cw_copy = (double *)malloc((size_t)n_threads * sizeof(double));
        bl_copy = (double *)malloc((size_t)n_threads * sizeof(double));
        if (p_copy && pw_copy && c_copy && cw_copy && bl_copy) {
            memcpy(p_copy, t_produced, (size_t)n_threads * sizeof(long));
            memcpy(pw_copy, t_prod_wait_ms, (size_t)n_threads * sizeof(double));
            memcpy(c_copy, t_consumed, (size_t)n_threads * sizeof(long));
            memcpy(cw_copy, t_cons_wait_ms, (size_t)n_threads * sizeof(double));
            memcpy(bl_copy, t_block_ms, (size_t)n_threads * sizeof(double));
        } else {
            free(p_copy);
            free(pw_copy);
            free(c_copy);
            free(cw_copy);
            free(bl_copy);
            p_copy = NULL;
            pw_copy = NULL;
            c_copy = NULL;
            cw_copy = NULL;
            bl_copy = NULL;
        }
    }
    pthread_mutex_unlock(&metrics_mutex);

    metrics_compute_snapshot(produced, prod_wait_sum, consumed, cons_wait_sum,
                             block_sum, deadlocks, elapsed_sec, &snap);

    printf("\n+----------------------------------+----------------------+\n");
    printf("| PERFORMANS VE DEADLOCK OZETI     |                DEGER |\n");
    printf("+----------------------------------+----------------------+\n");
    printf("| Gecen sure (sn)                  | %20.3f |\n", elapsed_sec > 0.0 ? elapsed_sec : 0.0);
    printf("| Toplam uretim                    | %20ld |\n", snap.produced);
    printf("| Toplam tuketim                   | %20ld |\n", snap.consumed);
    printf("| Uretim hizi (islem/sn)           | %20.2f |\n", snap.throughput_prod_s);
    printf("| Tuketim hizi (islem/sn)          | %20.2f |\n", snap.throughput_cons_s);
    printf("| Toplam islem hizi (islem/sn)     | %20.2f |\n", snap.throughput_total_s);
    printf("| Ort. uretim bekleme (ms)         | %20.3f |\n", snap.avg_prod_wait_ms);
    printf("| Ort. tuketim bekleme (ms)        | %20.3f |\n", snap.avg_cons_wait_ms);
    printf("| Ort. bloke suresi (ms)           | %20.3f |\n", snap.avg_block_ms);
    printf("| Toplam bloke suresi (ms)         | %20.3f |\n", snap.total_block_ms);
    printf("| Deadlock sayisi                  | %20ld |\n", snap.deadlocks);
    printf("| Deadlock orani (olay/dk)         | %20.2f |\n", snap.deadlocks_per_min);
    printf("| CPU user suresi (sn)             | %20.4f |\n", snap.cpu_user_s);
    printf("| CPU sys suresi (sn)              | %20.4f |\n", snap.cpu_sys_s);
    printf("| Yaklasik CPU kullanimi (%%) *     | %20.2f |\n", snap.cpu_pct);
    printf("+----------------------------------+----------------------+\n");
    printf("(*) Cok cekirdekli sistemlerde toplam CPU yuzdesi %%100'u asabilir.\n");

    if (p_copy && pw_copy && c_copy && cw_copy && bl_copy) {
        printf("\nThread Bazli Dokum:\n");
        printf("  %-6s %10s %14s %10s %14s %14s\n",
               "TID", "Uretim", "OrtUretBek(ms)", "Tuketim", "OrtTukBek(ms)", "BlokeTop(ms)");
        printf("  ------------------------------------------------------------------------\n");
        for (i = 0; i < n_threads; i++) {
            double avg_pw = p_copy[i] > 0 ? pw_copy[i] / (double)p_copy[i] : 0.0;
            double avg_cw = c_copy[i] > 0 ? cw_copy[i] / (double)c_copy[i] : 0.0;
            printf("  T%-5d %10ld %14.3f %10ld %14.3f %14.3f\n",
                   i, p_copy[i], avg_pw, c_copy[i], avg_cw, bl_copy[i]);
        }
    }
    fflush(stdout);

    free(p_copy);
    free(pw_copy);
    free(c_copy);
    free(cw_copy);
    free(bl_copy);
}

/**
 * Toplanan deney sonuçlarını belirtilen CSV dosyasına ekler.
 * Dosya yoksa veya boşsa (0 byte) önce başlık satırı yazılır.
 */
int metrics_export_csv(const char *path, const char *exp_name, double elapsed_sec) {
    struct stat st;
    int need_header = 0;
    FILE *fp;
    long produced;
    double prod_wait_sum;
    long consumed;
    double cons_wait_sum;
    double block_sum;
    long deadlocks;
    MetricsSnapshot snap;
    const char *safe_exp;

    if (!path || path[0] == '\0') {
        return -1;
    }

    safe_exp = (exp_name && exp_name[0] != '\0') ? exp_name : "unnamed";

    pthread_mutex_lock(&metrics_mutex);
    if (!m_initialized) {
        pthread_mutex_unlock(&metrics_mutex);
        return -1;
    }
    produced = total_produced;
    prod_wait_sum = total_prod_wait_ms;
    consumed = total_consumed;
    cons_wait_sum = total_cons_wait_ms;
    block_sum = total_block_ms;
    deadlocks = total_deadlocks;
    pthread_mutex_unlock(&metrics_mutex);

    metrics_compute_snapshot(produced, prod_wait_sum, consumed, cons_wait_sum,
                             block_sum, deadlocks, elapsed_sec, &snap);

    pthread_mutex_lock(&csv_mutex);

    if (stat(path, &st) != 0 || st.st_size == 0) {
        need_header = 1;
    }

    fp = fopen(path, "a");
    if (!fp) {
        pthread_mutex_unlock(&csv_mutex);
        return -1;
    }

    if (need_header) {
        if (fprintf(fp, "%s\n", METRICS_CSV_HEADER) < 0) {
            fclose(fp);
            pthread_mutex_unlock(&csv_mutex);
            return -1;
        }
    }

    if (fprintf(fp, "%s,%.3f,%ld,%ld,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%ld,%.3f,%.6f,%.6f,%.2f\n",
                safe_exp,
                elapsed_sec > 0.0 ? elapsed_sec : 0.0,
                snap.produced,
                snap.consumed,
                snap.throughput_prod_s,
                snap.throughput_cons_s,
                snap.avg_prod_wait_ms,
                snap.avg_cons_wait_ms,
                snap.avg_block_ms,
                snap.total_block_ms,
                snap.deadlocks,
                snap.deadlocks_per_min,
                snap.cpu_user_s,
                snap.cpu_sys_s,
                snap.cpu_pct) < 0) {
        fclose(fp);
        pthread_mutex_unlock(&csv_mutex);
        return -1;
    }

    if (fclose(fp) != 0) {
        pthread_mutex_unlock(&csv_mutex);
        return -1;
    }

    pthread_mutex_unlock(&csv_mutex);
    return 0;
}

/**
 * Metrik modülüne ait bellek kaynaklarını serbest bırakır.
 * Çift çağrıya ve metrics_init yapılmamış duruma karşı güvenlidir.
 */
void metrics_destroy(void) {
    pthread_mutex_lock(&metrics_mutex);
    if (m_initialized) {
        free(t_produced);
        free(t_prod_wait_ms);
        free(t_consumed);
        free(t_cons_wait_ms);
        free(t_block_ms);

        t_produced = NULL;
        t_prod_wait_ms = NULL;
        t_consumed = NULL;
        t_cons_wait_ms = NULL;
        t_block_ms = NULL;

        m_num_threads = 0;
        total_produced = 0;
        total_prod_wait_ms = 0.0;
        total_consumed = 0;
        total_cons_wait_ms = 0.0;
        total_block_ms = 0.0;
        total_deadlocks = 0;
        m_initialized = 0;
    }
    pthread_mutex_unlock(&metrics_mutex);
}
