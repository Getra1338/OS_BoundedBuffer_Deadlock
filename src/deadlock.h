#ifndef DEADLOCK_H
#define DEADLOCK_H

/**
 * Kaynak tahsis/bekleme çizgesi (Resource Allocation / Wait-For Graph)
 * ve deadlock izleme modülünü başlatır.
 *
 * @param num_threads   İzlenecek toplam thread sayısı.
 * @param num_resources İzlenecek toplam kaynak (tampon kilidi vb.) sayısı.
 * @return Başarılıysa 0, hata durumunda negatif değer.
 */
int dl_init(int num_threads, int num_resources);

/**
 * Belirli aralıklarla döngü (cycle) / kilitlenme taraması yapan izleyici
 * (monitor) thread'ini başlatır.
 *
 * @param interval_ms Deadlock kontrol periyodu (milisaniye).
 * @return Başarılıysa 0, hata durumunda negatif değer.
 */
int dl_start_monitor(int interval_ms);

/**
 * Deadlock izleyici thread'ini güvenli biçimde durdurur ve sonlanmasını bekler.
 */
void dl_stop_monitor(void);

/**
 * Bir thread'in belirli bir kaynağı talep ettiğini (beklemeye geçtiğini) kaydeder.
 *
 * @param tid    İsteği yapan thread kimliği.
 * @param res_id Talep edilen kaynak kimliği.
 */
void dl_request_resource(int tid, int res_id);

/**
 * Bir thread'in belirli bir kaynağı başarıyla elde ettiğini kaydeder.
 *
 * @param tid    Kaynağı alan thread kimliği.
 * @param res_id Alınan kaynak kimliği.
 */
void dl_acquire_resource(int tid, int res_id);

/**
 * Bir thread'in elinde tuttuğu kaynağı serbest bıraktığını kaydeder.
 *
 * @param tid    Kaynağı bırakan thread kimliği.
 * @param res_id Bırakılan kaynak kimliği.
 */
void dl_release_resource(int tid, int res_id);

/**
 * Deadlock modülü tarafından kullanılan tüm bellek ve senkronizasyon
 * kaynaklarını temizler.
 */
void dl_destroy(void);

#endif /* DEADLOCK_H */
