#include "logger.h"

/* Faz 0 stub: Thread-safe dosya/konsol logger uygulaması sonraki fazda eklenecek. */

int logger_init(const char *log_path) {
    (void)log_path;
    return 0;
}

void logger_log(const char *level, const char *component, const char *fmt, ...) {
    (void)level;
    (void)component;
    (void)fmt;
}

void logger_close(void) {
}
