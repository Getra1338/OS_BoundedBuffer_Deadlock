#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include "buffer.h"
#include "deadlock.h"
#include "logger.h"
#include "utils.h"

#include <errno.h>
#include <stddef.h>
#include <time.h>

/* main.c tarafından thread'lere geçirilen argüman yapısı */
typedef struct {
    Config *cfg;
    ThreadSpec *spec;
    volatile int *stop_flag;
} ThreadArgs;

/* Kilit beklenirken shutdown kontrol periyodu (ms) */
#define DL_LOCK_SLICE_MS 50

/* Kilitlenmeyi tetiklerken zaman dilimli mutex kilitleme */
static int try_lock_with_shutdown(Buffer *b, int tid, volatile int *stop_flag) {
    struct timespec ts;
    int rc;

    /* Wait-For Graph için talep kaydı */
    dl_request_resource(tid, b->id);

    do {
        clock_gettime(CLOCK_REALTIME, &ts);
        ts.tv_sec += DL_LOCK_SLICE_MS / 1000;
        ts.tv_nsec += (long)(DL_LOCK_SLICE_MS % 1000) * 1000000L;
        if (ts.tv_nsec >= 1000000000L) {
            ts.tv_sec++;
            ts.tv_nsec -= 1000000000L;
        }
        rc = pthread_mutex_timedlock(&b->mutex, &ts);
    } while (rc == ETIMEDOUT && !(*stop_flag) &&
             !__atomic_load_n(&b->shutdown, __ATOMIC_ACQUIRE));

    if (rc != 0) {
        return -1;
    }

    dl_acquire_resource(tid, b->id);
    logger_log("LOCK", logger_thread_name(tid), "%c kilidini aldi", b->name);
    return 0;
}

static void unlock_buffer_dl(Buffer *b, int tid) {
    logger_log("LOCK", logger_thread_name(tid), "%c kilidini birakti", b->name);
    dl_release_resource(tid, b->id);
    pthread_mutex_unlock(&b->mutex);
}

/**
 * Tüketici (consumer) ve Hibrit (A->B, B->A) iş parçacığı fonksiyonu.
 * Deney 3 için lock_order_flag == 1 ise kilitleri zıt sırada (B->A) alır.
 */
void *consumer_thread(void *arg) {
    ThreadArgs *args = (ThreadArgs *)arg;
    if (args == NULL || args->cfg == NULL || args->spec == NULL) {
        return NULL;
    }

    Config *cfg = args->cfg;
    ThreadSpec *spec = args->spec;
    int tid = spec->id;
    int in_idx = spec->input_buf_idx;
    int out_idx = spec->output_buf_idx;

    if (in_idx < 0 || in_idx >= cfg->num_buffers) {
        logger_log("ERROR", spec->name, "Gecersiz giris tampon indeksi: %d", in_idx);
        return NULL;
    }

    Buffer *in_buf = &cfg->buffers[in_idx];
    Buffer *out_buf = (spec->type == THREAD_HYBRID && out_idx >= 0 && out_idx < cfg->num_buffers)
                          ? &cfg->buffers[out_idx]
                          : NULL;

    if (out_buf != NULL) {
        logger_log("INFO", spec->name,
                   "Hibrit tuketici basladi: %c -> %c (%d ms, lock_order=%d)",
                   in_buf->name, out_buf->name, spec->interval_ms, spec->lock_order_flag);
    } else {
        logger_log("INFO", spec->name,
                   "Tuketici basladi <- kaynak: %c (%d ms)",
                   in_buf->name, spec->interval_ms);
    }

    while (!(*args->stop_flag) && !__atomic_load_n(&in_buf->shutdown, __ATOMIC_ACQUIRE)) {
        /* İşlem süresi kadar bekle */
        sleep_ms(spec->interval_ms);

        if (*args->stop_flag || __atomic_load_n(&in_buf->shutdown, __ATOMIC_ACQUIRE)) {
            break;
        }

        /* DENEY 3: Zıt kilit sırası ile kilitlenme (deadlock) senaryosu */
        if (spec->type == THREAD_HYBRID && out_buf != NULL && spec->lock_order_flag == 1) {
            Buffer *first = out_buf;   /* Ters sıra: önce çıkış (ör. B) */
            Buffer *second = in_buf;   /* sonra giriş (ör. A) */

            if (try_lock_with_shutdown(first, tid, args->stop_flag) != 0) {
                break;
            }
            /* Diğer thread'in karşı kilidi alabilmesi için küçük boşluk */
            sleep_ms(2);

            if (try_lock_with_shutdown(second, tid, args->stop_flag) != 0) {
                unlock_buffer_dl(first, tid);
                break;
            }

            /* Her iki kilit de alındıysa kritik bölgeden çık */
            unlock_buffer_dl(second, tid);
            unlock_buffer_dl(first, tid);
            continue;
        }

        /* Normal tüketim (Deney 1, 2, 4, 5) */
        int val = 0;
        if (buffer_pop(in_buf, tid, &val) != 0) {
            break;
        }

        /* DENEY 5: Hibrit thread ise tükettiği veriyi işleyip çıkış tamponuna ekle */
        if (out_buf != NULL) {
            if (*args->stop_flag || __atomic_load_n(&out_buf->shutdown, __ATOMIC_ACQUIRE)) {
                break;
            }
            if (buffer_push(out_buf, val + 1, tid) != 0) {
                break;
            }
        }
    }

    logger_log("INFO", spec->name, "Tuketici sonlandi.");
    return NULL;
}