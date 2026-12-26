#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include "utils.h"

#include <errno.h>
#include <time.h>

/* Verilen milisaniye süresi kadar nanosleep ile hassas bekleme yapar. */
void sleep_ms(int ms) {
    if (ms <= 0) {
        return;
    }

    struct timespec req;
    struct timespec rem;

    req.tv_sec = ms / 1000;
    req.tv_nsec = (long)(ms % 1000) * 1000000L;

    /* EINTR ile bölünürse kalan süre kadar uyumaya devam et. */
    while (nanosleep(&req, &rem) == -1 && errno == EINTR) {
        req = rem;
    }
}

/* CLOCK_MONOTONIC üzerinden milisaniye cinsinden zaman damgası üretir. */
double now_ms(void) {
    struct timespec ts;

    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        return 0.0;
    }

    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1000000.0;
}
