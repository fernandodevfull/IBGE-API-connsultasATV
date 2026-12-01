/*
 * q8_caixeiro.c - Questão 8: caixeiro viajante com os 19 municípios do RN
 *                 iniciados por A ou B (partindo e voltando para Acari).
 *
 * Estratégias implementadas:
 *   1) Vizinho mais próximo (heurística gulosa, rápida, mas não garante o ótimo).
 *   2) Held-Karp (programação dinâmica sobre subconjuntos): ÓTIMO exato.
 *      Com 19 cidades são 2^18 * 18 estados, roda em menos de 1 segundo.
 *
 * Compilar:  gcc -O2 -Wall -Wextra q8_caixeiro.c -o q8 -lm
 * Executar:  ./q8
 * Gera:      rota_tsp.kml  (importar no Google My Maps)
 *            rota_tsp.svg  (abrir no navegador)
 *
 * No Windows, rode "chcp 65001" antes para os acentos aparecerem certos.
 */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

#define N 19
#define RAIO_TERRA_KM 6371.0
#define PI 3.14159265358979323846

typedef struct {
    const char *nome;
    int codigo;
    double lat, lon;
} Cidade;

/* Dados da tabela do enunciado (índice 0 = Acari = origem e destino final). */
static const Cidade CIDADES[N] = {
    {"Acari",             2400109, -6.423950, -36.639350},
    {"Assú",              2400208, -5.592250, -37.005600},
    {"Afonso Bezerra",    2400307, -5.484150, -36.650150},
    {"Água Nova",         2400406, -6.208850, -38.314950},
    {"Alexandria",        2400505, -6.365650, -37.984400},
    {"Almino Afonso",     2400604, -6.156850, -37.748900},
    {"Alto do Rodrigues", 2400703, -5.342750, -36.687700},
    {"Angicos",           2400802, -5.642400, -36.516700},
    {"Antônio Martins",   2400901, -6.213250, -37.920050},
    {"Apodi",             2401008, -5.628800, -37.865950},
    {"Areia Branca",      2401107, -5.021650, -37.004300},
    {"Arez",              2401206, -6.195250, -35.204450},
    {"Baía Formosa",      2401404, -6.419300, -35.047900},
    {"Baraúna",           2401453, -5.081900, -37.627650},
    {"Barcelona",         2401503, -5.985350, -35.933300},
    {"Bento Fernandes",   2401602, -5.670900, -35.786900},
    {"Bodó",              2401651, -5.954100, -36.440700},
    {"Bom Jesus",         2401701, -6.005900, -35.593800},
    {"Brejinho",          2401800, -6.215850, -35.387900},
};

static double D[N][N];   /* matriz de distâncias (grafo completo) */

/* ---------- Haversine ---------- */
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

static void montarMatriz(void)
{
    for (int i = 0; i < N; i++)
        for (int j = 0; j < N; j++)
            D[i][j] = (i == j) ? 0.0
                               : haversine(CIDADES[i].lat, CIDADES[i].lon,
                                           CIDADES[j].lat, CIDADES[j].lon);
}

/* ---------- 1) Vizinho mais próximo ---------- */
/* ordem[0..N]: ordem[0] = ordem[N] = 0 (Acari). Devolve a distância total. */
static double vizinhoMaisProximo(int *ordem)
{
    int visitado[N] = {0};
    int atual = 0;
    double total = 0.0;

    ordem[0] = 0;
    visitado[0] = 1;
    for (int passo = 1; passo < N; passo++) {
        int melhor = -1;
        for (int j = 0; j < N; j++)
            if (!visitado[j] && (melhor == -1 || D[atual][j] < D[atual][melhor]))
                melhor = j;
        visitado[melhor] = 1;
        ordem[passo] = melhor;
        total += D[atual][melhor];
        atual = melhor;
    }
    total += D[atual][0];   /* volta para Acari */
    ordem[N] = 0;
    return total;
}

/* ---------- 2) Held-Karp (ótimo exato) ----------
 * Fixamos Acari (0) como início. As outras M = N-1 cidades viram bits de uma máscara.
 * dp[mask][j] = menor custo de sair de Acari, visitar exatamente as cidades de
 *               'mask' e terminar na cidade j (j pertence a mask).
 * Transição:  dp[mask | (1<<k)][k] = min( dp[mask][j] + dist(j, k) ).
 * Resposta:   min sobre j de dp[todas][j] + dist(j, Acari).
 * Complexidade: O(n^2 * 2^n) tempo, O(n * 2^n) memória.
 */
static double heldKarp(int *ordem)
{
    const int M = N - 1;
    const size_t S = (size_t)1 << M;

    double *dp = malloc(S * M * sizeof(double));
    signed char *pai = malloc(S * M);
    if (!dp || !pai) { fprintf(stderr, "Sem memória\n"); exit(1); }

    for (size_t i = 0; i < S * M; i++) { dp[i] = INFINITY; pai[i] = -1; }

    for (int j = 0; j < M; j++)                       /* base: Acari -> j */
        dp[((size_t)1 << j) * M + j] = D[0][j + 1];

    for (size_t mask = 1; mask < S; mask++) {
        for (int j = 0; j < M; j++) {
            if (!(mask & ((size_t)1 << j))) continue;
            double atual = dp[mask * M + j];
            if (atual == INFINITY) continue;
            for (int k = 0; k < M; k++) {
                if (mask & ((size_t)1 << k)) continue;
                size_t novo = mask | ((size_t)1 << k);
                double cand = atual + D[j + 1][k + 1];
                if (cand < dp[novo * M + k]) {
                    dp[novo * M + k] = cand;
                    pai[novo * M + k] = (signed char)j;
                }
            }
        }
    }

    /* fecha o ciclo voltando para Acari */
    size_t todas = S - 1;
    double melhor = INFINITY;
    int ultimo = -1;
    for (int j = 0; j < M; j++) {
        double c = dp[todas * M + j] + D[j + 1][0];
        if (c < melhor) { melhor = c; ultimo = j; }
    }

    /* reconstrói o caminho andando para trás pelos "pais" */
    ordem[0] = 0;
    ordem[N] = 0;
    size_t mask = todas;
    int j = ultimo;
    for (int pos = N - 1; pos >= 1; pos--) {
        ordem[pos] = j + 1;
        int anterior = pai[mask * M + j];
        mask &= ~((size_t)1 << j);
        j = anterior;
    }

    free(dp);
    free(pai);
    return melhor;
}

/* ---------- Saída ---------- */
static void imprimirRota(const char *titulo, const int *ordem)
{
    double soma = 0.0;
    printf("\n=== %s ===\n", titulo);
    for (int i = 0; i < N; i++) {
        int a = ordem[i], b = ordem[i + 1];
        soma += D[a][b];
        printf("%2d. %s -> %s: %.2f km\n", i + 1, CIDADES[a].nome, CIDADES[b].nome, D[a][b]);
    }
    printf("Distância total: %.2f km\n", soma);
}

/* KML: importe em mymaps.google.com (Criar novo mapa > Importar). */
static void gerarKML(const char *arquivo, const int *ordem, double total)
{
    FILE *f = fopen(arquivo, "w");
    if (!f) { perror(arquivo); return; }

    fprintf(f, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n");
    fprintf(f, "<kml xmlns=\"http://www.opengis.net/kml/2.2\">\n<Document>\n");
    fprintf(f, "<name>Caixeiro viajante RN (A e B) - %.2f km</name>\n", total);
    fprintf(f, "<Style id=\"linha\"><LineStyle><color>ff2828d6</color><width>4</width></LineStyle></Style>\n");

    for (int i = 0; i < N; i++) {
        int c = ordem[i];
        fprintf(f, "<Placemark><name>%d. %s</name><description>IBGE %d</description>"
                   "<Point><coordinates>%.6f,%.6f,0</coordinates></Point></Placemark>\n",
                i + 1, CIDADES[c].nome, CIDADES[c].codigo, CIDADES[c].lon, CIDADES[c].lat);
    }

    fprintf(f, "<Placemark><name>Rota (%.2f km em linha reta)</name><styleUrl>#linha</styleUrl>"
               "<LineString><tessellate>1</tessellate><coordinates>\n", total);
    for (int i = 0; i <= N; i++) {
        int c = ordem[i];
        fprintf(f, "%.6f,%.6f,0\n", CIDADES[c].lon, CIDADES[c].lat);   /* KML usa lon,lat */
    }
    fprintf(f, "</coordinates></LineString></Placemark>\n</Document>\n</kml>\n");
    fclose(f);
}

/* SVG simples: projeção equiretangular com correção do cos(latitude). */
static void gerarSVG(const char *arquivo, const int *ordem, double total)
{
    FILE *f = fopen(arquivo, "w");
    if (!f) { perror(arquivo); return; }

    double latMin = 1e9, latMax = -1e9, lonMin = 1e9, lonMax = -1e9;
    for (int i = 0; i < N; i++) {
        if (CIDADES[i].lat < latMin) latMin = CIDADES[i].lat;
        if (CIDADES[i].lat > latMax) latMax = CIDADES[i].lat;
        if (CIDADES[i].lon < lonMin) lonMin = CIDADES[i].lon;
        if (CIDADES[i].lon > lonMax) lonMax = CIDADES[i].lon;
    }
    double fx = cos(paraRadianos((latMin + latMax) / 2.0));
    const double margem = 50, larguraMapa = 800;
    double escala = larguraMapa / ((lonMax - lonMin) * fx);
    double alturaMapa = (latMax - latMin) * escala;
    double larguraSVG = larguraMapa + 2 * margem + 300;
    double alturaSVG = alturaMapa + 2 * margem + 20;
    if (alturaSVG < 24.0 * N + 100) alturaSVG = 24.0 * N + 100;

    double px[N], py[N];
    for (int i = 0; i < N; i++) {
        px[i] = margem + (CIDADES[i].lon - lonMin) * fx * escala;
        py[i] = margem + 20 + (latMax - CIDADES[i].lat) * escala;
    }

    fprintf(f, "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"%.0f\" height=\"%.0f\" "
               "viewBox=\"0 0 %.0f %.0f\" font-family=\"sans-serif\">\n",
            larguraSVG, alturaSVG, larguraSVG, alturaSVG);
    fprintf(f, "<rect width=\"100%%\" height=\"100%%\" fill=\"white\"/>\n");
    fprintf(f, "<text x=\"20\" y=\"28\" font-size=\"18\" font-weight=\"bold\">"
               "Rota do caixeiro viajante (Haversine) - total %.2f km</text>\n", total);

    fprintf(f, "<polyline fill=\"none\" stroke=\"#d62728\" stroke-width=\"2.5\" "
               "stroke-linejoin=\"round\" points=\"");
    for (int i = 0; i <= N; i++)
        fprintf(f, "%.1f,%.1f ", px[ordem[i]], py[ordem[i]]);
    fprintf(f, "\"/>\n");

    for (int i = 0; i < N; i++) {
        int c = ordem[i];
        fprintf(f, "<circle cx=\"%.1f\" cy=\"%.1f\" r=\"10\" fill=\"%s\" stroke=\"white\" stroke-width=\"1.5\"/>\n",
                px[c], py[c], i == 0 ? "#2ca02c" : "#1f77b4");
        fprintf(f, "<text x=\"%.1f\" y=\"%.1f\" font-size=\"10\" fill=\"white\" text-anchor=\"middle\">%d</text>\n",
                px[c], py[c] + 3.5, i + 1);
    }

    double lx = larguraMapa + 2 * margem;
    fprintf(f, "<text x=\"%.0f\" y=\"%.0f\" font-size=\"13\" font-weight=\"bold\">Ordem de visita (km do trecho)</text>\n",
            lx, margem + 20.0);
    for (int i = 0; i <= N; i++) {
        int c = ordem[i];
        double y = margem + 44 + 22.0 * i;
        if (i == 0)
            fprintf(f, "<text x=\"%.0f\" y=\"%.0f\" font-size=\"12\">1. %s (origem)</text>\n", lx, y, CIDADES[c].nome);
        else if (i < N)
            fprintf(f, "<text x=\"%.0f\" y=\"%.0f\" font-size=\"12\">%d. %s (%.2f)</text>\n",
                    lx, y, i + 1, CIDADES[c].nome, D[ordem[i - 1]][c]);
        else
            fprintf(f, "<text x=\"%.0f\" y=\"%.0f\" font-size=\"12\">volta: %s (%.2f)</text>\n",
                    lx, y, CIDADES[c].nome, D[ordem[i - 1]][c]);
    }
    fprintf(f, "</svg>\n");
    fclose(f);
}

int main(void)
{
    int ordemNN[N + 1], ordemOtima[N + 1];

    montarMatriz();

    printf("Grafo completo com %d municípios (%d arestas); peso = distância de Haversine.\n",
           N, N * (N - 1) / 2);

    double totalNN = vizinhoMaisProximo(ordemNN);
    imprimirRota("Heurística: vizinho mais próximo", ordemNN);

    double totalOtimo = heldKarp(ordemOtima);
    imprimirRota("Solução ótima: Held-Karp", ordemOtima);

    printf("\nComparação: vizinho mais próximo = %.2f km | ótimo = %.2f km | diferença = %.2f km (%.1f%%)\n",
           totalNN, totalOtimo, totalNN - totalOtimo, 100.0 * (totalNN - totalOtimo) / totalOtimo);
    printf("Obs.: são distâncias em linha reta (grande círculo), não distâncias por rodovia.\n");

    gerarKML("rota_tsp.kml", ordemOtima, totalOtimo);
    gerarSVG("rota_tsp.svg", ordemOtima, totalOtimo);
    printf("Arquivos gerados: rota_tsp.kml e rota_tsp.svg\n");
    return 0;
}
