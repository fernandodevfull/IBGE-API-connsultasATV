# Atividade: grafos e localização de municípios (C)

## Estrutura
- `include/ibge_api.h`: cabeçalho da biblioteca IBGE (do professor)
- `lib/libibge.so`: biblioteca IBGE compilada (Linux x86-64); faz as consultas ao IBGE usando o `curl`
- `src/`: código da atividade

## Como compilar e rodar (Linux ou WSL, com gcc, make e curl instalados)
```
make
./build/grafos 7      # Q7 primeiro: baixa os municípios e enche o cache
./build/grafos N      # N = 1, 2, 3, 5, 6 ou 7 (opcional: ./build/grafos 7 8 usa 8 processos)
./build/q8            # Q8 (gera rota_tsp.kml e rota_tsp.svg)
./sample/consulta_cidade 2304400  # consulta Fortaleza/CE pelo código IBGE
```

## Onde a API é chamada
Em `src/dados_ibge.c`:
- `listarCodigos()` chama `ibgeListarMunicipios()` (só devolve código e nome);
- `consultarBiblioteca()` chama `ibgeBuscarMunicipio()` (devolve latitude e longitude).

Os resultados ficam em `cache_municipios.csv` e `cache_lista.csv`.
Apague os dois para consultar a API de novo.
# IBGE-API-connsultasATV
