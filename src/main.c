#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include "buffer.h"
#include "config.h"
#include "consumer.h"
#include "deadlock.h"
#include "logger.h"
#include "metrics.h"
#include "producer.h"
#include "utils.h"

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Deadlock izleyici tarama periyodu (ms) — rapor d.1 ile birebir uyumlu. */
#define MONITOR_INTERVAL_MS 100

/* Varsayılan metrik CSV çıktısı yolu. */
#define DEFAULT_METRICS_CSV "logs/metrics.csv"

/* Dosya adı kök tamponu boyutu. */
#define EXP_NAME_SIZE 128

/**
 * Config dosya yolundan uzantısız deney kök adını çıkarır.
 * Örnek: "configs/deney1.cfg" -> "deney1".
 */
static void extract_exp_name(const char *path, char *out, size_t out_size) {
    const char *base;
    const char *dot;
    size_t len;

    if (out == NULL || out_size == 0) {
        return;
    }
    if (path == NULL || path[0] == '\0') {
        snprintf(out, out_size, "unnamed");
        return;
    }

    base = strrchr(path, '/');
    base = (base != NULL) ? (base + 1) : path;
    dot = strrchr(base, '.');
    len = (dot != NULL && dot > base) ? (size_t)(dot - base) : strlen(base);

    if (len == 0) {
        snprintf(out, out_size, "unnamed");
        return;
    }
    if (len >= out_size) {
        len = out_size - 1;
    }
    memcpy(out, base, len);
    out[len] = '\0';
}

int main(int argc, char *argv[]) {
    const char *config_path;
    const char *log_path;
    const char *csv_path;
    const char *env_csv;
    char exp_name[EXP_NAME_SIZE];
    char default_log[EXP_NAME_SIZE + 16];
    Config cfg;
    pthread_t *tids = NULL;
    int *created = NULL;
    ProducerArgs *pargs = NULL;
    ConsumerArgs *cargs = NULL;
    int stop_flag = 0;
    double start_time_ms;
    double elapsed_sec;
    int i;

    if (argc < 2) {
        fprintf(stderr, "Kullanim: %s <config_dosyasi> [log_dosyasi] [csv_dosyasi]\n", argv[0]);
        return 1;
    }

    config_path = argv[1];
    extract_exp_name(config_path, exp_name, sizeof(exp_name));

    if (argc >= 3 && argv[2][0] != '\0') {
        log_path = argv[2];
    } else {
        snprintf(default_log, sizeof(default_log), "logs/%s.log", exp_name);
        log_path = default_log;
    }

    if (argc >= 4 && argv[3][0] != '\0') {
        csv_path = argv[3];
    } else {
        env_csv = getenv("METRICS_CSV");
        csv_path = (env_csv != NULL && env_csv[0] != '\0') ? env_csv : DEFAULT_METRICS_CSV;
    }

    /* 1. Loglama sistemini başlat */
    if (logger_init(log_path) != 0) {
        fprintf(stderr, "Hata: Logger baslatilamadi.\n");
        return 1;
    }

    /* 2. Yapılandırma dosyasını yükle (buffer_init ve logger_set_threads dahil) */
    if (config_load(config_path, &cfg) != 0) {
        logger_log("ERROR", "MAIN", "Yapilandirma dosyasi yuklenemedi: %s", config_path);
        logger_close();
        return 1;
    }
    config_print(&cfg);

    /* 3. Deadlock ve metrik modüllerini başlat */
    if (dl_init(cfg.num_threads, cfg.num_buffers) != 0) {
        logger_log("ERROR", "MAIN", "Deadlock modulu baslatilamadi.");
        config_free(&cfg);
        logger_close();
        return 1;
    }

    if (metrics_init(cfg.num_threads) != 0) {
        logger_log("ERROR", "MAIN", "Metrics baslatilamadi.");
        dl_destroy();
        config_free(&cfg);
        logger_close();
        return 1;
    }

    /* 4. Deadlock izleyici thread'ini başlat (100 ms periyot) */
    if (dl_start_monitor(MONITOR_INTERVAL_MS) != 0) {
        logger_log("ERROR", "MAIN", "Deadlock monitor baslatilamadi.");
        dl_destroy();
        metrics_destroy();
        config_free(&cfg);
        logger_close();
        return 1;
    }

    /* 5. Thread dizilerini ayır ve iş parçacıklarını başlat */
    tids = calloc((size_t)cfg.num_threads, sizeof(pthread_t));
    created = calloc((size_t)cfg.num_threads, sizeof(int));
    pargs = calloc((size_t)cfg.num_threads, sizeof(ProducerArgs));
    cargs = calloc((size_t)cfg.num_threads, sizeof(ConsumerArgs));
    if (tids == NULL || created == NULL || pargs == NULL || cargs == NULL) {
        logger_log("ERROR", "MAIN", "Bellek ayrilamadi.");
        free(tids);
        free(created);
        free(pargs);
        free(cargs);
        dl_stop_monitor();
        dl_destroy();
        metrics_destroy();
        config_free(&cfg);
        logger_close();
        return 1;
    }

    start_time_ms = now_ms();
    logger_log("INFO", "MAIN", "Simulasyon basliyor: %s (sure: %d saniye)...",
               exp_name, cfg.duration_sec);

    for (i = 0; i < cfg.num_threads; i++) {
        int rc;

        if (cfg.threads[i].type == THREAD_PRODUCER) {
            pargs[i].cfg = &cfg;
            pargs[i].thread_idx = i;
            pargs[i].stop_flag = &stop_flag;
            rc = pthread_create(&tids[i], NULL, producer_thread, &pargs[i]);
        } else {
            cargs[i].cfg = &cfg;
            cargs[i].thread_idx = i;
            cargs[i].stop_flag = &stop_flag;
            rc = pthread_create(&tids[i], NULL, consumer_thread, &cargs[i]);
        }

        if (rc == 0) {
            created[i] = 1;
        } else {
            logger_log("ERROR", "MAIN", "Thread olusturulamadi: %s", cfg.threads[i].name);
        }
    }

    /* 6. Yapılandırmadaki süre (t saniye) boyunca simülasyonu çalıştır */
    sleep_ms(cfg.duration_sec * 1000);

    /* 7. Güvenli kapanış: atomik durdurma, tampon yayını ve standart pthread_join.
     * Zaman dilimli kilitler nedeniyle kilitlenmiş thread'ler de kapanışta çözülür. */
    logger_log("INFO", "MAIN", "Sure doldu, guvenli kapanis baslatiliyor...");
    __atomic_store_n(&stop_flag, 1, __ATOMIC_RELEASE);
    buffer_shutdown_all(cfg.buffers, cfg.num_buffers);

    for (i = 0; i < cfg.num_threads; i++) {
        if (created[i]) {
            pthread_join(tids[i], NULL);
        }
    }

    elapsed_sec = (now_ms() - start_time_ms) / 1000.0;

    /* 8. Deadlock izleyicisini durdur, özet ve CSV metriklerini yazdır */
    dl_stop_monitor();
    metrics_print_summary(elapsed_sec);

    if (metrics_export_csv(csv_path, exp_name, elapsed_sec) == 0) {
        logger_log("INFO", "MAIN", "Metrikler CSV dosyasina aktarildi: %s", csv_path);
    } else {
        logger_log("WARN", "MAIN", "Metrikler CSV dosyasina yazilamadi: %s", csv_path);
    }

    /* 9. Tüm kaynakları güvenli sırayla temizle (config_free tüm join'lerden sonra) */
    free(tids);
    free(created);
    free(pargs);
    free(cargs);
    dl_destroy();
    metrics_destroy();
    config_free(&cfg);
    logger_close();

    return 0;
}
