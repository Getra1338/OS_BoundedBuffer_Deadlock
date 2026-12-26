#include "buffer.h"

/* Faz 0 stub: Gerçek thread-safe dairesel tampon uygulaması Faz 1'de eklenecek. */

int buffer_init(Buffer *b, int id, char name, int capacity) {
    (void)b;
    (void)id;
    (void)name;
    (void)capacity;
    return 0;
}

void buffer_destroy(Buffer *b) {
    (void)b;
}

int buffer_push(Buffer *b, int val, int thread_id) {
    (void)b;
    (void)val;
    (void)thread_id;
    return 0;
}

int buffer_pop(Buffer *b, int thread_id, int *out_val) {
    (void)b;
    (void)thread_id;
    (void)out_val;
    return 0;
}

void buffer_shutdown_all(Buffer *buffers, int num_buffers) {
    (void)buffers;
    (void)num_buffers;
}
