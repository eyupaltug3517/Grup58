/* utils.c - zaman ve loglama için ortak yardımcı fonksiyonlar */
#include <stdio.h>
#include <stdarg.h>
#include <unistd.h>
#include "utils.h"

#define SATIR_UZUNLUK 512

static struct timespec baslangic;  // programın sıfır anı
static FILE *log_dosyasi = NULL;

void saat_baslat(void)
{
   clock_gettime(CLOCK_MONOTONIC, &baslangic);
}

double simdiki_ms(void)
{
   struct timespec ts;

   clock_gettime(CLOCK_MONOTONIC, &ts);
   return (ts.tv_sec - baslangic.tv_sec) * 1000.0
        + (ts.tv_nsec - baslangic.tv_nsec) / 1000000.0;
}

void bekle_ms(int ms)
{
   usleep(ms * 1000);
}

/* sem_timedwait ve pthread_mutex_timedlock mutlak zaman istiyor,
   o yüzden şimdiki zamanın üzerine ms ekliyoruz */
void ileri_zaman(struct timespec *ts, int ms)
{
   clock_gettime(CLOCK_REALTIME, ts);
   ts->tv_sec += ms / 1000;
   ts->tv_nsec += (ms % 1000) * 1000000L;
   if(ts->tv_nsec >= 1000000000L) {
      ts->tv_sec++;
      ts->tv_nsec -= 1000000000L;
   }
}

int log_ac(const char *dosya_adi)
{
   log_dosyasi = fopen(dosya_adi, "w");
   if(log_dosyasi == NULL) {
      perror("Log dosyası açılamadı");
      return -1;
   }
   return 0;
}

/* Satır önce yerel diziye hazırlanıp tek fprintf ile yazılıyor.
   fprintf kendi içinde dosyayı kilitlediği için satırlar birbirine karışmaz,
   ayrıca bir mutex kullanmaya gerek yok. */
void log_yaz(const char *bicim, ...)
{
   char satir[SATIR_UZUNLUK];
   va_list arg;

   if(log_dosyasi == NULL)
      return;

   va_start(arg, bicim);
   vsnprintf(satir, sizeof(satir), bicim, arg);
   va_end(arg);

   fprintf(log_dosyasi, "[%10.3f ms] %s\n", simdiki_ms(), satir);
}

void ekran_yaz(const char *bicim, ...)
{
   char satir[SATIR_UZUNLUK];
   va_list arg;

   va_start(arg, bicim);
   vsnprintf(satir, sizeof(satir), bicim, arg);
   va_end(arg);

   printf("%s\n", satir);
   fflush(stdout);
   if(log_dosyasi != NULL)
      fprintf(log_dosyasi, "[%10.3f ms] %s\n", simdiki_ms(), satir);
}

void log_kapat(void)
{
   if(log_dosyasi != NULL)
      fclose(log_dosyasi);
   log_dosyasi = NULL;
}
