/* config.c - yapılandırma dosyası ayrıştırıcısı.
   Desteklenen satırlar ("//" sonrası açıklama sayılır):
      A[22]      A tamponunun boyutu
      t:20       çalışma süresi (sn)
      P1>A       P1 üreticisi A tamponuna yazar
      A>C1       C1 tüketicisi A tamponundan alır
      B>C3>A     C3, B'den alıp A'ya yazar
      P1:2       P1'in aralığı / süresi (ms)
      P1>A+B     P1 her seferinde ikisine de yazar, kilitleri yazılış sırasıyla
                 alır (kilitlenme deneyi için biz ekledik) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "config.h"
#include "threads.h"
#include "buffer.h"

#define SATIR_UZUNLUK 256
#define MIN_THREAD 3
#define MAX_SAYI 1000000

int calisma_suresi = 0;

static int satir_no;

static int hata(const char *mesaj, const char *metin)
{
   fprintf(stderr, "Yapılandırma hatası (satır %d): %s: %s\n", satir_no, mesaj, metin);
   return -1;
}

/* Açıklamayı ve bütün boşlukları siler, "P1 > A  //üretici" -> "P1>A" */
static void temizle(char *satir)
{
   char *yorum = strstr(satir, "//");
   int i, j = 0;

   if(yorum != NULL)
      *yorum = '\0';
   for(i = 0; satir[i] != '\0'; i++)
      if(!isspace((unsigned char)satir[i]))
         satir[j++] = satir[i];
   satir[j] = '\0';
}

/* Pozitif tamsayı okur, değilse -1 döndürür */
static int sayi_oku(const char *metin)
{
   char *son;
   long deger = strtol(metin, &son, 10);

   if(son == metin || *son != '\0' || deger <= 0 || deger > MAX_SAYI)
      return -1;
   return (int)deger;
}

/* Ad sadece harf ve rakamdan oluşmalı */
static int ad_gecerli(const char *ad)
{
   int i;

   if(!isalpha((unsigned char)ad[0]) || strlen(ad) >= AD_UZUNLUK)
      return FALSE;
   for(i = 0; ad[i] != '\0'; i++)
      if(!isalnum((unsigned char)ad[i]))
         return FALSE;
   return TRUE;
}

static int tampon_bul(const char *ad)
{
   int i;

   for(i = 0; i < tampon_sayisi; i++)
      if(strcmp(tamponlar[i].ad, ad) == 0)
         return i;
   return -1;
}

static int thread_bul(const char *ad)
{
   int i;

   for(i = 0; i < thread_sayisi; i++)
      if(strcmp(threadler[i].ad, ad) == 0)
         return i;
   return -1;
}

/* A[22] */
static int tampon_satiri(char *satir)
{
   char *ac = strchr(satir, '[');
   char *kapa = strchr(satir, ']');
   int boyut;

   if(kapa == NULL || kapa < ac || kapa[1] != '\0')
      return hata("tampon satırı anlaşılamadı", satir);
   *ac = '\0';
   *kapa = '\0';
   boyut = sayi_oku(ac + 1);
   if(!ad_gecerli(satir))
      return hata("geçersiz tampon adı", satir);
   if(boyut == -1)
      return hata("tampon boyutu pozitif bir sayı olmalı", satir);
   if(tampon_bul(satir) != -1)
      return hata("tampon iki kere tanımlanmış", satir);
   if(tampon_sayisi == MAX_TAMPON)
      return hata("çok fazla tampon var", satir);

   strcpy(tamponlar[tampon_sayisi].ad, satir);
   tamponlar[tampon_sayisi].boyut = boyut;
   tampon_sayisi++;
   return 0;
}

/* "A" veya "A+B" yazısını tampon numaralarına çevirir, sayısını döndürür */
static int tampon_listesi(char *metin, int *liste)
{
   char *ikinci = strchr(metin, '+');

   if(ikinci != NULL) {
      *ikinci = '\0';
      ikinci++;
   }
   liste[0] = tampon_bul(metin);
   if(liste[0] == -1)
      return hata("tanımlanmamış tampon", metin);
   if(ikinci == NULL)
      return 1;

   liste[1] = tampon_bul(ikinci);
   if(liste[1] == -1)
      return hata("tanımlanmamış tampon", ikinci);
   if(liste[0] == liste[1])
      return hata("aynı tampon iki kere yazılmış", ikinci);
   return 2;
}

/* P1>A , A>C1 , B>C3>A */
static int baglanti_satiri(char *satir)
{
   thread_bilgi *t;
   char *parca[3] = {NULL, NULL, NULL};
   char *girdi = NULL, *ad, *cikti = NULL;
   char ilk[SATIR_UZUNLUK];
   int adet = 0;
   char *p = satir;

   /* '>' işaretlerinden böl */
   while(p != NULL) {
      if(adet == 3)
         return hata("bağlantıda en fazla iki '>' olabilir", satir);
      parca[adet++] = p;
      p = strchr(p, '>');
      if(p != NULL)
         *p++ = '\0';
   }

   /* Sol taraf tamponsa tüketici, değilse üreticidir */
   strcpy(ilk, parca[0]);
   ilk[strcspn(ilk, "+")] = '\0';
   if(adet == 3) {
      girdi = parca[0];
      ad = parca[1];
      cikti = parca[2];
   }
   else if(tampon_bul(ilk) != -1) {
      girdi = parca[0];
      ad = parca[1];
   }
   else {
      ad = parca[0];
      cikti = parca[1];
   }

   if(!ad_gecerli(ad) || tampon_bul(ad) != -1)
      return hata("geçersiz iş parçacığı adı", ad);
   if(thread_bul(ad) != -1)
      return hata("iş parçacığı iki kere tanımlanmış", ad);
   if(thread_sayisi == MAX_THREAD)
      return hata("çok fazla iş parçacığı var", ad);

   t = &threadler[thread_sayisi];
   strcpy(t->ad, ad);
   t->tur = (girdi == NULL) ? URETICI : TUKETICI;
   t->beklenen = -1;
   if(girdi != NULL) {
      t->girdi_sayisi = tampon_listesi(girdi, t->girdi);
      if(t->girdi_sayisi == -1)
         return -1;
   }
   if(cikti != NULL) {
      t->cikti_sayisi = tampon_listesi(cikti, t->cikti);
      if(t->cikti_sayisi == -1)
         return -1;
   }
   thread_sayisi++;
   return 0;
}

/* t:20 , P1:2 */
static int zaman_satiri(char *satir)
{
   char *iki_nokta = strchr(satir, ':');
   int deger, no;

   *iki_nokta = '\0';
   deger = sayi_oku(iki_nokta + 1);
   if(deger == -1)
      return hata("süre pozitif bir sayı olmalı", satir);
   if(strcmp(satir, "t") == 0) {
      calisma_suresi = deger;
      return 0;
   }
   no = thread_bul(satir);
   if(no == -1)
      return hata("tanımlanmamış iş parçacığı", satir);
   threadler[no].sure = deger;
   return 0;
}

/* Dosya bittikten sonra eksik bir şey kalmış mı diye bakar */
static int eksik_kontrol(void)
{
   int i, j, k, yazan, okuyan;

   if(calisma_suresi == 0) {
      fprintf(stderr, "Yapılandırma hatası: çalışma süresi (t) verilmemiş\n");
      return -1;
   }
   if(thread_sayisi < MIN_THREAD) {
      fprintf(stderr, "Yapılandırma hatası: en az %d iş parçacığı olmalı\n", MIN_THREAD);
      return -1;
   }
   for(i = 0; i < thread_sayisi; i++) {
      if(threadler[i].sure == 0) {
         fprintf(stderr, "Yapılandırma hatası: %s için süre verilmemiş\n", threadler[i].ad);
         return -1;
      }
   }
   for(i = 0; i < tampon_sayisi; i++) {
      yazan = 0;
      okuyan = 0;
      for(j = 0; j < thread_sayisi; j++) {
         for(k = 0; k < threadler[j].cikti_sayisi; k++)
            if(threadler[j].cikti[k] == i)
               yazan++;
         for(k = 0; k < threadler[j].girdi_sayisi; k++)
            if(threadler[j].girdi[k] == i)
               okuyan++;
      }
      if(yazan == 0 || okuyan == 0) {
         fprintf(stderr, "Yapılandırma hatası: %s tamponunun %s yok\n", tamponlar[i].ad,
                 yazan == 0 ? "üreticisi" : "tüketicisi");
         return -1;
      }
   }
   return 0;
}

/* Dosya 3 kere okunuyor: önce tamponlar, sonra bağlantılar, en son süreler.
   Böylece satırların dosyadaki sırası önemli olmuyor. */
int config_oku(const char *dosya_adi)
{
   FILE *f;
   char satir[SATIR_UZUNLUK];
   int gecis, sonuc = 0;

   f = fopen(dosya_adi, "r");
   if(f == NULL) {
      perror(dosya_adi);
      return -1;
   }

   for(gecis = 1; gecis <= 3 && sonuc == 0; gecis++) {
      rewind(f);
      satir_no = 0;
      while(sonuc == 0 && fgets(satir, sizeof(satir), f) != NULL) {
         satir_no++;
         temizle(satir);
         if(satir[0] == '\0') //boş satır veya sadece açıklama
            continue;

         if(strchr(satir, '[') != NULL) {
            if(gecis == 1)
               sonuc = tampon_satiri(satir);
         }
         else if(strchr(satir, '>') != NULL) {
            if(gecis == 2)
               sonuc = baglanti_satiri(satir);
         }
         else if(strchr(satir, ':') != NULL) {
            if(gecis == 3)
               sonuc = zaman_satiri(satir);
         }
         else
            sonuc = hata("satır anlaşılamadı", satir);
      }
   }
   fclose(f);

   if(sonuc != 0)
      return -1;
   return eksik_kontrol();
}
