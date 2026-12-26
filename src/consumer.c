#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include "consumer.h"
#include "buffer.h"
#include "deadlock.h"
#include "logger.h"
#include "utils.h"

#include <errno.h>
#include <stddef.h>
#include <time.h>

/* Kilit beklenirken shutdown kontrol periyodu (ms). */
#define DL_LOCK_SLICE_MS 50

/* Kilitlenme modunda ilk kilidi aldıktan sonra karşı thread'e zaman tanıma (ms). */
#define DL_HOLD_DELAY_MS 10

/* stop_flag ve tampon shutdown bayraklarını atomik (yarışsız) okur. */
static int is_stopped(const int *stop_flag, const Buffer *b) {
    if (stop_flag != NULL && __atomic_load_n(stop_flag, __ATOMIC_ACQUIRE)) {
        return 1;
    }
    return __atomic_load_n(&b->shutdown, __ATOMIC_ACQUIRE);
}

/* Config içinde herhangi bir thread'de ters kilit bayrağı (Deney 3) var mı? */
static int has_reverse_lock_order(const Config *cfg) {
    int i;

    for (i = 0; i < cfg->num_threads; i++) {
        if (cfg->threads[i].lock_order_flag != 0) {
            return 1;
        }
    }
    return 0;
}

/**
 * Mutex'i en fazla ms milisaniye bekleyerek alır (src/buffer.c ile uyumlu).
 * macOS'ta pthread_mutex_timedlock olmadığı için trylock + kısa uyku kullanılır.
 */
static int lock_timed_dl(pthread_mutex_t *m, int ms) {
#ifdef __APPLE__
    double deadline = now_ms() + ms;
    int rc;

    while ((rc = pthread_mutex_trylock(m)) == EBUSY) {
        if (now_ms() >= deadline) {
            return ETIMEDOUT;
        }
        sleep_ms(1);
    }
    return rc;
#else
    struct timespec ts;

    clock_gettime(CLOCK_REALTIME, &ts);
    ts.tv_sec += ms / 1000;
    ts.tv_nsec += (long)(ms % 1000) * 1000000L;
    if (ts.tv_nsec >= 1000000000L) {
        ts.tv_sec++;
        ts.tv_nsec -= 1000000000L;
    }
    return pthread_mutex_timedlock(m, &ts);
#endif
}

/* Kilitlenmeyi tetiklerken zaman dilimli mutex kilitleme ve WFG talep kaydı. */
static int try_lock_with_shutdown(Buffer *b, int tid, const int *stop_flag) {
    int rc;

    /* Beklemeye geçmeden ÖNCE WFG talep kenarı oluşturulur. */
    dl_request_resource(tid, b->id);

    do {
        rc = lock_timed_dl(&b->mutex, DL_LOCK_SLICE_MS);
    } while (rc == ETIMEDOUT && !is_stopped(stop_flag, b));

    if (rc != 0) {
        return -1;
    }

    dl_acquire_resource(tid, b->id);
    logger_log("LOCK", logger_thread_name(tid), "%c kilidini aldi", b->name);
    return 0;
}

/* Mutex bırakılmadan önce sahiplik kaydını temizler (yarış önleme). */
static void unlock_buffer_dl(Buffer *b, int tid) {
    logger_log("LOCK", logger_thread_name(tid), "%c kilidini birakti", b->name);
    dl_release_resource(tid, b->id);
    pthread_mutex_unlock(&b->mutex);
}

/**
 * Tüketici (consumer) ve Hibrit (A->B, B->A) iş parçacığı fonksiyonu.
 *
 * - Deney 3 modu: Yapılandırmadaki herhangi bir thread'de lock_order_flag != 0
 *   ise tüm hibrit thread'ler tut-ve-bekle uygular:
 *     * lock_order_flag == 0 (ör. C1, C2): önce düşük kimlikli (A), sonra yüksek (B)
 *     * lock_order_flag == 1 (ör. C3, C4): önce yüksek kimlikli (B), sonra düşük (A)
 *   Kilitli tamponlarda buffer_pop/buffer_push çağrılmaz (self-deadlock önlenir).
 * - Deney 1, 2, 4, 5: Standart buffer_pop -> (hibritse) buffer_push akışı kullanılır.
 */
void *consumer_thread(void *arg) {
    ConsumerArgs *args = (ConsumerArgs *)arg;
    const Config *cfg;
    const ThreadSpec *spec;
    Buffer *in_buf;
    Buffer *out_buf;
    int tid;
    int in_idx;
    int out_idx;
    int deadlock_mode;

    if (args == NULL || args->cfg == NULL) {
        return NULL;
    }

    cfg = args->cfg;
    if (args->thread_idx < 0 || args->thread_idx >= cfg->num_threads) {
        return NULL;
    }

    spec = &cfg->threads[args->thread_idx];
    tid = spec->id;
    in_idx = spec->input_buf_idx;
    out_idx = spec->output_buf_idx;
    deadlock_mode = has_reverse_lock_order(cfg);

    if (in_idx < 0 || in_idx >= cfg->num_buffers) {
        logger_log("ERROR", spec->name, "Gecersiz giris tampon indeksi: %d", in_idx);
        return NULL;
    }

    in_buf = &cfg->buffers[in_idx];
    out_buf = (spec->type == THREAD_HYBRID && out_idx >= 0 && out_idx < cfg->num_buffers)
                  ? &cfg->buffers[out_idx]
                  : NULL;

    if (out_buf != NULL) {
        logger_log("INFO", spec->name,
                   "Hibrit tuketici basladi: %c -> %c (%d ms, lock_order=%d, dl_mode=%d)",
                   in_buf->name, out_buf->name, spec->interval_ms,
                   spec->lock_order_flag, deadlock_mode);
    } else {
        logger_log("INFO", spec->name,
                   "Tuketici basladi <- kaynak: %c (%d ms)",
                   in_buf->name, spec->interval_ms);
    }

    while (!is_stopped(args->stop_flag, in_buf)) {
        /* İşlem süresi kadar bekle */
        sleep_ms(spec->interval_ms);

        if (is_stopped(args->stop_flag, in_buf)) {
            break;
        }

        /* DENEY 3: Tüm hibrit thread'lerde tut-ve-bekle ile zıt kilit sırası */
        if (deadlock_mode && spec->type == THREAD_HYBRID && out_buf != NULL) {
            Buffer *low = (in_buf->id < out_buf->id) ? in_buf : out_buf;   /* A */
            Buffer *high = (in_buf->id < out_buf->id) ? out_buf : in_buf;  /* B */
            Buffer *first = (spec->lock_order_flag == 0) ? low : high;
            Buffer *second = (spec->lock_order_flag == 0) ? high : low;

            if (try_lock_with_shutdown(first, tid, args->stop_flag) != 0) {
                break;
            }
            /* Karşı thread'in diğer tampon kilidini alabilmesi için kısa bekleme */
            sleep_ms(DL_HOLD_DELAY_MS);

            /* İlk kilidi BIRAKMADAN ikinci kilidi talep et (hold and wait) */
            if (try_lock_with_shutdown(second, tid, args->stop_flag) != 0) {
                unlock_buffer_dl(first, tid);
                break;
            }

            /* Her iki kilit de alındıysa self-deadlock riski olmadan ters sırayla bırak */
            unlock_buffer_dl(second, tid);
            unlock_buffer_dl(first, tid);
            continue;
        }

        /* Normal tüketim (Deney 1, 2, 4, 5 ve Deney 3'teki tek tamponlu C5) */
        int val = 0;
        if (buffer_pop(in_buf, tid, &val) != 0) {
            break;
        }

        /* DENEY 5: Hibrit thread tükettiği veriyi işleyip çıkış tamponuna ekler */
        if (out_buf != NULL) {
            if (is_stopped(args->stop_flag, out_buf)) {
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
