#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include "buffer.h"
#include "logger.h"
#include "utils.h"

#include <stddef.h>

/* main.c tarafından thread'lere geçirilen argüman yapısı */
typedef struct {
    Config *cfg;
    ThreadSpec *spec;
    volatile int *stop_flag;
} ThreadArgs;

/**
 * Üretici (producer) iş parçacığı fonksiyonu.
 * Belirlenen aralıklarla (interval_ms) tamsayı üretip çıkış tamponuna ekler.
 */
void *producer_thread(void *arg) {
    ThreadArgs *args = (ThreadArgs *)arg;
    if (args == NULL || args->cfg == NULL || args->spec == NULL) {
        return NULL;
    }

    Config *cfg = args->cfg;
    ThreadSpec *spec = args->spec;
    int tid = spec->id;
    int out_idx = spec->output_buf_idx;

    if (out_idx < 0 || out_idx >= cfg->num_buffers) {
        logger_log("ERROR", spec->name, "Gecersiz cikis tampon indeksi: %d", out_idx);
        return NULL;
    }

    Buffer *out_buf = &cfg->buffers[out_idx];
    int seq = 1; /* Üretilen her öğe için artan sıra numarası */

    logger_log("INFO", spec->name, "Uretici basladi -> hedef: %c (%d ms)",
               out_buf->name, spec->interval_ms);

    while (!(*args->stop_flag) && !__atomic_load_n(&out_buf->shutdown, __ATOMIC_ACQUIRE)) {
        /* Üretim aralığı kadar milisaniye bekle */
        sleep_ms(spec->interval_ms);

        if (*args->stop_flag || __atomic_load_n(&out_buf->shutdown, __ATOMIC_ACQUIRE)) {
            break;
        }

        /* Öğe üret ve tampona ekle */
        int val = tid * 10000 + seq++;
        if (buffer_push(out_buf, val, tid) != 0) {
            /* Shutdown veya iptal nedeniyle çıkılıyor */
            break;
        }
    }

    logger_log("INFO", spec->name, "Uretici sonlandi.");
    return NULL;
}