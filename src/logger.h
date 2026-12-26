#ifndef LOGGER_H
#define LOGGER_H

#include "utils.h"

/**
 * Thread-safe loglama alt sistemini başlatır.
 *
 * LOG_LOCKS ortam değişkeni "0" ise kilit alma/bırakma satırları yazılmaz
 * (varsayılan: yazılır).
 *
 * @param log_path Log dosyasının yolu (NULL ise yalnızca konsola yazdırılabilir).
 * @return Başarılıysa 0, hata durumunda negatif değer.
 */
int logger_init(const char *log_path);

/**
 * Zaman damgalı ve thread-safe bir log satırı üretir.
 *
 * @param level     Log seviyesi (ör. "INFO", "WARN", "ERROR", "DEADLOCK").
 * @param component Logu üreten bileşen veya thread adı (ör. "P1", "MONITOR").
 * @param fmt       printf biçim dizgesi.
 */
void logger_log(const char *level, const char *component, const char *fmt, ...);

/**
 * Loglarda sayısal kimlik yerine ad ("P1", "C3") basılabilmesi için thread
 * listesini tanıtır. config_load bunu kendisi çağırır; thread'ler başlamadan
 * önce çağrılmalı, dizi thread'ler bitene kadar geçerli kalmalıdır.
 *
 * @param threads     Thread dizisi (NULL ise kayıt silinir).
 * @param num_threads Dizideki thread sayısı.
 */
void logger_set_threads(const ThreadSpec *threads, int num_threads);

/**
 * Thread kimliğinin log adını döndürür.
 *
 * @param tid Thread kimliği (config'teki dizi indeksi).
 * @return Thread adı; kimlik tanınmıyorsa "T?".
 */
const char *logger_thread_name(int tid);

/**
 * Açık log dosyasını güvenli biçimde kapatır ve kaynakları temizler.
 */
void logger_close(void);

#endif /* LOGGER_H */
