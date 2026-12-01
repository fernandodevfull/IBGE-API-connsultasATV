#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ibge_api.h"

int main(void)
{
    char entrada[64];
    char *fim;
    long codigo;
    Municipio municipio;

    printf("Digite o código IBGE do município: ");
    fflush(stdout);
    if (!fgets(entrada, sizeof entrada, stdin)) {
        fprintf(stderr, "Não foi possível ler o código.\n");
        return 1;
    }

    entrada[strcspn(entrada, "\r\n")] = '\0';
    errno = 0;
    codigo = strtol(entrada, &fim, 10);
    if (errno != 0 || entrada[0] == '\0' || *fim != '\0' ||
        codigo < 1000000 || codigo > 9999999) {
        fprintf(stderr, "Código IBGE inválido: informe exatamente sete dígitos.\n");
        return 1;
    }

    IbgeStatus status = ibgeBuscarMunicipio((int)codigo, &municipio);
    if (status != IBGE_OK) {
        fprintf(stderr, "Falha ao consultar o município: %s\n", ibgeStatusMensagem(status));
        return 1;
    }

    printf("Município: %s\n", municipio.nome);
    printf("Código: %d\n", municipio.codigo);
    printf("Latitude: %.7f\n", municipio.latitude);
    printf("Longitude: %.7f\n", municipio.longitude);
    return 0;
}
