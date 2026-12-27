# Üretici - Tüketici ve Kilitlenme Tespiti

Sakarya Üniversitesi Bilgisayar Mühendisliği, 2026-2027 Güz İşletim Sistemleri dönem projesi.

Grup 58 üyeleri:

- Eyüp Altuğ Tunç - Y265012027
- Muhammed Emin Onay - Y265012026

## Derleme ve çalıştırma

Linux (veya WSL), gcc ve make yeterli.

```
make                                  # ./proje dosyasını oluşturur
make run                              # ödevdeki örnek yapılandırma (20 sn)
./proje config/deney3.conf            # istenen yapılandırma
./proje config/deney3.conf -k         # kurtarma kapalı, sadece tespit
./proje config/deney1.conf -l d1.log  # log dosyasının adını değiştirme
make deneyler                         # 5 deneyin hepsi (yaklaşık 5 dk), çıktılar cikti/ altında
make clean
```

Ekrana yapılandırma, 5 saniyede bir durum satırı, kilitlenmeler ve sondaki özet yazılır.
Bütün olaylar (üretme, tüketme, kilit alma/bırakma, bekleme) log dosyasına gider.
CTRL-C'ye basılırsa thread'ler düzgün kapanır ve özet yine yazılır.

## Yapılandırma dosyası

```
A[22]      // A tamponunun boyutu
t:20       // çalışma süresi (sn)
P1>A       // P1 üreticisi A'ya yazar
A>C1       // C1 tüketicisi A'dan alır
B>C3>A     // C3, B'den alır A'ya yazar
P1:2       // P1'in aralığı (ms)
```

Ödevdeki biçime ek olarak `P1>A+B` ve `A+B>C1` yazılabiliyor. Bu thread'ler iki tampona
birden erişir ve kilitleri yazıldığı sırada alır. Deney 3'teki kilitlenmeyi bununla oluşturduk.

| Dosya | İçerik |
|---|---|
| `ornek.conf` | ödev metnindeki örnek |
| `deney1.conf` ... `deney5.conf` | istenen 5 deney |
| `deney3_ayni_sira.conf` | deney 3, ama herkes kilitleri aynı sırada alıyor |
| `deney5_cikissiz.conf` | deney 5, ama döngüden çıkış yok |
| `yaris_testi.conf` | mutex'li ve mutex'siz halin karşılaştırması (`make kilitsiz`) |

## Dosyalar

| Dosya | Görev |
|---|---|
| `src/main.c` | parametreler, thread'lerin oluşturulması ve beklenmesi |
| `src/config.c` | yapılandırma dosyası ayrıştırıcısı |
| `src/buffer.c` | sınırlı tampon, semafor ve mutex işlemleri |
| `src/producer.c`, `src/consumer.c` | üretici ve tüketici thread'leri |
| `src/threads.c` | thread'lerin bekleme durumu kaydı |
| `src/deadlock.c` | bekleme grafı ve kilitlenme tespiti |
| `src/stats.c` | performans özeti |
| `src/common/utils.c` | zaman ve loglama |
| `docs/REPORT.pdf` | teknik rapor |
| `cikti/` | terminal çıktıları (`deney2.3.txt` = deney 2, 3. tekrar) ve logların ilk 400 satırı |
