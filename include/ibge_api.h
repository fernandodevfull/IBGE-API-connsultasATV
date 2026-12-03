#ifndef IBGE_API_H
#define IBGE_API_H

#define IBGE_NOME_TAMANHO 128
#define IBGE_SIGLA_UF_TAMANHO 3

typedef struct {
    int codigo;
    char nome[IBGE_NOME_TAMANHO];
    char microrregiao[IBGE_NOME_TAMANHO];
    char mesorregiao[IBGE_NOME_TAMANHO];
    char uf[IBGE_SIGLA_UF_TAMANHO];
    char regiao[IBGE_NOME_TAMANHO];
    double latitude;
    double longitude;
} Municipio;

typedef enum {
    IBGE_OK = 0,
    IBGE_ERRO_ARGUMENTO,
    IBGE_ERRO_CONEXAO,
    IBGE_ERRO_RESPOSTA,
    IBGE_ERRO_GPS,
    IBGE_ERRO_CALLBACK
} IbgeStatus;


typedef int (*IbgeMunicipioCallback)(int codigo, const char *nome, void *contexto);
IbgeStatus ibgeBuscarMunicipio(int codigo, Municipio *municipio);

 
IbgeStatus ibgeListarMunicipios(IbgeMunicipioCallback callback, void *contexto);


const char *ibgeStatusMensagem(IbgeStatus status);

#endif
