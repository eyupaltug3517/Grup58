/* main.c - Üretici / Tüketici projesi
   Kullanım: ./proje <yapılandırma dosyası> [-l log dosyası] [-k]
      -k : kurtarma kapalı, kilitlenme sadece tespit edilir */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <pthread.h>
#include "threads.h"
#include "buffer.h"
#include "config.h"
#include "deadlock.h"
#include "stats.h"
#include "common/utils.h"

#define VARSAYILAN_LOG "proje.log"
#define DURUM_ARALIGI 5   // kaç saniyede bir durum satırı yazılacağı

/* CTRL-C'ye basılırsa hemen çıkmak yerine thread'ler düzgünce bitsin */
void ctrl_c(int sinyal)
{
   (void)sinyal;
   bitti = TRUE;
}

int initializeData(void)
{
   int i;

   for(i = 0; i < tampon_sayisi; i++)
      if(tampon_baslat(&tamponlar[i]) != 0)
         return -1;
   return 0;
}

void yapilandirma_yazdir(const char *dosya_adi)
{
   thread_bilgi *t;
   int i, uretici = 0;

   for(i = 0; i < thread_sayisi; i++)
      if(threadler[i].tur == URETICI)
         uretici++;
   ekran_yaz("Yapılandırma : %s", dosya_adi);
   ekran_yaz("Süre         : %d sn, %d üretici, %d tüketici, kurtarma %s", calisma_suresi,
             uretici, thread_sayisi - uretici, kurtarma ? "açık" : "kapalı");
   for(i = 0; i < tampon_sayisi; i++)
      ekran_yaz("Tampon       : %s[%d]", tamponlar[i].ad, tamponlar[i].boyut);
   for(i = 0; i < thread_sayisi; i++) {
      t = &threadler[i];
      ekran_yaz("%s : %-4s %s%s%s -> %s%s%s (%d ms)",
                t->tur == URETICI ? "Üretici     " : "Tüketici    ", t->ad,
                t->girdi_sayisi > 0 ? tamponlar[t->girdi[0]].ad : "-",
                t->girdi_sayisi > 1 ? "+" : "",
                t->girdi_sayisi > 1 ? tamponlar[t->girdi[1]].ad : "",
                t->cikti_sayisi > 0 ? tamponlar[t->cikti[0]].ad : "-",
                t->cikti_sayisi > 1 ? "+" : "",
                t->cikti_sayisi > 1 ? tamponlar[t->cikti[1]].ad : "", t->sure);
   }
   ekran_yaz("");
}

int main(int argc, char *argv[])
{
   const char *config_adi = NULL, *log_adi = VARSAYILAN_LOG;
   int numara[MAX_THREAD];   // thread'lere parametre olarak giden numaralar
   pthread_t izleyici;
   double sure;
   int i, rc, baslayan = 0;

   /* Parametreleri oku */
   for(i = 1; i < argc; i++) {
      if(strcmp(argv[i], "-k") == 0)
         kurtarma = FALSE;
      else if(strcmp(argv[i], "-l") == 0 && i + 1 < argc)
         log_adi = argv[++i];
      else if(argv[i][0] != '-' && config_adi == NULL)
         config_adi = argv[i];
      else {
         config_adi = NULL;
         break;
      }
   }
   if(config_adi == NULL) {
      fprintf(stderr, "Kullanım: %s <yapılandırma dosyası> [-l log dosyası] [-k]\n", argv[0]);
      return 1;
   }

   if(config_oku(config_adi) != 0)
      return 1;
   if(initializeData() != 0)
      return 1;
   if(log_ac(log_adi) != 0)
      return 1;

   signal(SIGINT, ctrl_c);
   saat_baslat();
   yapilandirma_yazdir(config_adi);

   /* Üretici ve tüketici thread'leri oluştur */
   for(i = 0; i < thread_sayisi; i++) {
      numara[i] = i;
      rc = pthread_create(&threadler[i].tid, NULL,
                          threadler[i].tur == URETICI ? producer : consumer, &numara[i]);
      if(rc != 0) {
         fprintf(stderr, "%s oluşturulamadı: %s\n", threadler[i].ad, strerror(rc));
         bitti = TRUE;
         break;
      }
      baslayan++;
   }
   rc = pthread_create(&izleyici, NULL, deadlock_izleyici, NULL);
   if(rc != 0) {
      fprintf(stderr, "Kilitlenme izleyici oluşturulamadı: %s\n", strerror(rc));
      bitti = TRUE;
   }

   /* Süre dolana kadar bekle, arada durumu yaz */
   for(i = 1; !bitti; i++) {
      while(!bitti && simdiki_ms() < i * 1000.0)
         bekle_ms(10);
      if(i % DURUM_ARALIGI == 0)
         durum_satiri(i);
      if(i >= calisma_suresi)
         bitti = TRUE;
   }

   /* Bütün thread'lerin bitmesini bekle */
   for(i = 0; i < baslayan; i++)
      pthread_join(threadler[i].tid, NULL);
   sure = simdiki_ms();
   if(rc == 0)
      pthread_join(izleyici, NULL);

   ozet_yazdir(sure);

   for(i = 0; i < tampon_sayisi; i++)
      tampon_sil(&tamponlar[i]);
   log_kapat();
   return 0;
}
