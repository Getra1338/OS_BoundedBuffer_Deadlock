#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include "deadlock.h"
#include "metrics.h"
#include "utils.h"

#include <fcntl.h>
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define EXPECTED_CSV_HEADER \
    "experiment,elapsed_sec,produced,consumed,throughput_prod_s," \
    "throughput_cons_s,avg_prod_wait_ms,avg_cons_wait_ms,avg_block_ms," \
    "total_block_ms,deadlocks,deadlocks_per_min,cpu_user_s,cpu_sys_s,cpu_pct"

typedef struct {
    char experiment[64];
    double elapsed_sec;
    long produced;
    long consumed;
    double throughput_prod_s;
    double throughput_cons_s;
    double avg_prod_wait_ms;
    double avg_cons_wait_ms;
    double avg_block_ms;
    double total_block_ms;
    long deadlocks;
    double deadlocks_per_min;
    double cpu_user_s;
    double cpu_sys_s;
    double cpu_pct;
} CsvRow;

/**
 * Geçici CSV dosyasına mevcut metrikleri dışa aktarır, başlık + son veri
 * satırını ayrıştırır ve ardından dosyayı (remove_after != 0 ise) siler.
 */
static int export_and_read_csv(const char *path,
                               const char *exp_name,
                               double elapsed_sec,
                               int check_header,
                               int remove_after,
                               CsvRow *out) {
    FILE *fp;
    char header[512];
    char line[512];
    char last_line[512];
    int n;

    if (metrics_export_csv(path, exp_name, elapsed_sec) != 0) {
        return -1;
    }

    fp = fopen(path, "r");
    if (!fp) {
        return -1;
    }

    if (!fgets(header, sizeof(header), fp)) {
        fclose(fp);
        return -1;
    }
    header[strcspn(header, "\r\n")] = '\0';

    if (check_header && strcmp(header, EXPECTED_CSV_HEADER) != 0) {
        fprintf(stderr, "Beklenen CSV basligi eslesmedi!\n  Alinan: %s\n", header);
        fclose(fp);
        if (remove_after) {
            remove(path);
        }
        return -1;
    }

    last_line[0] = '\0';
    while (fgets(line, sizeof(line), fp)) {
        line[strcspn(line, "\r\n")] = '\0';
        if (line[0] != '\0') {
            strncpy(last_line, line, sizeof(last_line) - 1);
            last_line[sizeof(last_line) - 1] = '\0';
        }
    }
    fclose(fp);

    if (remove_after) {
        remove(path);
    }

    if (last_line[0] == '\0') {
        return -1;
    }

    n = sscanf(last_line,
               "%63[^,],%lf,%ld,%ld,%lf,%lf,%lf,%lf,%lf,%lf,%ld,%lf,%lf,%lf,%lf",
               out->experiment,
               &out->elapsed_sec,
               &out->produced,
               &out->consumed,
               &out->throughput_prod_s,
               &out->throughput_cons_s,
               &out->avg_prod_wait_ms,
               &out->avg_cons_wait_ms,
               &out->avg_block_ms,
               &out->total_block_ms,
               &out->deadlocks,
               &out->deadlocks_per_min,
               &out->cpu_user_s,
               &out->cpu_sys_s,
               &out->cpu_pct);

    return (n == 15) ? 0 : -1;
}

/* --- Senaryo 1: 2 thread klasik döngü (T0: R0->R1, T1: R1->R0) --- */
static int test_scenario_1_two_thread_cycle(void) {
    const char *csv = "/tmp/test_dl_s1.csv";
    CsvRow row;
    int pass = 0;

    printf("\n[Senaryo 1] 2 thread dongusel bekleme (pozitif)...\n");
    remove(csv);

    if (metrics_init(2) != 0 || dl_init(2, 2) != 0) {
        goto done;
    }

    /* T0: R0 tutuyor, R1 bekliyor. T1: R1 tutuyor, R0 bekliyor. */
    dl_acquire_resource(0, 0);
    dl_acquire_resource(1, 1);
    dl_request_resource(0, 1);
    dl_request_resource(1, 0);

    if (dl_start_monitor(50) != 0) {
        goto done;
    }
    sleep_ms(260);
    dl_stop_monitor();

    if (export_and_read_csv(csv, "s1_2thread_cycle", 0.26, 1, 1, &row) != 0) {
        goto done;
    }

    /* Sabit döngü en az 1 kez tespit edilmeli ve her taramada şişirilmemeli. */
    pass = (row.deadlocks == 1);
    printf("[Senaryo 1] Olculen deadlock sayisi: %ld (beklenen: 1)\n", row.deadlocks);

done:
    remove(csv);
    dl_destroy();
    metrics_destroy();
    printf("[Senaryo 1] %s\n", pass ? "PASS" : "FAIL");
    return pass;
}

/* --- Senaryo 2: 3 thread döngü (T0: R0->R1, T1: R1->R2, T2: R2->R0) --- */
static int test_scenario_2_three_thread_cycle(void) {
    const char *csv = "/tmp/test_dl_s2.csv";
    CsvRow row;
    int pass = 0;

    printf("\n[Senaryo 2] 3 thread dongusel bekleme (pozitif)...\n");
    remove(csv);

    if (metrics_init(3) != 0 || dl_init(3, 3) != 0) {
        goto done;
    }

    dl_acquire_resource(0, 0);
    dl_acquire_resource(1, 1);
    dl_acquire_resource(2, 2);

    dl_request_resource(0, 1);
    dl_request_resource(1, 2);
    dl_request_resource(2, 0);

    if (dl_start_monitor(50) != 0) {
        goto done;
    }
    sleep_ms(260);
    dl_stop_monitor();

    if (export_and_read_csv(csv, "s2_3thread_cycle", 0.26, 1, 1, &row) != 0) {
        goto done;
    }

    pass = (row.deadlocks == 1);
    printf("[Senaryo 2] Olculen deadlock sayisi: %ld (beklenen: 1)\n", row.deadlocks);

done:
    remove(csv);
    dl_destroy();
    metrics_destroy();
    printf("[Senaryo 2] %s\n", pass ? "PASS" : "FAIL");
    return pass;
}

/* --- Senaryo 3: Normal kullanım (aynı kilit sırası -> 0 deadlock) --- */
typedef struct {
    int tid;
    pthread_mutex_t *r0;
    pthread_mutex_t *r1;
} NormalWorkerArgs;

static void *normal_worker(void *arg) {
    NormalWorkerArgs *a = (NormalWorkerArgs *)arg;
    int i;

    for (i = 0; i < 10; i++) {
        /* Tüm thread'ler her zaman R0 -> R1 sırasıyla kilit alır. */
        dl_request_resource(a->tid, 0);
        pthread_mutex_lock(a->r0);
        dl_acquire_resource(a->tid, 0);

        dl_request_resource(a->tid, 1);
        pthread_mutex_lock(a->r1);
        dl_acquire_resource(a->tid, 1);

        sleep_ms(5);

        pthread_mutex_unlock(a->r1);
        dl_release_resource(a->tid, 1);

        pthread_mutex_unlock(a->r0);
        dl_release_resource(a->tid, 0);
    }

    return NULL;
}

static int test_scenario_3_normal_no_deadlock(void) {
    const char *csv = "/tmp/test_dl_s3.csv";
    pthread_mutex_t r0 = PTHREAD_MUTEX_INITIALIZER;
    pthread_mutex_t r1 = PTHREAD_MUTEX_INITIALIZER;
    pthread_t th[3];
    NormalWorkerArgs args[3];
    CsvRow row;
    int i;
    int pass = 0;

    printf("\n[Senaryo 3] Normal kullanim - ayni kilit sirasi (negatif)...\n");
    remove(csv);

    if (metrics_init(3) != 0 || dl_init(3, 2) != 0) {
        goto done;
    }
    if (dl_start_monitor(30) != 0) {
        goto done;
    }

    for (i = 0; i < 3; i++) {
        args[i].tid = i;
        args[i].r0 = &r0;
        args[i].r1 = &r1;
        if (pthread_create(&th[i], NULL, normal_worker, &args[i]) != 0) {
            int j;
            for (j = 0; j < i; j++) {
                pthread_join(th[j], NULL);
            }
            goto done;
        }
    }
    for (i = 0; i < 3; i++) {
        pthread_join(th[i], NULL);
    }

    dl_stop_monitor();

    if (export_and_read_csv(csv, "s3_normal_order", 0.30, 1, 1, &row) != 0) {
        goto done;
    }

    pass = (row.deadlocks == 0);
    printf("[Senaryo 3] Olculen deadlock sayisi: %ld (beklenen: 0)\n", row.deadlocks);

done:
    remove(csv);
    dl_destroy();
    metrics_destroy();
    pthread_mutex_destroy(&r0);
    pthread_mutex_destroy(&r1);
    printf("[Senaryo 3] %s\n", pass ? "PASS" : "FAIL");
    return pass;
}

/* --- Senaryo 4: Bloke olmuş thread'ler ve kaynak çekişmesi --- */
static int test_scenario_4_blocked_and_contention(void) {
    const char *csv = "/tmp/test_dl_s4.csv";
    const char *cap_path = "/tmp/test_dl_s4_stdout.tmp";
    CsvRow row;
    int saved_stdout = -1;
    int cap_fd = -1;
    char *captured = NULL;
    long cap_len = 0;
    FILE *fp;
    int pass = 0;

    printf("\n[Senaryo 4] Bloke thread (700 ms) ve kaynak cekismesi...\n");
    fflush(stdout);
    remove(csv);
    remove(cap_path);

    if (metrics_init(3) != 0 || dl_init(3, 1) != 0) {
        goto done;
    }

    /* Çıktıyı yakalayıp test sonunda hem ekrana bas hem de içerik doğrula. */
    saved_stdout = dup(STDOUT_FILENO);
    cap_fd = open(cap_path, O_CREAT | O_TRUNC | O_WRONLY, 0600);
    if (saved_stdout < 0 || cap_fd < 0) {
        goto done;
    }
    dup2(cap_fd, STDOUT_FILENO);
    close(cap_fd);
    cap_fd = -1;

    /* T0 kaynağı 700 ms tutarken T1 ve T2 aynı kaynağı bekler. */
    dl_acquire_resource(0, 0);
    dl_request_resource(1, 0);
    dl_request_resource(2, 0);

    if (dl_start_monitor(100) != 0) {
        goto restore_stdout;
    }
    sleep_ms(700);
    dl_stop_monitor();

    /* Çift dl_destroy çağrısının çökmediğini ve özeti tekrar basmadığını sına. */
    dl_destroy();
    dl_destroy();

restore_stdout:
    fflush(stdout);
    if (saved_stdout >= 0) {
        dup2(saved_stdout, STDOUT_FILENO);
        close(saved_stdout);
        saved_stdout = -1;
    }

    fp = fopen(cap_path, "r");
    if (fp) {
        fseek(fp, 0, SEEK_END);
        cap_len = ftell(fp);
        fseek(fp, 0, SEEK_SET);
        if (cap_len > 0) {
            captured = (char *)malloc((size_t)cap_len + 1);
            if (captured) {
                size_t rd = fread(captured, 1, (size_t)cap_len, fp);
                captured[rd] = '\0';
                printf("%s", captured);
                fflush(stdout);
            }
        }
        fclose(fp);
    }

    if (export_and_read_csv(csv, "s4_blocked_contention", 0.70, 1, 1, &row) != 0) {
        goto done;
    }

    if (captured != NULL) {
        int has_t1 = (strstr(captured, "Bloke thread: T1, kaynak R0") != NULL);
        int has_t2 = (strstr(captured, "Bloke thread: T2, kaynak R0") != NULL);
        int r0_contention = -1;
        int r0_max_waiters = -1;
        const char *r0_line = strstr(captured, "R0 -> cekisme:");
        if (r0_line != NULL) {
            sscanf(r0_line, "R0 -> cekisme: %d, maks. eszamanli bekleyen: %d",
                   &r0_contention, &r0_max_waiters);
        }
        pass = (row.deadlocks == 0 && has_t1 && has_t2 &&
                r0_contention == 2 && r0_max_waiters == 2);
        printf("[Senaryo 4] deadlocks=%ld, T1_bloke=%d, T2_bloke=%d, R0_cekisme=%d\n",
               row.deadlocks, has_t1, has_t2, r0_contention);
    }

done:
    if (cap_fd >= 0) {
        close(cap_fd);
    }
    if (saved_stdout >= 0) {
        dup2(saved_stdout, STDOUT_FILENO);
        close(saved_stdout);
    }
    free(captured);
    remove(cap_path);
    remove(csv);
    dl_destroy();
    metrics_destroy();
    printf("[Senaryo 4] %s\n", pass ? "PASS" : "FAIL");
    return pass;
}

/* --- Senaryo 5: Metrik ve 4-thread eşzamanlılık stresi --- */
#define S5_THREADS 4
#define S5_ITERS   1000

typedef struct {
    int tid;
} StressArgs;

static void *metrics_stress_worker(void *arg) {
    StressArgs *a = (StressArgs *)arg;
    int i;

    for (i = 0; i < S5_ITERS; i++) {
        metrics_record_produce(a->tid, 2.5);
        metrics_record_consume(a->tid, 1.5, 0.5);
    }
    return NULL;
}

static int approx_eq(double a, double b, double eps) {
    return fabs(a - b) <= eps;
}

static int test_scenario_5_metrics_stress(void) {
    const char *csv = "/tmp/test_metrics.csv";
    pthread_t th[S5_THREADS];
    StressArgs args[S5_THREADS];
    CsvRow row;
    int i;
    int pass = 0;
    long expected_count = (long)S5_THREADS * S5_ITERS;
    double expected_total_block = (double)expected_count * 0.5;

    printf("\n[Senaryo 5] 4-thread metrik stresi ve CSV disa aktarimi...\n");
    remove(csv);

    if (metrics_init(S5_THREADS) != 0) {
        goto done;
    }

    for (i = 0; i < S5_THREADS; i++) {
        args[i].tid = i;
        if (pthread_create(&th[i], NULL, metrics_stress_worker, &args[i]) != 0) {
            int j;
            for (j = 0; j < i; j++) {
                pthread_join(th[j], NULL);
            }
            goto done;
        }
    }
    for (i = 0; i < S5_THREADS; i++) {
        pthread_join(th[i], NULL);
    }

    metrics_print_summary(2.0);

    if (export_and_read_csv(csv, "s5_metrics_stress", 2.0, 1, 1, &row) != 0) {
        goto done;
    }

    pass = (row.produced == expected_count &&
            row.consumed == expected_count &&
            approx_eq(row.avg_prod_wait_ms, 2.5, 0.01) &&
            approx_eq(row.avg_cons_wait_ms, 1.5, 0.01) &&
            approx_eq(row.avg_block_ms, 0.5, 0.01) &&
            approx_eq(row.total_block_ms, expected_total_block, 0.1) &&
            row.deadlocks == 0);

    printf("[Senaryo 5] prod=%ld cons=%ld avg_pw=%.3f avg_cw=%.3f avg_bl=%.3f tot_bl=%.1f dl=%ld\n",
           row.produced, row.consumed, row.avg_prod_wait_ms,
           row.avg_cons_wait_ms, row.avg_block_ms, row.total_block_ms,
           row.deadlocks);

done:
    remove(csv);
    /* Çift metrics_destroy çağrısının güvenli olduğunu doğrula. */
    metrics_destroy();
    metrics_destroy();
    printf("[Senaryo 5] %s\n", pass ? "PASS" : "FAIL");
    return pass;
}

/* --- Senaryo 6: Tek taramada çoklu bağımsız (düğüm-ayrık) döngü --- */
static int test_scenario_6_multi_disjoint_cycles(void) {
    const char *csv = "/tmp/test_dl_s6.csv";
    const char *cap_path = "/tmp/test_dl_s6_stdout.tmp";
    CsvRow row;
    int saved_stdout = -1;
    int cap_fd = -1;
    char *captured = NULL;
    long cap_len = 0;
    FILE *fp;
    int pass = 0;

    printf("\n[Senaryo 6] Coklu bagimsiz dongu tespiti (T0<->T1 ve T2<->T3)...\n");
    fflush(stdout);
    remove(csv);
    remove(cap_path);

    if (metrics_init(4) != 0 || dl_init(4, 4) != 0) {
        goto done;
    }

    saved_stdout = dup(STDOUT_FILENO);
    cap_fd = open(cap_path, O_CREAT | O_TRUNC | O_WRONLY, 0600);
    if (saved_stdout < 0 || cap_fd < 0) {
        goto done;
    }
    dup2(cap_fd, STDOUT_FILENO);
    close(cap_fd);
    cap_fd = -1;

    /* 1. döngü: T0(R0->R1), T1(R1->R0) */
    dl_acquire_resource(0, 0);
    dl_acquire_resource(1, 1);
    dl_request_resource(0, 1);
    dl_request_resource(1, 0);

    /* 2. döngü: T2(R2->R3), T3(R3->R2) */
    dl_acquire_resource(2, 2);
    dl_acquire_resource(3, 3);
    dl_request_resource(2, 3);
    dl_request_resource(3, 2);

    if (dl_start_monitor(50) != 0) {
        goto restore_stdout;
    }
    sleep_ms(260);
    dl_stop_monitor();

restore_stdout:
    fflush(stdout);
    if (saved_stdout >= 0) {
        dup2(saved_stdout, STDOUT_FILENO);
        close(saved_stdout);
        saved_stdout = -1;
    }

    fp = fopen(cap_path, "r");
    if (fp) {
        fseek(fp, 0, SEEK_END);
        cap_len = ftell(fp);
        fseek(fp, 0, SEEK_SET);
        if (cap_len > 0) {
            captured = (char *)malloc((size_t)cap_len + 1);
            if (captured) {
                size_t rd = fread(captured, 1, (size_t)cap_len, fp);
                captured[rd] = '\0';
                printf("%s", captured);
                fflush(stdout);
            }
        }
        fclose(fp);
    }

    if (export_and_read_csv(csv, "s6_multi_cycles", 0.26, 1, 1, &row) != 0) {
        goto done;
    }

    if (captured != NULL) {
        int has_c1 = (strstr(captured, "T0 -> R1 -> T1 -> R0 -> T0") != NULL);
        int has_c2 = (strstr(captured, "T2 -> R3 -> T3 -> R2 -> T2") != NULL);
        pass = (row.deadlocks == 2 && has_c1 && has_c2);
        printf("[Senaryo 6] Olculen deadlock sayisi: %ld (beklenen: 2), dongu1=%d, dongu2=%d\n",
               row.deadlocks, has_c1, has_c2);
    }

done:
    if (cap_fd >= 0) {
        close(cap_fd);
    }
    if (saved_stdout >= 0) {
        dup2(saved_stdout, STDOUT_FILENO);
        close(saved_stdout);
    }
    free(captured);
    remove(cap_path);
    remove(csv);
    dl_destroy();
    metrics_destroy();
    printf("[Senaryo 6] %s\n", pass ? "PASS" : "FAIL");
    return pass;
}

/* --- Senaryo 7: Eşzamanlı yaşam döngüsü + CSV başlık yarışı --- */
#define S7_LC_THREADS  2
#define S7_LC_ITERS    5
#define S7_CSV_THREADS 4

typedef struct {
    pthread_barrier_t *barrier;
} LifecycleRaceArgs;

static void *lifecycle_race_worker(void *arg) {
    LifecycleRaceArgs *a = (LifecycleRaceArgs *)arg;
    int i;

    for (i = 0; i < S7_LC_ITERS; i++) {
        pthread_barrier_wait(a->barrier);
        (void)dl_start_monitor(10);
        pthread_barrier_wait(a->barrier);
        sleep_ms(15);
        pthread_barrier_wait(a->barrier);
        dl_stop_monitor();
    }
    return NULL;
}

typedef struct {
    int tid;
    const char *csv_path;
    pthread_barrier_t *barrier;
    int rc;
} CsvRaceArgs;

static void *csv_race_worker(void *arg) {
    CsvRaceArgs *a = (CsvRaceArgs *)arg;
    char exp_name[32];

    snprintf(exp_name, sizeof(exp_name), "s7_t%d", a->tid);
    pthread_barrier_wait(a->barrier);
    a->rc = metrics_export_csv(a->csv_path, exp_name, 1.0);
    return NULL;
}

static int test_scenario_7_lifecycle_and_csv_race(void) {
    const char *race_csv = "/tmp/test_metrics_race.csv";
    pthread_t lc_th[S7_LC_THREADS];
    pthread_barrier_t lc_barrier;
    LifecycleRaceArgs lc_args;
    int lc_barrier_init = 0;
    int lc_pass = 0;

    pthread_t csv_th[S7_CSV_THREADS];
    pthread_barrier_t csv_barrier;
    CsvRaceArgs csv_args[S7_CSV_THREADS];
    int csv_barrier_init = 0;
    int csv_rc_ok = 1;
    int header_count = 0;
    int data_count = 0;
    int total_lines = 0;
    int csv_pass = 0;
    int pass = 0;
    FILE *fp;
    char line[512];
    int i;

    printf("\n[Senaryo 7] Eszamanli yasam dongusu ve CSV baslik yarisi...\n");
    remove(race_csv);

    /* Bölüm A: 2 thread eşzamanlı dl_start_monitor / dl_stop_monitor + çift dl_destroy. */
    if (metrics_init(2) != 0 || dl_init(2, 2) != 0) {
        goto done;
    }
    if (pthread_barrier_init(&lc_barrier, NULL, S7_LC_THREADS) != 0) {
        goto done;
    }
    lc_barrier_init = 1;
    lc_args.barrier = &lc_barrier;

    for (i = 0; i < S7_LC_THREADS; i++) {
        if (pthread_create(&lc_th[i], NULL, lifecycle_race_worker, &lc_args) != 0) {
            int j;
            for (j = 0; j < i; j++) {
                pthread_join(lc_th[j], NULL);
            }
            goto done;
        }
    }
    for (i = 0; i < S7_LC_THREADS; i++) {
        pthread_join(lc_th[i], NULL);
    }

    dl_destroy();
    dl_destroy();
    lc_pass = (dl_start_monitor(10) < 0);
    metrics_destroy();

    /* Bölüm B: 4 thread eşzamanlı metrics_export_csv -> tam 1 başlık + 4 veri satırı. */
    if (metrics_init(S7_CSV_THREADS) != 0) {
        goto done;
    }
    for (i = 0; i < S7_CSV_THREADS; i++) {
        metrics_record_produce(i, 1.0);
    }

    if (pthread_barrier_init(&csv_barrier, NULL, S7_CSV_THREADS) != 0) {
        goto done;
    }
    csv_barrier_init = 1;

    for (i = 0; i < S7_CSV_THREADS; i++) {
        csv_args[i].tid = i;
        csv_args[i].csv_path = race_csv;
        csv_args[i].barrier = &csv_barrier;
        csv_args[i].rc = -1;
        if (pthread_create(&csv_th[i], NULL, csv_race_worker, &csv_args[i]) != 0) {
            int j;
            for (j = 0; j < i; j++) {
                pthread_join(csv_th[j], NULL);
            }
            goto done;
        }
    }
    for (i = 0; i < S7_CSV_THREADS; i++) {
        pthread_join(csv_th[i], NULL);
        if (csv_args[i].rc != 0) {
            csv_rc_ok = 0;
        }
    }

    fp = fopen(race_csv, "r");
    if (fp) {
        while (fgets(line, sizeof(line), fp)) {
            line[strcspn(line, "\r\n")] = '\0';
            if (line[0] == '\0') {
                continue;
            }
            total_lines++;
            if (strcmp(line, EXPECTED_CSV_HEADER) == 0) {
                header_count++;
            } else {
                CsvRow row;
                int n = sscanf(line,
                               "%63[^,],%lf,%ld,%ld,%lf,%lf,%lf,%lf,%lf,%lf,%ld,%lf,%lf,%lf,%lf",
                               row.experiment,
                               &row.elapsed_sec,
                               &row.produced,
                               &row.consumed,
                               &row.throughput_prod_s,
                               &row.throughput_cons_s,
                               &row.avg_prod_wait_ms,
                               &row.avg_cons_wait_ms,
                               &row.avg_block_ms,
                               &row.total_block_ms,
                               &row.deadlocks,
                               &row.deadlocks_per_min,
                               &row.cpu_user_s,
                               &row.cpu_sys_s,
                               &row.cpu_pct);
                if (n == 15) {
                    data_count++;
                }
            }
        }
        fclose(fp);
    }

    csv_pass = (csv_rc_ok && total_lines == 5 && header_count == 1 && data_count == 4);
    pass = (lc_pass && csv_pass);
    printf("[Senaryo 7] lifecycle=%d, csv_rc_ok=%d, total_lines=%d, headers=%d, data_rows=%d\n",
           lc_pass, csv_rc_ok, total_lines, header_count, data_count);

done:
    if (lc_barrier_init) {
        pthread_barrier_destroy(&lc_barrier);
    }
    if (csv_barrier_init) {
        pthread_barrier_destroy(&csv_barrier);
    }
    remove(race_csv);
    dl_destroy();
    metrics_destroy();
    printf("[Senaryo 7] %s\n", pass ? "PASS" : "FAIL");
    return pass;
}

int main(void) {
    int passed = 0;
    const int total = 7;

    printf("=== Deadlock ve Metrik Otomatik Test Paketi ===\n");

    passed += test_scenario_1_two_thread_cycle();
    passed += test_scenario_2_three_thread_cycle();
    passed += test_scenario_3_normal_no_deadlock();
    passed += test_scenario_4_blocked_and_contention();
    passed += test_scenario_5_metrics_stress();
    passed += test_scenario_6_multi_disjoint_cycles();
    passed += test_scenario_7_lifecycle_and_csv_race();

    printf("\n=== Sonuc: %d/%d senaryo PASS ===\n", passed, total);
    return (passed == total) ? 0 : 1;
}
