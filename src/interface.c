#define _POSIX_C_SOURCE 200809L
#include <ncurses.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include "common.h"

#define PAR_ENTRADA 1
#define PAR_SAIDA   2
#define PAR_ANEL    3
#define PAR_PISTA   4
#define PAR_VEICULO 5

static char simbolo_direcao(TipoCelula tipo, unsigned char dirs) {
    if (tipo == CEL_FORA) {
        return ' ';
    }
    if (tipo == CEL_SAIDA) {
        return 'S';
    }
    if (dirs == DIR_CIMA)  return '^';
    if (dirs == DIR_BAIXO) return 'v';
    if (dirs == DIR_ESQ)   return '<';
    if (dirs == DIR_DIR)   return '>';
    if (dirs != 0)         return '+'; /* bifurcacao */
    return '.';
}

static void desenhar_estatisticas(int lin, int col, Sim *sim, const Stats *st, double decorrido_s) {
    double espera_med = (st->concluidos > 0) ? (st->soma_espera_ms / st->concluidos) : 0.0;
    double viagem_med = (st->concluidos > 0) ? (st->soma_viagem_ms / st->concluidos) : 0.0;
    int ativos = atomic_load(&sim->veiculos_ativos);

    mvprintw(lin++, col, "=== ESTATISTICAS ===");
    mvprintw(lin++, col, "Cenario: %s", sim->cfg.nome);
    mvprintw(lin++, col, "Tempo:   %.1fs / %ds", decorrido_s, sim->cfg.duracao_s);
    mvprintw(lin++, col, "Ativos:  %d", ativos);
    mvprintw(lin++, col, "Gerados: %d / %d", st->gerados, sim->cfg.max_veiculos);
    mvprintw(lin++, col, "Entraram:%d", st->entraram);
    mvprintw(lin++, col, "Saidas:  %d", st->concluidos);
    mvprintw(lin++, col, "Esp med: %.1f ms", espera_med);
    mvprintw(lin++, col, "Esp max: %.1f ms", st->max_espera_ms);
    mvprintw(lin++, col, "Vgm med: %.1f ms", viagem_med);
    lin++;

    mvprintw(lin++, col, "Filas (atual / max):");
    for (int i = 0; i < sim->mapa.n_entradas; i++) {
        mvprintw(lin++, col, " E%d: %2d / %2d%s",
                 i, st->fila_atual[i], st->fila_max[i],
                 sim->cfg.entradas_ativas[i] ? "" : " (off)");
    }
    lin++;

    mvprintw(lin++, col, "Legenda:");
    attron(COLOR_PAIR(PAR_ENTRADA) | A_BOLD);
    mvprintw(lin++, col, " Verde   = Entrada");
    attroff(COLOR_PAIR(PAR_ENTRADA) | A_BOLD);
    attron(COLOR_PAIR(PAR_SAIDA) | A_BOLD);
    mvprintw(lin++, col, " Vermelho= Saida");
    attroff(COLOR_PAIR(PAR_SAIDA) | A_BOLD);
    attron(COLOR_PAIR(PAR_VEICULO) | A_BOLD);
    mvprintw(lin++, col, " Amarelo = Veiculo (ID)");
    attroff(COLOR_PAIR(PAR_VEICULO) | A_BOLD);
    mvprintw(lin++, col, " ^ v < > = Sentido (+ bif.)");
    lin++;
    mvprintw(lin++, col, "Pressione 'q' para encerrar");
}

/* modo texto simples quando nao ha terminal interativo (ex.: teste automatizado) */
static void interface_modo_texto(Sim *sim) {
    int ocup[GRID_H][GRID_W];
    Stats st;

    while (atomic_load(&sim->rodando)) {
        mapa_snapshot(&sim->mapa, ocup);
        stats_snapshot(&sim->stats, &st);
        double decorrido_s = (double)(agora_ms() - sim->t0_ms) / 1000.0;
        printf("[%.1fs] ativos=%d gerados=%d entraram=%d concluidos=%d\n",
               decorrido_s, atomic_load(&sim->veiculos_ativos),
               st.gerados, st.entraram, st.concluidos);
        fflush(stdout);

        struct timespec ts = { 0, 500000000L }; /* 500 ms */
        nanosleep(&ts, NULL);
    }
}

void *interface_thread(void *arg) {
    Sim *sim = (Sim *)arg;
    int ocup[GRID_H][GRID_W];
    Stats st;

    if (!isatty(STDOUT_FILENO) || !isatty(STDIN_FILENO)) {
        interface_modo_texto(sim);
        return NULL;
    }

    initscr();
    cbreak();
    noecho();
    curs_set(0);
    nodelay(stdscr, TRUE);
    keypad(stdscr, TRUE);

    if (has_colors()) {
        start_color();
        init_pair(PAR_ENTRADA, COLOR_GREEN, COLOR_BLACK);
        init_pair(PAR_SAIDA,   COLOR_RED,   COLOR_BLACK);
        init_pair(PAR_ANEL,    COLOR_CYAN,  COLOR_BLACK);
        init_pair(PAR_PISTA,   COLOR_WHITE, COLOR_BLACK);
        init_pair(PAR_VEICULO, COLOR_BLACK, COLOR_YELLOW);
    }

    while (atomic_load(&sim->rodando)) {
        mapa_snapshot(&sim->mapa, ocup);
        stats_snapshot(&sim->stats, &st);
        double decorrido_s = (double)(agora_ms() - sim->t0_ms) / 1000.0;

        erase();
        mvprintw(0, 0, "Simulacao de Rotatoria - %s (t=%.1fs/%ds)",
                 sim->cfg.nome, decorrido_s, sim->cfg.duracao_s);

        for (int y = 0; y < GRID_H; y++) {
            for (int x = 0; x < GRID_W; x++) {
                int lin = y + 2;
                int col = x * 3;
                int id = ocup[y][x];
                TipoCelula tipo = sim->mapa.cel[y][x].tipo;

                if (id >= 0) {
                    attron(COLOR_PAIR(PAR_VEICULO) | A_BOLD);
                    mvprintw(lin, col, "%02d ", id % 100);
                    attroff(COLOR_PAIR(PAR_VEICULO) | A_BOLD);
                } else if (tipo == CEL_ENTRADA) {
                    char c = simbolo_direcao(tipo, sim->mapa.cel[y][x].dirs);
                    attron(COLOR_PAIR(PAR_ENTRADA) | A_BOLD);
                    mvprintw(lin, col, " %c ", c);
                    attroff(COLOR_PAIR(PAR_ENTRADA) | A_BOLD);
                } else if (tipo == CEL_SAIDA) {
                    attron(COLOR_PAIR(PAR_SAIDA) | A_BOLD);
                    mvprintw(lin, col, " S ");
                    attroff(COLOR_PAIR(PAR_SAIDA) | A_BOLD);
                } else if (tipo == CEL_ANEL) {
                    char c = simbolo_direcao(tipo, sim->mapa.cel[y][x].dirs);
                    attron(COLOR_PAIR(PAR_ANEL));
                    mvprintw(lin, col, " %c ", c);
                    attroff(COLOR_PAIR(PAR_ANEL));
                } else if (tipo == CEL_PISTA) {
                    char c = simbolo_direcao(tipo, sim->mapa.cel[y][x].dirs);
                    attron(COLOR_PAIR(PAR_PISTA));
                    mvprintw(lin, col, " %c ", c);
                    attroff(COLOR_PAIR(PAR_PISTA));
                }
            }
        }

        if (COLS >= GRID_W * 3 + 30) {
            desenhar_estatisticas(2, GRID_W * 3 + 2, sim, &st, decorrido_s);
        } else {
            desenhar_estatisticas(GRID_H + 3, 0, sim, &st, decorrido_s);
        }

        refresh();

        int tecla = getch();
        if (tecla == 'q' || tecla == 'Q') {
            atomic_store(&sim->rodando, 0);
            break;
        }

        struct timespec ts = { 0, 80000000L }; /* ~12 FPS */
        nanosleep(&ts, NULL);
    }

    endwin();
    return NULL;
}
