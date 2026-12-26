# OS_BoundedBuffer_Deadlock

Sakarya Üniversitesi Siber Güvenlik Mühendisliği Bölümü — 2026–2027 Güz Dönemi İşletim Sistemleri dersi dönem projesi kapsamında C ve POSIX `pthread` kullanılarak geliştirilen **Sınırlı Tamponlu (Bounded Buffer) Üretici-Tüketici** ve **Kilitlenme (Deadlock) Tespit** simülasyonu.

- **Teknik Rapor:** [docs/REPORT.pdf](docs/REPORT.pdf) (8 sayfa, A4, Typst kaynağı: [docs/report.typ](docs/report.typ))
- **Deney Metrikleri (CSV):** [logs/metrics.csv](logs/metrics.csv)

> **Senkronizasyon Kısıtı:** Projede yalnızca `pthread_mutex_t` ve `pthread_cond_t` kullanılır (`sem_t` kullanılmaz).

## Proje Amacı

- Birden fazla sınırlı dairesel tampon (`A`, `B`) üzerinde üretici, tüketici ve hibrit iş parçacıklarıyla meşgul bekleme (busy waiting) olmadan güvenli eşzamanlılık sağlamak.
- Bekleme Grafiği (Wait-For Graph) üzerinde üç renkli iteratif DFS, kanonik imza tekilleştirmesi ve 500 ms eşikli bloke tespitiyle kilitlenme ve kaynak çekişmesi durumlarını çalışma zamanında izlemek.
- Üretim/tüketim hızı, bekleme ve bloke olma süreleri, kilitlenme sıklığı ve CPU kullanımını ölçüp özet tablo ve CSV formatında raporlamak.

## Dizin Yapısı

```text
.
├── src/
│   ├── common/
│   │   ├── utils.c             # sleep_ms ve CLOCK_MONOTONIC tabanlı now_ms
│   │   └── utils.h             # Buffer, ThreadSpec, Config veri yapıları
│   ├── buffer.c / buffer.h     # Sınırlı dairesel tampon, kilit ve kapanış yönetimi
│   ├── config.c / config.h     # Üç geçişli .cfg ayrıştırıcısı (TERS: desteği dahil)
│   ├── logger.c / logger.h     # Zaman damgalı thread-safe konsol/dosya loglayıcı
│   ├── deadlock.c / deadlock.h # WFG tabanlı deadlock izleyici (100 ms periyot)
│   ├── metrics.c / metrics.h   # Performans sayaçları, özet tablo ve CSV dışa aktarım
│   ├── producer.c / producer.h # Üretici iş parçacığı döngüsü
│   ├── consumer.c / consumer.h # Tüketici, hibrit ve Deney 3 tut-ve-bekle akışı
│   └── main.c                  # CLI giriş noktası ve güvenli başlatma/kapanış
├── configs/
│   └── deney1.cfg .. deney5.cfg
├── docs/
│   ├── REPORT.pdf              # Nihai teknik rapor (8 sayfa)
│   ├── report.typ              # Typst rapor kaynağı
│   ├── rapor_bolum_b_c.md      # Bölüm (b) ve (c) kaynak metni
│   ├── rapor_bolum_d.md        # Bölüm (d) kaynak metni
│   └── figures/                # Mimari SVG, WFG diyagramı ve 4 deney grafiği
├── logs/
│   ├── .gitkeep
│   └── metrics.csv             # 5 deneyin 60 sn ölçüm özeti (ham .log/.txt git dışı)
├── scripts/
│   ├── run_experiments.sh      # 5 deneyi sıralı çalıştırıp grafikleri üretir
│   ├── plot_experiments.py     # logs/metrics.csv -> docs/figures/exp_*.png
│   ├── plot_wfg_diagram.py     # docs/figures/wfg_cycle_diagram.png üretici
│   └── check_submission.sh     # Salt okunur teslim öncesi denetim betiği
├── tests/
│   ├── test_deadlock.c         # 7 senaryolu deadlock ve metrik birim testleri
│   └── test_infra.c            # Config, FIFO, stres ve kapanış testleri
├── Makefile
└── README.md
```

## C Dışı Dosyaların Amacı

Uygulamanın tüm çekirdek işlevselliği (iş parçacıkları, senkronizasyon, sınırlı tampon, yapılandırma ayrıştırıcı, kilitlenme tespiti, metrik toplama ve CSV dışa aktarımı) tamamen **C dilinde** (`src/` ve `src/common/`) geliştirilmiştir; proje aşağıdaki yardımcı betikler olmadan da tek başına derlenip çalışır:

- `scripts/run_experiments.sh`: Beş deney senaryosunu zaman aşımı korumasıyla (75 sn) sırayla çalıştırmak, terminal çıktılarını `logs/deney*.txt` dosyalarına kaydetmek ve ardından grafik üretimini tetiklemek için kullanılan yardımcı otomasyon betiğidir.
- `scripts/plot_experiments.py`: C uygulamasının ürettiği `logs/metrics.csv` verilerinden rapordaki 4 performans grafiğini (`docs/figures/exp_*.png`) çizmek için kullanılmıştır.
- `scripts/plot_wfg_diagram.py`: Rapordaki Bekleme Grafiği (WFG) ve kaynak çekişmesi şemasını (`docs/figures/wfg_cycle_diagram.png`) üretmek için kullanılmıştır.
- `scripts/check_submission.sh`: Teslim öncesinde Git katkılarını, raporun sayfa ve kod-yasağı kurallarını, zorunlu dosyaları ve `sem_t` kullanımını salt okunur denetleyen kontrol betiğidir.
- `docs/report.typ` ve `docs/figures/`: Teknik raporun (`docs/REPORT.pdf`) derlendiği kaynak belge ve diyagram/grafik görselleridir.
- `configs/deney1.cfg` .. `configs/deney5.cfg`: C uygulamasının çalıştırdığı beş deneyin düz metin yapılandırma girdi dosyalarıdır.

## Derleme, Çalıştırma ve Testler

```bash
# Temiz derleme (sıfır uyarı)
make clean && make

# Tekil deney çalıştırma
./app configs/deney1.cfg
./app configs/deney1.cfg [log_yolu] [csv_yolu]

# METRICS_CSV ortam değişkeni ile özel CSV yolu belirtme
METRICS_CSV=logs/metrics.csv ./app configs/deney1.cfg
```

- `argv[2]` (`log_yolu`) verilmezse varsayılan olarak `logs/<deney_adi>.log` dosyasına yazılır (`LOG_LOCKS=0` ortam değişkeniyle kilit satırları kapatılabilir).
- `argv[3]` (`csv_yolu`) verilmezse önce `METRICS_CSV` ortam değişkeni, o da tanımlı değilse varsayılan `logs/metrics.csv` kullanılır. CSV dosyasına her deney satırı eklenerek (append) yazılır.
- Standart kapanış `buffer_shutdown_all` ardından tüm iş parçacıkları için `pthread_join` ile yapılır.

```bash
# Tüm 5 deneyi (t:60 sn) sıralı çalıştırıp grafikleri üretme
./scripts/run_experiments.sh
# İsteğe bağlı ortam değişkenleri: APP_BIN=./app TIMEOUT_SEC=75 METRICS_CSV=logs/metrics.csv

# Deadlock ve metrik otomatik birim testi (7/7 senaryo)
make test-deadlock

# Teslim öncesi salt okunur denetim
./scripts/check_submission.sh

# Derleme artıklarını temizleme
make clean
```

> **macOS Taşınabilirlik Notu:** `make clean && make` ve `./app` macOS üzerinde derlenip çalışır (`src/buffer.c`, `src/consumer.c` ve `src/deadlock.c` içinde `__APPLE__` uyumluluk sarmalları mevcuttur). Ancak `tests/test_deadlock.c` (Senaryo 7) POSIX `pthread_barrier_t` kullandığından `make test-deadlock` Linux / POSIX barrier desteği gerektirir.

## 60 Saniyelik Deney Sonuç Özeti

Kaynak: [logs/metrics.csv](logs/metrics.csv) (her deney `t:60` sn).

| Deney | Süre (sn) | Üretim | Tüketim | Toplam Hız (işl./sn) | Ort. Tük. Bekl. (ms) | Ort. Bloke (ms) | Kilitlenme (olay/dk) | CPU (%) |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| **Deney 1:** Düşük Yük (`A[6]`) | 60,010 | 11.772 | 11.770 | 392,30 | 0,008 | 0,020 | 0 (0,000) | 0,96 |
| **Deney 2:** Yüksek Yük (`A[20]`) | 60,011 | 59.289 | 59.287 | 1.975,92 | 0,003 | 0,006 | 0 (0,000) | 2,15 |
| **Deney 3:** Kilitlenme (`A[5], B[5]`) | 60,030 | 3 | 0 | 0,05 | 0,000 | 0,000 | **1 (0,999)** | 0,18 |
| **Deney 4:** Darboğaz (`A[5]`) | 60,036 | 4.780 | 4.780 | 159,24 | 115,208 | 0,014 | 0 (0,000) | 0,66 |
| **Deney 5:** Döngüsel (`A[5], B[5]`) | 60,002 | 3.550 | 3.550 | 118,33 | 158,408 | 0,009 | 0 (0,000) | 0,39 |

- **Deney 3 İzleyici Özeti:** Tespit edilen döngü `T5 → R1 → T6 → R0 → T5` (`1` benzersiz kilitlenme, `599` toplam döngü tarama tespiti, `5.346` bloke uyarısı). Süre dolduğunda kapanış bayrağı ve zaman dilimli kilitlerin serbest bırakılması sayesinde program asılı kalmadan sonlanmıştır.

## Grup Üyeleri ve Görev Dağılımı

| Rol | Ad Soyad | Öğrenci No | GitHub | Başlıca Katkılar |
| --- | --- | --- | --- | --- |
| Kişi 1 | Zeynep Gönül Turhan | B251208017 | [gonulturhan-cyber](https://github.com/gonulturhan-cyber) | `buffer`, `config`, `logger`, `configs/deney1..5.cfg`, `tests/test_infra.c`, rapor (b)–(c) ve mimari SVG |
| Kişi 2 | Zehra Sancaklı | B251208014 | [zehrasancakl](https://github.com/zehrasancakl) | `producer`, `consumer`, `main` thread akışları, rapor (a) ve (e) taslak metinleri |
| Kişi 3 (Grup Temsilcisi) | Burak Erdağ | B251208006 | [Getra1338](https://github.com/Getra1338) | `deadlock`, `metrics`, `tests/test_deadlock.c`, entegrasyon/macOS/TSan düzeltmeleri, grafik ve rapor derlemesi (`REPORT.pdf`) |
