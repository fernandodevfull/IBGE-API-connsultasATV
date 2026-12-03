#ifndef DADOS_IBGE_H
#define DADOS_IBGE_H
#define MAX_NOME 64

typedef struct {
    int    codigo;         
    char   nome[MAX_NOME];
    char   uf[3];           
    double lat, lon;       
} Cidade;


int dadosBuscarCidade(int codigo, Cidade *saida);
int dadosCarregarUFs(const int *ufs, int nUF, Cidade *vetor, int max, int processos);

#endif
