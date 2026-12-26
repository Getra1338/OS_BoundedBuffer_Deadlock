#ifndef METRICS_H
#define METRICS_H

/**
 * Performans ve deadlock metrik toplama modülünü başlatır.
 *
 * @param num_threads Metrikleri tutulacak toplam thread sayısı.
 * @return Başarılıysa 0, hata durumunda negatif değer.
 */
int metrics_init(int num_threads);

/**
 * Bir üretici işlemini ve tamponda yer bekleyerek geçen süreyi kaydeder.
 *
 * @param tid     Üretimi yapan thread kimliği.
 * @param wait_ms Üretim öncesinde harcanan bekleme süresi (milisaniye).
 */
void metrics_record_produce(int tid, double wait_ms);

/**
 * Bir tüketici işlemini, veri bekleme süresini ve bloklanma süresini kaydeder.
 *
 * @param tid      Tüketimi yapan thread kimliği.
 * @param wait_ms  Veri beklerken geçen süre (milisaniye).
 * @param block_ms Kritik bölge / kaynak erişiminde bloklanma süresi (milisaniye).
 */
void metrics_record_consume(int tid, double wait_ms, double block_ms);

/**
 * İzleyici tarafından tespit edilen bir deadlock olayını sayaca ekler.
 */
void metrics_record_deadlock(void);

/**
 * Toplanan metriklerin özetini standart çıktıya (stdout) yazdırır.
 *
 * @param elapsed_sec Toplam geçen simülasyon süresi (saniye).
 */
void metrics_print_summary(double elapsed_sec);

/**
 * Toplanan deney sonuçlarını belirtilen CSV dosyasına dışa aktarır.
 *
 * @param path        Yazılacak CSV dosya yolu.
 * @param exp_name    Deney/senaryo adı (ör. "exp1_balanced").
 * @param elapsed_sec Toplam geçen simülasyon süresi (saniye).
 * @return Başarılıysa 0, hata durumunda negatif değer.
 */
int metrics_export_csv(const char *path, const char *exp_name, double elapsed_sec);

/**
 * Metrik modülüne ait bellek ve senkronizasyon kaynaklarını serbest bırakır.
 */
void metrics_destroy(void);

#endif /* METRICS_H */
