/* buffer.h - sınırlı tampon (bounded buffer) */
#ifndef BUFFER_H
#define BUFFER_H

#include <pthread.h>
#include <semaphore.h>
#include "threads.h"

#define MAX_TAMPON 8

/* tampona konulan öğe */
typedef struct {
   int deger;
   double giris;   // tampona girdiği an, tamponda ne kadar beklediğini ölçmek için
} buffer_item;

typedef struct {
   char ad[AD_UZUNLUK];
   int boyut;
   buffer_item *dizi;
   int in;                 // sıradaki ekleme yeri
   int out;                // sıradaki çıkarma yeri
   int count;              // içindeki öğe sayısı

   sem_t empty;            // boş yer sayısı, boyut ile başlar
   sem_t full;             // dolu yer sayısı, 0 ile başlar
   pthread_mutex_t mutex;  // in, out, count ve dizi için

   /* durum_kilidi ile korunuyor */
   int sahip;              // mutex'i tutan thread, yoksa -1
   int oncelikli;          // kilitlenme çözülürken kilidin ayrıldığı thread, yoksa -1
   long kilit_istek;       // mutex kaç kere istendi
   long cekisme;           // kaçında mutex başkasındaydı (kaynak çekişmesi)

   /* tamponun kendi mutex'i ile korunuyor */
   long eklenen, cikarilan;
   long eklenen_toplam, cikarilan_toplam;   // değerlerin toplamı (sağlama için)
   double tamponda_bekleme;                 // öğelerin toplam bekleme süresi (ms)
   int icerdeki;                            // kritik bölgedeki thread sayısı
   long ihlal;                              // kritik bölgede 2 thread görülürse artar
} tampon;

extern tampon tamponlar[MAX_TAMPON];
extern int tampon_sayisi;

int tampon_baslat(tampon *b);
void tampon_sil(tampon *b);
int dolu_mu(tampon *b);
int bos_mu(tampon *b);

/* no numaralı thread'in çıktı tamponlarına ekler / girdi tamponlarından alır */
int insert_item(int no, buffer_item item);
int remove_item(int no, buffer_item *item);

#endif
