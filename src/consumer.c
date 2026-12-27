/* consumer.c - tüketici iş parçacığı.
   Çıktı tamponu varsa (B>C3>A gibi) aldığı veriyi işleyip oraya ekler. */
#include "threads.h"
#include "buffer.h"
#include "common/utils.h"

/* Consumer Thread */
void *consumer(void *param)
{
   int no = *(int*)param;
   thread_bilgi *t = &threadler[no];
   buffer_item item;
   int sonuc;

   log_yaz("Tüketici %s başladı (her öğe %d ms)", t->ad, t->sure);

   while(!bitti) {
      sonuc = remove_item(no, &item);
      if(sonuc != TAMAM) //süre bitti ya da kurban oldu, elinde veri yok
         continue;

      bekle_ms(t->sure); //hesaplama yapıyormuş gibi bekle
      log_yaz("%s %d tüketti", t->ad, item.deger);

      if(t->cikti_sayisi > 0) {
         sonuc = insert_item(no, item);
         if(sonuc == KURBAN_OLDU) {
            t->atilan++;
            log_yaz("%s kurban seçildi, %d değerini attı", t->ad, item.deger);
         }
      }
   }

   log_yaz("Tüketici %s bitti", t->ad);
   return NULL;
}
