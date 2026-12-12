#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "common.h"

static void imprimir_resumo(const Sim *sim, const Stats *st, double duracao_real_s) {
    double espera_med = (st->concluidos > 0) ? (st->soma_espera_ms / st->concluidos) : 0.0;
    double viagem_med = (st->concluidos > 0) ? (st->soma_viagem_ms / st->concluidos) : 0.0;
    double vazao_min  = (duracao_real_s > 0.0) ? ((double)st->concluidos / duracao_real_s) * 60.0 : 0.0;

    printf("\n========== RESUMO DA SIMULACAO ==========\n");
    printf("Cenario:          %s\n", sim->cfg.nome);
    printf("Duracao real:     %.2f s (config: %d s)\n", duracao_real_s, sim->cfg.duracao_s);
    printf("Veiculos gerados: %d (max: %d)\n", st->gerados, sim->cfg.max_veiculos);
    printf("Entraram na via:  %d\n", st->entraram);
    printf("Concluidos:       %d\n", st->concluidos);
    printf("Vazao media:      %.2f veiculos/min\n", vazao_min);
    printf("Espera media:     %.2f ms\n", espera_med);
    printf("Espera maxima:    %.2f ms\n", st->max_espera_ms);
    printf("Viagem media:     %.2f ms\n", viagem_med);
    printf("Fila maxima por entrada:\n");
    for (int i = 0; i < sim->mapa.n_entradas; i++) {
        printf("  Entrada %d (%s): max=%d\n",
               i,
               sim->cfg.entradas_ativas[i] ? "ativa" : "inativa",
               st->fila_max[i]);
    }
    printf("=========================================\n");
}

int main(int argc, char *argv[]) {
    const char *cfg_path;
    const char *mapa_path = "mapas/rotatoria.txt";
    Sim sim;
    pthread_t th_gerador, th_interface;
    int criou_gerador = 0, criou_interface = 0;

    if (argc < 2) {
        fprintf(stderr, "Uso: %s <arquivo_cenario.cfg> [caminho_mapa.txt]\n", argv[0]);
        return 1;
    }
    cfg_path = argv[1];
    if (argc >= 3) {
        mapa_path = argv[2];
    }

    memset(&sim, 0, sizeof(sim));

    if (config_carregar(cfg_path, &sim.cfg) != 0) {
        fprintf(stderr, "Erro ao carregar configuracao: %s\n", cfg_path);
        return 1;
    }
    if (mapa_carregar(&sim.mapa, mapa_path) != 0) {
        fprintf(stderr, "Erro ao carregar mapa: %s\n", mapa_path);
        return 1;
    }

    stats_init(&sim.stats);
    atomic_init(&sim.rodando, 1);
    atomic_init(&sim.veiculos_ativos, 0);
    sim.t0_ms = agora_ms();

    if (pthread_create(&th_gerador, NULL, gerador_thread, &sim) == 0) {
        criou_gerador = 1;
    } else {
        fprintf(stderr, "Erro ao criar thread do gerador.\n");
        atomic_store(&sim.rodando, 0);
    }

    if (criou_gerador && pthread_create(&th_interface, NULL, interface_thread, &sim) == 0) {
        criou_interface = 1;
    } else if (criou_gerador) {
        fprintf(stderr, "Erro ao criar thread da interface.\n");
        atomic_store(&sim.rodando, 0);
    }

    /* aguarda o tempo da simulacao ou interrupcao pela tecla 'q' */
    while (atomic_load(&sim.rodando)) {
        uint64_t decorrido = agora_ms() - sim.t0_ms;
        if (decorrido >= (uint64_t)sim.cfg.duracao_s * 1000ULL) {
            break;
        }
        struct timespec ts = { 0, 50000000L }; /* 50 ms */
        nanosleep(&ts, NULL);
    }

    /* encerramento limpo: sinaliza parada, faz join e espera os veiculos */
    atomic_store(&sim.rodando, 0);

    if (criou_gerador) {
        pthread_join(th_gerador, NULL);
    }
    if (criou_interface) {
        pthread_join(th_interface, NULL);
    }

    while (atomic_load(&sim.veiculos_ativos) > 0) {
        struct timespec ts = { 0, 10000000L }; /* 10 ms */
        nanosleep(&ts, NULL);
    }

    double duracao_real_s = (double)(agora_ms() - sim.t0_ms) / 1000.0;
    Stats final_st;
    stats_snapshot(&sim.stats, &final_st);
    imprimir_resumo(&sim, &final_st, duracao_real_s);

    mapa_destruir(&sim.mapa);
    pthread_mutex_destroy(&sim.stats.lock);

    return 0;
}
