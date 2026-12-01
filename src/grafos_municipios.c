/*
 * grafos_municipios.c - Atividade: grafos e localização de municípios
 * Questões 1, 2, 3, 5, 6 e 7   (a questão 8 está em q8_caixeiro.c)
 *
 * Uso:  ./build/grafos <questão> [processos]
 *   questão   : 1, 2, 3, 5, 6 ou 7 (sem argumento, o programa pergunta)
 *   processos : quantos processos usar para consultar a API do IBGE (padrão 4)
 *
 * Os dados vêm da biblioteca IBGE da disciplina (ibge_api.h / libibge.so) por meio de
 * dados_ibge.c, que guarda um cache em cache_municipios.csv (veja o comentário lá).
 * A primeira execução de cada questão consulta a API; as seguintes usam o cache.
 *
 * Compilar: make   (ou veja o Makefile)
 */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

#include "dados_ibge.h"

#define RAIO_TERRA_KM 6371.0
#define PI 3.14159265358979323846
#define KM_POR_GRAU (RAIO_TERRA_KM * PI / 180.0)   /* ~111,19 km por grau de latitude */

#define MAX_MUN 5600                               /* o Brasil tem ~5570 municípios */

/* Códigos IBGE citados no enunciado */
#define COD_PAU_DOS_FERROS 2409407
#define COD_MOSSORO        2408003
#define COD_NATAL          2408102
#define COD_JOAO_PESSOA    2507507

/* O código de UF são os 2 primeiros dígitos do código do município (7 dígitos). */
#define UF_CE 23
#define UF_RN 24
#define UF_PB 25

static const int TODAS_UFS[27] = {11, 12, 13, 14, 15, 16, 17, 21, 22, 23, 24, 25, 26, 27,
                                  28, 29, 31, 32, 33, 35, 41, 42, 43, 50, 51, 52, 53};

static int g_processos = 4;                        /* processos para consultar a API */

static int codigoUF(const Cidade *c) { return c->codigo / 100000; }

/* Carrega todos os municípios das UFs pedidas (ver dados_ibge.c). */
static int carregarUFs(const int *ufs, int nUF, Cidade *v, int max)
{
    return dadosCarregarUFs(ufs, nUF, v, max, g_processos);
}

static int carregarUF(int uf, Cidade *v, int max)
{
    return carregarUFs(&uf, 1, v, max);
}

static int indicePorCodigo(const Cidade *v, int n, int codigo)
{
    for (int i = 0; i < n; i++)
        if (v[i].codigo == codigo) return i;
    return -1;
}

/* =====================================================================
 *  Distância de Haversine (grande círculo), em km
 * ===================================================================== */
static double paraRadianos(double graus) { return graus * PI / 180.0; }

static double haversine(double lat1, double lon1, double lat2, double lon2)
{
    double phi1 = paraRadianos(lat1), phi2 = paraRadianos(lat2);
    double dphi = phi2 - phi1;
    double dlam = paraRadianos(lon2) - paraRadianos(lon1);
    double a = sin(dphi / 2) * sin(dphi / 2) +
               cos(phi1) * cos(phi2) * sin(dlam / 2) * sin(dlam / 2);
    double c = 2 * atan2(sqrt(a), sqrt(1 - a));
    return RAIO_TERRA_KM * c;
}

static double distancia(const Cidade *a, const Cidade *b)
{
    return haversine(a->lat, a->lon, b->lat, b->lon);
}

/* =====================================================================
 *  Grafo não direcionado com lista de adjacência
 *  (matriz de adjacência com 5570 vértices ocuparia ~250 MB; a lista guarda
 *   só as arestas que existem)
 * ===================================================================== */
typedef struct { int destino; double peso; } Aresta;
typedef struct { Aresta *arestas; int grau, capacidade; } Vertice;
typedef struct { int n, m; Vertice *v; } Grafo;      /* m = nº de arestas não direcionadas */

static Grafo *grafoCriar(int n)
{
    Grafo *g = malloc(sizeof *g);
    if (!g) { fprintf(stderr, "Sem memória\n"); exit(1); }
    g->n = n;
    g->m = 0;
    g->v = calloc(n, sizeof(Vertice));
    if (!g->v) { fprintf(stderr, "Sem memória\n"); exit(1); }
    return g;
}

static void adicionarDirecionada(Vertice *v, int destino, double peso)
{
    if (v->grau == v->capacidade) {                   /* vetor dinâmico: dobra a capacidade */
        v->capacidade = v->capacidade ? v->capacidade * 2 : 4;
        v->arestas = realloc(v->arestas, v->capacidade * sizeof(Aresta));
        if (!v->arestas) { fprintf(stderr, "Sem memória\n"); exit(1); }
    }
    v->arestas[v->grau].destino = destino;
    v->arestas[v->grau].peso = peso;
    v->grau++;
}

static void grafoAdicionarAresta(Grafo *g, int a, int b, double peso)
{
    adicionarDirecionada(&g->v[a], b, peso);          /* a -> b */
    adicionarDirecionada(&g->v[b], a, peso);          /* b -> a (não direcionado) */
    g->m++;
}

static void grafoLiberar(Grafo *g)
{
    for (int i = 0; i < g->n; i++) free(g->v[i].arestas);
    free(g->v);
    free(g);
}

/* Liga duas cidades quando a distância de Haversine é <= limiteKm. O peso é a distância. */
static Grafo *construirGrafo(const Cidade *c, int n, double limiteKm)
{
    Grafo *g = grafoCriar(n);
    for (int i = 0; i < n; i++) {
        for (int j = i + 1; j < n; j++) {
            /* Filtro barato e EXATO: a distância de grande círculo nunca é menor que a
             * diferença de latitude entre os pontos. Evita calcular seno/cosseno à toa. */
            if (fabs(c[i].lat - c[j].lat) * KM_POR_GRAU > limiteKm) continue;
            double d = distancia(&c[i], &c[j]);
            if (d <= limiteKm) grafoAdicionarAresta(g, i, j, d);
        }
    }
    return g;
}

/* =====================================================================
 *  Busca em largura (BFS)
 *  pai[v] = SEM_PAI para a origem, NAO_ALCANCADO se v não é alcançável.
 * ===================================================================== */
#define SEM_PAI        (-1)
#define NAO_ALCANCADO  (-2)

static int bfs(const Grafo *g, int origem, int *pai)
{
    int *fila = malloc(g->n * sizeof(int));
    int ini = 0, fim = 0;
    for (int i = 0; i < g->n; i++) pai[i] = NAO_ALCANCADO;
    pai[origem] = SEM_PAI;
    fila[fim++] = origem;
    while (ini < fim) {
        int u = fila[ini++];
        for (int k = 0; k < g->v[u].grau; k++) {
            int w = g->v[u].arestas[k].destino;
            if (pai[w] == NAO_ALCANCADO) {
                pai[w] = u;
                fila[fim++] = w;
            }
        }
    }
    free(fila);
    return fim;                                       /* quantos vértices foram alcançados */
}

/* =====================================================================
 *  Dijkstra (versão O(V^2) com vetor, suficiente para ~600 vértices)
 *  Devolve a menor distância total (INFINITY se não há caminho).
 * ===================================================================== */
static double dijkstra(const Grafo *g, int origem, int destino, int *pai)
{
    int n = g->n;
    double *dist = malloc(n * sizeof(double));
    char *fechado = calloc(n, 1);
    for (int i = 0; i < n; i++) { dist[i] = INFINITY; pai[i] = NAO_ALCANCADO; }
    dist[origem] = 0.0;
    pai[origem] = SEM_PAI;

    for (int passo = 0; passo < n; passo++) {
        int u = -1;                                   /* vértice aberto de menor distância */
        for (int i = 0; i < n; i++)
            if (!fechado[i] && (u == -1 || dist[i] < dist[u])) u = i;
        if (u == -1 || dist[u] == INFINITY) break;    /* o resto é inalcançável */
        fechado[u] = 1;
        if (u == destino) break;
        for (int k = 0; k < g->v[u].grau; k++) {      /* relaxamento das arestas de u */
            int w = g->v[u].arestas[k].destino;
            double nova = dist[u] + g->v[u].arestas[k].peso;
            if (nova < dist[w]) { dist[w] = nova; pai[w] = u; }
        }
    }
    double resultado = dist[destino];
    free(dist);
    free(fechado);
    return resultado;
}

/* Variante do Dijkstra para responder "qual o menor limite de aresta que conecta
 * origem e destino?". Em vez de SOMAR os pesos, guarda o MAIOR trecho do caminho
 * (gargalo) e minimiza esse valor. Usa o grafo completo (Haversine sob demanda). */
static double limiarMinimo(const Cidade *c, int n, int origem, int destino, int *pai)
{
    double *gargalo = malloc(n * sizeof(double));
    char *fechado = calloc(n, 1);
    for (int i = 0; i < n; i++) { gargalo[i] = INFINITY; pai[i] = NAO_ALCANCADO; }
    gargalo[origem] = 0.0;
    pai[origem] = SEM_PAI;

    for (int passo = 0; passo < n; passo++) {
        int u = -1;
        for (int i = 0; i < n; i++)
            if (!fechado[i] && (u == -1 || gargalo[i] < gargalo[u])) u = i;
        fechado[u] = 1;
        if (u == destino) break;
        for (int w = 0; w < n; w++) {
            if (fechado[w]) continue;
            double d = distancia(&c[u], &c[w]);
            double cand = d > gargalo[u] ? d : gargalo[u];
            if (cand < gargalo[w]) { gargalo[w] = cand; pai[w] = u; }
        }
    }
    double resultado = gargalo[destino];
    free(gargalo);
    free(fechado);
    return resultado;
}

/* =====================================================================
 *  Saída
 * ===================================================================== */

/* Arredonda para CIMA com 2 casas: se o limite impresso for 28.75, uma aresta de
 * 28.7449 km realmente cabe nele (arredondar para baixo faria a frase ficar falsa). */
static double arredondarParaCima(double x) { return ceil(x * 100.0) / 100.0; }

static void imprimirCidade(const Cidade *c)
{
    printf("%s (IBGE %d) - latitude %.6f, longitude %.6f\n", c->nome, c->codigo, c->lat, c->lon);
}

/* Imprime o caminho origem -> destino seguindo o vetor pai[]. Devolve a distância total. */
static double imprimirCaminho(const Cidade *v, const int *pai, int destino)
{
    int tam = 0;
    for (int x = destino; x != SEM_PAI; x = pai[x]) tam++;
    int *seq = malloc(tam * sizeof(int));
    int k = tam;
    for (int x = destino; x != SEM_PAI; x = pai[x]) seq[--k] = x;   /* seq[0] = origem */

    double total = 0.0;
    for (int i = 0; i + 1 < tam; i++) {
        const Cidade *a = &v[seq[i]], *b = &v[seq[i + 1]];
        double d = distancia(a, b);
        total += d;
        printf("%3d) %s/%s -> %s/%s: %.2f km\n", i + 1, a->nome, a->uf, b->nome, b->uf, d);
    }
    printf("Municípios no caminho: %d | trechos: %d | distância total: %.2f km\n",
           tam, tam - 1, total);
    free(seq);
    return total;
}

/* =====================================================================
 *  Questão 1 - distância entre Pau dos Ferros e Mossoró
 * ===================================================================== */
static void questao1(void)
{
    Cidade a, b;
    if (!dadosBuscarCidade(COD_PAU_DOS_FERROS, &a) || !dadosBuscarCidade(COD_MOSSORO, &b)) {
        fprintf(stderr, "Não consegui consultar os municípios.\n");
        return;
    }
    imprimirCidade(&a);
    imprimirCidade(&b);
    printf("\nDistância de Haversine: %.2f km\n", distancia(&a, &b));
    printf("Obs.: é a distância de grande círculo (linha reta sobre a esfera), não a\n"
           "distância de uma rota por rodovias, que costuma ser maior.\n");
}

/* =====================================================================
 *  Questão 2 - 10 cidades mais próximas de Pau dos Ferros (RN, PB e CE)
 * ===================================================================== */
typedef struct { const Cidade *cidade; double dist; } Par;     /* par município-distância */

static int compararPar(const void *x, const void *y)
{
    double a = ((const Par *)x)->dist, b = ((const Par *)y)->dist;
    return (a > b) - (a < b);                                   /* ordem crescente */
}

static void questao2(void)
{
    const int ufs[3] = {UF_RN, UF_PB, UF_CE};
    Cidade *v = malloc(MAX_MUN * sizeof(Cidade));
    int n = carregarUFs(ufs, 3, v, MAX_MUN);
    int ref = indicePorCodigo(v, n, COD_PAU_DOS_FERROS);
    if (ref < 0) { fprintf(stderr, "Pau dos Ferros não encontrado.\n"); free(v); return; }

    Par *pares = malloc(n * sizeof(Par));
    int m = 0;
    for (int i = 0; i < n; i++) {
        if (i == ref) continue;                                 /* não inclui a cidade de referência */
        pares[m].cidade = &v[i];
        pares[m].dist = distancia(&v[ref], &v[i]);
        m++;
    }
    qsort(pares, m, sizeof(Par), compararPar);

    printf("Os 10 municípios mais próximos de %s (%d municípios de RN, PB e CE analisados):\n\n",
           v[ref].nome, n);
    for (int k = 0; k < 10 && k < m; k++)
        printf("%2d) %s/%s (IBGE %d): %.2f km\n", k + 1, pares[k].cidade->nome,
               pares[k].cidade->uf, pares[k].cidade->codigo, pares[k].dist);

    free(pares);
    free(v);
}

/* =====================================================================
 *  Questão 3 - RN: a até 100 km de Mossoró E de Pau dos Ferros
 * ===================================================================== */
static void questao3(void)
{
    Cidade *v = malloc(MAX_MUN * sizeof(Cidade));
    int n = carregarUF(UF_RN, v, MAX_MUN);
    int iMoss = indicePorCodigo(v, n, COD_MOSSORO);
    int iPdF = indicePorCodigo(v, n, COD_PAU_DOS_FERROS);
    if (iMoss < 0 || iPdF < 0) { fprintf(stderr, "Cidade de referência não encontrada.\n"); free(v); return; }

    int achados = 0;
    printf("Municípios do RN a no máximo 100 km de %s E de %s:\n\n", v[iMoss].nome, v[iPdF].nome);
    for (int i = 0; i < n; i++) {
        double dM = distancia(&v[i], &v[iMoss]);
        double dP = distancia(&v[i], &v[iPdF]);
        if (dM <= 100.0 && dP <= 100.0) {
            printf("- %s: %.2f km de Mossoró | %.2f km de Pau dos Ferros\n", v[i].nome, dM, dP);
            achados++;
        }
    }
    printf("\nTotal de municípios encontrados: %d (de %d no RN)\n", achados, n);
    free(v);
}

/* =====================================================================
 *  Questão 5 - existe rota Pau dos Ferros -> Natal com arestas de até 20 km?
 * ===================================================================== */
static void questao5(void)
{
    const double LIMITE = 20.0;
    Cidade *v = malloc(MAX_MUN * sizeof(Cidade));
    int n = carregarUF(UF_RN, v, MAX_MUN);
    int origem = indicePorCodigo(v, n, COD_PAU_DOS_FERROS);
    int destino = indicePorCodigo(v, n, COD_NATAL);
    if (origem < 0 || destino < 0) { fprintf(stderr, "Cidade não encontrada.\n"); free(v); return; }

    Grafo *g = construirGrafo(v, n, LIMITE);
    printf("Grafo do RN: %d vértices e %d arestas (ligações de até %.0f km)\n", g->n, g->m, LIMITE);

    int *pai = malloc(n * sizeof(int));
    int alcancados = bfs(g, origem, pai);
    printf("A partir de %s dá para chegar a %d dos %d municípios (contando ele mesmo).\n\n",
           v[origem].nome, alcancados, n);

    if (pai[destino] == NAO_ALCANCADO) {
        printf("NÃO existe rota entre %s e %s: as conexões de até %.0f km não são suficientes\n"
               "para ligar as duas cidades.\n", v[origem].nome, v[destino].nome, LIMITE);
        int *pai2 = malloc(n * sizeof(int));
        double lim = limiarMinimo(v, n, origem, destino, pai2);
        printf("Com ligações de até %.2f km a rota passaria a existir.\n", arredondarParaCima(lim));
        free(pai2);
    } else {
        printf("Existe rota (BFS, menor número de saltos):\n");
        imprimirCaminho(v, pai, destino);
    }
    free(pai);
    grafoLiberar(g);
    free(v);
}

/* =====================================================================
 *  Questão 6 - menor rota (Dijkstra) Pau dos Ferros -> João Pessoa, arestas até 30 km
 * ===================================================================== */
static void questao6(void)
{
    const double LIMITE = 30.0;
    const int ufs[3] = {UF_RN, UF_PB, UF_CE};
    Cidade *v = malloc(MAX_MUN * sizeof(Cidade));
    int n = carregarUFs(ufs, 3, v, MAX_MUN);
    int origem = indicePorCodigo(v, n, COD_PAU_DOS_FERROS);
    int destino = indicePorCodigo(v, n, COD_JOAO_PESSOA);
    if (origem < 0 || destino < 0) { fprintf(stderr, "Cidade não encontrada.\n"); free(v); return; }

    Grafo *g = construirGrafo(v, n, LIMITE);
    printf("Grafo RN+PB+CE: %d vértices e %d arestas (ligações de até %.0f km, inclusive entre estados)\n\n",
           g->n, g->m, LIMITE);

    int *pai = malloc(n * sizeof(int));
    double total = dijkstra(g, origem, destino, pai);

    if (isinf(total)) {
        printf("NÃO existe caminho entre %s e %s com ligações de até %.0f km.\n\n",
               v[origem].nome, v[destino].nome, LIMITE);
        /* 1) descobre o menor limite que liga as duas cidades; 2) refaz o grafo com ele */
        double novoLimite = arredondarParaCima(limiarMinimo(v, n, origem, destino, pai));
        printf("Limite mínimo que torna a rota possível: %.2f km.\n", novoLimite);
        Grafo *g2 = construirGrafo(v, n, novoLimite);
        dijkstra(g2, origem, destino, pai);
        printf("Menor rota com esse limite (Dijkstra):\n");
        imprimirCaminho(v, pai, destino);
        grafoLiberar(g2);
    } else {
        printf("Menor rota (Dijkstra):\n");
        imprimirCaminho(v, pai, destino);
    }
    free(pai);
    grafoLiberar(g);
    free(v);
}

/* =====================================================================
 *  Questão 7 - município com mais vizinhos (a até 15 km) em cada UF
 * ===================================================================== */
static void questao7(void)
{
    const double LIMITE = 15.0;
    Cidade *v = malloc(MAX_MUN * sizeof(Cidade));
    int n = carregarUFs(TODAS_UFS, 27, v, MAX_MUN);

    Grafo *g = construirGrafo(v, n, LIMITE);
    printf("Grafo do Brasil: %d vértices e %d arestas (ligações de até %.0f km, sem restringir à mesma UF)\n\n",
           g->n, g->m, LIMITE);

    for (int u = 0; u < 27; u++) {
        int uf = TODAS_UFS[u];
        int maior = -1;
        for (int i = 0; i < n; i++)                               /* 1ª passada: maior grau da UF */
            if (codigoUF(&v[i]) == uf && g->v[i].grau > maior) maior = g->v[i].grau;
        if (maior < 0) continue;
        for (int i = 0; i < n; i++) {                             /* 2ª passada: todos os empatados */
            if (codigoUF(&v[i]) != uf || g->v[i].grau != maior) continue;
            int outraUF = 0;
            for (int k = 0; k < g->v[i].grau; k++)
                if (codigoUF(&v[g->v[i].arestas[k].destino]) != uf) outraUF++;
            printf("%s | %s (IBGE %d) | %d vizinhos, %d de outra UF\n",
                   v[i].uf, v[i].nome, v[i].codigo, maior, outraUF);
        }
    }
    grafoLiberar(g);
    free(v);
}

int main(int argc, char **argv)
{
    int q = 0;
    if (argc > 1) {
        q = atoi(argv[1]);
    } else {
        printf("Qual questão rodar (1, 2, 3, 5, 6 ou 7)? ");
        if (scanf("%d", &q) != 1) return 1;
    }
    if (argc > 2) g_processos = atoi(argv[2]);

    switch (q) {
        case 1: questao1(); break;
        case 2: questao2(); break;
        case 3: questao3(); break;
        case 5: questao5(); break;
        case 6: questao6(); break;
        case 7: questao7(); break;
        default:
            fprintf(stderr, "Questão inválida. Use 1, 2, 3, 5, 6 ou 7 (a 8 está em q8_caixeiro.c).\n");
            return 1;
    }
    return 0;
}
