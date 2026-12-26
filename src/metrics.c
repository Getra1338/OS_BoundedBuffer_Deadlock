#include "metrics.h"

/* Faz 0 stub: Gerçek thread-safe metrik toplama ve CSV raporlama sonraki fazda eklenecek. */

int metrics_init(int num_threads) {
    (void)num_threads;
    return 0;
}

void metrics_record_produce(int tid, double wait_ms) {
    (void)tid;
    (void)wait_ms;
}

void metrics_record_consume(int tid, double wait_ms, double block_ms) {
    (void)tid;
    (void)wait_ms;
    (void)block_ms;
}

void metrics_record_deadlock(void) {
}

void metrics_print_summary(double elapsed_sec) {
    (void)elapsed_sec;
}

int metrics_export_csv(const char *path, const char *exp_name, double elapsed_sec) {
    (void)path;
    (void)exp_name;
    (void)elapsed_sec;
    return 0;
}

void metrics_destroy(void) {
}
