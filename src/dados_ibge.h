#ifndef DADOS_IBGE_H
#define DADOS_IBGE_H

#define MAX_NOME 64

/* Um município = um vértice do grafo. Copia da struct Municipio (ibge_api.h) os
 * campos que a atividade usa: codigo, nome, latitude e longitude, mais a sigla da UF. */
typedef struct {
    int    codigo;          /* código IBGE de 7 dígitos */
    char   nome[MAX_NOME];
    char   uf[3];           /* sigla, por exemplo "RN" */
    double lat, lon;        /* centro da caixa envolvente da malha municipal, em graus */
} Cidade;

/* Busca UM município pelo código IBGE (cache primeiro; se faltar, ibgeBuscarMunicipio).
 * Devolve 1 se conseguiu, 0 se falhou. */
int dadosBuscarCidade(int codigo, Cidade *saida);

/* Carrega TODOS os municípios das UFs pedidas (código numérico da UF: 24 = RN, 25 = PB...).
 * Copia no máximo 'max' cidades para 'vetor', ordenadas pelo código IBGE, e devolve a
 * quantidade. 'processos' é quantos processos usar para consultar a API (1 = sequencial).
 * Se algo falhar de forma definitiva, imprime o motivo e encerra o programa. */
int dadosCarregarUFs(const int *ufs, int nUF, Cidade *vetor, int max, int processos);

#endif
