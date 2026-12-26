# OS_BoundedBuffer_Deadlock

İşletim Sistemleri dersi dönem projesi kapsamında C ve POSIX `pthread` kullanılarak geliştirilen **Sınırlı Tampon (Bounded Buffer)** ve **Deadlock Tespiti** simülasyon projesi.

> **Senkronizasyon Kısıtı:** Projede yalnızca `pthread_mutex_t` ve `pthread_cond_t` kullanılır (`sem_t` kullanılmaz).

## Proje Amacı

- Birden fazla sınırlı dairesel tampon (`A`, `B`, ...) üzerinde üretici, tüketici ve hibrit thread'lerle güvenli eşzamanlılık sağlamak.
- Kaynak tahsis/bekleme çizgesi (Wait-For Graph) ile deadlock durumlarını periyodik olarak izlemek ve tespit etmek (özellikle zıt kilit sırası senaryolarında).
- Üretim/tüketim bekleme süreleri, bloklanma süreleri ve deadlock olaylarını ölçüp özet ve CSV formatında raporlamak.

## Dizin Yapısı

```text
.
├── common/      # Ortak veri yapıları ve yardımcı fonksiyonlar (utils.h / utils.c)
├── src/         # Çekirdek modüller (buffer, deadlock, metrics, config, logger, producer, consumer, main)
├── configs/     # Deney yapılandırma dosyaları (.cfg)
├── docs/        # Rapor ve proje dokümantasyonu (ileride docs/REPORT.pdf)
├── logs/        # Çalışma zamanı log ve geçici çıktıları
├── tests/       # Birim ve entegrasyon testleri
├── scripts/     # Deney çalıştırma ve analiz betikleri
├── Makefile     # Derleme kuralları
└── README.md
```

## Derleme ve Çalıştırma

Proje kök dizininde aşağıdaki komutu çalıştırarak uygulamayı derleyebilirsiniz:

    make

### Çalıştırma

    ./app <config_dosyasi> [log_dosyasi] [csv_dosyasi]

### Deney Senaryoları

    ./app configs/deney1.cfg logs/deney1.log logs/deney1.csv
    ./app configs/deney2.cfg logs/deney2.log logs/deney2.csv
    ./app configs/deney3.cfg logs/deney3.log logs/deney3.csv
    ./app configs/deney4.cfg logs/deney4.log logs/deney4.csv
    ./app configs/deney5.cfg logs/deney5.log logs/deney5.csv
    
## Grup Üyeleri

| Rol | Ad Soyad | Öğrenci No | GitHub |
| --- | --- | --- | --- |
| Kişi 1 | Zeynep Gönül Turhan | B251208017 | [gonulturhan-cyber](https://github.com/gonulturhan-cyber) |
| Kişi 2 | Zehra Sancaklı | B251208014 | [zehrasancakl](https://github.com/zehrasancakl) |
| Kişi 3 (Grup Temsilcisi) | Burak Erdağ | B251208006 | [Getra1338](https://github.com/Getra1338) |
