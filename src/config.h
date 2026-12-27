/* config.h - yapılandırma dosyası ayrıştırıcısı */
#ifndef CONFIG_H
#define CONFIG_H

extern int calisma_suresi;   // t değeri (sn)

/* Dosyayı okuyup tamponlar ve threadler dizilerini doldurur.
   Hata varsa satır numarasıyla birlikte yazdırır ve -1 döndürür. */
int config_oku(const char *dosya_adi);

#endif
