#ifndef CONFIG_H
#define CONFIG_H

#include "utils.h"

/**
 * Verilen yapılandırma dosyasını (.cfg) okur ve Config yapısını doldurur.
 *
 * @param filepath Yapılandırma dosyasının yolu.
 * @param cfg      Doldurulacak Config işaretçisi.
 * @return Başarılıysa 0, hata durumunda negatif değer.
 */
int config_load(const char *filepath, Config *cfg);

/**
 * Config içinde dinamik olarak ayrılmış tampon ve thread dizilerini serbest bırakır.
 *
 * @param cfg Temizlenecek Config işaretçisi.
 */
void config_free(Config *cfg);

/**
 * Yüklenen yapılandırmayı okunabilir biçimde standart çıktıya yazdırır.
 *
 * @param cfg Yazdırılacak Config işaretçisi.
 */
void config_print(const Config *cfg);

#endif /* CONFIG_H */
