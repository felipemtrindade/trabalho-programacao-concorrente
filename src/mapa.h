#ifndef MAPA_H
#define MAPA_H
#include "common.h"

/* Arquivo: 25 linhas de 25 tokens tipo+mascara hexadecimal.
   Tipos: . (fora), P (pista), A (anel), E (entrada), S (saida).
   Ex.: A9 permite cima e direita. Fora usa .0; saida usa S0.
   Entradas e saidas recebem indices na ordem de leitura.
   Carregar antes das threads; destruir somente depois dos joins.
   Falha no carregamento ja desfaz os mutexes inicializados.
   Rota nao inclui a origem; max conta posicoes do vetor.
   Tipos e direcoes ficam imutaveis durante a simulacao. */
#endif