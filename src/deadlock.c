#include "deadlock.h"

/* Faz 0 stub: Gerçek Wait-For Graph ve deadlock izleyici uygulaması sonraki fazda eklenecek. */

int dl_init(int num_threads, int num_resources) {
    (void)num_threads;
    (void)num_resources;
    return 0;
}

int dl_start_monitor(int interval_ms) {
    (void)interval_ms;
    return 0;
}

void dl_stop_monitor(void) {
}

void dl_request_resource(int tid, int res_id) {
    (void)tid;
    (void)res_id;
}

void dl_acquire_resource(int tid, int res_id) {
    (void)tid;
    (void)res_id;
}

void dl_release_resource(int tid, int res_id) {
    (void)tid;
    (void)res_id;
}

void dl_destroy(void) {
}
