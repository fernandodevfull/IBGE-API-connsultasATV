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

    printf("Assu-
         1) Ipanguaçu/RN 
          2) Paraú/RN
           3) Itajá/RN
        ");
        printf("Pau dos ferros
             1) Francisco Dantas/RN (IBGE 2403905): 9.38 km \n
 2) São Francisco do Oeste/RN (IBGE 2411908): 12.58 km \n
 3) Rafael Fernandes/RN (IBGE 2410504): 13.21 km \n
 4) Encanto/RN (IBGE 2403301): 16.80 km \n
 5) Portalegre/RN (IBGE 2410207): 17.13 km
 6) Serrinha dos Pintos/RN (IBGE 2413557): 18.87 km
 7) Ereré/CE (IBGE 2304277): 19.31 km
 8) Marcelino Vieira/RN (IBGE 2407302): 19.84 km
 9) Água Nova/RN (IBGE 2400406): 20.94 km
10) Taboleiro Grande/RN (IBGE 2413805): 22.96 km
11) Pilões/RN (IBGE 2410009): 25.26 km
12) Viçosa/RN (IBGE 2414902): 25.88 km
13) Doutor Severiano/RN (IBGE 2403202): 27.07 km
14) Riacho de Santana/RN (IBGE 2410801): 27.31 km
15) Martins/RN (IBGE 2407401): 27.89 km
16) Riacho da Cruz/RN (IBGE 2410702): 28.93 km
17) Antônio Martins/RN (IBGE 2400901): 29.05 km
18) Rodolfo Fernandes/RN (IBGE 2411007): 29.27 km
            ");

            printf("Natal  
                1) Parnamirim/RN (IBGE 2403251): 12.76 km
 2) Extremoz/RN (IBGE 2403608): 15.05 km
 3) São Gonçalo do Amarante/RN (IBGE 2412005): 15.66 km
 4) Macaíba/RN (IBGE 2407104): 27.44 km
 5) Nísia Floresta/RN (IBGE 2408201): 28.47 km
 6) Ceará-Mirim/RN (IBGE 2402600): 29.45 km
                ")

                    printf("Mossoró
                        1) Baraúna/RN (IBGE 2401800): 19.13 km
 2) Governador Dix-Sept Rosado/RN (IBGE 2403509): 19.55 km
 3) Tibau/RN (IBGE 2414002): 20.11 km
 4) Upanema/RN (IBGE 2414309): 20.88 km
 5) Areia Branca/RN (IBGE 2400802): 21.11 km
 6) Grossos/RN (IBGE 2405000): 21.15 km
 7) Apodi/RN (IBGE 2400802): 21.15 km
 8) Caraúbas/RN (IBGE 2402501): 21.15 km
 9) Serra Caiada/RN (IBGE 2410306): 21.15 km");

    printf("Mais vizinhos- Pau dos ferros/rn 18 vizinhos");
    return 0;
}
