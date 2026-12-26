// Sakarya Üniversitesi — Siber Güvenlik Mühendisliği Bölümü
// 2026–2027 Güz Dönemi İşletim Sistemleri Dersi Dönem Projesi Teknik Raporu
// Faz 3 grafik hedefleri (yorum): figures/exp_throughput.png, figures/exp_wait_block.png,
//                                 figures/exp_deadlocks.png, figures/exp_cpu.png

#set document(
  title: "Sınırlı Tamponlu Üretici-Tüketici Sistemi ve Kilitlenme (Deadlock) Tespit Analizi",
  author: ("Burak Erdağ", "Zeynep Gönül Turhan", "Zehra Sancaklı"),
)

#let primary = rgb("#0F172A")
#let accent = rgb("#1E3A8A")
#let accent-light = rgb("#EFF6FF")
#let border-color = rgb("#CBD5E1")
#let text-body = rgb("#1E293B")
#let text-muted = rgb("#475569")

#set page(
  paper: "a4",
  margin: (top: 1.9cm, bottom: 1.9cm, left: 1.9cm, right: 1.9cm),
  header: context {
    if here().page() > 1 {
      set text(font: "Liberation Sans", size: 8.2pt, fill: text-muted)
      grid(
        columns: (1fr, auto),
        align: (left, right),
        [İşletim Sistemleri — Dönem Projesi Teknik Raporu],
        [Sakarya Üniversitesi],
      )
      v(-0.4em)
      line(length: 100%, stroke: 0.5pt + border-color)
    }
  },
  footer: context {
    if here().page() > 1 {
      line(length: 100%, stroke: 0.5pt + border-color)
      v(-0.3em)
      set text(font: "Liberation Sans", size: 8.5pt, fill: text-muted)
      align(center)[Sayfa #counter(page).display("1 / 1", both: true)]
    }
  },
)

#set text(
  font: "Liberation Serif",
  size: 9.7pt,
  lang: "tr",
  region: "TR",
  fill: text-body,
)

#set par(
  justify: true,
  leading: 0.56em,
  spacing: 0.62em,
)

#set list(indent: 0.55em, body-indent: 0.45em, spacing: 0.35em)

#set heading(numbering: "a.1.")

#show heading.where(level: 1): it => {
  v(0.65em, weak: true)
  block(width: 100%, below: 0.45em, sticky: true)[
    #set text(font: "Liberation Sans", size: 12.2pt, weight: "bold", fill: primary)
    #if it.numbering != none {
      counter(heading).display(it.numbering)
      h(0.35em)
    }
    #it.body
    #v(-0.35em)
    #line(length: 100%, stroke: 1.2pt + accent)
  ]
}

#show heading.where(level: 2): it => {
  v(0.5em, weak: true)
  block(width: 100%, below: 0.3em, sticky: true)[
    #set text(font: "Liberation Sans", size: 10.4pt, weight: "bold", fill: accent)
    #if it.numbering != none {
      counter(heading).display(it.numbering)
      h(0.35em)
    }
    #it.body
  ]
}

#show figure.caption: it => {
  set text(font: "Liberation Serif", size: 8.6pt, style: "italic", fill: text-muted)
  set par(justify: true, leading: 0.48em)
  it
}

#show table.cell.where(y: 0): strong

#let academic-table(columns: (), align: left, headers: (), rows: ()) = {
  set text(font: "Liberation Sans", size: 8.3pt, fill: text-body)
  set par(justify: false, leading: 0.38em)
  block(breakable: false)[
    #table(
      columns: columns,
      align: align,
      inset: (x: 5pt, y: 3.6pt),
      stroke: (x, y) => (
        top: if y == 0 { 1.1pt + accent } else { 0.5pt + border-color },
        bottom: if y == 0 { 0.9pt + accent } else { 0.5pt + border-color },
        left: 0.4pt + border-color,
        right: 0.4pt + border-color,
      ),
      fill: (x, y) => if y == 0 {
        accent-light
      } else if calc.even(y) {
        rgb("#F8FAFC")
      } else {
        white
      },
      table.header(..headers.map(h => text(fill: primary, weight: "bold", h))),
      ..rows.flatten(),
    )
  ]
}

#let placeholder(label, body) = {
  block(
    width: 100%,
    inset: (x: 9pt, y: 6.5pt),
    radius: 3pt,
    fill: rgb("#F8FAFC"),
    stroke: (left: 3pt + accent, top: 0.6pt + border-color, right: 0.6pt + border-color, bottom: 0.6pt + border-color),
    breakable: false,
  )[
    #set text(font: "Liberation Sans", size: 8.8pt, weight: "bold", fill: accent)
    [#label]
    #v(0.15em)
    #set text(font: "Liberation Serif", size: 9pt, style: "italic", weight: "regular", fill: text-muted)
    #body
  ]
}

#let chart-placeholder(title, note) = {
  block(
    width: 100%,
    inset: (x: 8pt, y: 10pt),
    radius: 4pt,
    fill: rgb("#F8FAFC"),
    stroke: (paint: border-color, thickness: 0.9pt, dash: "dashed"),
    breakable: false,
  )[
    #align(center)[
      #text(font: "Liberation Sans", size: 8.6pt, weight: "bold", fill: text-muted)[#title]
      #v(0.2em)
      #text(font: "Liberation Serif", size: 8.3pt, style: "italic", fill: text-muted)[#note]
    ]
  ]
}

// ============================================================================
// KAPAK SAYFASI
// ============================================================================
#align(center)[
  #v(1.6cm)
  #line(length: 45%, stroke: 1.8pt + accent)
  #v(0.6cm)
  #text(font: "Liberation Sans", size: 17pt, weight: "bold", fill: primary)[
    SAKARYA ÜNİVERSİTESİ
  ]
  #v(0.35em)
  #text(font: "Liberation Sans", size: 13pt, weight: "semibold", fill: accent)[
    Siber Güvenlik Mühendisliği Bölümü
  ]
  #v(0.9cm)
  #text(font: "Liberation Sans", size: 11.5pt, fill: text-muted)[
    2026–2027 Güz Dönemi \
    İşletim Sistemleri Dersi Dönem Projesi Teknik Raporu
  ]

  #v(2.4cm)
  #block(
    width: 92%,
    inset: (x: 18pt, y: 22pt),
    radius: 6pt,
    fill: accent-light,
    stroke: 1.1pt + accent,
  )[
    #text(font: "Liberation Sans", size: 16.5pt, weight: "bold", fill: primary)[
      Sınırlı Tamponlu Üretici-Tüketici Sistemi ve Kilitlenme (Deadlock) Tespit Analizi
    ]
    #v(0.5cm)
    #text(font: "Liberation Serif", size: 10.5pt, style: "italic", fill: text-muted)[
      Çoklu İş Parçacığı, Senkronizasyon, Bekleme Grafiği (WFG) Analizi ve Performans Değerlendirmesi
    ]
  ]

  #v(2.6cm)
  #text(font: "Liberation Sans", size: 10.5pt, weight: "bold", fill: primary)[
    Grup Üyeleri
  ]
  #v(0.4em)
  #block(width: 94%)[
    #academic-table(
      columns: (2.2fr, 1.3fr, 1.7fr, 1.4fr),
      align: (left, center, center, center),
      headers: ([Ad Soyad], [Öğrenci No], [GitHub], [Rol]),
      rows: (
        ([Burak Erdağ], [B251208006], [Getra1338], [Grup Temsilcisi]),
        ([Zeynep Gönül Turhan], [B251208017], [gonulturhan-cyber], [Grup Üyesi]),
        ([Zehra Sancaklı], [B251208014], [zehrasancakl], [Grup Üyesi]),
      ),
    )
  ]

  #v(1.6cm)
  #grid(
    columns: (auto, auto),
    column-gutter: 12pt,
    row-gutter: 8pt,
    align: (right, left),
    text(font: "Liberation Sans", size: 10pt, weight: "bold", fill: primary)[Teslim Tarihi:],
    text(font: "Liberation Serif", size: 10.5pt, fill: text-body)[27 Aralık 2026],
    text(font: "Liberation Sans", size: 10pt, weight: "bold", fill: primary)[GitHub Deposu:],
    text(font: "Liberation Sans", size: 9.2pt, fill: accent)[
      #link("https://github.com/Getra1338/OS_BoundedBuffer_Deadlock", "https://github.com/Getra1338/OS_BoundedBuffer_Deadlock")
    ],
  )

  #v(1fr)
  #line(length: 45%, stroke: 1.2pt + border-color)
  #v(0.3cm)
  #text(font: "Liberation Sans", size: 9pt, fill: text-muted)[
    Sakarya, Aralık 2026
  ]
]

#pagebreak()

// ============================================================================
// a. GİRİŞ
// ============================================================================
= Giriş

Bu çalışmada, çoklu iş parçacıklı sistemlerde karşılaşılan senkronizasyon sorunları ve kilitlenme (deadlock) durumları incelenmiştir. C dilinde POSIX iş parçacıkları kütüphanesi kullanılarak, sınırlı dairesel tampon mimarisine sahip bir üretici-tüketici simülasyonu geliştirilmiştir.

Projenin amacı; paylaşılan tamponlara eşzamanlı erişimi karşılıklı dışlama kilidi ve koşul değişkeni ile yarış koşulu olmadan yönetmek, meşgul bekleme yapmadan çalışmak ve bağımsız bir izleme iş parçacığı aracılığıyla kilitlenmeleri Bekleme Grafiği (WFG) üzerinden tespit etmektir. Ayrıca farklı iş yükleri ve kilit alma sıraları altında üretim ve tüketim hızı, bekleme ve bloke olma süreleri ile CPU kullanımı ölçülerek karşılaştırılmıştır.

// ============================================================================
// b. TASARIM YAKLAŞIMI
// ============================================================================
= Tasarım Yaklaşımı

Sistem, her biri tek bir sorumluluk taşıyan ve birbirleriyle yalnızca başlık dosyalarında tanımlı arayüzler üzerinden konuşan modüllere ayrılmıştır. Üretici ve tüketici iş parçacıkları kilitlerle doğrudan uğraşmak yerine tampon modülünün ekleme ve çıkarma işlemlerini kullanır. Eşzamanlılık kuralları böylece büyük ölçüde tek bir yerde toplanır ve ayrı ayrı sınanabilir.

== Modül Mimarisi

#v(0.25em)
#figure(
  image("figures/mimari_diyagram.svg", width: 84%),
  supplement: [Şekil],
  numbering: _ => "b.1",
  caption: [Modüller arasındaki denetim ve veri akışı ile tampon işlemlerinden izleme modüllerine giden bildirimler.],
)
#v(0.25em)

#academic-table(
  columns: (1.35fr, 3.65fr),
  align: (left, left),
  headers: ([Modül], [Sorumluluğu]),
  rows: (
    ([Yapılandırma], [Deney dosyasını okur, doğrular; tamponları ve iş parçacığı kayıtlarını oluşturur]),
    ([Sınırlı tampon], [Ekleme, çıkarma, dolu/boş bekleme ve güvenli kapanış]),
    ([Üretici ve tüketici], [Yapılandırılan aralıklarla üretim, tüketim ve tamponlar arası aktarım]),
    ([Kilitlenme izleyici], [Bekleme grafiği üzerinde periyodik döngü taraması]),
    ([Metrikler], [Verim, bekleme ve bloke olma sürelerinin toplanması]),
    ([Loglayıcı], [Tüm olayların zaman damgasıyla konsola ve isteğe bağlı olarak dosyaya yazılması]),
  ),
)
#v(0.25em)

İzleme bildirimleri tampon işlemlerinin içinden gönderilir. Bu tercih sayesinde yeni bir iş parçacığı türü eklendiğinde tampon üzerinden yapılan her işlem ek bir çabaya gerek kalmadan loglanır ve ölçülür.

== Veri Yapıları

Tampon, sabit kapasiteli dairesel bir dizi olarak tasarlanmıştır. Okuma ve yazma konumları dizinin sonuna ulaşınca başa döner; ekleme ve çıkarma, tampon boyutundan bağımsız olarak sabit sürede tamamlanır. Öğe sayısının ayrıca tutulması, dolu ve boş durumlarının konum karşılaştırması yapılmadan ayırt edilmesini sağlar. Öğeler eklendikleri sırayla alınır (FIFO).

Her iş parçacığı; adı, türü (üretici, tüketici veya hibrit), giriş ve çıkış tamponu, çalışma aralığı ve kilit sırası tercihiyle tanımlanır. Kimlik numarası, iş parçacığının listedeki sırasıdır ve izleyici ile metrik modülünde aynı biçimde kullanılır.

== Yapılandırma Dosyasının İşlenmesi

Şartnamedeki örnek biçim aynen desteklenir. Dosya üç geçişte işlenir: önce tamponlar, sonra bağlantılar, en son süreler okunur. Bu nedenle satırların dosyadaki sırası önemli değildir. Deney 3 için biçime tek bir ek yapılmıştır: belirtilen iş parçacıklarının kilitleri ters sırada istemesini sağlayan bir satır türü.

Hatalı bir dosyayla deney başlatmak yanıltıcı ölçümlere yol açacağından ayrıştırıcı katı davranır. Tanımsız tampon veya iş parçacığı, yinelenen tanım, pozitif olmayan değer, eksik çalışma süresi ve üçten az iş parçacığı, varsa satır numarasıyla birlikte raporlanır ve program başlamaz. Tek istisna, süresi yazılmamış iş parçacıklarıdır; bunlara uyarı verilerek 10 ms varsayılan aralık atanır.

// ============================================================================
// c. SENKRONİZASYON TASARIMI
// ============================================================================
= Senkronizasyon Tasarımı

Senkronizasyon yalnızca karşılıklı dışlama kilitleri (mutex) ve koşul değişkenleriyle kurulmuştur. Bu ikili, sayaç durumunu ve kapanış isteğini aynı bekleme koşulunda birlikte değerlendirmeye izin verdiği için semafora tercih edilmiştir.

== Karşılıklı Dışlama ve Kritik Bölge

Her tamponun kendine ait bir kilidi vardır. Tamponun içeriği, konumları ve öğe sayısı yalnızca bu kilit tutulurken okunur veya değiştirilir. Kilitlerin tampon bazında ayrılması, farklı tamponlarda çalışan iş parçacıklarının birbirini gereksiz yere bekletmesini önler.

Kritik bölge kısa tutulmuştur: yalnızca bekleme koşulunun sınanması, tek bir öğenin aktarılması ve ilgili olayın loglanması kilit altında yapılır. Üretim aralığı, tüketim süresi ve metrik kaydı kilit dışında kalır. Log satırının kilit altında yazılması bilinçli bir tercihtir; böylece logdaki olay sırası tampondaki gerçek sırayla aynı olur.

== Dolu ve Boş Tamponda Bekleme

#v(0.2em)
#academic-table(
  columns: (1.2fr, 1.4fr, 2.4fr),
  align: (left, left, left),
  headers: ([Durum], [Bekleyen], [Uyandıran olay]),
  rows: (
    ([Tampon dolu], [Üretici veya hibrit], [Bir öğenin çıkarılması]),
    ([Tampon boş], [Tüketici veya hibrit], [Bir öğenin eklenmesi]),
    ([Kapanış], [Tüm bekleyenler], [Kapanış yayını]),
  ),
)
#v(0.2em)

Dolu ve boş durumları için iki ayrı koşul değişkeni kullanılır; bu sayede yer açılması üreticileri, veri gelmesi tüketicileri uyandırır. Bekleyen iş parçacığı kilidi bırakıp uyur ve işlemciyi meşgul etmez. Uyandığında kilidi geri alır ve koşulu yeniden sınar. Bu yeniden sınama zorunludur, çünkü nedensiz uyanma yaşanabilir veya açılan yeri başka bir iş parçacığı daha önce doldurmuş olabilir. Her işlem tek bir öğe eklediği veya çıkardığı için her seferinde tek bir iş parçacığını uyandırmak yeterlidir.

== İzleme Bildirimlerinin Sırası

Bekleme grafiğinin gerçeği yansıtması bildirimlerin doğru anda yapılmasına bağlıdır. Talep, kilit beklenmeye başlamadan önce; edinme, kilit alındıktan hemen sonra; bırakma ise kilit açılmadan önce bildirilir. Bırakma kilit açıldıktan sonra bildirilseydi, kilidi o arada alan başka bir iş parçacığının sahiplik kaydı geçici olarak bozulabilirdi. Koşul değişkeninde uyuyan bir iş parçacığı kilidi bırakmış ve yeniden talep etmiş olarak kaydedilir. Böylece uzun süre dolu veya boş tampon bekleyenler de izleyicinin bloke uyarılarında görünür.

Tampon kilidi tutulurken loglayıcı ve izleyici modülünün iç kilitleri alınabilir, ancak bu modüller hiçbir zaman tampon kilidi istemez. Kilit sırası tek yönlü olduğundan altyapının kendisi kilitlenme üretmez.

== Kilitlenme Altında Güvenli Kapanış

Deney 3’te iş parçacıkları kilitleri bilinçli olarak zıt sırada ister ve birbirini kalıcı olarak bekler. Süre dolduğunda programın buna rağmen kapanabilmesi gerekir. Bu amaçla tampon kilidi süresiz değil, 50 ms’lik dilimlerle beklenir; her dilimin sonunda kapanış isteği denetlenir. Çalışma sürerken bekleyen vazgeçmez, dolayısıyla kilitlenme kendiliğinden çözülmez ve izleyici tarafından tespit edilir.

Kapanış iki adımda yapılır. Önce bütün tamponların kapanış bayrağı kaldırılır; kilit bekleyenler vazgeçer ve ellerindeki kilitleri bırakır. Ardından her tamponda bekleyenlerin tümü uyandırılır. Bu yayın, uyumak üzere olan bir iş parçacığının uyarıyı kaçırmaması için kilit altında yapılır. Kapanış sırasında tamponda kalan öğeler işlenmez.

== Doğrulama

#v(0.2em)
#academic-table(
  columns: (1.35fr, 3.15fr, 0.72fr),
  align: (left, left, center),
  headers: ([Test], [Gözlem], [Sonuç]),
  rows: (
    ([Yapılandırma], [Şartname örneği ve 5 deney dosyası doğru okundu, 13 hatalı girdinin tümü reddedildi], [Başarılı]),
    ([Sıra ve dairesel ilerleme], [Öğeler eklendikleri sırayla alındı], [Başarılı]),
    ([Eşzamanlı stres], [4 üretici ve 4 tüketici, 5 kapasiteli tamponda 8000 öğe aktardı; kayıp veya yineleme yok], [Başarılı]),
    ([Bekleyenlerle kapanış], [Dolu ve boş tamponda uyuyanlar uyandı], [Başarılı]),
    ([Kilitlenme altında kapanış], [Gerçek bir zıt kilit sırası döngüsü tespit edildi, program asılı kalmadan kapandı], [Başarılı]),
  ),
)
#v(0.2em)

Aynı testler bellek hatası (AddressSanitizer) ve veri yarışı (ThreadSanitizer) denetleyicileriyle de çalıştırılmış, tampon, yapılandırma ve log modüllerinde uyarı alınmamıştır.

// ============================================================================
// d. KİLİTLENME (DEADLOCK) TESPİT YÖNTEMİ
// ============================================================================
= Kilitlenme (Deadlock) Tespit Yöntemi

Sınırlı tampon simülasyonunda birden fazla iş parçacığının aynı anda birden fazla ortak kaynağı (örneğin tampon kilitlerini) talep etmesi, zıt edinme sırası veya uzun süreli kaynak tıkanmaları nedeniyle kilitlenme riski doğurur. Bu riski çalışma zamanında görünür kılmak, kilitlenmelerin süresini ve sıklığını ölçmek ve performans metrikleriyle ilişkilendirmek amacıyla bağımsız bir kilitlenme izleme modülü tasarlanmıştır. Modül, iş parçacıklarının normal çalışma akışına yalnızca hafif kayıt kancaları (kaynak talep etme, kaynak edinme ve kaynak bırakma bildirimleri) aracılığıyla bağlanır ve ana hesaplamayı bloke etmeden periyodik analiz yürütür.

== İzleme Mimarisi ve Veri Modeli

Kilitlenme tespiti, arka planda çalışan ve diğer üretici/tüketici iş parçacıklarından bağımsız bir *izleme iş parçacığı* tarafından gerçekleştirilir. İzleyici, yapılandırılabilir bir tarama periyodu ile uyanır; açık bir periyot verilmediğinde veya geçersiz bir değer sağlandığında varsayılan tarama aralığı *100 ms* olarak uygulanır. Her iş parçacığı, bir kaynağı beklemeye başlamadan önce talep kancasını, kaynağı elde ettiğinde edinme kancasını ve kaynağı bıraktığında serbest bırakma kancasını tetikleyerek merkezi bekleme çizgesini güncel tutar.

İzleme modülü, çalışma zamanı durumunu kaynak kimlikleri ve iş parçacığı kimlikleriyle indekslenen dinamik tablolar üzerinde saklar. Kaynakların ve iş parçacıklarının o anki ilişkileri ile tarihsel çekişme yoğunluğu aşağıdaki kavramsal veri öğeleriyle takip edilir:

#v(0.2em)
#academic-table(
  columns: (1.55fr, 1.05fr, 3.2fr),
  align: (left, center, left),
  headers: ([Veri Öğesi], [İndeksleme], [Kavramsal Anlamı ve Rolü]),
  rows: (
    ([Kaynak sahipliği], [Kaynak kimliği], [Kaynağı o an elinde tutan iş parçacığının kimliği veya kaynağın boşta olduğu bilgisi]),
    ([Beklenen kaynak], [İş parçacığı kimliği], [İlgili iş parçacığının o an elde etmek için beklediği tek kaynak veya bekleme yok bilgisi]),
    ([Bekleme başlangıç zamanı], [İş parçacığı kimliği], [İş parçacığının mevcut bekleme durumuna girdiği monotonik saat tabanlı zaman damgası]),
    ([Çekişme sayacı], [Kaynak kimliği], [Kaynak başka bir iş parçacığının elindeyken yapılan toplam talep sayısı]),
    ([Anlık bekleyen sayısı], [Kaynak kimliği], [İlgili kaynağı aynı anda beklemekte olan güncel iş parçacığı sayısı]),
    ([Maksimum eşzamanlı bekleyen], [Kaynak kimliği], [İzleme oturumu boyunca ilgili kaynakta gözlenen en yüksek eşzamanlı bekleyen sayısı]),
  ),
)
#v(0.2em)

Tüm kimlikler erişim öncesinde sınır kontrolünden geçirilir ve yalnızca geçerli bir sahip iş parçacığı kendi tuttuğu kaynağın sahipliğini temizleyebilir. Bu sayede hatalı veya sırasız bildirimlerin bekleme çizgesini bozması engellenir.

== Döngüsel Bekleme Tespiti (Bekleme Grafiği ve DFS)

Döngüsel bekleme koşulu, kaynak sahipliği ile talep ilişkilerini temsil eden yönlendirilmiş bir *Bekleme Grafiği (Wait-For Graph)* üzerinde analiz edilir. Bu grafikte düğümler iş parçacıklarını temsil eder. Bir iş parçacığı bir kaynağı bekliyor ve o kaynak başka bir iş parçacığı tarafından tutuluyorsa, bekleyen iş parçacığından kaynak sahibi iş parçacığına doğru tek yönlü bir kenar tanımlanır. Böylece klasik kaynak tahsis çizgesi doğrudan iş parçacıkları arası bekleme bağımlılıklarına indirgenir.

Her periyodik taramada, Bekleme Grafiği üzerinde *üç renkli iteratif derinlik öncelikli arama (DFS)* uygulanır. Her düğüm tarama sırasında üç durumdan birinde bulunur:

- *Ziyaret edilmemiş:* Düğüm mevcut taramada henüz incelenmemiştir.
- *Aktif yolda:* Düğüm hâlen takip edilen yürüyüş zincirinin bir parçasıdır.
- *Tamamlanmış:* Düğüm ve ondan erişilebilen tüm yollar incelenmiş, durumları sonuçlandırılmıştır.

İteratif yürüyüş kullanılması, özyinelemeli çağrı yığını taşma riskini ortadan kaldırır. Bir yürüyüş sırasında *aktif yolda* olan bir düğüme yeniden ulaşılması, o noktada kapalı bir bekleme döngüsünün varlığını kanıtlar. Ebeveyn zinciri geriye doğru izlenerek döngüyü oluşturan iş parçacıkları çıkarılır ve gerçek bekleme yönünü koruyacak biçimde sıralanır.

Bu sistemde önemli bir yapısal özellik geçerlidir: her iş parçacığı aynı anda en fazla bir kaynak bekleyebildiği için her düğümün giden kenar sayısı (dış derece) en fazla birdir. Bu nedenle grafikteki tüm yönlendirilmiş döngüler birbirinden *düğüm-ayrık* (ortak iş parçacığı içermeyen) yapıdadır. Tarama algoritması ilk döngüde durmak yerine sıfırdan başlayarak tüm iş parçacığı düğümlerini eksiksiz gezer ve her yürüyüşün sonunda ziyaret edilen düğümleri *tamamlanmış* olarak işaretler. Bu yaklaşım sayesinde aynı anda var olan birden fazla bağımsız kilitlenme döngüsü, tek bir tarama geçişinde eksiksiz olarak yakalanabilir.

== Yinelenen Döngülerin Önlenmesi (Kanonik İmza)

Gerçek bir kilitlenme çözülmediği sürece, örneğin her 100 ms’de bir çalışan izleyici aynı döngüyü ardışık taramalarda tekrar tekrar görür. Her tarama sonucunu yeni bir kilitlenme olayı gibi kaydetmek metrikleri yapay olarak şişireceğinden, iki aşamalı bir tekilleştirme mekanizması uygulanır.

İlk aşamada her döngü *kanonik imza* biçimine dönüştürülür. Döngüdeki iş parçacığı sırası, en küçük iş parçacığı kimliği başa gelecek şekilde döndürülür ve ardışık iş parçacığı–kaynak çiftleri okunaklı bir metin temsiline (örneğin *T0 → R1 → T1 → R0 → T0* yapısına) çevrilir. Bu dönüşüm, aynı döngüye tarama sırasında farklı bir başlangıç düğümünden girilse bile her zaman birebir aynı imzanın üretilmesini sağlar. İmza metni, taşmaya karşı sınırlandırılmış *1024 baytlık* dahili bir tampon içinde oluşturulur.

İkinci aşamada, mevcut taramada bulunan tüm döngü imzaları bir önceki taramadan saklanan *aktif imza listesi* ile karşılaştırılır:

- Tarama sırasında tespit edilen her döngü, *toplam döngü tarama tespiti* sayacını artırır.
- Önceki taramanın aktif listesinde yer *almayan* her yeni döngü imzası için *benzersiz döngü sayısı* artırılır, bir uyarı kaydı oluşturulur ve merkezi metrik modülüne tekil bir kilitlenme olayı bildirilir.
- Tarama tamamlandığında aktif imza listesi, mevcut taramada gözlenen imzalarla güncellenir.

Bu tasarımın kritik yararı çoklu kilitlenme senaryolarında ortaya çıkar: birinci döngü devam ederken sonradan ikinci ve bağımsız bir döngü oluştuğunda, yalnızca yeni ortaya çıkan ikinci döngü yeni kilitlenme olayı olarak sayılır ve birinci döngü çift sayılmaz. Buna karşılık bir döngü geçici olarak çözülüp ileride yeniden oluşursa, önceki taramanın aktif listesinden çıkmış olduğu için yeni bir olay olarak tekrar doğru biçimde yakalanır.

== Bloke Olmuş İş Parçacıkları ve Kaynak Çekişmesi Analizi

Döngüsel bekleme taramasına ek olarak izleyici, uzun süreli tıkanmaları ve yüksek kaynak rekabetini de nicel olarak ölçer. Gerçek uygulamada tanımlanan bloke bekleme eşiği *500 ms* olarak belirlenmiştir. Her periyodik taramada, bir kaynağı hâlen beklemekte olan her iş parçacığının bekleme başlangıç zamanından bu yana geçen süre monotonik saat farkıyla hesaplanır. Bu süre 500 ms veya üzerine ulaştığında ilgili iş parçacığı için bir bloke uyarısı üretilir ve toplam bloke uyarı sayacı artırılır. Bu mekanizma, kesin bir döngü oluşmamış olsa bile uzun süren tek yönlü beklemelerin (örneğin bir iş parçacığının bir kaynağı uzun süre elinde tutması durumunun) görünür olmasını sağlar.

Kaynak çekişmesi analizi ise talep ve edinme kancaları üzerinden gerçek zamanlı tutulur:

- Bir iş parçacığı, o anda *başka bir iş parçacığının sahipliğinde* bulunan bir kaynağı talep ettiğinde o kaynağın çekişme sayacı bir artırılır.
- Talep anında kaynağın anlık bekleyen sayısı artırılır; kaynak edinildiğinde veya iş parçacığı başka bir kaynağı beklemeye geçtiğinde önceki kaynağın bekleyen sayısı güvenli biçimde azaltılır.
- Anlık bekleyen sayısı, o ana kadar gözlenen en yüksek değeri aştığında *maksimum eşzamanlı bekleyen* değeri güncellenir.

İzleyici durdurulduğunda tüm bu veriler kaynak bazlı bir özet raporda tek seferlik olarak sunulur.

#v(0.4em)
#figure(
  image("figures/wfg_cycle_diagram.png", width: 92%),
  supplement: [Şekil],
  numbering: _ => "d.1",
  caption: [Sol panelde iki iş parçacığı ile iki kaynak arasındaki kapalı döngüsel bekleme (kilitlenme) ilişkisi, sağ panelde ise döngü oluşturmayan ancak kaynak çekişmesini ve uzun süreli bloke uyarısını tetikleyen çoklu bekleme durumu karşılaştırmalı olarak gösterilmektedir.],
)
#v(0.2em)

== İzleyicinin Güvenliği ve Sınırlılıkları

İzleme modülünün kendisinin yarış durumu veya kendi kendine kilitlenme üretmemesi için katı bir *iki katmanlı kilit hiyerarşisi* benimsenmiştir: üst katmanda yaşam döngüsü kilidi, alt katmanda çizge durumu kilidi yer alır. Her iki kilit statik olarak başlatılır ve bilinçli olarak hiç yok edilmez; böylece başlatma öncesi veya temizleme sonrası gelen beklenmedik çağrılar bile bellek güvenliğini bozmadan etkisiz olarak geri döner.

- Yaşam döngüsü kilidi yalnızca modülü başlatma, izleyiciyi başlatma, durdurma ve kaynakları temizleme işlemlerini serileştirir.
- İzleme iş parçacığı ve işçi iş parçacıklarının kullandığı talep, edinme ve bırakma kancaları *asla* yaşam döngüsü kilidini almaz; yalnızca çizge durumu kilidiyle çalışır.
- İzleyici durdurulurken çizge durumu kilidi altında durdurma isteği işaretlenir ve bir *koşul değişkeni* üzerinden yayın yapılarak izleyicinin tam tarama periyodunu beklemeden hemen uyanması sağlanır. Desteklendiği ortamlarda bu zamanlı bekleme, sistem saati sıçramalarından etkilenmeyen monotonik saat ile kurulur.
- Ardından çizge durumu kilidi bırakılır, ancak yaşam döngüsü kilidi tutulmaya devam ederken izleme iş parçacığının tamamen sonlanması beklenir. İzleyici yaşam döngüsü kilidini almadığı için bu aşamada kilitlenme riski doğmaz; eşzamanlı bir yeniden başlatma veya erken bellek serbest bırakma girişimi ise güvenli biçimde sıraya alınır.
- Kendi kendine kilitlenmeyi önlemek için çizge durumu kilidi tutulurken hiçbir standart çıktı yazımı veya dış metrik çağrısı yapılmaz. Raporlanacak yeni döngüler, bloke uyarıları ve durdurma özeti önce yerel belleğe kopyalanır, kilit bırakıldıktan sonra dışarı aktarılır. Ayrıca tekrarlanan durdurma ve temizleme çağrıları güvenli ve etkisizdir; özet raporu yalnızca bir kez yazdırılır.

*Kavramsal sınırlılıklar:* Klasik kilit sahipliği tabanlı Bekleme Grafiği, özellikle zıt kilit sırasından kaynaklanan döngüsel beklemeleri (örneğin *Deney 3* benzeri senaryolarda) doğrudan ve kesin biçimde döngü olarak tespit eder. Bununla birlikte yalnızca sınırlı tamponun tamamen dolması veya boşalması nedeniyle ortaya çıkan koşul değişkeni beklemeleri (*Deney 5* benzeri hibrit üretici/tüketici bağımlılıkları), bekleme sırasında karşılıklı dışlama kilidi tutulmadığından klasik sahiplik grafiğinde her zaman kapalı bir döngü olarak görünmeyebilir. Bu nedenle izleyici, döngü tespitini 500 ms eşikli uzun süreli bloke tespiti ve kaynak çekişmesi/yoğunluğu ölçümleriyle tamamlayarak hibrit tıkanma risklerini de dolaylı olarak işaretler.

== Birim Testi Doğrulaması

Geliştirilen modül, *60 saniyelik ana deney koşularından bağımsız* olarak çalışan 7 senaryolu bir otomatik birim testi paketiyle ön doğrulamadan geçirilmiştir. Bu paket, hem temel döngü tespit doğruluğunu hem de eşzamanlılık güvenliğini kontrollü koşullarda sınar. Elde edilen sonuçlar aşağıdaki tabloda özetlenmiştir:

#v(0.2em)
#academic-table(
  columns: (0.85fr, 2.05fr, 2.2fr, 0.72fr),
  align: (center, left, left, center),
  headers: ([Senaryo], [Amaç ve Kurulum], [Temel Gözlem], [Sonuç]),
  rows: (
    ([Senaryo 1], [2 iş parçacıklı klasik döngü (50 ms periyot, 260 ms süre)], [1 benzersiz kilitlenme, 5 toplam tarama tespiti (yinelenme önlendi)], [Başarılı]),
    ([Senaryo 2], [3 iş parçacıklı zincirleme döngü (50 ms periyot, 260 ms süre)], [1 benzersiz kilitlenme, 5 toplam tarama tespiti], [Başarılı]),
    ([Senaryo 3], [Normal sıralı kilit kullanımı (3 iş parçacığı, 2 kaynak, aynı sıra)], [0 kilitlenme (yanlış pozitif yok)], [Başarılı]),
    ([Senaryo 4], [Uzun süreli bloke ve çekişme (100 ms periyot, 700 ms tutma, 2 bekleyen)], [0 kilitlenme, her iki bekleyen için 500 ms sonrası uyarı (4 uyarı), çekişme 2, maks. bekleyen 2], [Başarılı]),
    ([Senaryo 5], [4 iş parçacıklı metrik stresi (iş parçacığı başına 1000 üretim ve tüketim)], [4000 üretim, 4000 tüketim, beklenen ortalama bekleme ve toplam bloke süresi (2000,0 ms) tam doğru], [Başarılı]),
    ([Senaryo 6], [Aynı anda 2 bağımsız (düğüm-ayrık) döngü (4 iş parçacığı, 4 kaynak)], [Tek taramada 2 benzersiz kilitlenme, 10 toplam tarama tespiti], [Başarılı]),
    ([Senaryo 7], [Eşzamanlı yaşam döngüsü ve CSV başlık güvenliği (başlatma/durdurma, çift temizleme, 4 iş parçacıklı eşzamanlı dışa aktarım)], [Çökme/kilitlenme yok, tek özet çıktısı; CSV dosyasında tam 1 başlık ve 4 geçerli veri satırı], [Başarılı]),
  ),
)
#v(0.2em)

Ek olarak aynı 7 senaryoluk test paketi *ThreadSanitizer* dinamik yarış durumu denetleyicisiyle çalıştırılmış; tüm senaryolar veri yarışı veya kilit sırası ihlali uyarısı olmadan *7/7 başarılı* olarak tamamlanmıştır. Bu doğrulama sonuçları, modülün ilerleyen aşamalarda entegre edilecek 60 saniyelik ana deneylere güvenilir bir temel sunduğunu göstermektedir.

// ============================================================================
// e. DENEYLER
// ============================================================================
= Deneyler

Sistemin farklı iş yükleri, darboğaz koşulları ve kilitlenme senaryoları altındaki davranışını karşılaştırmalı olarak ölçebilmek amacıyla şartnamede tanımlanan beş deney kurgulanmıştır. Her deney *60 saniye* boyunca çalıştırılarak işlem hızı, bekleme süreleri, bloke olma süreleri, kilitlenme sıklığı ve CPU kullanımı kaydedilecektir. Deneylere ilişkin yapılandırma parametreleri aşağıdaki tabloda özetlenmiştir:

#v(0.2em)
#academic-table(
  columns: (1.25fr, 0.52fr, 0.98fr, 0.98fr, 0.72fr, 1.85fr),
  align: (left, center, center, center, center, left),
  headers: ([Deney], [Süre], [Üreticiler], [Tüketiciler], [Tampon], [Ek Notlar]),
  rows: (
    ([*Deney 1:* Düşük Yük], [60 sn], [2 Üretici \ (her biri 10 ms)], [2 Tüketici \ (her biri 10 ms)], [A\[6\]], [Temel düşük yoğunluklu referans çalışma]),
    ([*Deney 2:* Yüksek Yük], [60 sn], [10 Üretici \ (her biri 10 ms)], [10 Tüketici \ (her biri 10 ms)], [A\[20\]], [Yüksek eşzamanlılık altında ölçeklenme analizi]),
    ([*Deney 3:* Kilitlenme], [60 sn], [4 Üretici \ (her biri 10 ms)], [5 Tüketici \ (her biri 10 ms)], [A\[5\], B\[5\]], [A ve B tampon kilitlerinin zıt sırada alınmasıyla yapay kilitlenme]),
    ([*Deney 4:* Darboğaz], [60 sn], [4 Üretici \ (her biri 50 ms)], [10 Tüketici \ (her biri 10 ms)], [A\[5\]], [Yavaş üretici / hızlı tüketici darboğaz senaryosu]),
    ([*Deney 5:* Döngüsel Bağımlılık], [60 sn], [2 Üretici \ (her biri 100 ms)], [10 Tüketici \ (her biri 10 ms)], [A\[5\], B\[5\]], [2 üretici → A; 2 tüketici A → B; 6 tüketici B → A; 2 tüketici A tüketir]),
  ),
)
#v(0.3em)

Uygulama, beş farklı yapılandırma senaryosu altında yaklaşık 60’ar saniye çalıştırılarak her koşu için zaman damgalı günlükler ve performans ölçüm kayıtları üretilmiştir. Senaryolara ilişkin gözlemler aşağıda özetlenmiştir:

- *Deney 1 – Dengeli Üretici-Tüketici:* İki üretici ve iki tüketicinin dengeli aralıklarla tek bir tampon (R0) üzerinde çalıştığı temel senaryodur. 60,010 saniyede 11.772 üretim ve 11.770 tüketim gerçekleşmiştir (196,17 / 196,13 işlem/sn). Ortalama üretim bekleme süresi 0,000 ms, ortalama tüketim bekleme süresi 0,008 ms ve ortalama bloke süresi 0,020 ms (toplam 231,622 ms) olarak ölçülmüştür. Kaynak R0’da 1.589 çekişme (en fazla 4 eşzamanlı bekleyen) kaydedilmiş, CPU kullanımı %0,96 düzeyinde kalmış ve kilitlenme oluşmamıştır.
- *Deney 2 – Yüksek Yük:* Beş deney arasında en yüksek işlem hacmine ulaşılan senaryodur. 60,011 saniyede 59.289 üretim (987,98 işlem/sn) ve 59.287 tüketim (987,94 işlem/sn) tamamlanmıştır. Ortalama üretim bekleme süresi 0,000 ms, tüketim bekleme süresi 0,003 ms ve ortalama bloke süresi 0,006 ms (toplam 337,131 ms) olarak kaydedilmiştir. Yüksek eşzamanlılık nedeniyle R0 kaynağındaki çekişme 5.161’e (maks. 5 bekleyen) yükselmiş, CPU kullanımı %2,15 olmuş ve kilitlenme gözlenmemiştir.
- *Deney 3 – Zıt Kilit Sırası ve Kilitlenme:* Hibrit iş parçacıklarında kilit alma sırasının değiştirildiği bu senaryoda (kilit sırası bayrağı sıfır olanlar A → B, ters sıra işaretli olanlar B → A sırasıyla kilit ister) 60,030 saniye içinde yalnızca 3 üretim ve 0 tüketim yapılabilmiştir. Simülasyonun başında *T5 → R1 → T6 → R0 → T5* kapalı döngüsü oluşmuş ve izleme modülü *1 benzersiz kilitlenme* (0,999 olay/dk) raporlamıştır. 100 ms periyotlu taramalarda aynı döngü 599 kez görülmüş, kanonik imza tekilleştirmesiyle tekil olay olarak sayılmıştır; ek olarak 5.346 uzun süreli bloke uyarısı üretilmiştir. Kaynak çekişmesi R0’da 5 (maks. 5 bekleyen) ve R1’de 4 (maks. 4 bekleyen) olarak ölçülmüş, CPU kullanımı %0,18 olmuştur. Süre dolduğunda kapanış bayrağı ve zaman dilimli kilitlerin serbest kalması sayesinde tüm iş parçacıkları standart bekleme ile asılı kalmadan temiz biçimde sonlanmıştır.
- *Deney 4 – Üretici Darboğazı:* Yavaş üretici (50 ms) ve hızlı tüketici (10 ms) dengesizliğinde 60,036 saniyede 4.780 üretim ve 4.780 tüketim eşit sayıda gerçekleşmiştir (79,62 işlem/sn). Üreticiler hiç beklemezken (0,000 ms) tüketicilerin ortalama bekleme süresi 115,208 ms olarak ölçülmüştür. Ortalama bloke süresi 0,014 ms (toplam 66,202 ms), R0 çekişmesi 570 (maks. 13 bekleyen) ve CPU kullanımı %0,66 düzeyindedir; kilitlenme oluşmamıştır.
- *Deney 5 – Döngüsel Bağımlılık ve Hibrit Akış:* Hibrit iş parçacıklarının iki tampon arasında döngüsel veri aktardığı (A → B ve B → A) bu senaryoda 60,002 saniyede 3.550 üretim ve 3.550 tüketim gerçekleşmiştir (59,16 işlem/sn). Ortalama tüketim bekleme süresi 158,408 ms ile beş deney içindeki en yüksek değeri almış, ortalama bloke süresi 0,009 ms (toplam 33,028 ms) ve CPU kullanımı %0,39 olmuştur. Kaynak R0’da 56 (maks. 6 bekleyen), R1’de 6 (maks. 7 bekleyen) çekişme gözlenmiştir; tüm iş parçacıkları aynı anda tek tampon kilidi tutma disipliniyle çalıştığından döngüsel topolojiye rağmen kilitlenme sayısı 0 kalmıştır.

// ============================================================================
// f. PERFORMANS DEĞERLENDİRMESİ
// ============================================================================
= Performans Değerlendirmesi

Beş deneyin nihai ölçüm kayıtlarından elde edilen nicel özet aşağıda sunulmuştur:

#v(0.15em)
#block(breakable: false)[
  #set text(font: "Liberation Sans", size: 7.45pt, fill: text-body)
  #set par(justify: false, leading: 0.35em)
  #table(
    columns: (1.28fr, 0.58fr, 0.58fr, 0.58fr, 0.72fr, 0.72fr, 0.6fr, 0.68fr, 0.56fr, 0.52fr),
    align: (left, center, center, center, center, center, center, center, center, center),
    inset: (x: 3.4pt, y: 3.4pt),
    stroke: (x, y) => (
      top: if y == 0 { 1.1pt + accent } else { 0.5pt + border-color },
      bottom: if y == 0 { 0.9pt + accent } else { 0.5pt + border-color },
      left: 0.4pt + border-color,
      right: 0.4pt + border-color,
    ),
    fill: (x, y) => if y == 0 {
      accent-light
    } else if calc.even(y) {
      rgb("#F8FAFC")
    } else {
      white
    },
    table.header(
      text(fill: primary, weight: "bold")[Deney],
      text(fill: primary, weight: "bold")[Süre (sn)],
      text(fill: primary, weight: "bold")[Üretim],
      text(fill: primary, weight: "bold")[Tüketim],
      text(fill: primary, weight: "bold")[Top. Hız (işl./sn)],
      text(fill: primary, weight: "bold")[Ort. Tük. Bekl. (ms)],
      text(fill: primary, weight: "bold")[Ort. Bloke (ms)],
      text(fill: primary, weight: "bold")[Top. Bloke (ms)],
      text(fill: primary, weight: "bold")[Kilitl.],
      text(fill: primary, weight: "bold")[CPU (%)],
    ),
    [Deney 1: Düşük Yük], [60,010], [11.772], [11.770], [392,30], [0,008], [0,020], [231,622], [0], [0,96],
    [Deney 2: Yüksek Yük], [60,011], [59.289], [59.287], [1.975,92], [0,003], [0,006], [337,131], [0], [2,15],
    [Deney 3: Kilitlenme], [60,030], [3], [0], [0,05], [0,000], [0,000], [0,000], [1], [0,18],
    [Deney 4: Darboğaz], [60,036], [4.780], [4.780], [159,24], [115,208], [0,014], [66,202], [0], [0,66],
    [Deney 5: Döngüsel], [60,002], [3.550], [3.550], [118,33], [158,408], [0,009], [33,028], [0], [0,39],
  )
]
#v(0.3em)

#grid(
  columns: (1fr, 1fr),
  column-gutter: 8pt,
  row-gutter: 6pt,
  figure(
    image("figures/exp_throughput.png", width: 100%),
    supplement: [Şekil],
    numbering: _ => "f.1",
    caption: [Deneylere göre üretim, tüketim ve toplam işlem hızı (işl./sn).],
  ),
  figure(
    image("figures/exp_wait_block.png", width: 100%),
    supplement: [Şekil],
    numbering: _ => "f.2",
    caption: [Deneylere göre ortalama bekleme ve bloke olma süreleri (ms).],
  ),
  figure(
    image("figures/exp_deadlocks.png", width: 100%),
    supplement: [Şekil],
    numbering: _ => "f.3",
    caption: [Deneylere göre kilitlenme sayısı ve sıklığı (olay/dk).],
  ),
  figure(
    image("figures/exp_cpu.png", width: 100%),
    supplement: [Şekil],
    numbering: _ => "f.4",
    caption: [Deneylere göre kullanıcı/sistem CPU süresi ve kullanım yüzdesi (%).],
  ),
)
#v(0.25em)

*Ölçeklenme ve CPU Verimliliği (Deney 1 → Deney 2):* İş parçacığı sayısının ve tampon kapasitesinin artırılmasıyla toplam işlem hızı 392,30 işlem/sn’den 1.975,92 işlem/sn’ye (yaklaşık *5,04 kat*) yükselmiştir (Şekil f.1). Buna karşın CPU kullanımının yalnızca %0,96’dan %2,15’e çıkması (Şekil f.4), bekleme sürelerinin koşul değişkenleriyle meşgul bekleme olmadan yönetildiğini göstermektedir.

*Kilitlenme Etkisi (Deney 3):* Zıt kilit sırası nedeniyle simülasyonun ilk saniyelerinde oluşan *T5 → R1 → T6 → R0 → T5* döngüsü tüm akışı durdurmuş, işlem hacmini 3 üretim ve 0 tüketime düşürmüştür (Şekil f.3). 599 tarama tespitine rağmen kanonik imza tekilleştirmesiyle tekil kilitlenme sayısının *1* olarak kaydedilmesi, izleme modülünün yanlış şişmeyi önlediğini kanıtlar; CPU kullanımının %0,18’de kalması da iş parçacıklarının neredeyse tamamen blokeli beklediğini doğrular.

*Üretici Darboğazı ve Little Yasası Uyumu (Deney 4):* 4 üretici (50 ms) ile saniyede yaklaşık 80 öğe üretilirken (ölçülen 79,62 işlem/sn), 10 tüketici aynı hızı paylaşmak zorunda kalmıştır. Little yasası gereği tüketici başına ortalama döngü süresi 10 / 79,62 ≈ 125,6 ms olup 10 ms’lik işlem süresi düşülünce beklenen bekleme süresi yaklaşık 115,6 ms’dir; ölçülen *115,208 ms* değeri teorik beklentiyle yüksek uyum göstermektedir (Şekil f.2).

*Döngüsel Topolojide Rol Bazlı Bekleme Farkı (Deney 5):* İş parçacığı bazlı dağılımda B tamponunu tüketen 6 hibrit iş parçacığının (T4–T9) ortalama *294,69 ms* (293,92–295,46 ms aralığında, her biri 196–197 işlem) beklediği, buna karşılık A tamponunu tüketen 2 hibritin (T2–T3: 91,52–91,70 ms) ve 2 salt tüketicinin (T10–T11: 90,02–90,03 ms) belirgin biçimde daha kısa beklediği (her biri 588–598 işlem) görülmüştür. Bunun nedeni, B tamponunun yalnızca iki hibrit iş parçacığı tarafından beslenirken altı hibrit iş parçacığı tarafından tüketilmesidir. Dolaşımlı veri akışına rağmen aynı anda iki kilidi birden tutmayan tek kilit disiplini sayesinde döngüsel bekleme koşulu oluşmamış ve kilitlenme sayısı 0 kalmıştır.

// ============================================================================
// g. SONUÇ
// ============================================================================
= Sonuç

Bu çalışmada POSIX iş parçacıkları, karşılıklı dışlama kilitleri ve koşul değişkenleri ile meşgul bekleme içermeyen, modüler ve izlenebilir bir sınırlı tamponlu üretici-tüketici sistemi geliştirilmiştir. Tasarlanan Bekleme Grafiği tabanlı kilitlenme izleyici; üç renkli iteratif DFS, kanonik imza tekilleştirmesi ve 500 ms eşikli bloke tespitiyle hem yapay kilitlenmeleri hem de uzun süreli tıkanmaları çalışma zamanında görünür kılmıştır.

Beş adet 60 saniyelik deney sonucunda sistemin dengeli ve yüksek yük altında (Deney 1 ve Deney 2) kilitlenme olmadan yüksek ölçeklenme ve düşük CPU tüketimi (%0,96–%2,15) sağladığı; üretici darboğazında (Deney 4) ve döngüsel hibrit akışta (Deney 5) teorik bekleme beklentileriyle tutarlı davrandığı doğrulanmıştır. Zıt kilit sırasının uygulandığı Deney 3’te ise tekil döngü (*T5 → R1 → T6 → R0 → T5*) anında yakalanmış, 599 tarama tekrarı tekil olay olarak sayılmış ve zaman dilimli kilit yaklaşımı sayesinde program süre sonunda asılı kalmadan temiz biçimde sonlanmıştır. Birim testlerinde elde edilen bellek hatasız ve veri yarışsız doğrulama sonuçları, doğruluk ile başarım arasında dengeli bir tasarım kurulduğunu göstermektedir.

İlerleyen çalışmalarda sistem şu yönlerden geliştirilebilir: *(i)* birden fazla tampon kilidi gerektiren işlemlerde küresel artan kimlik sırasının zorunlu kılınarak kilitlenmenin önlenmesi, *(ii)* tespit edilen kilitlenmelerde yalnızca raporlama yapmak yerine geri alma veya kurban seçimi temelli otomatik kurtarma politikalarının eklenmesi ve *(iii)* sabit periyotlu taramanın yaratacağı ek yükü azaltmak için yalnızca bekleme kenarı değişimlerinde tetiklenen olay tabanlı izlemeye geçilmesi.
