#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include "buffer.h"
#include "deadlock.h"
#include "logger.h"
#include "metrics.h"

#include <errno.h>
#include <stdlib.h>
#include <time.h>

/*
 * Sınırlı dairesel tampon (bounded buffer) uygulaması.
 *
 * Senkronizasyon özeti:
 *  - Her tamponun kendi mutex'i vardır; head/tail/count/data yalnızca bu kilit
 *    tutulurken okunur ve yazılır (karşılıklı dışlama).
 *  - Dolu tamponda üreticiler not_full, boş tamponda tüketiciler not_empty
 *    koşul değişkeninde uyur; meşgul bekleme (busy waiting) yapılmaz.
 *  - Kilit sırası: tampon mutex'i -> (deadlock modülü | logger) iç kilidi.
 *    Bu iki modül hiçbir zaman tampon kilidi almadığı için döngü oluşmaz.
 *  - Tamponun id alanı, deadlock modülündeki kaynak kimliği (res_id) olarak
 *    kullanılır.
 */

/* Kilit beklenirken shutdown bayrağının kontrol edilme aralığı (ms). */
#define LOCK_SLICE_MS 50

/* Kapanışta bir tampon kilidinin en fazla ne kadar bekleneceği (ms). */
#define SHUTDOWN_LOCK_TIMEOUT_MS 500

/* shutdown bayrağı kilit tutulmadan da okunduğu için atomik erişilir. */
static int is_shutdown(const Buffer *b) {
    return __atomic_load_n(&b->shutdown, __ATOMIC_ACQUIRE);
}

/**
 * Mutex'i en fazla ms milisaniye bekleyerek almaya çalışır.
 *
 * @return Kilit alındıysa 0, süre dolduysa ETIMEDOUT, aksi hâlde hata kodu.
 */
static int lock_timed(pthread_mutex_t *m, int ms) {
#ifdef __APPLE__
    /* macOS'ta pthread_mutex_timedlock yoktur; kısa aralıklarla denenir. */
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

    /* pthread_mutex_timedlock mutlak CLOCK_REALTIME zamanı bekler. */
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

/**
 * Tampon kilidini alır ve deadlock modülünü bilgilendirir.
 *
 * Düz pthread_mutex_lock yerine zaman dilimli kilit kullanılır: gerçek bir
 * kilitlenme varsa (Deney 3) thread süresiz asılı kalmaz, program kapanırken
 * shutdown bayrağını görüp vazgeçebilir. Kilitlenme çalışma sırasında
 * kendiliğinden çözülmez; izleyici onu normal şekilde tespit eder.
 *
 * @return Kilit alındıysa 0, kapanış veya hata nedeniyle vazgeçildiyse -1.
 */
static int buffer_lock(Buffer *b, int tid) {
    int rc;

    /* Talep, beklemeye başlamadan ÖNCE bildirilir (WFG kenarı oluşur). */
    dl_request_resource(tid, b->id);

    do {
        rc = lock_timed(&b->mutex, LOCK_SLICE_MS);
    } while (rc == ETIMEDOUT && !is_shutdown(b));

    if (rc != 0) {
        return -1;
    }

    dl_acquire_resource(tid, b->id);
    logger_log("LOCK", logger_thread_name(tid), "%c kilidini aldi", b->name);
    return 0;
}

/**
 * Tampon kilidini bırakır. Sahiplik kaydı mutex açılmadan ÖNCE silinir; aksi
 * hâlde kilidi hemen alan başka bir thread'in kaydı ezilebilirdi.
 */
static void buffer_unlock(Buffer *b, int tid) {
    logger_log("LOCK", logger_thread_name(tid), "%c kilidini birakti", b->name);
    dl_release_resource(tid, b->id);
    pthread_mutex_unlock(&b->mutex);
}

/**
 * Koşul değişkeninde uyur. pthread_cond_wait mutex'i uyurken bırakıp uyanınca
 * geri aldığı için deadlock modülüne de aynı sıra bildirilir. Bekleme talep
 * olarak kaydedildiğinden, uzun süre dolu/boş bekleyen thread'ler izleyicinin
 * "bloke thread" uyarısında görünür.
 */
static void buffer_wait(Buffer *b, pthread_cond_t *cond, int tid) {
    logger_log("LOCK", logger_thread_name(tid), "%c kilidini birakti (uykuya geciyor)", b->name);
    dl_release_resource(tid, b->id);
    dl_request_resource(tid, b->id);
    pthread_cond_wait(cond, &b->mutex);
    dl_acquire_resource(tid, b->id);
    logger_log("LOCK", logger_thread_name(tid), "%c kilidini geri aldi (uyandi)", b->name);
}

/* Tamponu ve senkronizasyon nesnelerini hazırlar. */
int buffer_init(Buffer *b, int id, char name, int capacity) {
    if (b == NULL || id < 0 || capacity <= 0) {
        return -1;
    }

    b->id = id;
    b->name = name;
    b->capacity = capacity;
    b->head = 0;
    b->tail = 0;
    b->count = 0;
    b->shutdown = 0;

    b->data = malloc((size_t)capacity * sizeof(int));
    if (b->data == NULL) {
        return -1;
    }

    /* Bir adım başarısız olursa o ana kadar oluşturulanlar geri alınır. */
    if (pthread_mutex_init(&b->mutex, NULL) != 0) {
        goto fail_data;
    }
    if (pthread_cond_init(&b->not_full, NULL) != 0) {
        goto fail_mutex;
    }
    if (pthread_cond_init(&b->not_empty, NULL) != 0) {
        goto fail_not_full;
    }
    return 0;

fail_not_full:
    pthread_cond_destroy(&b->not_full);
fail_mutex:
    pthread_mutex_destroy(&b->mutex);
fail_data:
    free(b->data);
    b->data = NULL;
    return -1;
}

/* Tamponu yok eder; data == NULL kontrolü sayesinde çift çağrı güvenlidir. */
void buffer_destroy(Buffer *b) {
    if (b == NULL || b->data == NULL) {
        return;
    }

    pthread_cond_destroy(&b->not_empty);
    pthread_cond_destroy(&b->not_full);
    pthread_mutex_destroy(&b->mutex);
    free(b->data);
    b->data = NULL;
    b->count = 0;
}

/* Tampona öğe ekler; doluysa yer açılana veya kapanışa kadar bekler. */
int buffer_push(Buffer *b, int val, int thread_id) {
    double wait_ms = 0.0;

    if (b == NULL || b->data == NULL) {
        return -1;
    }
    if (buffer_lock(b, thread_id) != 0) {
        return -1;
    }

    /* ---- Kritik bölge başlangıcı ---- */
    if (b->count == b->capacity && !is_shutdown(b)) {
        double start = now_ms();

        logger_log("WAIT", logger_thread_name(thread_id),
                   "%c tamponu dolu, yer bekliyor", b->name);
        /* while zorunlu: sahte uyanma olabilir veya açılan yeri başka bir
         * üretici kapmış olabilir, koşul her uyanışta yeniden sınanır. */
        while (b->count == b->capacity && !is_shutdown(b)) {
            buffer_wait(b, &b->not_full, thread_id);
        }
        wait_ms = now_ms() - start;
    }

    if (is_shutdown(b)) {
        buffer_unlock(b, thread_id);
        return -1;
    }

    b->data[b->tail] = val;
    b->tail = (b->tail + 1) % b->capacity;   /* Dairesel ilerleme */
    b->count++;
    logger_log("INFO", logger_thread_name(thread_id),
               "%d degerini uretti -> %c tamponu [%d/%d]",
               val, b->name, b->count, b->capacity);

    /* Bir öğe eklendi: bekleyen tek bir tüketiciyi uyandırmak yeterlidir. */
    pthread_cond_signal(&b->not_empty);
    buffer_unlock(b, thread_id);
    /* ---- Kritik bölge sonu ---- */

    /* Kritik bölgeyi uzatmamak için metrik kilit dışında kaydedilir. */
    metrics_record_produce(thread_id, wait_ms);
    return 0;
}

/* Tampondan öğe alır; boşsa veri gelene veya kapanışa kadar bekler. */
int buffer_pop(Buffer *b, int thread_id, int *out_val) {
    double wait_ms = 0.0;
    double block_ms;
    double start;

    if (b == NULL || b->data == NULL || out_val == NULL) {
        return -1;
    }

    /* block_ms: kilidi beklerken, wait_ms: veri beklerken geçen süre. */
    start = now_ms();
    if (buffer_lock(b, thread_id) != 0) {
        return -1;
    }
    block_ms = now_ms() - start;

    /* ---- Kritik bölge başlangıcı ---- */
    if (b->count == 0 && !is_shutdown(b)) {
        start = now_ms();
        logger_log("WAIT", logger_thread_name(thread_id),
                   "%c tamponu bos, veri bekliyor", b->name);
        while (b->count == 0 && !is_shutdown(b)) {
            buffer_wait(b, &b->not_empty, thread_id);
        }
        wait_ms = now_ms() - start;
    }

    if (is_shutdown(b)) {
        buffer_unlock(b, thread_id);
        return -1;
    }

    *out_val = b->data[b->head];
    b->head = (b->head + 1) % b->capacity;   /* Dairesel ilerleme */
    b->count--;
    logger_log("INFO", logger_thread_name(thread_id),
               "%d degerini tuketti <- %c tamponu [%d/%d]",
               *out_val, b->name, b->count, b->capacity);

    /* Bir yer açıldı: bekleyen tek bir üreticiyi uyandırmak yeterlidir. */
    pthread_cond_signal(&b->not_full);
    buffer_unlock(b, thread_id);
    /* ---- Kritik bölge sonu ---- */

    metrics_record_consume(thread_id, wait_ms, block_ms);
    return 0;
}

/* Tüm tamponları kapatır ve bekleyen thread'leri uyandırır. */
void buffer_shutdown_all(Buffer *buffers, int num_buffers) {
    int i;

    if (buffers == NULL) {
        return;
    }

    /* 1. Önce bütün bayraklar kaldırılır: kilitlenmiş thread'ler bekledikleri
     *    kilitten vazgeçip ellerindeki kilidi bırakabilsin. */
    for (i = 0; i < num_buffers; i++) {
        __atomic_store_n(&buffers[i].shutdown, 1, __ATOMIC_RELEASE);
    }

    /* 2. Yayın, kayıp uyanma olmasın diye kilit altında yapılır. Kilit süre
     *    içinde alınamazsa main'in asılı kalmaması için kilitsiz yayınlanır. */
    for (i = 0; i < num_buffers; i++) {
        Buffer *b = &buffers[i];
        int rc;

        if (b->data == NULL) {
            continue;
        }
        rc = lock_timed(&b->mutex, SHUTDOWN_LOCK_TIMEOUT_MS);
        pthread_cond_broadcast(&b->not_full);
        pthread_cond_broadcast(&b->not_empty);
        if (rc == 0) {
            pthread_mutex_unlock(&b->mutex);
        }
    }
}
