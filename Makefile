# Makefile - compila os programas da atividade (rode "make" na raiz do projeto).
#
# Estrutura esperada (a mesma sugerida no COMO_USAR.md da biblioteca):
#   include/ibge_api.h    lib/libibge.so    src/*.c e src/*.h    build/ (criada pelo make)
#
#   make          compila build/grafos (questões 1, 2, 3, 5, 6, 7) e build/q8 (questão 8)
#   make clean    apaga a pasta build

CC     = gcc
CFLAGS = -std=c11 -Wall -Wextra -Wpedantic -O2 -Iinclude
RPATH  = -Wl,-rpath,'$$ORIGIN/../lib'

all: build/grafos build/q8 sample/consulta_cidade

build/grafos: src/grafos_municipios.c src/dados_ibge.c src/dados_ibge.h include/ibge_api.h
	@mkdir -p build
	$(CC) $(CFLAGS) src/grafos_municipios.c src/dados_ibge.c -Llib -libge $(RPATH) -lm -o $@

build/q8: src/q8_caixeiro.c include/ibge_api.h lib/libibge.so
	@mkdir -p build
	$(CC) $(CFLAGS) src/q8_caixeiro.c -Llib -libge $(RPATH) -lm -o $@

sample/consulta_cidade: src/consulta_cidade.c src/dados_ibge.c src/dados_ibge.h include/ibge_api.h
	@mkdir -p sample
	$(CC) $(CFLAGS) src/consulta_cidade.c src/dados_ibge.c -Llib -libge $(RPATH) -lm -o $@

clean:
	rm -rf build
	rm -f sample/consulta_cidade

.PHONY: all clean
