#ifndef COMMON_H
#define COMMON_H
#include <pthread.h>
#include <stdint.h>
#include <stdatomic.h>
#include <time.h>

#define GRID_W 25
#define GRID_H 25
#define MAX_ACESSOS 8

/* bitmask de direções de saída permitidas a partir de uma célula */
#define DIR_CIMA  1
#define DIR_BAIXO 2
#define DIR_ESQ   4
#define DIR_DIR   8

typedef enum { CEL_FORA=0, CEL_PISTA, CEL_ANEL, CEL_ENTRADA, CEL_SAIDA } TipoCelula;

typedef struct { int x, y; } Pos;          /* x = coluna, y = linha */

typedef struct {
    TipoCelula tipo;
    unsigned char dirs;       /* pode ter 2 bits (bifurcação) */
    int ocupante;             /* id do veículo ou -1; protegido por lock */
    pthread_mutex_t lock;
} Celula;

typedef struct {
    Celula cel[GRID_H][GRID_W];
    Pos entradas[MAX_ACESSOS]; int n_entradas;
    Pos saidas[MAX_ACESSOS];   int n_saidas;
    int anel_total;           /* nº de células CEL_ANEL */
    int anel_ocupadas;        /* protegido por lock_anel */
    pthread_mutex_t lock_anel;
} Mapa;

typedef struct {
    char nome[64];
    int duracao_s;
    int max_veiculos;
    int intervalo_min_ms, intervalo_max_ms;  /* entre gerações */
    int vel_min_ms, vel_max_ms;              /* ms por célula (menor = mais rápido) */
    int entradas_ativas[MAX_ACESSOS];        /* 1/0 por índice de entrada */
    int saidas_ativas[MAX_ACESSOS];          /* 1/0 por índice de saída */
    unsigned seed;
} Config;

typedef struct {
    pthread_mutex_t lock;
    int gerados, entraram, concluidos;
    double soma_espera_ms, soma_viagem_ms, max_espera_ms;
    int fila_atual[MAX_ACESSOS], fila_max[MAX_ACESSOS];
} Stats;

typedef struct {
    int id;
    int velocidade_ms;
    Pos pos;
    int entrada_idx, saida_idx;
    uint64_t t_criacao_ms;
} Veiculo;

typedef struct Sim {
    Mapa mapa; Stats stats; Config cfg;
    atomic_int rodando;          /* 1 = simulando; 0 = encerrar */
    atomic_int veiculos_ativos;  /* threads de veículo vivas */
    uint64_t t0_ms;
} Sim;

typedef struct { Sim *sim; Veiculo v; } VeiculoArg;  /* arg da thread do veículo (malloc) */

static inline uint64_t agora_ms(void) {
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec*1000 + ts.tv_nsec/1000000;
}

/* ===== API da Pessoa A (mapa.c / veiculo.c) ===== */
int   mapa_carregar(Mapa *m, const char *caminho);   /* 0 = ok */
void  mapa_destruir(Mapa *m);
int   mapa_calcular_rota(Mapa *m, Pos de, Pos para, Pos *rota, int max); /* BFS; retorna nº de passos, 0 se inválida */
int   mapa_ocupar(Mapa *m, int id, Pos p);           /* tenta ocupar (sem bloquear); 1 ok, 0 ocupada */
int   mapa_mover(Mapa *m, int id, Pos de, Pos para); /* tenta mover; 1 ok, 0 não */
void  mapa_liberar(Mapa *m, int id, Pos p);
void  mapa_snapshot(Mapa *m, int ocup[GRID_H][GRID_W]); /* cópia consistente dos ocupantes (-1 = livre) */
void *veiculo_thread(void *arg);                     /* arg = VeiculoArg* (a thread dá free e decrementa veiculos_ativos) */

/* ===== API da Pessoa B (stats.c / config.c / gerador.c / interface.c) ===== */
void  stats_init(Stats *s);
void  stats_gerado(Stats *s);
void  stats_entrou(Stats *s);
void  stats_concluido(Stats *s, double espera_ms, double viagem_ms);
void  stats_fila_delta(Stats *s, int entrada_idx, int delta);
void  stats_snapshot(Stats *s, Stats *out);
int   config_carregar(const char *caminho, Config *c);   /* 0 = ok */
void *gerador_thread(void *arg);                         /* arg = Sim* */
void *interface_thread(void *arg);                       /* arg = Sim*; 'q' põe rodando=0 */
#endif