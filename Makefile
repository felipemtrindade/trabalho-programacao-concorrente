CC = gcc
CFLAGS = -Wall -Wextra -pthread
LDFLAGS = -pthread -lncurses

SRC_A = src/mapa.c src/veiculo.c
SRC_B = src/stats.c src/config.c src/gerador.c src/interface.c src/main.c
STUB_A = tests/stub_a.c

CENARIO ?= cenarios/medio.cfg

.PHONY: all clean run tsan stub

all: simulador

simulador: $(SRC_A) $(SRC_B) src/common.h
	$(CC) $(CFLAGS) $(SRC_A) $(SRC_B) -o simulador $(LDFLAGS)

stub: $(STUB_A) $(SRC_B) src/common.h
	$(CC) $(CFLAGS) $(STUB_A) $(SRC_B) -o simulador_stub $(LDFLAGS)

tsan: $(SRC_A) $(SRC_B) src/common.h
	$(CC) $(CFLAGS) -fsanitize=thread -g $(SRC_A) $(SRC_B) -o simulador_tsan $(LDFLAGS)

run: simulador
	./simulador $(CENARIO)

clean:
	rm -f simulador simulador_stub simulador_tsan
