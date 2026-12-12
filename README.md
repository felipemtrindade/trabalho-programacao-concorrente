# Simulacao Concorrente de Rotatoria (DF)

Simulador concorrente de transito em rotatoria sem semaforo escrito em C com POSIX Threads (`pthread`) e interface em tempo real com `ncurses`.

Referencia real modelada: rotatoria da **W5 Norte com N2 e acessos ao SHN** (`-15.787607, -47.891695`), com 4 entradas e 4 saidas em uma grade 25x25.

## Pre-requisitos (Ubuntu 24.04)

```sh
sudo apt update
sudo apt install build-essential libncurses-dev
```

## Compilacao

```sh
make          # compila o simulador completo (./simulador)
make stub     # compila a parte da Pessoa B com stub da Pessoa A (./simulador_stub)
make tsan     # compila com ThreadSanitizer (./simulador_tsan)
make clean    # remove os executaveis gerados
```

## Execucao

```sh
./simulador cenarios/baixo.cfg
./simulador cenarios/medio.cfg
./simulador cenarios/alto.cfg
```

Tambem e possivel usar o alvo `run` do `Makefile` ou passar um mapa alternativo como segundo argumento:

```sh
make run CENARIO=cenarios/alto.cfg
./simulador cenarios/medio.cfg mapas/rotatoria.txt
```

Para rodar com ThreadSanitizer no Ubuntu 24.04 (onde o mapa usa mutex por celula):

```sh
TSAN_OPTIONS=detect_deadlocks=0 setarch $(uname -m) -R ./simulador_tsan cenarios/medio.cfg
```

Durante a execucao em terminal interativo, pressione **`q`** para encerrar a simulacao antecipadamente.

## Estrutura do Projeto

- `src/common.h` — structs compartilhadas e contrato entre Pessoa A e Pessoa B
- `src/mapa.c`, `src/veiculo.c` — grade, sincronizacao de celulas/anel e thread de veiculo (Pessoa A)
- `src/stats.c` — coleta thread-safe e snapshot das estatisticas (Pessoa B)
- `src/config.c` — leitura dinamica de cenarios `chave=valor` (Pessoa B)
- `src/gerador.c` — thread geradora de veiculos (Pessoa B)
- `src/interface.c` — visualizacao em tempo real com `ncurses` (Pessoa B)
- `src/main.c` — inicializacao, controle de duracao, encerramento limpo e resumo final (Pessoa B)
- `mapas/rotatoria.txt` — grade 25x25 da rotatoria
- `cenarios/*.cfg` — configuracoes dos cenarios (`baixo`, `medio`, `alto`)
- `tests/stub_a.c` — stub isolado da API da Pessoa A para testes independentes
- `docs_A.md`, `docs_B.md` — documentacao tecnica de cada parte
