#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include "logger.h"

#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Tek bir log mesajının en fazla uzunluğu; daha uzunu kesilir. */
#define LOG_MSG_SIZE 512

/*
 * Satırların birbirine karışmasını önleyen kilit. Statik olarak başlatılır ve
 * yok edilmez; böylece logger_init öncesi ve logger_close sonrası gelen
 * çağrılar da güvenlidir (yalnızca konsola yazarlar).
 */
static pthread_mutex_t log_mutex = PTHREAD_MUTEX_INITIALIZER;

static FILE *log_file = NULL;       /* İsteğe bağlı log dosyası */
static double log_start_ms = 0.0;   /* Zaman damgalarının sıfır noktası */
static int log_locks = 1;           /* LOCK satırları yazılsın mı? */

/* Thread adları; yalnızca thread'ler başlamadan önce yazılır. */
static const ThreadSpec *log_threads = NULL;
static int log_num_threads = 0;

/* Log dosyasını açar ve zaman damgası başlangıcını belirler. */
int logger_init(const char *log_path) {
    const char *env = getenv("LOG_LOCKS");
    int rc = 0;

    pthread_mutex_lock(&log_mutex);
    if (log_file != NULL) {          /* Yeniden başlatma: eskisini kapat */
        fclose(log_file);
        log_file = NULL;
    }
    log_start_ms = now_ms();
    log_locks = !(env != NULL && strcmp(env, "0") == 0);

    if (log_path != NULL) {
        log_file = fopen(log_path, "w");
        if (log_file == NULL) {
            fprintf(stderr, "[HATA] Log dosyasi acilamadi: %s\n", log_path);
            rc = -1;
        }
    }
    pthread_mutex_unlock(&log_mutex);
    return rc;
}

/* Tek bir log satırını konsola ve (varsa) dosyaya yazar. */
void logger_log(const char *level, const char *component, const char *fmt, ...) {
    char msg[LOG_MSG_SIZE];
    va_list args;
    double t;
    int urgent;

    if (level == NULL || component == NULL || fmt == NULL) {
        return;
    }

    /* Mesaj kilit dışında biçimlendirilir; kilit yalnızca yazma sürerken tutulur. */
    va_start(args, fmt);
    vsnprintf(msg, sizeof(msg), fmt, args);
    va_end(args);

    /* Önemli olaylar, program zorla kapatılsa da kaybolmasın diye hemen yazılır. */
    urgent = strcmp(level, "ERROR") == 0 || strcmp(level, "DEADLOCK") == 0;

    pthread_mutex_lock(&log_mutex);
    if (!log_locks && strcmp(level, "LOCK") == 0) {
        pthread_mutex_unlock(&log_mutex);
        return;
    }
    if (log_start_ms <= 0.0) {
        log_start_ms = now_ms();
    }
    /* Zaman kilit altında alınır; satırlar her zaman artan sıradadır. */
    t = (now_ms() - log_start_ms) / 1000.0;

    printf("[%9.3f] [%-5s] [%s] %s\n", t, level, component, msg);
    if (log_file != NULL) {
        fprintf(log_file, "[%9.3f] [%-5s] [%s] %s\n", t, level, component, msg);
    }
    if (urgent) {
        fflush(stdout);
        if (log_file != NULL) {
            fflush(log_file);
        }
    }
    pthread_mutex_unlock(&log_mutex);
}

/* Thread adlarını tanıtır (thread'ler oluşturulmadan önce çağrılır). */
void logger_set_threads(const ThreadSpec *threads, int num_threads) {
    log_threads = threads;
    log_num_threads = (threads != NULL) ? num_threads : 0;
}

/* Kimlikten thread adını bulur. */
const char *logger_thread_name(int tid) {
    if (tid < 0 || tid >= log_num_threads) {
        return "T?";
    }
    return log_threads[tid].name;
}

/* Tamponlanmış satırları diske yazar ve dosyayı kapatır. */
void logger_close(void) {
    pthread_mutex_lock(&log_mutex);
    fflush(stdout);
    if (log_file != NULL) {
        fclose(log_file);
        log_file = NULL;
    }
    pthread_mutex_unlock(&log_mutex);
}
