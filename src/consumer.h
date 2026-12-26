#ifndef CONSUMER_H
#define CONSUMER_H

#include "utils.h"

/**
 * Tüketici thread'e geçirilen argüman yapısı.
 */
typedef struct {
    const Config *cfg;  /* Salt-okunur simülasyon yapılandırması */
    int thread_idx;     /* cfg->threads dizisindeki ilgili thread indeksi */
    int *stop_flag;     /* Atomik durdurma bayrağı (opsiyonel, NULL olabilir) */
} ConsumerArgs;

/**
 * Tüketici thread giriş fonksiyonu (pthread_create ile kullanılır).
 *
 * @param arg ConsumerArgs işaretçisi.
 * @return Her zaman NULL (pthread sözleşmesi gereği).
 */
void *consumer_thread(void *arg);

#endif /* CONSUMER_H */
