#ifndef VEICULO_H
#define VEICULO_H
#include "common.h"

/* O gerador incrementa veiculos_ativos antes do pthread_create e
   desfaz o incremento se a criacao falhar. A thread assume o argumento.
   Fila: da criacao ate ocupar a entrada. Viagem: entrada ate saida.
   Encerramento libera a celula, mas nao registra viagem concluida. */
#endif