#include "../src/mapa.h"
#include "../src/veiculo.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Substitutos de stats apenas para testar A sem os arquivos de B. */
void stats_entrou(Stats *s){
    pthread_mutex_lock(&s->lock);
    s->entraram++;
    pthread_mutex_unlock(&s->lock);
}

void stats_concluido(Stats *s, double espera_ms, double viagem_ms){
    pthread_mutex_lock(&s->lock);
    s->concluidos++;
    s->soma_espera_ms += espera_ms;
    s->soma_viagem_ms += viagem_ms;
    if(espera_ms > s->max_espera_ms) s->max_espera_ms = espera_ms;
    pthread_mutex_unlock(&s->lock);
}

void stats_fila_delta(Stats *s, int entrada_idx, int delta){
    pthread_mutex_lock(&s->lock);
    s->fila_atual[entrada_idx] += delta;
    assert(s->fila_atual[entrada_idx] >= 0);
    if(s->fila_atual[entrada_idx] > s->fila_max[entrada_idx]){
        s->fila_max[entrada_idx] = s->fila_atual[entrada_idx];
    }
    pthread_mutex_unlock(&s->lock);
}

static void pausa(void){
    struct timespec t = {0, 1000000};
    nanosleep(&t, NULL);
}

static int iguais(Pos a, Pos b){
    return a.x == b.x && a.y == b.y;
}

static void conferir_vazio(Mapa *m){
    int ocup[GRID_H][GRID_W];
    mapa_snapshot(m, ocup);
    for(int y = 0; y < GRID_H; y++){
        for(int x = 0; x < GRID_W; x++) assert(ocup[y][x] == -1);
    }
    pthread_mutex_lock(&m->lock_anel);
    assert(m->anel_ocupadas == 0);
    pthread_mutex_unlock(&m->lock_anel);
}

static void testar_rotas(Mapa *m){
    assert(m->n_entradas == 4 && m->n_saidas == 4);
    Pos rota[GRID_H * GRID_W];
    for(int i = 0; i < m->n_entradas; i++){
        for(int j = 0; j < m->n_saidas; j++){
            Pos anterior = m->entradas[i];
            int n = mapa_calcular_rota(m, anterior, m->saidas[j], rota, GRID_H * GRID_W);
            assert(n > 0 && iguais(rota[n - 1], m->saidas[j]));
            assert(mapa_ocupar(m, 7, anterior));
            for(int k = 0; k < n; k++){
                assert(abs(rota[k].x - anterior.x) + abs(rota[k].y - anterior.y) == 1);
                assert(mapa_mover(m, 7, anterior, rota[k]));
                anterior = rota[k];
            }
            mapa_liberar(m, 7, anterior);
            assert(mapa_calcular_rota(m, m->entradas[i], m->saidas[j], rota, n - 1) == 0);
        }
    }
    assert(mapa_calcular_rota(m, (Pos){-1, 0}, m->saidas[0], rota, 625) == 0);
    assert(mapa_calcular_rota(m, m->saidas[0], m->entradas[0], rota, 625) == 0);
    assert(mapa_calcular_rota(m, m->entradas[0], m->saidas[0], NULL, 625) == 0);
    conferir_vazio(m);
}

static void testar_ocupacao(Mapa *m){
    Pos p = m->entradas[0], rota[625];
    assert(mapa_calcular_rota(m, p, m->saidas[0], rota, 625) > 0);
    Pos q = rota[0];
    assert(!mapa_ocupar(m, -1, p));
    assert(!mapa_ocupar(m, 1, (Pos){0, 0}));
    assert(mapa_ocupar(m, 1, p));
    assert(!mapa_ocupar(m, 2, p));
    assert(!mapa_mover(m, 2, p, q));
    assert(!mapa_mover(m, 1, p, p));
    assert(!mapa_mover(m, 1, p, rota[1]));
    mapa_liberar(m, 2, p);
    assert(!mapa_ocupar(m, 2, p));
    assert(mapa_ocupar(m, 2, q));
    assert(!mapa_mover(m, 1, p, q));
    mapa_liberar(m, 2, q);
    pthread_mutex_lock(&m->cel[q.y][q.x].lock);
    assert(!mapa_mover(m, 1, p, q));
    assert(!mapa_ocupar(m, 3, q));
    /* Falhar no destino precisa liberar o lock da origem. */
    assert(pthread_mutex_trylock(&m->cel[p.y][p.x].lock) == 0);
    pthread_mutex_unlock(&m->cel[p.y][p.x].lock);
    pthread_mutex_unlock(&m->cel[q.y][q.x].lock);
    assert(mapa_mover(m, 1, p, q));
    assert(!mapa_mover(m, 1, q, p));
    mapa_liberar(m, 1, q);
    conferir_vazio(m);
}

static void testar_limite_anel(Mapa *m){
    Pos anel[625], rota[625];
    int total = 0;
    for(int y = 0; y < GRID_H; y++){
        for(int x = 0; x < GRID_W; x++){
            if(m->cel[y][x].tipo == CEL_ANEL) anel[total++] = (Pos){x, y};
        }
    }
    assert(total == m->anel_total);
    int n = mapa_calcular_rota(m, m->entradas[0], m->saidas[0], rota, 625);
    int i = 0;
    while(i < n && m->cel[rota[i].y][rota[i].x].tipo != CEL_ANEL) i++;
    assert(i > 0 && i < n);
    Pos antes = rota[i - 1], entrada = rota[i];
    for(int k = 0; k < total; k++){
        if(!iguais(anel[k], entrada)) assert(mapa_ocupar(m, 10, anel[k]));
    }
    assert(m->anel_ocupadas == total - 1);
    assert(!mapa_ocupar(m, 11, entrada));
    assert(mapa_ocupar(m, 11, antes));
    assert(!mapa_mover(m, 11, antes, entrada));
    Pos liberada = iguais(anel[0], entrada) ? anel[1] : anel[0];
    mapa_liberar(m, 10, liberada);
    assert(mapa_mover(m, 11, antes, entrada));
    mapa_liberar(m, 11, entrada);
    for(int k = 0; k < total; k++) mapa_liberar(m, 10, anel[k]);
    conferir_vazio(m);
}

typedef struct{
    Mapa *mapa;
    atomic_int pronto, rodando;
    Pos origem, destino;
} Movimento;

static void *mover_repetidamente(void *arg){
    Movimento *mov = arg;
    atomic_store(&mov->pronto, 1);
    while(atomic_load(&mov->rodando)){
        mapa_mover(mov->mapa, 42, mov->origem, mov->destino);
        mapa_mover(mov->mapa, 42, mov->destino, mov->origem);
    }
    return NULL;
}

static void testar_snapshot(Mapa *m){
    Movimento mov;
    mov.mapa = m;
    mov.origem = m->entradas[0];
    mov.destino = (Pos){mov.origem.x, mov.origem.y + 1};
    /* Topologia privada do teste, alterada antes de iniciar a thread. */
    Celula *destino = &m->cel[mov.destino.y][mov.destino.x];
    unsigned char dirs = destino->dirs;
    destino->dirs |= DIR_CIMA;
    atomic_init(&mov.pronto, 0);
    atomic_init(&mov.rodando, 1);
    assert(mapa_ocupar(m, 42, mov.origem));
    pthread_t thread;
    assert(pthread_create(&thread, NULL, mover_repetidamente, &mov) == 0);
    while(!atomic_load(&mov.pronto)) pausa();
    for(int i = 0; i < 1000; i++){
        int ocup[GRID_H][GRID_W], achados = 0;
        mapa_snapshot(m, ocup);
        for(int y = 0; y < GRID_H; y++){
            for(int x = 0; x < GRID_W; x++) achados += ocup[y][x] == 42;
        }
        assert(achados == 1);
    }
    atomic_store(&mov.rodando, 0);
    assert(pthread_join(thread, NULL) == 0);
    destino->dirs = dirs;
    mapa_liberar(m, 42, mov.origem);
    mapa_liberar(m, 42, mov.destino);
    conferir_vazio(m);
}

static void iniciar_sim(Sim *sim, const char *caminho){
    memset(sim, 0, sizeof(*sim));
    assert(mapa_carregar(&sim->mapa, caminho) == 0);
    assert(pthread_mutex_init(&sim->stats.lock, NULL) == 0);
    atomic_init(&sim->rodando, 1);
    atomic_init(&sim->veiculos_ativos, 0);
}

static pthread_t criar_veiculo(Sim *sim, int id, int entrada, int saida, int velocidade){
    VeiculoArg *arg = malloc(sizeof(*arg));
    assert(arg);
    *arg = (VeiculoArg){.sim = sim, .v = {.id = id, .entrada_idx = entrada,
        .saida_idx = saida, .velocidade_ms = velocidade, .t_criacao_ms = agora_ms()}};
    pthread_t thread;
    atomic_fetch_add(&sim->veiculos_ativos, 1);
    assert(pthread_create(&thread, NULL, veiculo_thread, arg) == 0);
    return thread;
}

static void esperar_termino(Sim *sim){
    uint64_t limite = agora_ms() + 15000;
    while(atomic_load(&sim->veiculos_ativos) > 0 && agora_ms() < limite) pausa();
    assert(atomic_load(&sim->veiculos_ativos) == 0);
}

static void destruir_sim(Sim *sim){
    conferir_vazio(&sim->mapa);
    for(int i = 0; i < MAX_ACESSOS; i++) assert(sim->stats.fila_atual[i] == 0);
    pthread_mutex_destroy(&sim->stats.lock);
    mapa_destruir(&sim->mapa);
}

static void testar_veiculos(const char *caminho){
    Sim sim;
    iniciar_sim(&sim, caminho);
    pthread_t threads[80];
    for(int i = 0; i < 80; i++){
        threads[i] = criar_veiculo(&sim, i, i % sim.mapa.n_entradas,
                                 (i / sim.mapa.n_entradas) % sim.mapa.n_saidas, i % 3);
    }
    esperar_termino(&sim);
    for(int i = 0; i < 80; i++) assert(pthread_join(threads[i], NULL) == 0);
    assert(sim.stats.entraram == 80 && sim.stats.concluidos == 80);
    assert(sim.stats.soma_espera_ms >= 0 && sim.stats.soma_viagem_ms >= 0);
    destruir_sim(&sim);
}

static void testar_encerramento(const char *caminho){
    for(int caso = 0; caso < 5; caso++){
        Sim sim;
        iniciar_sim(&sim, caminho);
        Pos entrada = sim.mapa.entradas[0];
        Pos bloqueio = {-1, -1};
        if(caso == 0) assert(mapa_ocupar(&sim.mapa, 900, entrada));
        if(caso == 3){
            Pos rota[625];
            int n = mapa_calcular_rota(&sim.mapa, entrada, sim.mapa.saidas[0], rota, 625);
            for(int i = 1; i < n; i++){
                if(sim.mapa.cel[rota[i - 1].y][rota[i - 1].x].tipo == CEL_ANEL &&
                   sim.mapa.cel[rota[i].y][rota[i].x].tipo != CEL_ANEL){
                    bloqueio = rota[i];
                    break;
                }
            }
            assert(bloqueio.x >= 0 && mapa_ocupar(&sim.mapa, 900, bloqueio));
        }
        if(caso == 4) atomic_store(&sim.rodando, 0);
        pthread_t thread = criar_veiculo(&sim, 1, caso == 2 ? -1 : 0, 0, caso == 3 ? 0 : 10000);
        uint64_t limite = agora_ms() + 2000;
        int pronto = caso == 2 || caso == 4;
        while(!pronto && agora_ms() < limite){
            if(caso == 3){
                pthread_mutex_lock(&sim.mapa.lock_anel);
                pronto = sim.mapa.anel_ocupadas == 1;
                pthread_mutex_unlock(&sim.mapa.lock_anel);
            }else{
                pthread_mutex_lock(&sim.stats.lock);
                pronto = caso == 0 ? sim.stats.fila_atual[0] == 1 : sim.stats.entraram == 1;
                pthread_mutex_unlock(&sim.stats.lock);
            }
            if(!pronto) pausa();
        }
        assert(pronto);
        atomic_store(&sim.rodando, 0);
        esperar_termino(&sim);
        assert(pthread_join(thread, NULL) == 0);
        assert(sim.stats.concluidos == 0);
        if(caso == 0) mapa_liberar(&sim.mapa, 900, entrada);
        if(caso == 3) mapa_liberar(&sim.mapa, 900, bloqueio);
        destruir_sim(&sim);
    }
}

static void testar_arquivo_invalido(void){
    Mapa m;
    const char *caminho = "tests/mapa_invalido.tmp";
    FILE *f = fopen(caminho, "w");
    assert(f);
    fputs(".0 .0 token_invalido\n", f);
    assert(fclose(f) == 0);
    assert(mapa_carregar(&m, caminho) != 0);
    assert(remove(caminho) == 0);
    assert(mapa_carregar(&m, "tests/arquivo_que_nao_existe.txt") != 0);
}

int main(int argc, char **argv){
    const char *caminho = argc > 1 ? argv[1] : "mapas/rotatoria.txt";
    Mapa m;
    assert(mapa_carregar(&m, caminho) == 0);
    testar_rotas(&m);
    testar_ocupacao(&m);
    testar_limite_anel(&m);
    testar_snapshot(&m);
    mapa_destruir(&m);
    testar_arquivo_invalido();
    testar_veiculos(caminho);
    testar_encerramento(caminho);
    puts("OK: rotas, ocupacao, anel, snapshot concorrente e ciclo dos veiculos.");
    return 0;
}