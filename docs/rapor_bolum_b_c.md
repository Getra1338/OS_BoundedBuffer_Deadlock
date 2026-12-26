# (b) Tasarım Yaklaşımı

Sistem, her biri tek bir sorumluluk taşıyan ve birbirleriyle yalnızca başlık dosyalarında tanımlı arayüzler üzerinden konuşan modüllere ayrılmıştır. Üretici ve tüketici iş parçacıkları kilitlerle doğrudan uğraşmak yerine tampon modülünün ekleme ve çıkarma işlemlerini kullanır. Eşzamanlılık kuralları böylece büyük ölçüde tek bir yerde toplanır ve ayrı ayrı sınanabilir.

## b.1. Modül Mimarisi

![Modül mimarisi](figures/mimari_diyagram.svg)

*Şekil b.1: Modüller arasındaki denetim ve veri akışı ile tampon işlemlerinden izleme modüllerine giden bildirimler.*

| Modül | Sorumluluğu |
| --- | --- |
| Yapılandırma | Deney dosyasını okur, doğrular; tamponları ve iş parçacığı kayıtlarını oluşturur |
| Sınırlı tampon | Ekleme, çıkarma, dolu/boş bekleme ve güvenli kapanış |
| Üretici ve tüketici | Yapılandırılan aralıklarla üretim, tüketim ve tamponlar arası aktarım |
| Kilitlenme izleyici | Bekleme grafiği üzerinde periyodik döngü taraması |
| Metrikler | Verim, bekleme ve bloke olma sürelerinin toplanması |
| Loglayıcı | Tüm olayların zaman damgasıyla konsola ve isteğe bağlı olarak dosyaya yazılması |

İzleme bildirimleri tampon işlemlerinin içinden gönderilir. Bu tercih sayesinde yeni bir iş parçacığı türü eklendiğinde tampon üzerinden yapılan her işlem ek bir çabaya gerek kalmadan loglanır ve ölçülür.

## b.2. Veri Yapıları

Tampon, sabit kapasiteli dairesel bir dizi olarak tasarlanmıştır. Okuma ve yazma konumları dizinin sonuna ulaşınca başa döner; ekleme ve çıkarma, tampon boyutundan bağımsız olarak sabit sürede tamamlanır. Öğe sayısının ayrıca tutulması, dolu ve boş durumlarının konum karşılaştırması yapılmadan ayırt edilmesini sağlar. Öğeler eklendikleri sırayla alınır (FIFO).

Her iş parçacığı; adı, türü (üretici, tüketici veya hibrit), giriş ve çıkış tamponu, çalışma aralığı ve kilit sırası tercihiyle tanımlanır. Kimlik numarası, iş parçacığının listedeki sırasıdır ve izleyici ile metrik modülünde aynı biçimde kullanılır.

## b.3. Yapılandırma Dosyasının İşlenmesi

Şartnamedeki örnek biçim aynen desteklenir. Dosya üç geçişte işlenir: önce tamponlar, sonra bağlantılar, en son süreler okunur. Bu nedenle satırların dosyadaki sırası önemli değildir. Deney 3 için biçime tek bir ek yapılmıştır: belirtilen iş parçacıklarının kilitleri ters sırada istemesini sağlayan bir satır türü.

Hatalı bir dosyayla deney başlatmak yanıltıcı ölçümlere yol açacağından ayrıştırıcı katı davranır. Tanımsız tampon veya iş parçacığı, yinelenen tanım, pozitif olmayan değer, eksik çalışma süresi ve üçten az iş parçacığı, varsa satır numarasıyla birlikte raporlanır ve program başlamaz. Tek istisna, süresi yazılmamış iş parçacıklarıdır; bunlara uyarı verilerek 10 ms varsayılan aralık atanır.

# (c) Senkronizasyon Tasarımı

Senkronizasyon yalnızca karşılıklı dışlama kilitleri (mutex) ve koşul değişkenleriyle kurulmuştur. Bu ikili, sayaç durumunu ve kapanış isteğini aynı bekleme koşulunda birlikte değerlendirmeye izin verdiği için semafora tercih edilmiştir.

## c.1. Karşılıklı Dışlama ve Kritik Bölge

Her tamponun kendine ait bir kilidi vardır. Tamponun içeriği, konumları ve öğe sayısı yalnızca bu kilit tutulurken okunur veya değiştirilir. Kilitlerin tampon bazında ayrılması, farklı tamponlarda çalışan iş parçacıklarının birbirini gereksiz yere bekletmesini önler.

Kritik bölge kısa tutulmuştur: yalnızca bekleme koşulunun sınanması, tek bir öğenin aktarılması ve ilgili olayın loglanması kilit altında yapılır. Üretim aralığı, tüketim süresi ve metrik kaydı kilit dışında kalır. Log satırının kilit altında yazılması bilinçli bir tercihtir; böylece logdaki olay sırası tampondaki gerçek sırayla aynı olur.

## c.2. Dolu ve Boş Tamponda Bekleme

| Durum | Bekleyen | Uyandıran olay |
| --- | --- | --- |
| Tampon dolu | Üretici veya hibrit | Bir öğenin çıkarılması |
| Tampon boş | Tüketici veya hibrit | Bir öğenin eklenmesi |
| Kapanış | Tüm bekleyenler | Kapanış yayını |

Dolu ve boş durumları için iki ayrı koşul değişkeni kullanılır; bu sayede yer açılması üreticileri, veri gelmesi tüketicileri uyandırır. Bekleyen iş parçacığı kilidi bırakıp uyur ve işlemciyi meşgul etmez. Uyandığında kilidi geri alır ve koşulu yeniden sınar. Bu yeniden sınama zorunludur, çünkü nedensiz uyanma yaşanabilir veya açılan yeri başka bir iş parçacığı daha önce doldurmuş olabilir. Her işlem tek bir öğe eklediği veya çıkardığı için her seferinde tek bir iş parçacığını uyandırmak yeterlidir.

## c.3. İzleme Bildirimlerinin Sırası

Bekleme grafiğinin gerçeği yansıtması bildirimlerin doğru anda yapılmasına bağlıdır. Talep, kilit beklenmeye başlamadan önce; edinme, kilit alındıktan hemen sonra; bırakma ise kilit açılmadan önce bildirilir. Bırakma kilit açıldıktan sonra bildirilseydi, kilidi o arada alan başka bir iş parçacığının sahiplik kaydı geçici olarak bozulabilirdi. Koşul değişkeninde uyuyan bir iş parçacığı kilidi bırakmış ve yeniden talep etmiş olarak kaydedilir. Böylece uzun süre dolu veya boş tampon bekleyenler de izleyicinin bloke uyarılarında görünür.

Tampon kilidi tutulurken loglayıcı ve izleyici modülünün iç kilitleri alınabilir, ancak bu modüller hiçbir zaman tampon kilidi istemez. Kilit sırası tek yönlü olduğundan altyapının kendisi kilitlenme üretmez.

## c.4. Kilitlenme Altında Güvenli Kapanış

Deney 3'te iş parçacıkları kilitleri bilinçli olarak zıt sırada ister ve birbirini kalıcı olarak bekler. Süre dolduğunda programın buna rağmen kapanabilmesi gerekir. Bu amaçla tampon kilidi süresiz değil, 50 ms'lik dilimlerle beklenir; her dilimin sonunda kapanış isteği denetlenir. Çalışma sürerken bekleyen vazgeçmez, dolayısıyla kilitlenme kendiliğinden çözülmez ve izleyici tarafından tespit edilir.

Kapanış iki adımda yapılır. Önce bütün tamponların kapanış bayrağı kaldırılır; kilit bekleyenler vazgeçer ve ellerindeki kilitleri bırakır. Ardından her tamponda bekleyenlerin tümü uyandırılır. Bu yayın, uyumak üzere olan bir iş parçacığının uyarıyı kaçırmaması için kilit altında yapılır. Kapanış sırasında tamponda kalan öğeler işlenmez.

## c.5. Doğrulama

| Test | Gözlem | Sonuç |
| --- | --- | --- |
| Yapılandırma | Şartname örneği ve 5 deney dosyası doğru okundu, 13 hatalı girdinin tümü reddedildi | Başarılı |
| Sıra ve dairesel ilerleme | Öğeler eklendikleri sırayla alındı | Başarılı |
| Eşzamanlı stres | 4 üretici ve 4 tüketici, 5 kapasiteli tamponda 8000 öğe aktardı; kayıp veya yineleme yok | Başarılı |
| Bekleyenlerle kapanış | Dolu ve boş tamponda uyuyanlar uyandı | Başarılı |
| Kilitlenme altında kapanış | Gerçek bir zıt kilit sırası döngüsü tespit edildi, program asılı kalmadan kapandı | Başarılı |

Aynı testler bellek hatası (AddressSanitizer) ve veri yarışı (ThreadSanitizer) denetleyicileriyle de çalıştırılmış, tampon, yapılandırma ve log modüllerinde uyarı alınmamıştır.
