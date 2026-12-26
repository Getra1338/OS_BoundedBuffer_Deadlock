#ifndef PRODUCER_H
#define PRODUCER_H

#include "utils.h"

/**
 * Üretici (veya üretim yapan hibrit) thread'e geçirilen argüman yapısı.
 */
typedef struct {
    const Config *cfg;  /* Salt-okunur simülasyon yapılandırması */
    int thread_idx;     /* cfg->threads dizisindeki ilgili thread indeksi */
} ProducerArgs;

/**
 * Üretici thread giriş fonksiyonu (pthread_create ile kullanılır).
 *
 * @param arg ProducerArgs işaretçisi.
 * @return Her zaman NULL (pthread sözleşmesi gereği).
 */
void *producer_thread(void *arg);

#endif /* PRODUCER_H */
