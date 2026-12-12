#define _POSIX_C_SOURCE 200809L
#include <stdlib.h>
#include <time.h>
#include <unistd.h>
#include "common.h"

typedef struct {
    int entrada_idx;
    int saida_idx;
} ParAcesso;

static int sortear_faixa(unsigned *seed, int min_v, int max_v) {
    if (max_v <= min_v) {
        return min_v;
    }
    return min_v + (int)(rand_r(seed) % (unsigned)(max_v - min_v + 1));
}

/* dorme em fatias curtas para responder rapido ao encerramento */
static void dormir_ms(Sim *sim, int total_ms) {
    int restante = total_ms;
    while (restante > 0 && atomic_load(&sim->rodando)) {
        int passo = (restante > 20) ? 20 : restante;
        struct timespec ts = { 0, (long)passo * 1000000L };
        nanosleep(&ts, NULL);
        restante -= passo;
    }
}

/* monta todos os pares validos (entrada, saida) de acordo com o mapa e config */
static int montar_pares_validos(Sim *sim, ParAcesso *pares, int max_pares, int evitar_retorno) {
    int n = 0;
    Pos rota[GRID_W * GRID_H];

    for (int e = 0; e < sim->mapa.n_entradas; e++) {
        if (!sim->cfg.entradas_ativas[e]) {
            continue;
        }
        Pos pe = sim->mapa.entradas[e];

        for (int s = 0; s < sim->mapa.n_saidas; s++) {
            if (!sim->cfg.saidas_ativas[s]) {
                continue;
            }
            Pos ps = sim->mapa.saidas[s];

            if (evitar_retorno) {
                /* evita sair pelo mesmo ramo da entrada (celulas adjacentes) */
                int dist = abs(pe.x - ps.x) + abs(pe.y - ps.y);
                if (dist <= 2) {
                    continue;
                }
            }

            if (mapa_calcular_rota(&sim->mapa, pe, ps, rota, GRID_W * GRID_H) > 0) {
                if (n < max_pares) {
                    pares[n].entrada_idx = e;
                    pares[n].saida_idx = s;
                    n++;
                }
            }
        }
    }
    return n;
}

void *gerador_thread(void *arg) {
    Sim *sim = (Sim *)arg;
    unsigned seed = sim->cfg.seed ? sim->cfg.seed : (unsigned)time(NULL);
    ParAcesso pares[MAX_ACESSOS * MAX_ACESSOS];
    int n_pares;
    int criados = 0;
    int prox_id = 1;

    n_pares = montar_pares_validos(sim, pares, MAX_ACESSOS * MAX_ACESSOS, 1);
    if (n_pares == 0) {
        /* fallback caso a config so tenha entrada e saida no mesmo ramo */
        n_pares = montar_pares_validos(sim, pares, MAX_ACESSOS * MAX_ACESSOS, 0);
    }
    if (n_pares == 0) {
        return NULL;
    }

    while (atomic_load(&sim->rodando) && criados < sim->cfg.max_veiculos) {
        uint64_t decorrido = agora_ms() - sim->t0_ms;
        if (decorrido >= (uint64_t)sim->cfg.duracao_s * 1000ULL) {
            break;
        }

        int escolha = (int)(rand_r(&seed) % (unsigned)n_pares);
        int e_idx = pares[escolha].entrada_idx;
        int s_idx = pares[escolha].saida_idx;

        VeiculoArg *va = malloc(sizeof(VeiculoArg));
        if (!va) {
            break;
        }

        va->sim = sim;
        va->v.id = prox_id++;
        va->v.velocidade_ms = sortear_faixa(&seed, sim->cfg.vel_min_ms, sim->cfg.vel_max_ms);
        va->v.pos = sim->mapa.entradas[e_idx];
        va->v.entrada_idx = e_idx;
        va->v.saida_idx = s_idx;
        va->v.t_criacao_ms = agora_ms();

        /* incrementa antes do pthread_create como exige o contrato da Pessoa A */
        atomic_fetch_add(&sim->veiculos_ativos, 1);

        pthread_t tid;
        if (pthread_create(&tid, NULL, veiculo_thread, va) != 0) {
            atomic_fetch_sub(&sim->veiculos_ativos, 1);
            free(va);
            break;
        }

        pthread_detach(tid);
        stats_gerado(&sim->stats);
        criados++;

        int espera = sortear_faixa(&seed, sim->cfg.intervalo_min_ms, sim->cfg.intervalo_max_ms);
        dormir_ms(sim, espera);
    }

    return NULL;
}
