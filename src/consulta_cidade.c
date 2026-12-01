#include <errno.h>
#include <stdio.h>
#include <stdlib.h>

#include "dados_ibge.h"

int main(int argc, char **argv)
{
    char *fim;
    long codigo;
    Cidade cidade;

    if (argc != 2) {
        fprintf(stderr, "Uso: %s <codigo_ibge_de_sete_digitos>\n", argv[0]);
        return 1;
    }

    errno = 0;
    codigo = strtol(argv[1], &fim, 10);
    if (errno != 0 || *argv[1] == '\0' || *fim != '\0' ||
        codigo < 1000000 || codigo > 9999999) {
        fprintf(stderr, "Código IBGE inválido: use exatamente sete dígitos.\n");
        return 1;
    }

    if (!dadosBuscarCidade((int)codigo, &cidade)) {
        fprintf(stderr, "Não foi possível encontrar o município com código %ld.\n",
                codigo);
        return 1;
    }

    printf("Código: %d\n", cidade.codigo);
    printf("Município: %s\n", cidade.nome);
    printf("UF: %s\n", cidade.uf);
    printf("Latitude: %.7f\n", cidade.lat);
    printf("Longitude: %.7f\n", cidade.lon);
    return 0;
}
