/* utils.h - zaman ve loglama için ortak yardımcı fonksiyonlar */
#ifndef UTILS_H
#define UTILS_H

#include <time.h>

/* Zaman fonksiyonları */
void saat_baslat(void);      // programın sıfır anını belirler
double simdiki_ms(void);     // sıfır anından beri geçen süre (ms)
void bekle_ms(int ms);       // usleep'in ms ile çalışan hali
void ileri_zaman(struct timespec *ts, int ms); // şu an + ms (timedwait için)

/* Loglama fonksiyonları */
int log_ac(const char *dosya_adi);
void log_yaz(const char *bicim, ...);    // sadece log dosyasına yazar
void ekran_yaz(const char *bicim, ...);  // hem ekrana hem log dosyasına yazar
void log_kapat(void);

#endif
