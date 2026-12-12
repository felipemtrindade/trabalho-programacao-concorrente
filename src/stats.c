#include <string.h>
#include "common.h"

void stats_init(Stats *s) {
    memset(s, 0, sizeof(*s));
    pthread_mutex_init(&s->lock, NULL);
}

void stats_gerado(Stats *s) {
    pthread_mutex_lock(&s->lock);
    s->gerados++;
    pthread_mutex_unlock(&s->lock);
}

void stats_entrou(Stats *s) {
    pthread_mutex_lock(&s->lock);
    s->entraram++;
    pthread_mutex_unlock(&s->lock);
}

void stats_concluido(Stats *s, double espera_ms, double viagem_ms) {
    pthread_mutex_lock(&s->lock);
    s->concluidos++;
    s->soma_espera_ms += espera_ms;
    s->soma_viagem_ms += viagem_ms;
    if (espera_ms > s->max_espera_ms) {
        s->max_espera_ms = espera_ms;
    }
    pthread_mutex_unlock(&s->lock);
}

void stats_fila_delta(Stats *s, int entrada_idx, int delta) {
    if (entrada_idx < 0 || entrada_idx >= MAX_ACESSOS) {
        return;
    }
    pthread_mutex_lock(&s->lock);
    s->fila_atual[entrada_idx] += delta;
    if (s->fila_atual[entrada_idx] < 0) {
        s->fila_atual[entrada_idx] = 0;
    }
    if (s->fila_atual[entrada_idx] > s->fila_max[entrada_idx]) {
        s->fila_max[entrada_idx] = s->fila_atual[entrada_idx];
    }
    pthread_mutex_unlock(&s->lock);
}

void stats_snapshot(Stats *s, Stats *out) {
    /* copia apenas os dados numericos para nao copiar o mutex travado */
    memset(out, 0, sizeof(*out));
    pthread_mutex_lock(&s->lock);
    out->gerados = s->gerados;
    out->entraram = s->entraram;
    out->concluidos = s->concluidos;
    out->soma_espera_ms = s->soma_espera_ms;
    out->soma_viagem_ms = s->soma_viagem_ms;
    out->max_espera_ms = s->max_espera_ms;
    memcpy(out->fila_atual, s->fila_atual, sizeof(s->fila_atual));
    memcpy(out->fila_max, s->fila_max, sizeof(s->fila_max));
    pthread_mutex_unlock(&s->lock);
}
