#ifndef BUFFER_H
#define BUFFER_H

#include "utils.h"

/**
 * Sınırlı tamponu (Buffer) başlangıç durumuna getirir ve senkronizasyon
 * nesnelerini (pthread_mutex_t, pthread_cond_t) oluşturur.
 *
 * @param b        Başlatılacak tampon işaretçisi.
 * @param id       Tamponun sayısal kimliği.
 * @param name     Tampon etiketi (ör. 'A', 'B').
 * @param capacity Tampon kapasitesi (maksimum öğe sayısı).
 * @return Başarılıysa 0, hata durumunda negatif değer.
 */
int buffer_init(Buffer *b, int id, char name, int capacity);

/**
 * Tampon tarafından ayrılmış belleği ve senkronizasyon nesnelerini serbest bırakır.
 *
 * @param b Yok edilecek tampon işaretçisi.
 */
void buffer_destroy(Buffer *b);

/**
 * Tampona bir veri öğesi ekler. Tampon doluysa yer açılana veya shutdown
 * bayrağı ayarlanana kadar condition variable üzerinde bekler.
 *
 * @param b         Hedef tampon işaretçisi.
 * @param val       Tampona yazılacak tam sayı değer.
 * @param thread_id İşlemi yapan thread'in kimliği (loglama ve izleme için).
 * @return Başarılıysa 0, shutdown nedeniyle iptal veya hata durumunda negatif değer.
 */
int buffer_push(Buffer *b, int val, int thread_id);

/**
 * Tampondan bir veri öğesi alır. Tampon boşsa veri gelene veya shutdown
 * bayrağı ayarlanana kadar condition variable üzerinde bekler.
 *
 * @param b         Kaynak tampon işaretçisi.
 * @param thread_id İşlemi yapan thread'in kimliği (loglama ve izleme için).
 * @param out_val   Alınan değerin yazılacağı çıktı işaretçisi.
 * @return Başarılıysa 0, shutdown nedeniyle iptal veya hata durumunda negatif değer.
 */
int buffer_pop(Buffer *b, int thread_id, int *out_val);

/**
 * Tüm tamponların shutdown bayrağını aktif eder ve bekleyen tüm üretici/tüketici
 * thread'lerini güvenli kapanış için uyandırır (pthread_cond_broadcast).
 *
 * @param buffers     Tampon dizisi.
 * @param num_buffers Dizideki toplam tampon sayısı.
 */
void buffer_shutdown_all(Buffer *buffers, int num_buffers);

#endif /* BUFFER_H */
