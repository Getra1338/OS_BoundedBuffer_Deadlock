# (d) Kilitlenme (Deadlock) Tespit Yöntemi

Sınırlı tampon simülasyonunda birden fazla iş parçacığının aynı anda birden fazla ortak kaynağı (örneğin tampon kilitlerini) talep etmesi, zıt edinme sırası veya uzun süreli kaynak tıkanmaları nedeniyle kilitlenme riski doğurur. Bu riski çalışma zamanında görünür kılmak, kilitlenmelerin süresini ve sıklığını ölçmek ve performans metrikleriyle ilişkilendirmek amacıyla bağımsız bir kilitlenme izleme modülü tasarlanmıştır. Modül, iş parçacıklarının normal çalışma akışına yalnızca hafif kayıt kancaları (kaynak talep etme, kaynak edinme ve kaynak bırakma bildirimleri) aracılığıyla bağlanır ve ana hesaplamayı bloke etmeden periyodik analiz yürütür.

## d.1. İzleme Mimarisi ve Veri Modeli

Kilitlenme tespiti, arka planda çalışan ve diğer üretici/tüketici iş parçacıklarından bağımsız bir **izleme iş parçacığı** tarafından gerçekleştirilir. İzleyici, yapılandırılabilir bir tarama periyodu ile uyanır; açık bir periyot verilmediğinde veya geçersiz bir değer sağlandığında varsayılan tarama aralığı **100 ms** olarak uygulanır. Her iş parçacığı, bir kaynağı beklemeye başlamadan önce talep kancasını, kaynağı elde ettiğinde edinme kancasını ve kaynağı bıraktığında serbest bırakma kancasını tetikleyerek merkezi bekleme çizgesini güncel tutar.

İzleme modülü, çalışma zamanı durumunu kaynak kimlikleri ve iş parçacığı kimlikleriyle indekslenen dinamik tablolar üzerinde saklar. Kaynakların ve iş parçacıklarının o anki ilişkileri ile tarihsel çekişme yoğunluğu aşağıdaki kavramsal veri öğeleriyle takip edilir:

| Veri Öğesi | İndeksleme | Kavramsal Anlamı ve Rolü |
| --- | --- | --- |
| Kaynak sahipliği | Kaynak kimliği | Kaynağı o an elinde tutan iş parçacığının kimliği veya kaynağın boşta olduğu bilgisi |
| Beklenen kaynak | İş parçacığı kimliği | İlgili iş parçacığının o an elde etmek için beklediği tek kaynak veya bekleme yok bilgisi |
| Bekleme başlangıç zamanı | İş parçacığı kimliği | İş parçacığının mevcut bekleme durumuna girdiği monotonik saat tabanlı zaman damgası |
| Çekişme sayacı | Kaynak kimliği | Kaynak başka bir iş parçacığının elindeyken yapılan toplam talep sayısı |
| Anlık bekleyen sayısı | Kaynak kimliği | İlgili kaynağı aynı anda beklemekte olan güncel iş parçacığı sayısı |
| Maksimum eşzamanlı bekleyen | Kaynak kimliği | İzleme oturumu boyunca ilgili kaynakta gözlenen en yüksek eşzamanlı bekleyen sayısı |

Tüm kimlikler erişim öncesinde sınır kontrolünden geçirilir ve yalnızca geçerli bir sahip iş parçacığı kendi tuttuğu kaynağın sahipliğini temizleyebilir. Bu sayede hatalı veya sırasız bildirimlerin bekleme çizgesini bozması engellenir.

## d.2. Döngüsel Bekleme Tespiti (Bekleme Grafiği ve DFS)

Döngüsel bekleme koşulu, kaynak sahipliği ile talep ilişkilerini temsil eden yönlendirilmiş bir **Bekleme Grafiği (Wait-For Graph)** üzerinde analiz edilir. Bu grafikte düğümler iş parçacıklarını temsil eder. Bir iş parçacığı bir kaynağı bekliyor ve o kaynak başka bir iş parçacığı tarafından tutuluyorsa, bekleyen iş parçacığından kaynak sahibi iş parçacığına doğru tek yönlü bir kenar tanımlanır. Böylece klasik kaynak tahsis çizgesi doğrudan iş parçacıkları arası bekleme bağımlılıklarına indirgenir.

Her periyodik taramada, Bekleme Grafiği üzerinde **üç renkli iteratif derinlik öncelikli arama (DFS)** uygulanır. Her düğüm tarama sırasında üç durumdan birinde bulunur:

- **Ziyaret edilmemiş:** Düğüm mevcut taramada henüz incelenmemiştir.
- **Aktif yolda:** Düğüm hâlen takip edilen yürüyüş zincirinin bir parçasıdır.
- **Tamamlanmış:** Düğüm ve ondan erişilebilen tüm yollar incelenmiş, durumları sonuçlandırılmıştır.

İteratif yürüyüş kullanılması, özyinelemeli çağrı yığını taşma riskini ortadan kaldırır. Bir yürüyüş sırasında **aktif yolda** olan bir düğüme yeniden ulaşılması, o noktada kapalı bir bekleme döngüsünün varlığını kanıtlar. Ebeveyn zinciri geriye doğru izlenerek döngüyü oluşturan iş parçacıkları çıkarılır ve gerçek bekleme yönünü koruyacak biçimde sıralanır.

Bu sistemde önemli bir yapısal özellik geçerlidir: her iş parçacığı aynı anda en fazla bir kaynak bekleyebildiği için her düğümün giden kenar sayısı (dış derece) en fazla birdir. Bu nedenle grafikteki tüm yönlendirilmiş döngüler birbirinden **düğüm-ayrık** (ortak iş parçacığı içermeyen) yapıdadır. Tarama algoritması ilk döngüde durmak yerine sıfırdan başlayarak tüm iş parçacığı düğümlerini eksiksiz gezer ve her yürüyüşün sonunda ziyaret edilen düğümleri **tamamlanmış** olarak işaretler. Bu yaklaşım sayesinde aynı anda var olan birden fazla bağımsız kilitlenme döngüsü, tek bir tarama geçişinde eksiksiz olarak yakalanabilir.

## d.3. Yinelenen Döngülerin Önlenmesi (Kanonik İmza)

Gerçek bir kilitlenme çözülmediği sürece, örneğin her 100 ms’de bir çalışan izleyici aynı döngüyü ardışık taramalarda tekrar tekrar görür. Her tarama sonucunu yeni bir kilitlenme olayı gibi kaydetmek metrikleri yapay olarak şişireceğinden, iki aşamalı bir tekilleştirme mekanizması uygulanır.

İlk aşamada her döngü **kanonik imza** biçimine dönüştürülür. Döngüdeki iş parçacığı sırası, en küçük iş parçacığı kimliği başa gelecek şekilde döndürülür ve ardışık iş parçacığı–kaynak çiftleri okunaklı bir metin temsiline (örneğin **T0 -> R1 -> T1 -> R0 -> T0** yapısına) çevrilir. Bu dönüşüm, aynı döngüye tarama sırasında farklı bir başlangıç düğümünden girilse bile her zaman birebir aynı imzanın üretilmesini sağlar. İmza metni, taşmaya karşı sınırlandırılmış **1024 baytlık** dahili bir tampon içinde oluşturulur.

İkinci aşamada, mevcut taramada bulunan tüm döngü imzaları bir önceki taramadan saklanan **aktif imza listesi** ile karşılaştırılır:

- Tarama sırasında tespit edilen her döngü, **toplam döngü tarama tespiti** sayacını artırır.
- Önceki taramanın aktif listesinde yer **almayan** her yeni döngü imzası için **benzersiz döngü sayısı** artırılır, bir uyarı kaydı oluşturulur ve merkezi metrik modülüne tekil bir kilitlenme olayı bildirilir.
- Tarama tamamlandığında aktif imza listesi, mevcut taramada gözlenen imzalarla güncellenir.

Bu tasarımın kritik yararı çoklu kilitlenme senaryolarında ortaya çıkar: birinci döngü devam ederken sonradan ikinci ve bağımsız bir döngü oluştuğunda, yalnızca yeni ortaya çıkan ikinci döngü yeni kilitlenme olayı olarak sayılır ve birinci döngü çift sayılmaz. Buna karşılık bir döngü geçici olarak çözülüp ileride yeniden oluşursa, önceki taramanın aktif listesinden çıkmış olduğu için yeni bir olay olarak tekrar doğru biçimde yakalanır.

## d.4. Bloke Olmuş İş Parçacıkları ve Kaynak Çekişmesi Analizi

Döngüsel bekleme taramasına ek olarak izleyici, uzun süreli tıkanmaları ve yüksek kaynak rekabetini de nicel olarak ölçer. Gerçek uygulamada tanımlanan bloke bekleme eşiği **500 ms** olarak belirlenmiştir. Her periyodik taramada, bir kaynağı hâlen beklemekte olan her iş parçacığının bekleme başlangıç zamanından bu yana geçen süre monotonik saat farkıyla hesaplanır. Bu süre 500 ms veya üzerine ulaştığında ilgili iş parçacığı için bir bloke uyarısı üretilir ve toplam bloke uyarı sayacı artırılır. Bu mekanizma, kesin bir döngü oluşmamış olsa bile uzun süren tek yönlü beklemelerin (örneğin bir iş parçacığının bir kaynağı uzun süre elinde tutması durumunun) görünür olmasını sağlar.

Kaynak çekişmesi analizi ise talep ve edinme kancaları üzerinden gerçek zamanlı tutulur:

- Bir iş parçacığı, o anda **başka bir iş parçacığının sahipliğinde** bulunan bir kaynağı talep ettiğinde o kaynağın çekişme sayacı bir artırılır.
- Talep anında kaynağın anlık bekleyen sayısı artırılır; kaynak edinildiğinde veya iş parçacığı başka bir kaynağı beklemeye geçtiğinde önceki kaynağın bekleyen sayısı güvenli biçimde azaltılır.
- Anlık bekleyen sayısı, o ana kadar gözlenen en yüksek değeri aştığında **maksimum eşzamanlı bekleyen** değeri güncellenir.

İzleyici durdurulduğunda tüm bu veriler kaynak bazlı bir özet raporda tek seferlik olarak sunulur.

![Bekleme Grafiği (WFG) ve Kaynak Çekişmesi Şeması](figures/wfg_cycle_diagram.png)

*Şekil d.1: Sol panelde iki iş parçacığı ile iki kaynak arasındaki kapalı döngüsel bekleme (kilitlenme) ilişkisi, sağ panelde ise döngü oluşturmayan ancak kaynak çekişmesini ve uzun süreli bloke uyarısını tetikleyen çoklu bekleme durumu karşılaştırmalı olarak gösterilmektedir.*

## d.5. İzleyicinin Güvenliği ve Sınırlılıkları

İzleme modülünün kendisinin yarış durumu veya kendi kendine kilitlenme üretmemesi için katı bir **iki katmanlı kilit hiyerarşisi** benimsenmiştir: üst katmanda yaşam döngüsü kilidi, alt katmanda çizge durumu kilidi yer alır. Her iki kilit statik olarak başlatılır ve bilinçli olarak hiç yok edilmez; böylece başlatma öncesi veya temizleme sonrası gelen beklenmedik çağrılar bile bellek güvenliğini bozmadan etkisiz olarak geri döner.

- Yaşam döngüsü kilidi yalnızca modülü başlatma, izleyiciyi başlatma, durdurma ve kaynakları temizleme işlemlerini serileştirir.
- İzleme iş parçacığı ve işçi iş parçacıklarının kullandığı talep, edinme ve bırakma kancaları **asla** yaşam döngüsü kilidini almaz; yalnızca çizge durumu kilidiyle çalışır.
- İzleyici durdurulurken çizge durumu kilidi altında durdurma isteği işaretlenir ve bir **koşul değişkeni** üzerinden yayın yapılarak izleyicinin tam tarama periyodunu beklemeden hemen uyanması sağlanır. Desteklendiği ortamlarda bu zamanlı bekleme, sistem saati sıçramalarından etkilenmeyen monotonik saat ile kurulur.
- Ardından çizge durumu kilidi bırakılır, ancak yaşam döngüsü kilidi tutulmaya devam ederken izleme iş parçacığının tamamen sonlanması beklenir. İzleyici yaşam döngüsü kilidini almadığı için bu aşamada kilitlenme riski doğmaz; eşzamanlı bir yeniden başlatma veya erken bellek serbest bırakma girişimi ise güvenli biçimde sıraya alınır.
- Kendi kendine kilitlenmeyi önlemek için çizge durumu kilidi tutulurken hiçbir standart çıktı yazımı veya dış metrik çağrısı yapılmaz. Raporlanacak yeni döngüler, bloke uyarıları ve durdurma özeti önce yerel belleğe kopyalanır, kilit bırakıldıktan sonra dışarı aktarılır. Ayrıca tekrarlanan durdurma ve temizleme çağrıları güvenli ve etkisizdir; özet raporu yalnızca bir kez yazdırılır.

**Kavramsal sınırlılıklar:** Klasik kilit sahipliği tabanlı Bekleme Grafiği, özellikle zıt kilit sırasından kaynaklanan döngüsel beklemeleri (örneğin **Deney 3** benzeri senaryolarda) doğrudan ve kesin biçimde döngü olarak tespit eder. Bununla birlikte yalnızca sınırlı tamponun tamamen dolması veya boşalması nedeniyle ortaya çıkan koşul değişkeni beklemeleri (**Deney 5** benzeri hibrit üretici/tüketici bağımlılıkları), bekleme sırasında karşılıklı dışlama kilidi tutulmadığından klasik sahiplik grafiğinde her zaman kapalı bir döngü olarak görünmeyebilir. Bu nedenle izleyici, döngü tespitini 500 ms eşikli uzun süreli bloke tespiti ve kaynak çekişmesi/yoğunluğu ölçümleriyle tamamlayarak hibrit tıkanma risklerini de dolaylı olarak işaretler.

## d.6. Birim Testi Doğrulaması

Geliştirilen modül, **60 saniyelik ana deney koşularından bağımsız** olarak çalışan 7 senaryolu bir otomatik birim testi paketiyle ön doğrulamadan geçirilmiştir. Bu paket, hem temel döngü tespit doğruluğunu hem de eşzamanlılık güvenliğini kontrollü koşullarda sınar. Elde edilen sonuçlar aşağıdaki tabloda özetlenmiştir:

| Senaryo | Amaç ve Kurulum | Temel Gözlem | Sonuç |
| --- | --- | --- | --- |
| Senaryo 1 | 2 iş parçacıklı klasik döngü (50 ms periyot, 260 ms süre) | 1 benzersiz kilitlenme, 5 toplam tarama tespiti (yinelenme önlendi) | Başarılı |
| Senaryo 2 | 3 iş parçacıklı zincirleme döngü (50 ms periyot, 260 ms süre) | 1 benzersiz kilitlenme, 5 toplam tarama tespiti | Başarılı |
| Senaryo 3 | Normal sıralı kilit kullanımı (3 iş parçacığı, 2 kaynak, aynı sıra) | 0 kilitlenme (yanlış pozitif yok) | Başarılı |
| Senaryo 4 | Uzun süreli bloke ve çekişme (100 ms periyot, 700 ms tutma, 2 bekleyen) | 0 kilitlenme, her iki bekleyen için 500 ms sonrası uyarı (4 uyarı), çekişme 2, maks. bekleyen 2 | Başarılı |
| Senaryo 5 | 4 iş parçacıklı metrik stresi (iş parçacığı başına 1000 üretim ve tüketim) | 4000 üretim, 4000 tüketim, beklenen ortalama bekleme ve toplam bloke süresi (2000,0 ms) tam doğru | Başarılı |
| Senaryo 6 | Aynı anda 2 bağımsız (düğüm-ayrık) döngü (4 iş parçacığı, 4 kaynak) | Tek taramada 2 benzersiz kilitlenme, 10 toplam tarama tespiti | Başarılı |
| Senaryo 7 | Eşzamanlı yaşam döngüsü ve CSV başlık güvenliği (başlatma/durdurma, çift temizleme, 4 iş parçacıklı eşzamanlı dışa aktarım) | Çökme/kilitlenme yok, tek özet çıktısı; CSV dosyasında tam 1 başlık ve 4 geçerli veri satırı | Başarılı |

Ek olarak aynı 7 senaryoluk test paketi **ThreadSanitizer** dinamik yarış durumu denetleyicisiyle çalıştırılmış; tüm senaryolar veri yarışı veya kilit sırası ihlali uyarısı olmadan **7/7 başarılı** olarak tamamlanmıştır. Bu doğrulama sonuçları, modülün ilerleyen aşamalarda entegre edilecek 60 saniyelik ana deneylere güvenilir bir temel sunduğunu göstermektedir.
