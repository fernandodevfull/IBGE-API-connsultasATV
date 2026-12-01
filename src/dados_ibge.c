/*
 * dados_ibge.c - Camada de dados: obtém os municípios pela biblioteca IBGE da disciplina
 *                (ibge_api.h / libibge.so) e guarda um cache em arquivo texto.
 *
 * Por que um cache?
 *   - ibgeListarMunicipios() só devolve CÓDIGO e NOME. As coordenadas só vêm de
 *     ibgeBuscarMunicipio(), que faz consultas HTTP (usando o curl) para CADA município.
 *     A questão 7 precisa de ~5,5 mil municípios; sem cache, toda execução repetiria tudo.
 *   - O cache (cache_municipios.csv) é gravado município a município. Se a execução for
 *     interrompida (Ctrl+C, queda de internet), a próxima continua de onde parou.
 *   - A lista de códigos de todos os municípios também fica guardada (cache_lista.csv). Assim,
 *     depois da primeira carga o programa roda sem internet (útil na apresentação).
 *   - Para apagar o cache e consultar tudo de novo: rm cache_municipios.csv cache_lista.csv
 *
 * Formato de cada linha de cache_municipios.csv:  codigo;nome;uf;latitude;longitude
 * Formato de cache_lista.csv: um código IBGE por linha.
 *
 * Por que processos (fork) e não threads?
 *   - Cada consulta da biblioteca é um processo curl lançado por popen(). Vários processos
 *     independentes deixam as esperas de rede acontecerem ao mesmo tempo, sem depender de a
 *     biblioteca ser segura para threads.
 */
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
#define TENTATIVAS     3          /* quantas vezes tentar cada consulta antes de desistir */
#define MAX_PROCESSOS  16
#define MAX_FALHAS_SEGUIDAS 3     /* depois disso, supomos que a internet caiu e paramos */

/* ---------------------------------------------------------------------
 *  Utilidades
 * --------------------------------------------------------------------- */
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

/* ---------------------------------------------------------------------
 *  Cache em memória (vetor ordenado por código) e em arquivo
 * --------------------------------------------------------------------- */
static Cidade *cache = NULL;
static int nCache = 0, capCache = 0;

static Cidade *procurarNoCache(int codigo)
{
    Cidade chave;
    if (nCache == 0) return NULL;                     /* cache vazio: não há o que buscar */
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
    if (!f) return;                                   /* ainda não existe: tudo bem */
    while (fgets(linha, sizeof linha, f)) {
        Cidade c;
        if (!lerLinhaCache(linha, &c)) continue;      /* linha quebrada: ignora */
        if (nCache == capCache) {
            capCache = capCache ? capCache * 2 : 256;
            cache = realloc(cache, capCache * sizeof(Cidade));
            if (!cache) { fprintf(stderr, "Sem memória\n"); exit(1); }
        }
        cache[nCache++] = c;
    }
    fclose(f);

    if (nCache == 0) return;                          /* arquivo existe, mas está vazio */
    qsort(cache, nCache, sizeof(Cidade), compararCodigo);
    int w = 0;                                        /* remove duplicatas (se houver) */
    for (int i = 0; i < nCache; i++)
        if (w == 0 || cache[i].codigo != cache[w - 1].codigo) cache[w++] = cache[i];
    nCache = w;
}

/* Acrescenta UMA linha ao arquivo. Abre em modo "a" (append) e fecha logo em seguida:
 * cada linha sai num único write(), então vários processos podem gravar ao mesmo tempo
 * sem misturar linhas. */
static void guardarNoCache(const Cidade *c)
{
    FILE *f = fopen(ARQUIVO_CACHE, "a");
    if (!f) { perror(ARQUIVO_CACHE); return; }
    fprintf(f, "%d;%s;%s;%.7f;%.7f\n", c->codigo, c->nome, c->uf, c->lat, c->lon);
    fclose(f);
}

/* ---------------------------------------------------------------------
 *  Consulta à biblioteca IBGE
 * --------------------------------------------------------------------- */
/* ibgeBuscarMunicipio com algumas tentativas (falha de rede costuma ser passageira). */
static int consultarBiblioteca(int codigo, Cidade *c)
{
    Municipio m;
    IbgeStatus st = IBGE_ERRO_CONEXAO;

    for (int t = 1; t <= TENTATIVAS; t++) {
        st = ibgeBuscarMunicipio(codigo, &m);
        if (st == IBGE_OK || st == IBGE_ERRO_ARGUMENTO) break;   /* argumento inválido não melhora */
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

/* Lista de códigos (vetor dinâmico) usada pela listagem. */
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

/* Chamada uma vez por município da API (a biblioteca só informa código e nome). */
static int coletar(int codigo, const char *nome, void *contexto)
{
    (void)nome;
    adicionarCodigo(contexto, codigo);
    return 1;                                         /* diferente de zero = continuar */
}

/* Lê a lista salva numa execução anterior. Devolve 1 se existia. */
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

/* Grava num arquivo temporário e só então renomeia: o arquivo final nunca fica pela metade. */
static void guardarLista(const Lista *l)
{
    FILE *f = fopen(ARQUIVO_LISTA ".tmp", "w");
    if (!f) return;
    for (int i = 0; i < l->n; i++) fprintf(f, "%d\n", l->codigos[i]);
    if (fclose(f) == 0) rename(ARQUIVO_LISTA ".tmp", ARQUIVO_LISTA);
}

/* Devolve (em *saida) os códigos dos municípios das UFs pedidas. Usa a lista em cache;
 * se ela não existir, chama ibgeListarMunicipios e guarda o resultado. */
static int listarCodigos(const int *ufs, int nUF, int **saida)
{
    Lista l = { NULL, 0, 0 };
    int *sel, n = 0;

    if (!lerListaCache(&l)) {
        IbgeStatus st = IBGE_ERRO_CONEXAO;
        for (int t = 1; t <= TENTATIVAS; t++) {
            l.n = 0;                                  /* recomeça a coleta a cada tentativa */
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
    for (int i = 0; i < l.n; i++) {                   /* a UF é o código dividido por 100000 */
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

/* ---------------------------------------------------------------------
 *  Download (sequencial ou em vários processos)
 * --------------------------------------------------------------------- */
/* Processa os itens inicio, inicio+passo, inicio+2*passo... Devolve quantas falhas teve.
 * Uma falha isolada (um município problemático) é tolerada; várias seguidas indicam que a
 * internet caiu, e então paramos logo em vez de insistir em centenas de municípios. */
static int baixarFatia(const int *codigos, int n, int inicio, int passo)
{
    int falhas = 0, seguidas = 0, feitos = 0;
    int total = (n - inicio + passo - 1) / passo;     /* quantos itens esta fatia processa */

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

/* Divide a lista entre 'processos' filhos (o filho k pega os itens k, k+P, k+2P...).
 * Devolve 1 se tudo deu certo. */
static int baixar(const int *codigos, int n, int processos)
{
    pid_t filhos[MAX_PROCESSOS];
    int lancados = 0, ok = 1;

    if (processos < 1) processos = 1;
    if (processos > MAX_PROCESSOS) processos = MAX_PROCESSOS;
    if (processos > n) processos = n;

    if (processos == 1) return baixarFatia(codigos, n, 0, 1) == 0;

    fflush(NULL);                                     /* evita saída duplicada nos filhos */
    for (int k = 0; k < processos; k++) {
        pid_t pid = fork();
        if (pid < 0) { perror("fork"); ok = 0; break; }
        if (pid == 0)                                 /* processo filho */
            _exit(baixarFatia(codigos, n, k, processos) == 0 ? 0 : 1);
        filhos[lancados++] = pid;
    }
    for (int k = 0; k < lancados; k++) {              /* o pai espera todos terminarem */
        int status = 0;
        pid_t r;
        do { r = waitpid(filhos[k], &status, 0); } while (r < 0 && errno == EINTR);
        if (r < 0 || !WIFEXITED(status) || WEXITSTATUS(status) != 0) ok = 0;
    }
    return ok;
}

/* ---------------------------------------------------------------------
 *  Interface pública
 * --------------------------------------------------------------------- */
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
    for (int i = 0; i < total; i++)                   /* quais ainda não estão no cache? */
        if (!procurarNoCache(codigos[i])) faltam[nFaltam++] = codigos[i];

    if (nFaltam > 0) {
        fprintf(stderr, "%d municípios pedidos: %d já estão no cache; consultando %d na API do IBGE "
                        "(%d processo(s))...\n", total, total - nFaltam, nFaltam, processos);
        if (!baixar(faltam, nFaltam, processos)) {
            fprintf(stderr, "Alguns municípios falharam. Rode de novo: o cache guarda o que já foi "
                            "baixado e só o restante será consultado.\n");
            exit(1);
        }
        lerCache();                                   /* inclui o que os filhos gravaram */
    }

    for (int i = 0; i < total; i++) {
        const Cidade *c = procurarNoCache(codigos[i]);
        if (!c) {
            fprintf(stderr, "O município %d não está no cache. Rode de novo.\n", codigos[i]);
            exit(1);
        }
        vetor[n++] = *c;
    }
    qsort(vetor, n, sizeof(Cidade), compararCodigo);  /* ordem estável: por código IBGE */

    free(faltam);
    free(codigos);
    return n;
}
