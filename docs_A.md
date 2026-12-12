# Pessoa A - mapa e veículos

Referência aprovada: W5 Norte com N2 e acessos ao SHN,
**-15.787607, -47.891695**. São quatro entradas e quatro saídas: oito acessos.
A grade 25 x 25 usa uma faixa por sentido e anel anti-horário de 48 células.
Referências: [Google Maps](https://maps.app.goo.gl/Dsur3PzaTuwF1QT17) e
[traçado no OpenStreetMap](https://www.openstreetmap.org/way/41648334).

Compartilhamos ocupantes das células, contador do anel, estatísticas e
indicadores atômicos. Tipos, sentidos e acessos não mudam após carregar.
Cada veículo mantém sua rota e posição localmente.

Ocupar, mover e liberar são seções críticas protegidas por mutex por célula.
Mover altera origem e destino juntos, conferindo dono, adjacência, sentido
e destino livre. As tentativas usam `pthread_mutex_trylock`; se falharem,
liberam os locks anteriores. Liberar pode esperar pelo primeiro mutex,
mas tenta o contador sem bloquear e recua se necessário. Nunca se espera
por outro mutex mantendo um anterior. Não existe lock global; movimentos
independentes podem ocorrer juntos.

`lock_anel` protege o contador nas entradas e saídas do anel. Só entra se
`anel_ocupadas < anel_total - 1`: sobra uma célula livre para a fila circular
avançar. Isso evita o anel completamente cheio; tentar locks sem bloquear
evita espera circular entre mutexes. Não há garantia de justiça.

O snapshot tenta todos os mutexes; se falhar, solta tudo e espera 1 ms.
Com todos adquiridos, copia os ocupantes e libera os locks. A cópia representa
um único estado, sem enxergar movimentos pela metade.

A thread calcula BFS sem incluir a origem, espera na fila, ocupa a entrada,
percorre a rota na sua velocidade e conclui na saída. Espera conta da criação
à entrada; viagem, da entrada à saída. Ao encerrar, limpa fila e célula,
libera o argumento e decrementa `veiculos_ativos`; interrupções não concluem.
Estatísticas usam funções da Pessoa B; os indicadores usam operações atômicas.
O gerador incrementa o contador antes de criar a thread e desfaz se falhar.
Destruir o mapa somente após os joins.

O arquivo contém 625 tokens `tipo+direções` em ordem de linha: `.`, `P`, `A`,
`E`, `S` e máscara hexadecimal (cima=1, baixo=2, esquerda=4, direita=8).
Índices seguem a leitura: entradas norte/leste/oeste/sul; saídas norte/oeste/leste/sul.
Teste isolado em Linux, com substitutos de stats somente no arquivo de teste:

```sh
gcc -Wall -Wextra -pthread src/mapa.c src/veiculo.c tests/test_mapa.c -o /tmp/test_mapa
/tmp/test_mapa
```