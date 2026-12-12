#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "common.h"

/* remove espacos no inicio e no fim da string */
static char *limpar_espacos(char *s) {
    char *fim;
    while (*s && isspace((unsigned char)*s)) {
        s++;
    }
    fim = s + strlen(s);
    while (fim > s && isspace((unsigned char)fim[-1])) {
        fim--;
    }
    *fim = '\0';
    return s;
}

/* le lista separada por virgula do tipo "1,0,1,1" */
static void ler_lista_ativos(const char *valor, int dest[MAX_ACESSOS]) {
    int i = 0;
    const char *p = valor;

    for (int k = 0; k < MAX_ACESSOS; k++) {
        dest[k] = 0;
    }
    while (*p && i < MAX_ACESSOS) {
        while (*p && (isspace((unsigned char)*p) || *p == ',')) {
            p++;
        }
        if (!*p) {
            break;
        }
        dest[i++] = (atoi(p) != 0) ? 1 : 0;
        while (*p && *p != ',') {
            p++;
        }
    }
}

int config_carregar(const char *caminho, Config *c) {
    FILE *f;
    char linha[256];

    if (!caminho || !c) {
        return -1;
    }

    /* valores padrao caso alguma chave nao esteja no arquivo */
    memset(c, 0, sizeof(*c));
    snprintf(c->nome, sizeof(c->nome), "padrao");
    c->duracao_s = 30;
    c->max_veiculos = 40;
    c->intervalo_min_ms = 300;
    c->intervalo_max_ms = 900;
    c->vel_min_ms = 80;
    c->vel_max_ms = 200;
    c->seed = 42;
    for (int i = 0; i < MAX_ACESSOS; i++) {
        c->entradas_ativas[i] = 1;
        c->saidas_ativas[i] = 1;
    }

    f = fopen(caminho, "r");
    if (!f) {
        return -1;
    }

    while (fgets(linha, sizeof(linha), f)) {
        char *eq, *chave, *valor;
        char *comentario = strchr(linha, '#');
        if (comentario) {
            *comentario = '\0';
        }
        eq = strchr(linha, '=');
        if (!eq) {
            continue;
        }
        *eq = '\0';
        chave = limpar_espacos(linha);
        valor = limpar_espacos(eq + 1);
        if (*chave == '\0' || *valor == '\0') {
            continue;
        }

        if (strcmp(chave, "nome") == 0) {
            snprintf(c->nome, sizeof(c->nome), "%s", valor);
        } else if (strcmp(chave, "duracao_s") == 0) {
            c->duracao_s = atoi(valor);
        } else if (strcmp(chave, "max_veiculos") == 0) {
            c->max_veiculos = atoi(valor);
        } else if (strcmp(chave, "intervalo_min_ms") == 0) {
            c->intervalo_min_ms = atoi(valor);
        } else if (strcmp(chave, "intervalo_max_ms") == 0) {
            c->intervalo_max_ms = atoi(valor);
        } else if (strcmp(chave, "vel_min_ms") == 0) {
            c->vel_min_ms = atoi(valor);
        } else if (strcmp(chave, "vel_max_ms") == 0) {
            c->vel_max_ms = atoi(valor);
        } else if (strcmp(chave, "entradas_ativas") == 0) {
            ler_lista_ativos(valor, c->entradas_ativas);
        } else if (strcmp(chave, "saidas_ativas") == 0) {
            ler_lista_ativos(valor, c->saidas_ativas);
        } else if (strcmp(chave, "seed") == 0) {
            c->seed = (unsigned)strtoul(valor, NULL, 10);
        }
    }

    fclose(f);

    /* validacao basica dos intervalos */
    if (c->duracao_s <= 0 || c->max_veiculos <= 0) {
        return -1;
    }
    if (c->intervalo_min_ms < 0 || c->intervalo_max_ms < c->intervalo_min_ms) {
        return -1;
    }
    if (c->vel_min_ms <= 0 || c->vel_max_ms < c->vel_min_ms) {
        return -1;
    }

    return 0;
}
