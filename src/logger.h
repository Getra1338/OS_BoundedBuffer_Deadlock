#ifndef LOGGER_H
#define LOGGER_H

/**
 * Thread-safe loglama alt sistemini başlatır.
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
 * Açık log dosyasını güvenli biçimde kapatır ve kaynakları temizler.
 */
void logger_close(void);

#endif /* LOGGER_H */
