// Sakarya Üniversitesi — Bilgisayar Mühendisliği Bölümü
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
  margin: (top: 2.3cm, bottom: 2.3cm, left: 2.4cm, right: 2.4cm),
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
  size: 10.5pt,
  lang: "tr",
  region: "TR",
  fill: text-body,
)

#set par(
  justify: true,
  leading: 0.65em,
  spacing: 0.85em,
)

#set list(indent: 0.6em, body-indent: 0.5em, spacing: 0.55em)

#set heading(numbering: "a.1.")

#show heading.where(level: 1): it => {
  v(0.8em, weak: true)
  block(width: 100%, below: 0.7em, sticky: true)[
    #set text(font: "Liberation Sans", size: 13.5pt, weight: "bold", fill: primary)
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
  v(0.75em, weak: true)
  block(width: 100%, below: 0.45em, sticky: true)[
    #set text(font: "Liberation Sans", size: 11.2pt, weight: "bold", fill: accent)
    #if it.numbering != none {
      counter(heading).display(it.numbering)
      h(0.35em)
    }
    #it.body
  ]
}

#show figure.caption: it => {
  set text(font: "Liberation Serif", size: 9.2pt, style: "italic", fill: text-muted)
  set par(justify: true, leading: 0.55em)
  it
}

#show table.cell.where(y: 0): strong

#let academic-table(columns: (), align: left, headers: (), rows: ()) = {
  set text(font: "Liberation Sans", size: 8.7pt, fill: text-body)
  set par(justify: false, leading: 0.42em)
  block(breakable: false)[
    #table(
      columns: columns,
      align: align,
      inset: (x: 5.5pt, y: 4.5pt),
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
    inset: (x: 11pt, y: 8.5pt),
    radius: 3pt,
    fill: rgb("#F8FAFC"),
    stroke: (left: 3pt + accent, top: 0.6pt + border-color, right: 0.6pt + border-color, bottom: 0.6pt + border-color),
    breakable: false,
  )[
    #set text(font: "Liberation Sans", size: 9.2pt, weight: "bold", fill: accent)
    [#label]
    #v(0.2em)
    #set text(font: "Liberation Serif", size: 9.5pt, style: "italic", weight: "regular", fill: text-muted)
    #body
  ]
}

#let chart-placeholder(title, note) = {
  block(
    width: 100%,
    inset: (x: 12pt, y: 16pt),
    radius: 4pt,
    fill: rgb("#F8FAFC"),
    stroke: (paint: border-color, thickness: 0.9pt, dash: "dashed"),
    breakable: false,
  )[
    #align(center)[
      #text(font: "Liberation Sans", size: 9.4pt, weight: "bold", fill: text-muted)[#title]
      #v(0.25em)
      #text(font: "Liberation Serif", size: 9pt, style: "italic", fill: text-muted)[#note]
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
    Bilgisayar Mühendisliği Bölümü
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

#placeholder("KİŞİ 2 (Zehra) metni eklenecek")[
  Bu bölümde projenin amacı, çoklu iş parçacıklı sınırlı tampon probleminin kapsamı, gerçek dünya karşılıkları (görev kuyruklama, veri hatları, iş sıralama ve paylaşılan kaynak yönetimi) ve raporun genel akışı özetlenecektir.
]

// ============================================================================
// b. TASARIM YAKLAŞIMI
// ============================================================================
= Tasarım Yaklaşımı

#placeholder("KİŞİ 1 (Zeynep) metni eklenecek")[
  Bu bölümde genel sistem mimarisi, üretici ve tüketici iş parçacıklarının görev dağılımı, sınırlı tampon veri yapısı, yapılandırma dosyası ayrıştırıcısı ve modüller arası etkileşim açıklanacaktır.
]

// ============================================================================
// c. SENKRONİZASYON TASARIMI
// ============================================================================
= Senkronizasyon Tasarımı

#placeholder("KİŞİ 1 (Zeynep) metni eklenecek")[
  Bu bölümde karşılıklı dışlama (mutual exclusion), kritik bölge koruması, dolu/boş tampon bekleme mekanizmaları, yarış durumlarının önlenmesi ve olay günlükleme yaklaşımı detaylandırılacaktır.
]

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
  image("figures/wfg_cycle_diagram.png", width: 100%),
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

#pagebreak()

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
#v(0.4em)

#placeholder("KİŞİ 2 (Zehra) deney açıklaması eklenecek")[
  Bu alanda her bir deneyin kurulum gerekçesi, yapılandırma dosyası özellikleri, test ortamı (işletim sistemi, çekirdek sayısı, derleme ayarları) ve çalışma sırasında gözlenen davranış notları eklenecektir.
]

// ============================================================================
// f. PERFORMANS DEĞERLENDİRMESİ
// ============================================================================
= Performans Değerlendirmesi

Beş deneyin tamamlanmasıyla elde edilecek ham metrik kayıtları aşağıdaki özet tabloya aktarılacak ve karşılaştırmalı grafiklerle değerlendirilecektir.

#v(0.2em)
#academic-table(
  columns: (1.25fr, 0.72fr, 0.72fr, 0.76fr, 0.76fr, 0.68fr, 0.88fr, 0.56fr),
  align: (left, center, center, center, center, center, center, center),
  headers: (
    [Deney],
    [Üretim Hızı (işl./sn)],
    [Tüketim Hızı (işl./sn)],
    [Ort. Üret. Bekl. (ms)],
    [Ort. Tük. Bekl. (ms)],
    [Ort. Bloke (ms)],
    [Kilitlenme (adet / olay·dk⁻¹)],
    [CPU (%)],
  ),
  rows: (
    ([Deney 1: Düşük Yük], [—], [—], [—], [—], [—], [—], [—]),
    ([Deney 2: Yüksek Yük], [—], [—], [—], [—], [—], [—], [—]),
    ([Deney 3: Kilitlenme], [—], [—], [—], [—], [—], [—], [—]),
    ([Deney 4: Darboğaz], [—], [—], [—], [—], [—], [—], [—]),
    ([Deney 5: Döngüsel Bağımlılık], [—], [—], [—], [—], [—], [—], [—]),
  ),
)
#v(0.4em)

// Faz 3 grafik ekleme noktası: figures/exp_throughput.png
#chart-placeholder(
  "Şekil f.1 (Yer Tutucu): Deneylere Göre Üretim, Tüketim ve Toplam İşlem Hızı",
  "Faz 3 deney verileri üretildikten sonra işlem hızı karşılaştırma grafiği buraya eklenecektir.",
)
#v(0.3em)

// Faz 3 grafik ekleme noktası: figures/exp_wait_block.png
#chart-placeholder(
  "Şekil f.2 (Yer Tutucu): Deneylere Göre Ortalama Bekleme ve Bloke Olma Süreleri",
  "Faz 3 deney verileri üretildikten sonra bekleme ve bloke süreleri grafiği buraya eklenecektir.",
)
#v(0.3em)

// Faz 3 grafik ekleme noktası: figures/exp_deadlocks.png
#chart-placeholder(
  "Şekil f.3 (Yer Tutucu): Deneylere Göre Kilitlenme Sayısı ve Sıklığı",
  "Faz 3 deney verileri üretildikten sonra kilitlenme sayısı ve olay/dk sıklık grafiği buraya eklenecektir.",
)
#v(0.3em)

// Faz 3 grafik ekleme noktası: figures/exp_cpu.png
#chart-placeholder(
  "Şekil f.4 (Yer Tutucu): Deneylere Göre Kullanıcı/Sistem CPU Süresi ve Kullanım Yüzdesi",
  "Faz 3 deney verileri üretildikten sonra CPU süresi ve yaklaşık kullanım yüzdesi grafiği buraya eklenecektir.",
)

// ============================================================================
// g. SONUÇ
// ============================================================================
= Sonuç

#placeholder("Deney sonuçları sonrası KİŞİ 3 (Burak) tarafından tamamlanacak")[
  Bu bölümde beş deneyden elde edilen nicel bulgular, senkronizasyon doğruluğu, kilitlenme tespit başarımı, gözlenen sınırlılıklar ve gelecek iyileştirme önerileri özetlenecektir.
]
