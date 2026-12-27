/* deadlock.c - kilitlenme (deadlock) tespit modülü.
   Belirli aralıklarla thread'lerin durumunun kopyasını alır ve:
     1) bekleme grafını kurar           (Pi -> Pj : Pi, Pj'yi bekliyor)
     2) tespit algoritmasını çalıştırır (Tamamlanmış[i] == false kalanlar kilitli)
     3) kilitli olanlar arasında çevrim arar (dairesel bekleme)
   İstenirse çevrimden bir kurban seçip kilitlenmeyi çözer. */
#include <stdio.h>
#include <string.h>
#include "deadlock.h"
#include "threads.h"
#include "buffer.h"
#include "common/utils.h"

deadlock_istatistik kilitlenme;
int kurtarma = TRUE;

/* Thread durumlarının o anki kopyası. Kopya üzerinde çalışıyoruz ki
   analiz sürerken durum_kilidi'ni tutup herkesi bekletmeyelim. */
static int durum[MAX_THREAD];
static int beklenen[MAX_THREAD];
static long bekleme_no[MAX_THREAD];
static double bekleme_basi[MAX_THREAD];
static int sahip[MAX_TAMPON];

static int graf[MAX_THREAD][MAX_THREAD];   // bekleme grafı (komşuluk matrisi)
static int tamamlanmis[MAX_THREAD];
static long aday_no[MAX_THREAD];           // önceki turda kilitli görünenler
static long bildirilen_no[MAX_THREAD];     // daha önce bildirilen beklemeler
static long uyarilan_no[MAX_THREAD];       // uzun bekleme uyarısı verilenler

static int cevrim[MAX_THREAD];             // bulunan çevrimdeki thread'ler
static int cevrim_uzunluk;

static void durum_kopyala(void)
{
   int i;

   pthread_mutex_lock(&durum_kilidi);
   for(i = 0; i < thread_sayisi; i++) {
      durum[i] = threadler[i].durum;
      beklenen[i] = threadler[i].beklenen;
      bekleme_no[i] = threadler[i].bekleme_no;
      bekleme_basi[i] = threadler[i].bekleme_basi;
   }
   for(i = 0; i < tampon_sayisi; i++)
      sahip[i] = tamponlar[i].sahip;
   pthread_mutex_unlock(&durum_kilidi);
}

static int listede_var(int *liste, int sayi, int aranan)
{
   int i;

   for(i = 0; i < sayi; i++)
      if(liste[i] == aranan)
         return TRUE;
   return FALSE;
}

/* Bekleyen her thread'den, onu uyandırabilecek thread'lere kenar çizer:
     mutex bekleyen -> mutex'in sahibi
     yer bekleyen   -> o tampondan veri alan thread'ler
     veri bekleyen  -> o tampona veri ekleyen thread'ler */
static void graf_olustur(void)
{
   int i, j, b;

   memset(graf, 0, sizeof(graf));
   for(i = 0; i < thread_sayisi; i++) {
      b = beklenen[i];
      if(durum[i] == CALISIYOR)
         continue;
      if(durum[i] == KILIT_BEKLIYOR) {
         if(sahip[b] != -1)
            graf[i][sahip[b]] = 1;
         continue;
      }
      for(j = 0; j < thread_sayisi; j++) {
         if(j == i)
            continue;
         if(durum[i] == YER_BEKLIYOR &&
            listede_var(threadler[j].girdi, threadler[j].girdi_sayisi, b))
            graf[i][j] = 1;
         if(durum[i] == VERI_BEKLIYOR &&
            listede_var(threadler[j].cikti, threadler[j].cikti_sayisi, b))
            graf[i][j] = 1;
      }
   }
}

/* Tespit algoritması. Beklemeyen thread'ler tamamlanmış sayılır. Bekleyen bir
   thread'i uyandırabilecek tamamlanmış bir thread varsa o da tamamlanır.
   Değişiklik olmayana kadar devam eder. Kalanlar kilitlenmiştir.
   Kilitli thread sayısını döndürür. */
static int tespit_et(void)
{
   int i, j, degisti, kilitli = 0;

   for(i = 0; i < thread_sayisi; i++) {
      tamamlanmis[i] = (durum[i] == CALISIYOR);
      /* kilit tam o anda bırakılmış, thread birazdan uyanacak */
      if(durum[i] == KILIT_BEKLIYOR && sahip[beklenen[i]] == -1)
         tamamlanmis[i] = TRUE;
   }

   do {
      degisti = FALSE;
      for(i = 0; i < thread_sayisi; i++) {
         if(tamamlanmis[i])
            continue;
         for(j = 0; j < thread_sayisi; j++) {
            if(graf[i][j] && tamamlanmis[j]) {
               tamamlanmis[i] = TRUE;
               degisti = TRUE;
               break;
            }
         }
      }
   } while(degisti);

   for(i = 0; i < thread_sayisi; i++)
      if(!tamamlanmis[i])
         kilitli++;
   return kilitli;
}

/* Derinlik öncelikli arama ile çevrim bulur.
   yol: şu ana kadar gidilen düğümler, ziyaret: 1 ise düğüm daha önce gezildi
   sadece_mutex: 1 ise yalnızca mutex bekleyenlerin kenarlarından gidilir */
static int cevrim_ara(int i, int *yol, int derinlik, int *ziyaret, int sadece_mutex)
{
   int j, k;

   ziyaret[i] = TRUE;
   yol[derinlik] = i;
   if(sadece_mutex && durum[i] != KILIT_BEKLIYOR)
      return FALSE;

   for(j = 0; j < thread_sayisi; j++) {
      if(!graf[i][j] || tamamlanmis[j])
         continue;
      for(k = 0; k <= derinlik; k++) {
         if(yol[k] == j) { //yolun üstündeki bir düğüme geri döndük: çevrim
            cevrim_uzunluk = derinlik - k + 1;
            memcpy(cevrim, &yol[k], cevrim_uzunluk * sizeof(int));
            return TRUE;
         }
      }
      if(!ziyaret[j] && cevrim_ara(j, yol, derinlik + 1, ziyaret, sadece_mutex))
         return TRUE;
   }
   return FALSE;
}

/* Mutex'ler kilitlenince arkasından tamponlar da dolup boşaldığı için onlara
   takılan thread'ler de çevrim oluşturuyor. Asıl sebebi bulmak için önce sadece
   mutex çevrimi aranır, o yoksa tamponlara da bakılır. */
static int cevrim_bul(void)
{
   int yol[MAX_THREAD], ziyaret[MAX_THREAD];
   int i, sadece_mutex;

   for(sadece_mutex = TRUE; sadece_mutex >= FALSE; sadece_mutex--) {
      memset(ziyaret, 0, sizeof(ziyaret));
      for(i = 0; i < thread_sayisi; i++)
         if(!tamamlanmis[i] && !ziyaret[i] &&
            cevrim_ara(i, yol, 0, ziyaret, sadece_mutex))
            return TRUE;
   }
   return FALSE;
}

/* Aynı kilitlenmeyi tekrar tekrar saymamak için.
   Kurtarma açıkken kurbanın bıraktığı kilidi sıradaki thread kapıp çevrimi
   yeniden kurabiliyor. O zaman çevrimin bir kısmı hâlâ eski beklemesindedir ama
   kilitlenme yenidir, bu yüzden bir tane yeni bekleme olması yetiyor.
   Kurtarma kapalıyken ilk kilitlenme hiç çözülmez, sonradan ona takılanlar
   yeni kilitlenme sayılmaz. */
static int yeni_mi(void)
{
   int i, eski = 0;

   for(i = 0; i < cevrim_uzunluk; i++)
      if(bildirilen_no[cevrim[i]] == bekleme_no[cevrim[i]])
         eski++;
   if(kurtarma)
      return eski < cevrim_uzunluk;
   return eski == 0;
}

static const char *durum_yazisi(int d)
{
   if(d == KILIT_BEKLIYOR)
      return "kilidini bekliyor";
   if(d == YER_BEKLIYOR)
      return "tamponunda boş yer bekliyor";
   return "tamponundan veri bekliyor";
}

/* Kilitlenmeyi ekrana ve loga yazar */
static void bildir(int kilitli)
{
   char satir[512];
   int i, b, t, uzunluk = 0, mutex_var = TRUE;
   double olusma = 0;

   for(i = 0; i < cevrim_uzunluk; i++) {
      t = cevrim[i];
      bildirilen_no[t] = bekleme_no[t];
      if(durum[t] != KILIT_BEKLIYOR)
         mutex_var = FALSE;
      if(bekleme_basi[t] > olusma) //çevrim son thread beklemeye geçince kapanır
         olusma = bekleme_basi[t];
      if(uzunluk < (int)sizeof(satir))
         uzunluk += snprintf(satir + uzunluk, sizeof(satir) - uzunluk, "%s -> ",
                             threadler[t].ad);
   }
   if(uzunluk < (int)sizeof(satir))
      snprintf(satir + uzunluk, sizeof(satir) - uzunluk, "%s", threadler[cevrim[0]].ad);

   if(kilitlenme.sayi == 0)
      kilitlenme.ilk = olusma;
   kilitlenme.sayi++;
   if(mutex_var)
      kilitlenme.mutex_kaynakli++;
   else
      kilitlenme.tampon_kaynakli++;
   kilitlenme.gecikme_toplam += simdiki_ms() - olusma;

   ekran_yaz("*** KİLİTLENME #%ld (%s kaynaklı, %.0f. ms'de oluştu) ***",
             kilitlenme.sayi, mutex_var ? "mutex" : "tampon", olusma);
   ekran_yaz("    Dairesel bekleme: %s", satir);
   for(i = 0; i < cevrim_uzunluk; i++) {
      t = cevrim[i];
      for(b = 0; b < tampon_sayisi; b++)
         if(sahip[b] == t)
            ekran_yaz("    %s, %s kilidini tutuyor", threadler[t].ad, tamponlar[b].ad);
      ekran_yaz("    %s, %s %s", threadler[t].ad, tamponlar[beklenen[t]].ad,
                durum_yazisi(durum[t]));
   }
   ekran_yaz("    Bloke olan toplam iş parçacığı: %d / %d", kilitli, thread_sayisi);
}

/* Çevrimden en son beklemeye başlayanı kurban seçer (en az vakti o kaybetti).
   Veri bekleyenin bırakacak bir şeyi olmadığı için mümkünse o seçilmez.
   Mutex kaynaklıysa kurbanın bıraktığı kilit, çevrimde onu bekleyen thread'e
   ayrılır. Yoksa kuyruktaki başka bir thread kilidi kapıp aynı kilitlenmeyi
   tekrar oluşturuyor. */
static void kurban_sec(void)
{
   int i, t, onceki, kurban = -1, sira = 0;

   for(i = 0; i < cevrim_uzunluk; i++) {
      t = cevrim[i];
      if(durum[t] == VERI_BEKLIYOR)
         continue;
      if(kurban == -1 || bekleme_basi[t] > bekleme_basi[kurban]) {
         kurban = t;
         sira = i;
      }
   }
   if(kurban == -1)
      kurban = cevrim[0];
   onceki = cevrim[(sira + cevrim_uzunluk - 1) % cevrim_uzunluk]; //kurbanı bekleyen

   pthread_mutex_lock(&durum_kilidi);
   if(threadler[kurban].bekleme_no == bekleme_no[kurban] &&
      threadler[kurban].durum != CALISIYOR) { //hâlâ aynı beklemede mi
      threadler[kurban].kurban = TRUE;
      if(durum[onceki] == KILIT_BEKLIYOR)
         tamponlar[beklenen[onceki]].oncelikli = onceki;
   }
   pthread_mutex_unlock(&durum_kilidi);
   ekran_yaz("    Kurban: %s (beklemekten vazgeçecek)", threadler[kurban].ad);
}

/* Kilitlenme olmasa da kaynak çekişmesini ve uzun süre bloke kalanları loga yazar */
static void bloke_kontrol(void)
{
   int i, b, bekleyen;

   for(b = 0; b < tampon_sayisi; b++) {
      bekleyen = 0;
      for(i = 0; i < thread_sayisi; i++)
         if(durum[i] == KILIT_BEKLIYOR && beklenen[i] == b)
            bekleyen++;
      if(bekleyen >= 2)
         log_yaz("KAYNAK ÇEKİŞMESİ: %s kilidini %d iş parçacığı bekliyor (sahibi %s)",
                 tamponlar[b].ad, bekleyen,
                 sahip[b] == -1 ? "yok" : threadler[sahip[b]].ad);
   }

   for(i = 0; i < thread_sayisi; i++) {
      if(durum[i] != CALISIYOR && uyarilan_no[i] != bekleme_no[i] &&
         simdiki_ms() - bekleme_basi[i] > UZUN_BEKLEME) {
         uyarilan_no[i] = bekleme_no[i];
         log_yaz("UZUN BEKLEME: %s %d ms'den uzun süredir %s %s", threadler[i].ad,
                 UZUN_BEKLEME, tamponlar[beklenen[i]].ad, durum_yazisi(durum[i]));
      }
   }
}

/* İzleyici thread */
void *deadlock_izleyici(void *param)
{
   int i, kilitli, kesin;

   (void)param;
   while(!bitti) {
      bekle_ms(TESPIT_ARALIGI);
      durum_kopyala();
      graf_olustur();
      bloke_kontrol();
      kilitli = tespit_et();

      /* Semafor sinyali gelmiş ama henüz uyanmamış bir thread yanlışlıkla kilitli
         görünebilir. Bu yüzden aynı thread'ler aynı beklemede iki tur üst üste
         kilitli çıkarsa kilitlenme diyoruz. */
      kesin = (kilitli > 0);
      for(i = 0; i < thread_sayisi; i++) {
         if(tamamlanmis[i]) {
            aday_no[i] = 0;
            continue;
         }
         if(aday_no[i] != bekleme_no[i])
            kesin = FALSE;
         aday_no[i] = bekleme_no[i];
      }
      if(!kesin || !cevrim_bul())
         continue;

      if(!yeni_mi())
         continue;
      bildir(kilitli);
      if(kurtarma)
         kurban_sec();
   }
   return NULL;
}
