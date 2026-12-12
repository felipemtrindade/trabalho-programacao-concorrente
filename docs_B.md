# Pessoa B - geracao, cenarios, interface e estatisticas

## 1. Estrategia de Geracao de Veiculos

A thread `gerador_thread` (`src/gerador.c`) le os parametros dinamicos carregados por `config_carregar` (`src/config.c`) a partir de arquivos `chave=valor`. Na inicializacao, ela monta a lista de pares validos `(entrada, saida)` respeitando as mascaras `entradas_ativas` e `saidas_ativas`, exigindo rota alcancavel via `mapa_calcular_rota` e evitando retorno imediato pelo mesmo ramo da entrada (distancia de Manhattan <= 2, com fallback caso so exista esse par).

Em cada iteracao, enquanto `rodando == 1`, o tempo decorrido nao exceder `duracao_s` e o limite `max_veiculos` nao for atingido, o gerador usa `rand_r` (com a `seed` do cenario, garantindo reproducibilidade) para sortear um par valido e uma velocidade entre `vel_min_ms` e `vel_max_ms`. Antes de chamar `pthread_create`, incrementa `veiculos_ativos` atomicamente (desfazendo se a criacao falhar), desanexa a thread (`pthread_detach`), registra `stats_gerado` e dorme um intervalo aleatorio entre `intervalo_min_ms` e `intervalo_max_ms` em fatias curtas de 20 ms para responder rapido ao encerramento (`'q'` ou fim do tempo).

## 2. Cenarios Configurados

| Cenario | Arquivo | Duracao | Max. Veic. | Intervalo (ms) | Velocidade (ms/cel) | Entradas (N,L,O,S) | Saidas (N,O,L,S) | Seed |
| :--- | :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| Fluxo Baixo | `cenarios/baixo.cfg` | 20 s | 20 | 600 - 1200 | 90 - 150 | 1,1,0,1 | 1,1,1,0 | 101 |
| Fluxo Medio | `cenarios/medio.cfg` | 30 s | 60 | 250 - 600 | 70 - 180 | 1,1,1,1 | 1,1,1,1 | 202 |
| Fluxo Alto | `cenarios/alto.cfg` | 40 s | 150 | 80 - 200 | 60 - 220 | 1,1,1,1 | 1,0,1,1 | 303 |

- **Fluxo Baixo:** simula horario fora de pico, com menos acessos ativos e chegadas espacadas.
- **Fluxo Medio:** simula operacao regular com todos os acessos abertos e maior variacao de velocidades.
- **Fluxo Alto:** simula horario de pico com chegadas frequentes, maior dispersao de velocidade e fechamento da saida Oeste para induzir concentracao de trafego no anel.

## 3. Estatisticas Coletadas e Sincronizacao

Todas as metricas ficam na struct `Stats` protegida por `Stats.lock` (`src/stats.c`):
- **Contadores de fluxo:** `gerados`, `entraram` e `concluidos` (veiculos que alcancaram a saida antes do encerramento).
- **Tempos:** `soma_espera_ms` (criacao ate ocupar a entrada), `max_espera_ms` (pior espera registrada) e `soma_viagem_ms` (entrada ate saida), usados para calcular espera media e viagem media.
- **Filas por entrada:** `fila_atual[i]` e `fila_max[i]`, atualizadas com `stats_fila_delta`.

A `interface_thread` (`src/interface.c`) e o resumo final (`src/main.c`) leem os dados por `stats_snapshot`, que copia os campos numericos sob `Stats.lock` sem bloquear o fluxo dos veiculos, combinando com `mapa_snapshot` para exibir a grade 25x25 em `ncurses` de forma consistente.

## 4. Interpretacao das Metricas

- **Vazao media (`concluidos / duracao`):** mede a capacidade efetiva de escoamento da rotatoria no cenario. Se `gerados` cresce muito acima de `concluidos` mesmo apos o transiente inicial, a via atingiu saturacao.
- **Espera media e maxima:** indicam retencao nos acessos antes de entrar na pista. Espera maxima alta em comparacao a media aponta bloqueios pontuais causados por veiculos lentos ou disputas no anel.
- **Viagem media:** reflete a fluidez interna. Aumento expressivo em relacao ao tempo livre (numero de celulas x velocidade media) evidencia congestionamento dentro do anel.
- **Fila maxima por entrada:** localiza exatamente quais acessos sofrem mais retencao, orientando intervencoes como abertura de faixas adicionais, ajuste de acessos ou implantacao de semaforos.
