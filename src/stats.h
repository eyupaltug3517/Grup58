/* stats.h - çalışma sonundaki performans özeti */
#ifndef STATS_H
#define STATS_H

void durum_satiri(int saniye);      // çalışırken tamponların doluluğu
void ozet_yazdir(double sure_ms);   // bütün thread'ler bittikten sonra çağrılır

#endif
