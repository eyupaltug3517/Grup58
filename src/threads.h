/* threads.h - iş parçacığı bilgileri ve bekleme durumları */
#ifndef THREADS_H
#define THREADS_H

#include <pthread.h>
#include <stdatomic.h>

#define TRUE 1
#define FALSE 0

#define MAX_THREAD 64
#define MAX_BAGLANTI 2     // bir thread en fazla 2 tampondan alır / 2 tampona yazar
#define AD_UZUNLUK 16

/* thread türleri */
#define URETICI 0
#define TUKETICI 1

/* thread durumları */
#define CALISIYOR 0
#define KILIT_BEKLIYOR 1   // tamponun mutex'ini bekliyor
#define YER_BEKLIYOR 2     // tampon dolu, boş yer bekliyor (empty semaforu)
#define VERI_BEKLIYOR 3    // tampon boş, veri bekliyor (full semaforu)
#define DURUM_SAYISI 4

/* bekleyen fonksiyonların dönüş değerleri */
#define TAMAM 0
#define SURE_BITTI -1      // çalışma süresi doldu
#define KURBAN_OLDU -2     // kilitlenmeyi çözmek için bu thread seçildi

typedef struct {
   /* yapılandırma dosyasından gelenler */
   char ad[AD_UZUNLUK];
   int tur;
   int girdi[MAX_BAGLANTI];   // veri alınan tamponların numaraları
   int girdi_sayisi;
   int cikti[MAX_BAGLANTI];   // veri yazılan tamponların numaraları
   int cikti_sayisi;
   int sure;                  // üretme aralığı veya tüketme süresi (ms)

   pthread_t tid;

   /* anlık durum: durum_kilidi ile korunuyor */
   int durum;
   int beklenen;              // beklediği tamponun numarası
   long bekleme_no;           // her yeni beklemede bir artar
   double bekleme_basi;       // beklemenin başladığı an (ms)
   int kurban;

   /* sayaçlar: sadece thread'in kendisi yazar, main join'den sonra okur */
   long uretilen;
   long tuketilen;
   long atilan;               // kurban olunca çöpe giden öğeler
   long geri_cekilme;         // kurban olunca kilitleri bırakma sayısı
   long bekleme_sayisi[DURUM_SAYISI];
   double bekleme_suresi[DURUM_SAYISI];
} thread_bilgi;

extern thread_bilgi threadler[MAX_THREAD];
extern int thread_sayisi;

extern atomic_int bitti;               // süre dolunca 1 olur
extern pthread_mutex_t durum_kilidi;   // durum, beklenen, sahip... alanları için

/* bekleme öncesi ve sonrası durum kaydı (threads.c) */
void bekleme_basla(int no, int durum, int tampon_no);
void bekleme_bitir(int no);
int kurban_mi(int no);

void *producer(void *param); // producer.c
void *consumer(void *param); // consumer.c

#endif
