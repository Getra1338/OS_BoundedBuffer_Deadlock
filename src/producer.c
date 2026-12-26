#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include "producer.h"
#include "buffer.h"
#include "logger.h"
#include "utils.h"

#include <stddef.h>

/* stop_flag ve tampon shutdown bayraklarını veri yarışı olmadan okur. */
static int is_stopped(const int *stop_flag, const Buffer *b) {
    if (stop_flag != NULL && __atomic_load_n(stop_flag, __ATOMIC_ACQUIRE)) {
        return 1;
    }
    return __atomic_load_n(&b->shutdown, __ATOMIC_ACQUIRE);
}

/**
 * Üretici (producer) iş parçacığı fonksiyonu.
 * Belirlenen aralıklarla (interval_ms) tamsayı üretip çıkış tamponuna ekler.
 * Üretim logları ve metrik kayıtları buffer_push içinde yapılır (çift kayıt yok).
 */
void *producer_thread(void *arg) {
    ProducerArgs *args = (ProducerArgs *)arg;
    const Config *cfg;
    const ThreadSpec *spec;
    Buffer *out_buf;
    int tid;
    int out_idx;
    int seq = 1;

    if (args == NULL || args->cfg == NULL) {
        return NULL;
    }

    cfg = args->cfg;
    if (args->thread_idx < 0 || args->thread_idx >= cfg->num_threads) {
        return NULL;
    }

    spec = &cfg->threads[args->thread_idx];
    tid = spec->id;
    out_idx = spec->output_buf_idx;

    if (out_idx < 0 || out_idx >= cfg->num_buffers) {
        logger_log("ERROR", spec->name, "Gecersiz cikis tampon indeksi: %d", out_idx);
        return NULL;
    }

    out_buf = &cfg->buffers[out_idx];

    logger_log("INFO", spec->name, "Uretici basladi -> hedef: %c (%d ms)",
               out_buf->name, spec->interval_ms);

    while (!is_stopped(args->stop_flag, out_buf)) {
        /* Üretim aralığı kadar milisaniye bekle */
        sleep_ms(spec->interval_ms);

        if (is_stopped(args->stop_flag, out_buf)) {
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
