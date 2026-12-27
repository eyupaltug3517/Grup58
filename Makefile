# İşletim Sistemleri dönem projesi
#   make            projeyi derler (./proje)
#   make run        örnek yapılandırmayı çalıştırır
#   make deneyler   5 deneyi sırayla çalıştırır, çıktılar cikti/ klasörüne yazılır
#   make kilitsiz   mutex'leri kapatılmış hali (yarış durumunu göstermek için)
#   make clean      derleme çıktılarını siler

CC = gcc
CFLAGS = -std=gnu11 -Wall -Wextra -O2 -pthread -Isrc
SRC = $(wildcard src/*.c) $(wildcard src/common/*.c)
HDR = $(wildcard src/*.h) $(wildcard src/common/*.h)
OBJ = $(SRC:.c=.o)

all: proje

proje: $(OBJ)
	$(CC) $(CFLAGS) -o $@ $(OBJ)

%.o: %.c $(HDR)
	$(CC) $(CFLAGS) -c -o $@ $<

kilitsiz: $(SRC) $(HDR)
	$(CC) $(CFLAGS) -DKILITSIZ -o proje_kilitsiz $(SRC)

run: proje
	./proje config/ornek.conf

deneyler: proje
	mkdir -p cikti
	for i in 1 2 3 4 5; do \
	   ./proje config/deney$$i.conf -l cikti/deney$$i.log | tee cikti/deney$$i.txt; \
	done

clean:
	rm -f $(OBJ) proje proje_kilitsiz proje.log

.PHONY: all run deneyler kilitsiz clean
