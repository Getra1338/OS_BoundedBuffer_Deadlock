/*
 * Altyapı modülleri (config, buffer, logger) için bağımsız testler.
 *
 * Proje kökünden derleme ve çalıştırma:
 *   gcc -Wall -Wextra -pthread -Isrc/common -Isrc tests/test_infra.c src/common/utils.c \
 *       src/buffer.c src/config.c src/logger.c src/deadlock.c src/metrics.c \
 *       -o /tmp/test_infra && LOG_LOCKS=0 /tmp/test_infra > /dev/null
 *
 * Sonuçlar stderr'e, tampon logları stdout'a yazılır.
 */
#include "buffer.h"
#include "config.h"
#include "deadlock.h"
#include "logger.h"
#include "metrics.h"

#include <stdio.h>
#include <string.h>

#define TMP_CFG "/tmp/test_infra.cfg"
#define ITEMS 2000              /* Stres testinde üretici başına öğe */

static int failures = 0;

#define CHECK(cond, name) do {                                         \
        int ok_ = (cond);                                              \
        fprintf(stderr, "[%s] %s\n", ok_ ? "GECTI" : "KALDI", name);   \
        failures += !ok_;                                              \
    } while (0)

/* Verilen metni geçici dosyaya yazıp config olarak yükler. */
static int load_text(const char *text, Config *cfg) {
    FILE *fp = fopen(TMP_CFG, "w");

    if (fp == NULL) {
        return -2;
    }
    fputs(text, fp);
    fclose(fp);
    return config_load(TMP_CFG, cfg);
}

/* Şartnamedeki örnek yapılandırma ve hatalı girdiler. */
static void test_config(void) {
    static const char *const bad[] = {
        "A[5]\nt:1\nP1>A\nA>C1\n",                    /* 3'ten az thread */
        "A[0]\nt:1\nP1>A\nP2>A\nA>C1\n",              /* boyut 0 */
        "A[5]\nP1>A\nP2>A\nA>C1\n",                   /* t yok */
        "A[5]\nt:1\nP1>B\nP2>A\nA>C1\n",              /* tanımsız tampon */
        "A[5]\nt:1\nP1>A\nP1>A\nA>C1\n",              /* yinelenen thread */
        "A[5]\nt:1\nP1>A\nP2>A\nA>C1\nC9:5\n",        /* tanımsız thread süresi */
        "A[5]\nt:1\nP1>A\nP2>A\nA>C1\nP1:-3\n",       /* negatif süre */
        "A[5]\nt:1\nP1>A\nP2>A\nA>C1>A\n",            /* aynı giriş/çıkış */
        "A[5]\nt:1\nC1>A\nP2>A\nA>C2\n",              /* C üretici olamaz */
        "A[5\nt:1\nP1>A\nP2>A\nA>C1\n",               /* eksik parantez */
        "A[5]\nt:1\nP1>A\nP2>A\nA>C1\nmerhaba\n",     /* tanınmayan satır */
        "A[5]\nt:1\n>\n[\n:\n",                       /* yalnız ayraçlar */
        ""                                            /* boş dosya */
    };
    Config cfg;
    size_t i;
    int n;
    char path[64];

    n = load_text("P1:2 //sure once\r\nA[22] //yorum\r\nB[12]\r\nt:20\r\nP1>A\r\n"
                  "P2>A\r\nP3>B\r\nA>C1\r\nB > C2\r\nB>C3>A\r\nP2:3\r\nP3:2\r\n"
                  "C1:2\r\nC2:3\r\nTERS:C3", &cfg);
    CHECK(n == 0 && cfg.num_buffers == 2 && cfg.num_threads == 6 &&
          cfg.duration_sec == 20 && cfg.buffers[0].capacity == 22 &&
          cfg.threads[0].interval_ms == 2 && cfg.threads[5].id == 5 &&
          cfg.threads[5].type == THREAD_HYBRID &&
          cfg.threads[5].input_buf_idx == 1 && cfg.threads[5].output_buf_idx == 0 &&
          cfg.threads[5].interval_ms == 10 && cfg.threads[5].lock_order_flag == 1 &&
          cfg.threads[4].lock_order_flag == 0 &&
          strcmp(logger_thread_name(5), "C3") == 0,
          "sartname ornegi dogru ayristirildi");
    config_free(&cfg);
    config_free(&cfg);          /* Çift serbest bırakma güvenli olmalı */

    for (i = 0, n = 0; i < sizeof(bad) / sizeof(bad[0]); i++) {
        n += (load_text(bad[i], &cfg) == -1);
    }
    CHECK(n == (int)i, "hatali configler reddedildi");
    CHECK(config_load("/yok/boyle.cfg", &cfg) == -1, "olmayan dosya reddedildi");

    for (i = 1, n = 0; i <= 5; i++) {
        static const int want[] = { 4, 20, 9, 14, 12 };

        snprintf(path, sizeof(path), "configs/deney%d.cfg", (int)i);
        if (config_load(path, &cfg) == 0) {
            n += (cfg.duration_sec == 60 && cfg.num_threads == want[i - 1]);
            config_print(&cfg);
            config_free(&cfg);
        }
    }
    CHECK(n == 5, "bes deney dosyasi yuklendi");
}

/* Tek thread: FIFO sırası ve dairesel sarma. */
static void test_fifo(void) {
    Buffer b;
    int i, v, ok = 1;

    ok &= buffer_init(&b, 0, 'A', 0) == -1;
    ok &= buffer_init(&b, 0, 'A', 3) == 0;
    for (i = 0; i < 10; i++) {
        ok &= buffer_push(&b, i, 0) == 0 && buffer_push(&b, i + 100, 0) == 0;
        ok &= buffer_pop(&b, 0, &v) == 0 && v == i;
        ok &= buffer_pop(&b, 0, &v) == 0 && v == i + 100 && b.count == 0;
    }
    buffer_destroy(&b);
    buffer_destroy(&b);
    CHECK(ok, "FIFO sirasi ve dairesel sarma");
}

static Buffer sb[2];

static void *stress_producer(void *arg) {
    int tid = *(int *)arg, i;

    for (i = 1; i <= ITEMS; i++) {
        buffer_push(&sb[0], i, tid);
    }
    return NULL;
}

static long long sums[8];

static void *stress_consumer(void *arg) {
    int tid = *(int *)arg, i, v;

    for (i = 0; i < ITEMS; i++) {
        if (buffer_pop(&sb[0], tid, &v) == 0) {
            sums[tid] += v;
        }
    }
    return NULL;
}

/* 4 üretici + 4 tüketici: hiçbir öğe kaybolmamalı veya iki kez okunmamalı. */
static void test_stress(void) {
    pthread_t t[8];
    int ids[8], i;
    long long total = 0;

    buffer_init(&sb[0], 0, 'A', 5);
    for (i = 0; i < 8; i++) {
        ids[i] = i;
        pthread_create(&t[i], NULL, i < 4 ? stress_producer : stress_consumer, &ids[i]);
    }
    for (i = 0; i < 8; i++) {
        pthread_join(t[i], NULL);
        total += sums[i];
    }
    CHECK(total == 4LL * ITEMS * (ITEMS + 1) / 2 && sb[0].count == 0,
          "coklu thread: kayip/yinelenen oge yok");
    buffer_destroy(&sb[0]);
}

static int block_rc[2];

static void *blocked_push(void *arg) {
    (void)arg;
    block_rc[0] = buffer_push(&sb[0], 2, 0);   /* Dolu tampon */
    return NULL;
}

static void *blocked_pop(void *arg) {
    int v;

    (void)arg;
    block_rc[1] = buffer_pop(&sb[1], 1, &v);   /* Boş tampon */
    return NULL;
}

/* Dolu/boş bekleyen thread'ler kapanışta uyanmalı. */
static void test_shutdown(void) {
    pthread_t t[2];

    buffer_init(&sb[0], 0, 'A', 1);
    buffer_init(&sb[1], 1, 'B', 1);
    buffer_push(&sb[0], 1, 0);
    pthread_create(&t[0], NULL, blocked_push, NULL);
    pthread_create(&t[1], NULL, blocked_pop, NULL);
    sleep_ms(100);
    buffer_shutdown_all(sb, 2);
    pthread_join(t[0], NULL);
    pthread_join(t[1], NULL);
    CHECK(block_rc[0] < 0 && block_rc[1] < 0, "kapanis bekleyenleri uyandirdi");
    buffer_destroy(&sb[0]);
    buffer_destroy(&sb[1]);
}

/* Kendi tamponunu kilitli tutarken diğerine yazmaya çalışır (tut ve bekle). */
static void *deadlock_worker(void *arg) {
    int tid = *(int *)arg;
    Buffer *mine = &sb[tid], *other = &sb[1 - tid];

    dl_request_resource(tid, mine->id);
    pthread_mutex_lock(&mine->mutex);
    dl_acquire_resource(tid, mine->id);
    sleep_ms(50);
    block_rc[tid] = buffer_push(other, 1, tid);
    dl_release_resource(tid, mine->id);
    pthread_mutex_unlock(&mine->mutex);
    return NULL;
}

/* Gerçek A->B / B->A kilitlenmesinde kapanış programı asılı bırakmamalı. */
static void test_deadlock_shutdown(void) {
    pthread_t t[2];
    int ids[2] = { 0, 1 }, i;
    double start;

    for (i = 0; i < 2; i++) {
        buffer_init(&sb[i], i, (char)('A' + i), 2);
    }
    dl_init(2, 2);
    dl_start_monitor(50);
    for (i = 0; i < 2; i++) {
        pthread_create(&t[i], NULL, deadlock_worker, &ids[i]);
    }
    sleep_ms(400);
    start = now_ms();
    buffer_shutdown_all(sb, 2);
    pthread_join(t[0], NULL);
    pthread_join(t[1], NULL);
    CHECK(block_rc[0] < 0 && block_rc[1] < 0 && now_ms() - start < 1500.0,
          "kilitlenme varken temiz kapanis");
    dl_stop_monitor();
    dl_destroy();
    buffer_destroy(&sb[0]);
    buffer_destroy(&sb[1]);
}

int main(void) {
    logger_init(NULL);
    metrics_init(8);
    test_config();
    test_fifo();
    test_stress();
    test_shutdown();
    test_deadlock_shutdown();
    metrics_print_summary(1.0);
    metrics_destroy();
    logger_close();
    remove(TMP_CFG);
    fprintf(stderr, "%s\n", failures ? "BASARISIZ" : "TUM TESTLER GECTI");
    return failures != 0;
}
