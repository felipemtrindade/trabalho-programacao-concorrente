#include "veiculo.h"
#include "mapa.h"
#include <errno.h>
#include <stdlib.h>

static void esperar(Sim *sim, int ms){
    while(ms > 0 && atomic_load(&sim->rodando)){
        int parte = ms > 10 ? 10 : ms;
        struct timespec t = {0, parte * 1000000L};
        while(nanosleep(&t, &t) != 0 && errno == EINTR){}
        ms -= parte;
    }
}

void *veiculo_thread(void *arg){
    if(!arg) return NULL;
    VeiculoArg *dados = arg;
    Sim *sim = dados->sim;
    Veiculo v = dados->v;
    free(dados);
    if(!sim) return NULL;
    Pos rota[GRID_H * GRID_W];
    int na_fila = 0, no_mapa = 0;
    if(v.id < 0 || v.velocidade_ms < 0 || v.entrada_idx < 0 ||
       v.entrada_idx >= sim->mapa.n_entradas || v.saida_idx < 0 ||
       v.saida_idx >= sim->mapa.n_saidas) goto fim;
    v.pos = sim->mapa.entradas[v.entrada_idx];
    int n = mapa_calcular_rota(&sim->mapa, v.pos,
                              sim->mapa.saidas[v.saida_idx], rota, GRID_H * GRID_W);
    if(n == 0) goto fim;
    stats_fila_delta(&sim->stats, v.entrada_idx, 1);
    na_fila = 1;
    while(atomic_load(&sim->rodando)){
        if(mapa_ocupar(&sim->mapa, v.id, v.pos)){
            no_mapa = 1;
            break;
        }
        esperar(sim, 2);
    }
    if(!no_mapa) goto fim;
    uint64_t entrada_ms = agora_ms();
    double espera_ms = (double)(entrada_ms - v.t_criacao_ms);
    stats_fila_delta(&sim->stats, v.entrada_idx, -1);
    na_fila = 0;
    stats_entrou(&sim->stats);
    for(int i = 0; i < n; i++){
        esperar(sim, v.velocidade_ms);
        for(;;){
            if(!atomic_load(&sim->rodando)) goto fim;
            if(mapa_mover(&sim->mapa, v.id, v.pos, rota[i])) break;
            esperar(sim, 2);
        }
        v.pos = rota[i];
    }
    stats_concluido(&sim->stats, espera_ms, (double)(agora_ms() - entrada_ms));
fim:
    if(na_fila) stats_fila_delta(&sim->stats, v.entrada_idx, -1);
    if(no_mapa) mapa_liberar(&sim->mapa, v.id, v.pos);
    atomic_fetch_sub(&sim->veiculos_ativos, 1);
    return NULL;
}