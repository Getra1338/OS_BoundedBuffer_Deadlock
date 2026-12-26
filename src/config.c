#include "config.h"

/* Faz 0 stub: Yapılandırma dosyası ayrıştırıcı (parser) sonraki fazda eklenecek. */

int config_load(const char *filepath, Config *cfg) {
    (void)filepath;
    (void)cfg;
    return 0;
}

void config_free(Config *cfg) {
    (void)cfg;
}

void config_print(const Config *cfg) {
    (void)cfg;
}
