/* stats.c - performans ölçümlerinin hesaplanması ve yazdırılması */
#include <stdio.h>
#include <sys/resource.h>
#include "stats.h"
#include "threads.h"
#include "buffer.h"
#include "deadlock.h"
#include "common/utils.h"

void durum_satiri(int saniye)
{
   char satir[256];
   int i, sahip, dolu, uzunluk;

   uzunluk = snprintf(satir, sizeof(satir), "%3d. sn |", saniye);
   for(i = 0; i < tampon_sayisi; i++) {
      pthread_mutex_lock(&durum_kilidi);
      sahip = tamponlar[i].sahip;
      pthread_mutex_unlock(&durum_kilidi);
      /* count'u okumak için tamponun mutex'ini almadık, kilitlenme olursa main de
         takılırdı. full semaforunun değeri zaten içindeki öğe sayısı. */
      uzunluk += snprintf(satir + uzunluk, sizeof(satir) - uzunluk, " kilit %s: %s,",
                          tamponlar[i].ad, sahip == -1 ? "boşta" : threadler[sahip].ad);
      sem_getvalue(&tamponlar[i].full, &dolu);
      uzunluk += snprintf(satir + uzunluk, sizeof(satir) - uzunluk, " dolu %d/%d |",
                          dolu, tamponlar[i].boyut);
   }
   snprintf(satir + uzunluk, sizeof(satir) - uzunluk, " kilitlenme: %ld", kilitlenme.sayi);
   ekran_yaz("%s", satir);
}

/* İşlemcide geçen süre / gerçek süre (tek çekirdeğin yüzdesi) */
static double cpu_yuzdesi(double sure_ms)
{
   struct rusage r;
   double cpu_ms;

   getrusage(RUSAGE_SELF, &r);
   cpu_ms = (r.ru_utime.tv_sec + r.ru_stime.tv_sec) * 1000.0
          + (r.ru_utime.tv_usec + r.ru_stime.tv_usec) / 1000.0;
   return 100.0 * cpu_ms / sure_ms;
}

static void thread_tablosu(double sure_ms)
{
   thread_bilgi *t;
   double toplam;
   int i;

   ekran_yaz("--- İş parçacıkları (bekleme süreleri ms) ---");
   ekran_yaz("Ad      Üretilen Tüketilen  Yer bekl. Veri bekl. Kilit bekl.  Bloke %%");
   for(i = 0; i < thread_sayisi; i++) {
      t = &threadler[i];
      toplam = t->bekleme_suresi[YER_BEKLIYOR] + t->bekleme_suresi[VERI_BEKLIYOR]
             + t->bekleme_suresi[KILIT_BEKLIYOR];
      ekran_yaz("%-6s %9ld %9ld %10.1f %10.1f %11.1f %8.1f", t->ad,
                t->uretilen, t->tuketilen, t->bekleme_suresi[YER_BEKLIYOR],
                t->bekleme_suresi[VERI_BEKLIYOR], t->bekleme_suresi[KILIT_BEKLIYOR],
                100.0 * toplam / sure_ms);
   }
}

/* Tampon tablosu ve sağlama: eklenen = çıkarılan + tamponda kalan olmalı.
   Öğe sayısı da değerlerin toplamı da tutuyorsa hiçbir öğe kaybolmamış,
   iki kere alınmamış veya üzerine yazılmamış demektir. */
static void tampon_tablosu(void)
{
   tampon *b;
   long kalan_toplam;
   int i, j, dogru;

   ekran_yaz("--- Tamponlar ---");
   for(i = 0; i < tampon_sayisi; i++) {
      b = &tamponlar[i];
      kalan_toplam = 0;
      for(j = b->out; j != b->out + b->count; j++)
         kalan_toplam += b->dizi[j % b->boyut].deger;
      dogru = (b->eklenen == b->cikarilan + b->count) &&
              (b->eklenen_toplam == b->cikarilan_toplam + kalan_toplam) &&
              (b->ihlal == 0);

      ekran_yaz("%s[%d]: eklenen %ld, çıkarılan %ld, kalan %d, öğe başına tamponda "
                "bekleme %.2f ms", b->ad, b->boyut, b->eklenen, b->cikarilan, b->count,
                b->cikarilan > 0 ? b->tamponda_bekleme / b->cikarilan : 0.0);
      ekran_yaz("    kilit %ld kere istendi, %ld kere çekişme oldu (%%%.2f)", b->kilit_istek,
                b->cekisme, b->kilit_istek > 0 ? 100.0 * b->cekisme / b->kilit_istek : 0.0);
      ekran_yaz("    sağlama: %s (kritik bölge ihlali: %ld)",
                dogru ? "DOĞRU" : "HATALI", b->ihlal);
   }
}

void ozet_yazdir(double sure_ms)
{
   long uretilen = 0, tuketilen = 0, atilan = 0, geri = 0, islem, bekleme = 0;
   double bloke[DURUM_SAYISI] = {0}, toplam;
   int i, j;

   for(i = 0; i < thread_sayisi; i++) {
      uretilen += threadler[i].uretilen;
      tuketilen += threadler[i].tuketilen;
      atilan += threadler[i].atilan;
      geri += threadler[i].geri_cekilme;
      for(j = KILIT_BEKLIYOR; j < DURUM_SAYISI; j++) {
         bloke[j] += threadler[i].bekleme_suresi[j];
         bekleme += threadler[i].bekleme_sayisi[j];
      }
   }
   islem = uretilen + tuketilen;
   toplam = bloke[KILIT_BEKLIYOR] + bloke[YER_BEKLIYOR] + bloke[VERI_BEKLIYOR];

   ekran_yaz("");
   ekran_yaz("================ SONUÇLAR ================");
   thread_tablosu(sure_ms);
   tampon_tablosu();
   ekran_yaz("--- Genel ---");
   ekran_yaz("Çalışma süresi          : %.2f sn", sure_ms / 1000);
   ekran_yaz("Tampona eklenen öğe     : %ld (%.1f öğe/sn)", uretilen, uretilen * 1000 / sure_ms);
   ekran_yaz("Tüketilen öğe (verim)   : %ld (%.1f öğe/sn)", tuketilen, tuketilen * 1000 / sure_ms);
   ekran_yaz("İşlem başına bekleme    : %.3f ms", islem > 0 ? toplam / islem : 0.0);
   ekran_yaz("Bloke olma sayısı       : %ld (ortalama %.3f ms)", bekleme,
             bekleme > 0 ? toplam / bekleme : 0.0);
   ekran_yaz("Toplam bloke süre       : %.1f sn (yer %.1f, veri %.1f, kilit %.1f)",
             toplam / 1000, bloke[YER_BEKLIYOR] / 1000, bloke[VERI_BEKLIYOR] / 1000,
             bloke[KILIT_BEKLIYOR] / 1000);
   ekran_yaz("Zamanın bloke oranı     : %%%.1f", 100.0 * toplam / (sure_ms * thread_sayisi));
   ekran_yaz("CPU kullanımı           : %%%.2f (tek çekirdek)", cpu_yuzdesi(sure_ms));
   ekran_yaz("Kilitlenme sayısı       : %ld (dakikada %.1f)", kilitlenme.sayi,
             kilitlenme.sayi * 60000.0 / sure_ms);
   if(kilitlenme.sayi > 0) {
      ekran_yaz("    mutex kaynaklı %ld, tampon kaynaklı %ld", kilitlenme.mutex_kaynakli,
                kilitlenme.tampon_kaynakli);
      ekran_yaz("    ilk kilitlenme %.1f. ms'de oluştu, ortalama tespit gecikmesi %.1f ms",
                kilitlenme.ilk, kilitlenme.gecikme_toplam / kilitlenme.sayi);
      ekran_yaz("    geri çekilme %ld, atılan öğe %ld", geri, atilan);
   }
}
