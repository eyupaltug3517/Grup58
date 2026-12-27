/* threads.c - thread'lerin "kim neyi bekliyor" kaydı.
   Kilitlenme tespiti bekleme grafını buradaki bilgilerden çıkarıyor. */
#include "threads.h"
#include "common/utils.h"

thread_bilgi threadler[MAX_THREAD];
int thread_sayisi = 0;

atomic_int bitti = 0;
pthread_mutex_t durum_kilidi = PTHREAD_MUTEX_INITIALIZER;

/* Thread bloke olmadan hemen önce çağrılır */
void bekleme_basla(int no, int durum, int tampon_no)
{
   pthread_mutex_lock(&durum_kilidi);
   threadler[no].durum = durum;
   threadler[no].beklenen = tampon_no;
   threadler[no].bekleme_no++;
   threadler[no].bekleme_basi = simdiki_ms();
   pthread_mutex_unlock(&durum_kilidi);
}

/* Bekleme bitince çağrılır, geçen süreyi ilgili sayaca ekler */
void bekleme_bitir(int no)
{
   thread_bilgi *t = &threadler[no];
   int durum;

   pthread_mutex_lock(&durum_kilidi);
   durum = t->durum;
   t->bekleme_sayisi[durum]++;
   t->bekleme_suresi[durum] += simdiki_ms() - t->bekleme_basi;
   t->durum = CALISIYOR;
   t->beklenen = -1;
   t->kurban = FALSE; //geç kalan kurban işareti sonraki beklemeye taşınmasın
   pthread_mutex_unlock(&durum_kilidi);
}

int kurban_mi(int no)
{
   int sonuc;

   pthread_mutex_lock(&durum_kilidi);
   sonuc = threadler[no].kurban;
   pthread_mutex_unlock(&durum_kilidi);
   return sonuc;
}
