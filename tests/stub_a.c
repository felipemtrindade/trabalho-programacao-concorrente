#define _POSIX_C_SOURCE 200809L
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "../src/common.h"

/* Stub simples da API da Pessoa A para testar a parte da Pessoa B isoladamente */

static void definir_cel(Mapa *m, int x, int y, TipoCelula tipo, unsigned char dirs) {
    m->cel[y][x].tipo = tipo;
    m->cel[y][x].dirs = dirs;
}

int mapa_carregar(Mapa *m, const char *caminho) {
    (void)caminho;
    memset(m, 0, sizeof(*m));

    for (int y = 0; y < GRID_H; y++) {
        for (int x = 0; x < GRID_W; x++) {
            m->cel[y][x].tipo = CEL_FORA;
            m->cel[y][x].dirs = 0;
            m->cel[y][x].ocupante = -1;
            pthread_mutex_init(&m->cel[y][x].lock, NULL);
        }
    }
    pthread_mutex_init(&m->lock_anel, NULL);

    /* anel anti-horario de (6,6) ate (18,18) */
    for (int x = 7; x <= 18; x++) definir_cel(m, x, 6, CEL_ANEL, DIR_ESQ);
    for (int y = 6; y <= 17; y++) definir_cel(m, 6, y, CEL_ANEL, DIR_BAIXO);
    for (int x = 6; x <= 17; x++) definir_cel(m, x, 18, CEL_ANEL, DIR_DIR);
    for (int y = 7; y <= 18; y++) definir_cel(m, 18, y, CEL_ANEL, DIR_CIMA);

    /* acessos norte (x=11 entra, x=12 sai) */
    definir_cel(m, 11, 0, CEL_ENTRADA, DIR_BAIXO);
    for (int y = 1; y <= 5; y++) definir_cel(m, 11, y, CEL_PISTA, DIR_BAIXO);
    definir_cel(m, 12, 6, CEL_ANEL, DIR_ESQ | DIR_CIMA);
    for (int y = 5; y >= 1; y--) definir_cel(m, 12, y, CEL_PISTA, DIR_CIMA);
    definir_cel(m, 12, 0, CEL_SAIDA, 0);

    /* acessos oeste (y=12 entra, y=11 sai) */
    definir_cel(m, 0, 12, CEL_ENTRADA, DIR_DIR);
    for (int x = 1; x <= 5; x++) definir_cel(m, x, 12, CEL_PISTA, DIR_DIR);
    definir_cel(m, 6, 11, CEL_ANEL, DIR_BAIXO | DIR_ESQ);
    for (int x = 5; x >= 1; x--) definir_cel(m, x, 11, CEL_PISTA, DIR_ESQ);
    definir_cel(m, 0, 11, CEL_SAIDA, 0);

    /* acessos sul (x=12 entra, x=11 sai) */
    definir_cel(m, 12, 24, CEL_ENTRADA, DIR_CIMA);
    for (int y = 23; y >= 19; y--) definir_cel(m, 12, y, CEL_PISTA, DIR_CIMA);
    definir_cel(m, 11, 18, CEL_ANEL, DIR_DIR | DIR_BAIXO);
    for (int y = 19; y <= 23; y++) definir_cel(m, 11, y, CEL_PISTA, DIR_BAIXO);
    definir_cel(m, 11, 24, CEL_SAIDA, 0);

    /* acessos leste (y=11 entra, y=12 sai) */
    definir_cel(m, 24, 11, CEL_ENTRADA, DIR_ESQ);
    for (int x = 23; x >= 19; x--) definir_cel(m, x, 11, CEL_PISTA, DIR_ESQ);
    definir_cel(m, 18, 12, CEL_ANEL, DIR_CIMA | DIR_DIR);
    for (int x = 19; x <= 23; x++) definir_cel(m, x, 12, CEL_PISTA, DIR_DIR);
    definir_cel(m, 24, 12, CEL_SAIDA, 0);

    for (int y = 0; y < GRID_H; y++) {
        for (int x = 0; x < GRID_W; x++) {
            if (m->cel[y][x].tipo == CEL_ENTRADA && m->n_entradas < MAX_ACESSOS) {
                m->entradas[m->n_entradas++] = (Pos){ x, y };
            } else if (m->cel[y][x].tipo == CEL_SAIDA && m->n_saidas < MAX_ACESSOS) {
                m->saidas[m->n_saidas++] = (Pos){ x, y };
            } else if (m->cel[y][x].tipo == CEL_ANEL) {
                m->anel_total++;
            }
        }
    }
    return 0;
}

void mapa_destruir(Mapa *m) {
    for (int y = 0; y < GRID_H; y++) {
        for (int x = 0; x < GRID_W; x++) {
            pthread_mutex_destroy(&m->cel[y][x].lock);
        }
    }
    pthread_mutex_destroy(&m->lock_anel);
}

int mapa_calcular_rota(Mapa *m, Pos de, Pos para, Pos *rota, int max) {
    int vis[GRID_H][GRID_W];
    Pos pai[GRID_H][GRID_W];
    Pos fila[GRID_H * GRID_W];
    int ini = 0, fim = 0;

    memset(vis, 0, sizeof(vis));
    vis[de.y][de.x] = 1;
    fila[fim++] = de;

    const int dx[4] = { 0, 0, -1, 1 };
    const int dy[4] = { -1, 1, 0, 0 };
    const unsigned char bit[4] = { DIR_CIMA, DIR_BAIXO, DIR_ESQ, DIR_DIR };

    while (ini < fim) {
        Pos cur = fila[ini++];
        if (cur.x == para.x && cur.y == para.y) {
            Pos rev[GRID_H * GRID_W];
            int n = 0;
            while (!(cur.x == de.x && cur.y == de.y)) {
                rev[n++] = cur;
                cur = pai[cur.y][cur.x];
            }
            if (n > max) return 0;
            for (int i = 0; i < n; i++) {
                rota[i] = rev[n - 1 - i];
            }
            return n;
        }
        unsigned char dirs = m->cel[cur.y][cur.x].dirs;
        for (int d = 0; d < 4; d++) {
            if (!(dirs & bit[d])) continue;
            int nx = cur.x + dx[d];
            int ny = cur.y + dy[d];
            if (nx < 0 || nx >= GRID_W || ny < 0 || ny >= GRID_H) continue;
            if (vis[ny][nx] || m->cel[ny][nx].tipo == CEL_FORA) continue;
            vis[ny][nx] = 1;
            pai[ny][nx] = cur;
            fila[fim++] = (Pos){ nx, ny };
        }
    }
    return 0;
}

int mapa_ocupar(Mapa *m, int id, Pos p) {
    int ok = 0;
    if (pthread_mutex_trylock(&m->cel[p.y][p.x].lock) != 0) return 0;
    if (m->cel[p.y][p.x].ocupante == -1) {
        m->cel[p.y][p.x].ocupante = id;
        ok = 1;
    }
    pthread_mutex_unlock(&m->cel[p.y][p.x].lock);
    return ok;
}

int mapa_mover(Mapa *m, int id, Pos de, Pos para) {
    if (pthread_mutex_trylock(&m->cel[de.y][de.x].lock) != 0) return 0;
    if (pthread_mutex_trylock(&m->cel[para.y][para.x].lock) != 0) {
        pthread_mutex_unlock(&m->cel[de.y][de.x].lock);
        return 0;
    }
    int ok = 0;
    if (m->cel[de.y][de.x].ocupante == id && m->cel[para.y][para.x].ocupante == -1) {
        m->cel[para.y][para.x].ocupante = id;
        m->cel[de.y][de.x].ocupante = -1;
        ok = 1;
    }
    pthread_mutex_unlock(&m->cel[para.y][para.x].lock);
    pthread_mutex_unlock(&m->cel[de.y][de.x].lock);
    return ok;
}

void mapa_liberar(Mapa *m, int id, Pos p) {
    pthread_mutex_lock(&m->cel[p.y][p.x].lock);
    if (m->cel[p.y][p.x].ocupante == id) {
        m->cel[p.y][p.x].ocupante = -1;
    }
    pthread_mutex_unlock(&m->cel[p.y][p.x].lock);
}

void mapa_snapshot(Mapa *m, int ocup[GRID_H][GRID_W]) {
    for (int y = 0; y < GRID_H; y++) {
        for (int x = 0; x < GRID_W; x++) {
            pthread_mutex_lock(&m->cel[y][x].lock);
            ocup[y][x] = m->cel[y][x].ocupante;
            pthread_mutex_unlock(&m->cel[y][x].lock);
        }
    }
}

void *veiculo_thread(void *arg) {
    VeiculoArg *va = (VeiculoArg *)arg;
    Sim *sim = va->sim;
    Veiculo v = va->v;
    free(va);

    Pos rota[GRID_W * GRID_H];
    int passos = mapa_calcular_rota(&sim->mapa,
                                    sim->mapa.entradas[v.entrada_idx],
                                    sim->mapa.saidas[v.saida_idx],
                                    rota, GRID_W * GRID_H);
    if (passos <= 0) {
        atomic_fetch_sub(&sim->veiculos_ativos, 1);
        return NULL;
    }

    stats_fila_delta(&sim->stats, v.entrada_idx, 1);
    int entrou = 0;
    while (atomic_load(&sim->rodando)) {
        if (mapa_ocupar(&sim->mapa, v.id, v.pos)) {
            entrou = 1;
            break;
        }
        struct timespec ts = { 0, 10000000L };
        nanosleep(&ts, NULL);
    }
    stats_fila_delta(&sim->stats, v.entrada_idx, -1);

    if (!entrou) {
        atomic_fetch_sub(&sim->veiculos_ativos, 1);
        return NULL;
    }

    uint64_t t_entrada = agora_ms();
    double espera_ms = (double)(t_entrada - v.t_criacao_ms);
    stats_entrou(&sim->stats);

    int i = 0;
    while (i < passos && atomic_load(&sim->rodando)) {
        struct timespec ts = { v.velocidade_ms / 1000, (long)(v.velocidade_ms % 1000) * 1000000L };
        nanosleep(&ts, NULL);
        while (atomic_load(&sim->rodando)) {
            if (mapa_mover(&sim->mapa, v.id, v.pos, rota[i])) {
                v.pos = rota[i];
                i++;
                break;
            }
            struct timespec wait_ts = { 0, 10000000L };
            nanosleep(&wait_ts, NULL);
        }
    }

    mapa_liberar(&sim->mapa, v.id, v.pos);
    if (i == passos) {
        double viagem_ms = (double)(agora_ms() - t_entrada);
        stats_concluido(&sim->stats, espera_ms, viagem_ms);
    }

    atomic_fetch_sub(&sim->veiculos_ativos, 1);
    return NULL;
}
