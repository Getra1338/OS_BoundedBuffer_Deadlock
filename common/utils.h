#ifndef UTILS_H
#define UTILS_H

#include <pthread.h>
#include <stddef.h>

/* Thread adı için maksimum karakter uzunluğu (sonlandırıcı '\0' dahil). */
#define MAX_THREAD_NAME_LEN 32

/* Giriş veya çıkış tamponu kullanmayan thread'ler için özel indeks değeri. */
#define BUF_NONE (-1)

/**
 * Thread-safe sınırlı dairesel tampon (Bounded Buffer) veri yapısı.
 *
 * Senkronizasyon tamamen POSIX mutex ve condition variable (pthread_mutex_t,
 * pthread_cond_t) ile sağlanır; sem_t kullanılmaz.
 */
typedef struct {
    int id;                    /* Tamponun benzersiz sayısal kimliği (0, 1, ...) */
    char name;                 /* Tamponun tek karakterlik etiketi (ör. 'A', 'B') */
    int capacity;              /* Tamponun alabileceği maksimum öğe sayısı */
    int *data;                 /* Dinamik olarak ayrılmış dairesel veri dizisi */
    int head;                  /* Bir sonraki okuma (pop) işleminin yapılacağı indeks */
    int tail;                  /* Bir sonraki yazma (push) işleminin yapılacağı indeks */
    int count;                 /* Tamponda o an bulunan geçerli öğe sayısı */
    pthread_mutex_t mutex;     /* Tampon durumunu koruyan karşılıklı dışlama kilidi */
    pthread_cond_t not_full;   /* Tamponda boş yer açıldığında üreticileri uyandırır */
    pthread_cond_t not_empty;  /* Tampona veri eklendiğinde tüketicileri uyandırır */
    int shutdown;              /* Güvenli kapanış bayrağı (0: aktif, 1: kapanıyor) */
} Buffer;

/**
 * Yapılandırma dosyasından okunan iş parçacığı (thread) rol tipleri.
 */
typedef enum {
    THREAD_PRODUCER = 0,       /* Yalnızca çıkış tamponuna veri üreten thread */
    THREAD_CONSUMER = 1,       /* Yalnızca giriş tamponundan veri tüketen thread */
    THREAD_HYBRID   = 2        /* Hem tüketip hem üreten ara (köprü) thread */
} ThreadType;

/**
 * Tek bir thread'in çalışma parametrelerini tutan yapılandırma kaydı.
 */
typedef struct {
    int id;                            /* Thread'in benzersiz sayısal kimliği */
    char name[MAX_THREAD_NAME_LEN];    /* Loglarda görünecek thread adı (ör. "P1", "C3") */
    ThreadType type;                   /* Thread rolü (üretici, tüketici veya hibrit) */
    int input_buf_idx;                 /* Giriş tamponu indeksi (yoksa BUF_NONE) */
    int output_buf_idx;                /* Çıkış tamponu indeksi (yoksa BUF_NONE) */
    int interval_ms;                   /* İşlem adımları arasındaki bekleme süresi (ms) */
    int lock_order_flag;               /* Deney 3 zıt kilit sırası bayrağı (0: normal, 1: ters) */
} ThreadSpec;

/**
 * Tüm simülasyon senaryosunu temsil eden ana yapılandırma yapısı.
 */
typedef struct {
    Buffer *buffers;           /* Dinamik tampon dizisi */
    int num_buffers;           /* Toplam tampon sayısı */
    int duration_sec;          /* Toplam simülasyon çalışma süresi (t, saniye) */
    ThreadSpec *threads;       /* Dinamik thread yapılandırma dizisi */
    int num_threads;           /* Toplam thread sayısı */
} Config;

/**
 * Verilen milisaniye süresi kadar thread'i uyutur.
 * Sinyal kesintilerinde (EINTR) kalan süre boyunca uyku sürdürülür.
 *
 * @param ms Beklenecek süre (milisaniye). 0 veya negatifse hemen döner.
 */
void sleep_ms(int ms);

/**
 * CLOCK_MONOTONIC kullanarak milisaniye cinsinden monotonik zaman damgası döndürür.
 * Sistem saati değişimlerinden etkilenmediği için süre ölçümleri için uygundur.
 *
 * @return Milisaniye cinsinden monotonik zaman değeri.
 */
double now_ms(void);

#endif /* UTILS_H */
