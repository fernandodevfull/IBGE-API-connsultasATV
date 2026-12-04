# Atividade: grafos e municípios do IBGE
## Requisitos

- Linux ou WSL x86-64;
- GCC, `make` e `curl`;
- biblioteca fornecida em `lib/libibge.so` e cabeçalho `include/ibge_api.h`.

## Compilar

Na pasta raiz do projeto:

```bash
make
```

Isso compila os programas em `build/` e o exemplo em `sample/`.

## Executar as questões

As questões 1, 2, 3, 5, 6 e 7 são executadas pelo programa `grafos`:

```bash
./build/grafos 1
./build/grafos 2
./build/grafos 3
./build/grafos 5
./build/grafos 6
./build/grafos 7
```

Também é possível iniciar sem argumento; o programa pedirá o número da questão:

```bash
./build/grafos
```

| Questão | O que calcula |
|---|---|
| 1 | Distância em linha reta entre Pau dos Ferros e Mossoró. |
| 2 | Municípios de todo o Brasil a até 30 km do município informado pelo código IBGE. |
| 3 | Municípios do RN a até 100 km de Mossoró e de Pau dos Ferros. |
| 5 | Verifica uma rota entre Pau dos Ferros e Natal com trechos de até 20 km. |
| 6 | Procura a menor rota entre Pau dos Ferros e João Pessoa, com trechos de até 30 km. |
| 7 | Encontra, em cada UF, o município com mais vizinhos a até 15 km. |

A questão 4 não está implementada neste programa. As distâncias são calculadas
em linha reta usando as coordenadas dos municípios, não por estradas.

Na questão 2, informe o código IBGE de sete dígitos quando solicitado. Por
exemplo, use `2400208` para Assú. O programa lista todos os outros municípios
que ficam a até 30 km, em ordem de distância.

### Processos para consultar o IBGE

O comando aceita um segundo argumento opcional para definir quantos processos
usar nas consultas. O padrão é 4; o máximo é 16:

```bash
./build/grafos 7 8
```

Se as consultas falharem ou o serviço do IBGE estiver instável, tente novamente
mais tarde ou reduza a concorrência:

```bash
./build/grafos 7 1
```

## Consultar coordenadas de um município

O programa `q8` pede um código IBGE de sete dígitos e mostra o nome, o código,
a latitude e a longitude:

```bash
./build/q8
```

Também há um exemplo que recebe o código como argumento:

```bash
./sample/consulta_cidade 2304400
```

## Cache dos dados

As questões 1 a 7 guardam os municípios consultados em
`cache_municipios.csv` e a lista de códigos em `cache_lista.csv`. Na primeira
execução, a questão 7 pode fazer milhares de consultas. Se alguma falhar, rode
o mesmo comando novamente: os dados já obtidos ficam salvos e o programa tenta
buscar o que falta.

Para apagar os caches e consultar os dados novamente do zero:

```bash
rm cache_municipios.csv cache_lista.csv
```

`make clean` remove os programas compilados, mas preserva os caches.
