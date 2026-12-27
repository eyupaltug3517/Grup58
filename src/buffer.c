/* buffer.c - sınırlı tampon ve senkronizasyon.
   Derste gördüğümüz çözüm: empty + full semaforları ve mutex.
      üretici : wait(empty) -> lock(mutex)   -> ekle   -> unlock -> signal(full)
      tüketici: wait(full)  -> lock(mutex)   -> çıkar  -> unlock -> signal(empty) */
#include <stdio.h>
#include <stdlib.h>
#include "buffer.h"
#include "common/utils.h"

#define DILIM 50            // beklerken kaç ms'de bir bitti/kurban kontrolü yapılacağı
#define KILITLER_ARASI 1    // iki kilit alan thread'in iki kilit arasındaki beklemesi (ms)

tampon tamponlar[MAX_TAMPON];
int tampon_sayisi = 0;

int tampon_baslat(tampon *b)
{
   b->dizi = malloc(b->boyut * sizeof(buffer_item));
   if(b->dizi == NULL) {
      perror("Tampon için yer ayrılamadı");
      return -1;
   }
   b->in = 0;
   b->out = 0;
   b->count = 0;
   b->sahip = -1;
   b->oncelikli = -1;
   sem_init(&b->empty, 0, b->boyut); //başta bütün yerler boş
   sem_init(&b->full, 0, 0);         //başta hiç veri yok
   pthread_mutex_init(&b->mutex, NULL);
   return 0;
}

void tampon_sil(tampon *b)
{
   sem_destroy(&b->empty);
   sem_destroy(&b->full);
   pthread_mutex_destroy(&b->mutex);
   free(b->dizi);
}

/* dolu / boş kontrolleri, mutex alınmışken çağrılır */
int dolu_mu(tampon *b)
{
   return b->count == b->boyut;
}

int bos_mu(tampon *b)
{
   return b->count == 0;
}

/* ---------- semafor ve mutex bekleme ---------- */

/* Tamponda yer (empty) veya veri (full) bekler.
   sem_wait yerine sem_timedwait kullandık, çünkü sem_wait'te takılan thread
   ne sürenin bittiğini ne de kurban seçildiğini görebiliyor. Semafor
   serbest kalınca thread yine hemen uyanır, dilim sadece kontrol içindir. */
static int sem_bekle(int no, int tampon_no, int durum)
{
   tampon *b = &tamponlar[tampon_no];
   sem_t *s = (durum == YER_BEKLIYOR) ? &b->empty : &b->full;
   struct timespec ts;
   int sonuc;

   if(sem_trywait(s) == 0) //beklemeye gerek yok
      return TAMAM;

   log_yaz("%s, %s tamponu %s olduğu için bekliyor", threadler[no].ad, b->ad,
           durum == YER_BEKLIYOR ? "dolu" : "boş");
   bekleme_basla(no, durum, tampon_no);
   while(TRUE) {
      if(bitti) {
         sonuc = SURE_BITTI;
         break;
      }
      if(kurban_mi(no)) {
         sonuc = KURBAN_OLDU;
         break;
      }
      ileri_zaman(&ts, DILIM);
      if(sem_timedwait(s, &ts) == 0) {
         sonuc = TAMAM;
         break;
      }
   }
   bekleme_bitir(no);
   return sonuc;
}

#ifndef KILITSIZ   // "make kilitsiz" ile mutex'siz denemek için
/* Mutex alındıktan sonra çağrılır, thread'i kilidin sahibi olarak kaydeder.
   Kilit başka bir thread'e ayrılmışsa mutex'i geri bırakıp FALSE döndürür. */
static int sahip_ol(int no, tampon *b)
{
   int izin;

   pthread_mutex_lock(&durum_kilidi);
   izin = (b->oncelikli == -1 || b->oncelikli == no);
   if(izin) {
      b->oncelikli = -1;
      b->sahip = no;
   }
   pthread_mutex_unlock(&durum_kilidi);

   if(!izin)
      pthread_mutex_unlock(&b->mutex);
   return izin;
}
#endif

/* Tamponun mutex'ini alır, gerekirse bekler */
static int kilit_al(int no, int tampon_no)
{
#ifndef KILITSIZ
   tampon *b = &tamponlar[tampon_no];
   struct timespec ts;
   int cekisme = FALSE;
   int sonuc = TAMAM;

   if(pthread_mutex_trylock(&b->mutex) != 0 || !sahip_ol(no, b)) { //kilit başkasında
      cekisme = TRUE;
      log_yaz("%s, %s kilidini bekliyor", threadler[no].ad, b->ad);
      bekleme_basla(no, KILIT_BEKLIYOR, tampon_no);
      while(TRUE) {
         if(bitti) {
            sonuc = SURE_BITTI;
            break;
         }
         if(kurban_mi(no)) {
            sonuc = KURBAN_OLDU;
            break;
         }
         ileri_zaman(&ts, DILIM);
         if(pthread_mutex_timedlock(&b->mutex, &ts) == 0) {
            if(sahip_ol(no, b))
               break;
            bekle_ms(1); //kilit başkasına ayrılmış, önce o alsın
         }
      }
      bekleme_bitir(no);
   }

   pthread_mutex_lock(&durum_kilidi);
   b->kilit_istek++;
   if(cekisme)
      b->cekisme++;
   pthread_mutex_unlock(&durum_kilidi);

   if(sonuc == TAMAM)
      log_yaz("%s, %s kilidini aldı", threadler[no].ad, b->ad); //kilitlendi
   return sonuc;
#else
   (void)no;
   (void)tampon_no;
   return TAMAM;
#endif
}

static void kilit_birak(int no, int tampon_no)
{
#ifndef KILITSIZ
   tampon *b = &tamponlar[tampon_no];

   log_yaz("%s, %s kilidini bıraktı", threadler[no].ad, b->ad);
   pthread_mutex_lock(&durum_kilidi);
   b->sahip = -1;
   pthread_mutex_unlock(&durum_kilidi);
   pthread_mutex_unlock(&b->mutex); //kilit açıldı
#else
   (void)no;
   (void)tampon_no;
#endif
}

/* Listedeki tamponların kilitlerini YAZILDIĞI SIRADA alır.
   A+B ve B+A yazan iki thread burada birbirini kilitleyebilir (deney 3).
   Kurban seçilirse elindekileri bırakır, biraz bekleyip baştan dener. */
static int kilitleri_al(int no, int *liste, int sayi)
{
   int i, j, sonuc;

   while(TRUE) {
      sonuc = TAMAM;
      for(i = 0; i < sayi; i++) {
         if(i > 0)
            bekle_ms(KILITLER_ARASI);
         sonuc = kilit_al(no, liste[i]);
         if(sonuc != TAMAM)
            break;
      }
      if(sonuc == TAMAM)
         return TAMAM;

      for(j = i - 1; j >= 0; j--) //alabildiği kilitleri geri ver
         kilit_birak(no, liste[j]);
      if(sonuc == SURE_BITTI)
         return SURE_BITTI;

      threadler[no].geri_cekilme++;
      log_yaz("%s geri çekildi, tekrar deneyecek", threadler[no].ad);
      bekle_ms(1 + no % 5); //hepsi aynı anda tekrar denemesin
   }
}

static void kilitleri_birak(int no, int *liste, int sayi)
{
   int i;

   for(i = sayi - 1; i >= 0; i--) //aldığının tersi sırada
      kilit_birak(no, liste[i]);
}

/* Listedeki bütün tamponlar için semafor bekler. Burada sıra yazılışa göre değil
   tampon numarasına göre, kilitlenme sadece mutex'lerden kaynaklansın diye. */
static int semaforlari_bekle(int no, int *liste, int sayi, int durum)
{
   int alinan[MAX_BAGLANTI];
   int i, b, adet = 0, sonuc;

   for(b = 0; b < tampon_sayisi; b++) {
      for(i = 0; i < sayi; i++) {
         if(liste[i] != b)
            continue;
         sonuc = sem_bekle(no, b, durum);
         if(sonuc != TAMAM) {
            while(adet > 0) { //aldığı semaforları geri ver
               adet--;
               if(durum == YER_BEKLIYOR)
                  sem_post(&tamponlar[alinan[adet]].empty);
               else
                  sem_post(&tamponlar[alinan[adet]].full);
            }
            return sonuc;
         }
         alinan[adet] = b;
         adet++;
      }
   }
   return TAMAM;
}

/* ---------- ekleme ve çıkarma ---------- */

/* Kritik bölgeye giriş/çıkış kontrolü: içeride ikinci bir thread varsa
   karşılıklı dışlama bozulmuş demektir */
static void kritik_giris(tampon *b)
{
   if(b->icerdeki != 0)
      b->ihlal++;
   b->icerdeki++;
}

static void kritik_cikis(tampon *b)
{
   b->icerdeki--;
}

int insert_item(int no, buffer_item item)
{
   thread_bilgi *t = &threadler[no];
   tampon *b;
   int i, sonuc;

   sonuc = semaforlari_bekle(no, t->cikti, t->cikti_sayisi, YER_BEKLIYOR);
   if(sonuc != TAMAM)
      return sonuc;

   if(kilitleri_al(no, t->cikti, t->cikti_sayisi) != TAMAM) {
      for(i = 0; i < t->cikti_sayisi; i++)
         sem_post(&tamponlar[t->cikti[i]].empty); //ayırdığı yeri geri ver
      return SURE_BITTI;
   }

   /* --- kritik bölge --- */
   for(i = 0; i < t->cikti_sayisi; i++) {
      b = &tamponlar[t->cikti[i]];
      kritik_giris(b);
      if(dolu_mu(b)) //semafor doğru çalışıyorsa buraya hiç girmez
         b->ihlal++;
      item.giris = simdiki_ms();
      b->dizi[b->in] = item;
      b->in = (b->in + 1) % b->boyut;
      b->count++;
      b->eklenen++;
      b->eklenen_toplam += item.deger;
      log_yaz("%s, %s tamponuna %d ekledi (%d/%d)", t->ad, b->ad,
              item.deger, b->count, b->boyut);
      kritik_cikis(b);
   }
   /* --- kritik bölge sonu --- */

   kilitleri_birak(no, t->cikti, t->cikti_sayisi);
   for(i = 0; i < t->cikti_sayisi; i++)
      sem_post(&tamponlar[t->cikti[i]].full); //veri var sinyali
   t->uretilen += t->cikti_sayisi;
   return TAMAM;
}

/* İki tampondan alıyorsa değerleri toplayıp tek öğe olarak döndürür */
int remove_item(int no, buffer_item *item)
{
   thread_bilgi *t = &threadler[no];
   tampon *b;
   buffer_item alinan;
   int i, sonuc;

   sonuc = semaforlari_bekle(no, t->girdi, t->girdi_sayisi, VERI_BEKLIYOR);
   if(sonuc != TAMAM)
      return sonuc;

   if(kilitleri_al(no, t->girdi, t->girdi_sayisi) != TAMAM) {
      for(i = 0; i < t->girdi_sayisi; i++)
         sem_post(&tamponlar[t->girdi[i]].full); //almaktan vazgeçti
      return SURE_BITTI;
   }

   /* --- kritik bölge --- */
   item->deger = 0;
   for(i = 0; i < t->girdi_sayisi; i++) {
      b = &tamponlar[t->girdi[i]];
      kritik_giris(b);
      if(bos_mu(b))
         b->ihlal++;
      alinan = b->dizi[b->out];
      b->out = (b->out + 1) % b->boyut;
      b->count--;
      b->cikarilan++;
      b->cikarilan_toplam += alinan.deger;
      b->tamponda_bekleme += simdiki_ms() - alinan.giris;
      item->deger += alinan.deger;
      log_yaz("%s, %s tamponundan %d aldı (%d/%d)", t->ad, b->ad,
              alinan.deger, b->count, b->boyut);
      kritik_cikis(b);
   }
   /* --- kritik bölge sonu --- */

   kilitleri_birak(no, t->girdi, t->girdi_sayisi);
   for(i = 0; i < t->girdi_sayisi; i++)
      sem_post(&tamponlar[t->girdi[i]].empty); //yer açıldı sinyali
   t->tuketilen += t->girdi_sayisi;
   return TAMAM;
}
