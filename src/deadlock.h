/* deadlock.h - kilitlenme tespiti */
#ifndef DEADLOCK_H
#define DEADLOCK_H

#include <stdatomic.h>

#define TESPIT_ARALIGI 200   // bekleme grafı kaç ms'de bir kontrol edilecek
#define UZUN_BEKLEME 1000    // bundan uzun bloke kalan thread loga yazılır (ms)

typedef struct {
   atomic_long sayi;       // tespit edilen kilitlenme sayısı
   long mutex_kaynakli;    // mutex'ler yüzünden (dairesel kilit bekleme)
   long tampon_kaynakli;   // dolu/boş tamponlar yüzünden
   double ilk;             // ilk kilitlenmenin oluştuğu an (ms)
   double gecikme_toplam;  // oluşma ile tespit arasındaki süreler toplamı (ms)
} deadlock_istatistik;

extern deadlock_istatistik kilitlenme;
extern int kurtarma;       // 1 ise kilitlenme kurban seçilerek çözülür

void *deadlock_izleyici(void *param);

#endif
