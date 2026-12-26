#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include "buffer.h"
#include "config.h"
#include "deadlock.h"
#include "logger.h"
#include "metrics.h"
#include "utils.h"

#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

/* producer.c ve consumer.c içindeki thread fonksiyonları */
extern void *producer_thread(void *arg);
extern void *consumer_thread(void *arg);

typedef struct {
    Config *cfg;
    ThreadSpec *spec;
    volatile int *stop_flag;
} ThreadArgs;

/* Kapanışta her thread için maksimum bekleme süresi (saniye) */
#define JOIN_TIMEOUT_SEC 2

/* Deadlock izleyici tarama periyodu (ms) */
#define MONITOR_INTERVAL_MS 200

int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr, "Kullanim: %s <config_dosyasi> [log_dosyasi] [csv_dosyasi]\n", argv[0]);
        return 1;
    }

    const char *config_path = argv[1];
    const char *log_path = (argc >= 3) ? argv[2] : NULL;
    const char *csv_path = (argc >= 4) ? argv[3] : NULL;

    /* 1. Loglama sistemini başlat */
    if (logger_init(log_path) != 0) {
        fprintf(stderr, "Hata: Logger baslatilamadi.\n");
        return 1;
    }

    /* 2. Yapılandırma dosyasını yükle */
    Config cfg;
    if (config_load(config_path, &cfg) != 0) {
        logger_log("ERROR", "MAIN", "Yapilandirma dosyasi yuklenemedi: %s", config_path);
        logger_close();
        return 1;
    }
    config_print(&cfg);

    /* 3. Metrik ve deadlock modüllerini başlat */
    if (metrics_init(cfg.num_threads) != 0) {
        logger_log("ERROR", "MAIN", "Metrics baslatilamadi.");
        config_free(&cfg);
        logger_close();
        return 1;
    }

    if (dl_init(cfg.num_threads, cfg.num_buffers) != 0) {
        logger_log("ERROR", "MAIN", "Deadlock modulu baslatilamadi.");
        metrics_destroy();
        config_free(&cfg);
        logger_close();
        return 1;
    }

    /* 4. Deadlock izleyici thread'ini başlat */
    if (dl_start_monitor(MONITOR_INTERVAL_MS) != 0) {
        logger_log("ERROR", "MAIN", "Deadlock monitor baslatilamadi.");
        dl_destroy();
        metrics_destroy();
        config_free(&cfg);
        logger_close();
        return 1;
    }

    /* 5. Thread dizilerini ayır ve başlat */
    pthread_t *tids = calloc((size_t)cfg.num_threads, sizeof(pthread_t));
    ThreadArgs *args = calloc((size_t)cfg.num_threads, sizeof(ThreadArgs));
    if (tids == NULL || args == NULL) {
        logger_log("ERROR", "MAIN", "Bellek ayrilamadi.");
        free(tids);
        free(args);
        dl_stop_monitor();
        dl_destroy();
        metrics_destroy();
        config_free(&cfg);
        logger_close();
        return 1;
    }

    volatile int stop_flag = 0;
    double start_time_ms = now_ms();

    logger_log("INFO", "MAIN", "Simulasyon basliyor (sure: %d saniye)...", cfg.duration_sec);

    for (int i = 0; i < cfg.num_threads; i++) {
        args[i].cfg = &cfg;
        args[i].spec = &cfg.threads[i];
        args[i].stop_flag = &stop_flag;

        void *(*entry)(void *) = (cfg.threads[i].type == THREAD_PRODUCER)
                                     ? producer_thread
                                     : consumer_thread;

        if (pthread_create(&tids[i], NULL, entry, &args[i]) != 0) {
            logger_log("ERROR", "MAIN", "Thread olusturulamadi: %s", cfg.threads[i].name);
        }
    }

    /* 6. t saniye boyunca simülasyonu çalıştır */
    sleep_ms(cfg.duration_sec * 1000);

    /* 7. Temiz kapanış: shutdown bayrağını kaldır ve bekleyenleri uyandır */
    logger_log("INFO", "MAIN", "Sure doldu, guvenli kapanis baslatiliyor...");
    stop_flag = 1;
    buffer_shutdown_all(cfg.buffers, cfg.num_buffers);

    /* Deadlock olsa bile takılı kalmamak için timed join uygula */
    for (int i = 0; i < cfg.num_threads; i++) {
        struct timespec ts;
        clock_gettime(CLOCK_REALTIME, &ts);
        ts.tv_sec += JOIN_TIMEOUT_SEC;

        int rc = pthread_timedjoin_np(tids[i], NULL, &ts);
        if (rc == ETIMEDOUT) {
            logger_log("WARN", "MAIN",
                       "%s thread'i zaman asimina ugradi (deadlock/bloke olabilir), zorla geciliyor.",
                       cfg.threads[i].name);
        }
    }

    double elapsed_sec = (now_ms() - start_time_ms) / 1000.0;

    /* 8. Deadlock izleyicisini durdur ve metrik özetini yazdır */
    dl_stop_monitor();
    metrics_print_summary(elapsed_sec);

    if (csv_path != NULL) {
        if (metrics_export_csv(csv_path, config_path, elapsed_sec) == 0) {
            logger_log("INFO", "MAIN", "Metrikler CSV dosyasina aktarildi: %s", csv_path);
        }
    }

    /* 9. Kaynakları temizle */
    free(tids);
    free(args);
    dl_destroy();
    metrics_destroy();
    config_free(&cfg);
    logger_close();

    return 0;
}