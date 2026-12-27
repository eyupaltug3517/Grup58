/* producer.c - üretici iş parçacığı */
#include <stdlib.h>
#include "threads.h"
#include "buffer.h"
#include "common/utils.h"

/* Producer Thread */
void *producer(void *param)
{
   int no = *(int*)param;
   thread_bilgi *t = &threadler[no];
   unsigned int tohum = no + 1;   // rand() ortak olduğu için her thread'e ayrı tohum
   buffer_item item;
   int sonuc;

   log_yaz("Üretici %s başladı (her %d ms'de bir)", t->ad, t->sure);

   while(!bitti) {
      bekle_ms(t->sure); //üretim aralığı
      if(bitti)
         break;

      item.deger = rand_r(&tohum) % 1000;
      log_yaz("%s %d üretti", t->ad, item.deger);

      sonuc = insert_item(no, item);
      if(sonuc == KURBAN_OLDU) {
         t->atilan++;
         log_yaz("%s kurban seçildi, %d değerini attı", t->ad, item.deger);
      }
   }

   log_yaz("Üretici %s bitti", t->ad);
   return NULL;
}
