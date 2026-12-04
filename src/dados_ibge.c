#define _POSIX_C_SOURCE 200809L   /* fork, waitpid, sleep, _exit com -std=c11 */

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include "dados_ibge.h"
#include "ibge_api.h"

#define ARQUIVO_CACHE  "cache_municipios.csv"
#define ARQUIVO_LISTA  "cache_lista.csv"
#define TENTATIVAS     3        
#define MAX_PROCESSOS  16
#define MAX_FALHAS_SEGUIDAS 3    


static void copiarTexto(char *dest, size_t tam, const char *orig) 
{
    size_t n = strlen(orig);
    if (n >= tam) n = tam - 1;
    memcpy(dest, orig, n);
    dest[n] = '\0';
}

static int compararCodigo(const void *a, const void *b)
{
    int x = ((const Cidade *)a)->codigo, y = ((const Cidade *)b)->codigo;
    return (x > y) - (x < y);
}

 // Cache em memória (vetor ordenado por código) 

static Cidade *cache = NULL;
static int nCache = 0, capCache = 0;

static Cidade *procurarNoCache(int codigo)
{
    Cidade chave;
    if (nCache == 0) return NULL;                     // cache vazio: não há o que buscar 
    chave.codigo = codigo;
    return bsearch(&chave, cache, nCache, sizeof(Cidade), compararCodigo);
}

/* Lê "codigo;nome;uf;lat;lon". Devolve 0 se a linha estiver quebrada. */
static int lerLinhaCache(char *linha, Cidade *c)
{
    char *campo[5];
    char *fim;
    char *p = linha;
    int n = 0;

    while (n < 5) {
        campo[n++] = p;
        p = strchr(p, ';');
        if (!p) break;
        *p++ = '\0';
    }
    if (n < 5) return 0;
    campo[4][strcspn(campo[4], "\r\n")] = '\0';

    c->codigo = (int)strtol(campo[0], &fim, 10);
    if (*fim != '\0' || c->codigo <= 0) return 0;
    copiarTexto(c->nome, sizeof c->nome, campo[1]);
    copiarTexto(c->uf, sizeof c->uf, campo[2]);
    c->lat = strtod(campo[3], &fim);
    if (*fim != '\0') return 0;
    c->lon = strtod(campo[4], &fim);
    if (*fim != '\0') return 0;
    return 1;
}

/* (Re)lê o arquivo de cache inteiro. Chamada de novo depois que os filhos terminam. */
static void lerCache(void)
{
    char linha[512];
    FILE *f;

    free(cache);
    cache = NULL;
    nCache = capCache = 0;

    f = fopen(ARQUIVO_CACHE, "r");
    if (!f) return;                                   
    while (fgets(linha, sizeof linha, f)) {
        Cidade c;
        if (!lerLinhaCache(linha, &c)) continue;      
        if (nCache == capCache) {
            capCache = capCache ? capCache * 2 : 256;
            cache = realloc(cache, capCache * sizeof(Cidade));
            if (!cache) { fprintf(stderr, "Sem memória\n"); exit(1); }
        }
        cache[nCache++] = c;
    }
    fclose(f);

    if (nCache == 0) return;                          
    qsort(cache, nCache, sizeof(Cidade), compararCodigo);
    int w = 0;                                       
    for (int i = 0; i < nCache; i++)
        if (w == 0 || cache[i].codigo != cache[w - 1].codigo) cache[w++] = cache[i];
    nCache = w;
}

static void guardarNoCache(const Cidade *c)
{
    FILE *f = fopen(ARQUIVO_CACHE, "a");
    if (!f) { perror(ARQUIVO_CACHE); return; }
    fprintf(f, "%d;%s;%s;%.7f;%.7f\n", c->codigo, c->nome, c->uf, c->lat, c->lon);
    fclose(f);
}


 //Consulta à biblioteca IBGE


static int consultarBiblioteca(int codigo, Cidade *c)
{
    Municipio m;
    IbgeStatus st = IBGE_ERRO_CONEXAO;

    for (int t = 1; t <= TENTATIVAS; t++) {
        st = ibgeBuscarMunicipio(codigo, &m);
        if (st == IBGE_OK || st == IBGE_ERRO_ARGUMENTO) break;   
        if (t < TENTATIVAS) sleep(1);
    }
    if (st != IBGE_OK) {
        fprintf(stderr, "Falha ao consultar o município %d: %s\n", codigo, ibgeStatusMensagem(st));
        return 0;
    }
    c->codigo = codigo;
    copiarTexto(c->nome, sizeof c->nome, m.nome);
    copiarTexto(c->uf, sizeof c->uf, m.uf);
    c->lat = m.latitude;
    c->lon = m.longitude;
    return 1;
}

// Lista de códigos 
typedef struct { int *codigos; int n, cap; } Lista;

static void adicionarCodigo(Lista *l, int codigo)
{
    if (l->n == l->cap) {
        l->cap = l->cap ? l->cap * 2 : 256;
        l->codigos = realloc(l->codigos, l->cap * sizeof(int));
        if (!l->codigos) { fprintf(stderr, "Sem memória\n"); exit(1); }
    }
    l->codigos[l->n++] = codigo;
}


static int coletar(int codigo, const char *nome, void *contexto)
{
    (void)nome;
    adicionarCodigo(contexto, codigo);
    return 1;                                        
}

// Lê a lista salva numa execução anterior
static int lerListaCache(Lista *l)
{
    char linha[64];
    FILE *f = fopen(ARQUIVO_LISTA, "r");
    if (!f) return 0;
    while (fgets(linha, sizeof linha, f)) {
        int codigo = atoi(linha);
        if (codigo > 0) adicionarCodigo(l, codigo);
    }
    fclose(f);
    return l->n > 0;
}

// Grava num arquivo temporário e só então renomeia: o arquivo final nunca fica pela metade. 
static void guardarLista(const Lista *l)
{
    FILE *f = fopen(ARQUIVO_LISTA ".tmp", "w");
    if (!f) return;
    for (int i = 0; i < l->n; i++) fprintf(f, "%d\n", l->codigos[i]);
    if (fclose(f) == 0) rename(ARQUIVO_LISTA ".tmp", ARQUIVO_LISTA);
}


static int listarCodigos(const int *ufs, int nUF, int **saida)
{
    Lista l = { NULL, 0, 0 };
    int *sel, n = 0;

    if (!lerListaCache(&l)) {
        IbgeStatus st = IBGE_ERRO_CONEXAO;
        for (int t = 1; t <= TENTATIVAS; t++) {
            l.n = 0;                                  
            st = ibgeListarMunicipios(coletar, &l);
            if (st == IBGE_OK) break;
            if (t < TENTATIVAS) sleep(1);
        }
        if (st != IBGE_OK) {
            fprintf(stderr, "Não consegui listar os municípios: %s\n", ibgeStatusMensagem(st));
            exit(1);
        }
        guardarLista(&l);
    }

    sel = malloc((l.n + 1) * sizeof(int));
    if (!sel) { fprintf(stderr, "Sem memória\n"); exit(1); }
    for (int i = 0; i < l.n; i++) {                  
        int uf = l.codigos[i] / 100000;
        for (int j = 0; j < nUF; j++)
            if (ufs[j] == uf) { sel[n++] = l.codigos[i]; break; }
    }
    free(l.codigos);
    if (n == 0) {
        fprintf(stderr, "A lista de municípios não tem nenhum das UFs pedidas.\n");
        exit(1);
    }
    *saida = sel;
    return n;
}


static int baixarFatia(const int *codigos, int n, int inicio, int passo)
{
    int falhas = 0, seguidas = 0, feitos = 0;
    int total = (n - inicio + passo - 1) / passo;     

    for (int i = inicio; i < n; i += passo) {
        Cidade c;
        if (consultarBiblioteca(codigos[i], &c)) {
            guardarNoCache(&c);
            seguidas = 0;
        } else {
            falhas++;
            if (++seguidas >= MAX_FALHAS_SEGUIDAS) {
                fprintf(stderr, "  [processo %d] %d falhas seguidas: a internet (ou o curl) parece "
                                "fora do ar. Interrompendo.\n", inicio + 1, seguidas);
                return falhas;
            }
        }
        feitos++;
        if (feitos % 25 == 0 || feitos == total)
            fprintf(stderr, "  [processo %d] %d/%d\n", inicio + 1, feitos, total);
    }
    return falhas;
}


static int baixar(const int *codigos, int n, int processos)
{
    pid_t filhos[MAX_PROCESSOS];
    int lancados = 0, ok = 1;

    if (processos < 1) processos = 1;
    if (processos > MAX_PROCESSOS) processos = MAX_PROCESSOS;
    if (processos > n) processos = n;

    if (processos == 1) return baixarFatia(codigos, n, 0, 1) == 0;

    fflush(NULL);                                     
    for (int k = 0; k < processos; k++) {
        pid_t pid = fork();
        if (pid < 0) { perror("fork"); ok = 0; break; }
        if (pid == 0)                                
            _exit(baixarFatia(codigos, n, k, processos) == 0 ? 0 : 1);
        filhos[lancados++] = pid;
    }
    for (int k = 0; k < lancados; k++) {             
        int status = 0;
        pid_t r;
        do { r = waitpid(filhos[k], &status, 0); } while (r < 0 && errno == EINTR);
        if (r < 0 || !WIFEXITED(status) || WEXITSTATUS(status) != 0) ok = 0;
    }
    return ok;
}



int dadosBuscarCidade(int codigo, Cidade *saida)
{
    const Cidade *c;

    lerCache();
    c = procurarNoCache(codigo);
    if (c) { *saida = *c; return 1; }

    if (!consultarBiblioteca(codigo, saida)) return 0;
    guardarNoCache(saida);
    return 1;
}

int dadosCarregarUFs(const int *ufs, int nUF, Cidade *vetor, int max, int processos)
{
    int *codigos = NULL;
    int total = listarCodigos(ufs, nUF, &codigos);
    int *faltam = malloc(total * sizeof(int));
    int nFaltam = 0, n = 0;

    if (!faltam) { fprintf(stderr, "Sem memória\n"); exit(1); }
    if (total > max) {
        fprintf(stderr, "A API devolveu %d municípios, mas o vetor só comporta %d.\n", total, max);
        exit(1);
    }

    lerCache();
    for (int i = 0; i < total; i++)                   
        if (!procurarNoCache(codigos[i])) faltam[nFaltam++] = codigos[i];

    if (nFaltam > 0) {
        fprintf(stderr, "%d municípios pedidos: %d já estão no cache; consultando %d na API do IBGE "
                        "(%d processo(s))...\n", total, total - nFaltam, nFaltam, processos);
        if (!baixar(faltam, nFaltam, processos)) {
            fprintf(stderr, "Alguns municípios falharam. Rode de novo: o cache guarda o que já foi "
                            "baixado e só o restante será consultado.\n");
        }
        lerCache();                                   
    }

    for (int i = 0; i < total; i++) {
        const Cidade *c = procurarNoCache(codigos[i]);
        if (!c) {
            fprintf(stderr, "Ignorando o município %d: dados não disponíveis no cache nem na API.\n",
                    codigos[i]);
            continue;
        }
        vetor[n++] = *c;
    }
    qsort(vetor, n, sizeof(Cidade), compararCodigo);  

    free(faltam);
    free(codigos);
    return n;
}
