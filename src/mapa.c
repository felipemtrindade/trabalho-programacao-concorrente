#include "mapa.h"
#include <stdio.h>
#include <string.h>

static const int dx[4] = {0, 0, -1, 1};
static const int dy[4] = {-1, 1, 0, 0};
static const int bits[4] = {DIR_CIMA, DIR_BAIXO, DIR_ESQ, DIR_DIR};

static int dentro(Pos p){
    return p.x >= 0 && p.x < GRID_W && p.y >= 0 && p.y < GRID_H;
}

static void pausa(void){
    struct timespec t = {0, 1000000};
    nanosleep(&t, NULL);
}

int mapa_carregar(Mapa *m, const char *caminho){
    if(!m || !caminho) return -1;
    FILE *f = fopen(caminho, "r");
    if(!f) return -1;
    memset(m, 0, sizeof(*m));
    int inicializadas = 0;
    if(pthread_mutex_init(&m->lock_anel, NULL) != 0){
        fclose(f);
        return -1;
    }
    for(int y = 0; y < GRID_H; y++){
        for(int x = 0; x < GRID_W; x++){
            char token[4];
            if(fscanf(f, "%3s", token) != 1 || strlen(token) != 2) goto erro;
            const char *hexadecimal = "0123456789ABCDEF";
            const char *digito = strchr(hexadecimal, token[1]);
            if(!digito) goto erro;
            Celula *c = &m->cel[y][x];
            c->dirs = (unsigned char)(digito - hexadecimal);
            switch(token[0]){
                case '.': c->tipo = CEL_FORA; break;
                case 'P': c->tipo = CEL_PISTA; break;
                case 'A': c->tipo = CEL_ANEL; m->anel_total++; break;
                case 'E':
                    if(m->n_entradas == MAX_ACESSOS) goto erro;
                    c->tipo = CEL_ENTRADA;
                    m->entradas[m->n_entradas++] = (Pos){x, y};
                    break;
                case 'S':
                    if(m->n_saidas == MAX_ACESSOS) goto erro;
                    c->tipo = CEL_SAIDA;
                    m->saidas[m->n_saidas++] = (Pos){x, y};
                    break;
                default: goto erro;
            }
            if((c->tipo == CEL_FORA || c->tipo == CEL_SAIDA) ? c->dirs != 0 : c->dirs == 0) goto erro;
            c->ocupante = -1;
            if(pthread_mutex_init(&c->lock, NULL) != 0) goto erro;
            inicializadas++;
        }
    }
    char extra[2];
    if(fscanf(f, "%1s", extra) != EOF || ferror(f) ||
       m->n_entradas == 0 || m->n_saidas == 0 || m->anel_total < 2) goto erro;
    for(int y = 0; y < GRID_H; y++){
        for(int x = 0; x < GRID_W; x++){
            for(int d = 0; d < 4; d++){
                Pos p = {x + dx[d], y + dy[d]};
                if((m->cel[y][x].dirs & bits[d]) &&
                   (!dentro(p) || m->cel[p.y][p.x].tipo == CEL_FORA)) goto erro;
            }
        }
    }
    fclose(f);
    return 0;
erro:
    for(int i = 0; i < inicializadas; i++){
        pthread_mutex_destroy(&m->cel[i / GRID_W][i % GRID_W].lock);
    }
    pthread_mutex_destroy(&m->lock_anel);
    fclose(f);
    return -1;
}

void mapa_destruir(Mapa *m){
    for(int y = 0; y < GRID_H; y++){
        for(int x = 0; x < GRID_W; x++) pthread_mutex_destroy(&m->cel[y][x].lock);
    }
    pthread_mutex_destroy(&m->lock_anel);
}

int mapa_calcular_rota(Mapa *m, Pos de, Pos para, Pos *rota, int max){
    if(!m || !rota || max <= 0 || !dentro(de) || !dentro(para) ||
       m->cel[de.y][de.x].tipo == CEL_FORA || m->cel[para.y][para.x].tipo == CEL_FORA) return 0;
    int anterior[GRID_H * GRID_W];
    int fila[GRID_H * GRID_W], inicio = 0, fim = 0;
    for(int i = 0; i < GRID_H * GRID_W; i++) anterior[i] = -1;
    int origem = de.y * GRID_W + de.x, destino = para.y * GRID_W + para.x;
    fila[fim++] = origem;
    anterior[origem] = origem;
    while(inicio < fim && anterior[destino] == -1){
        int atual = fila[inicio++];
        Pos p = {atual % GRID_W, atual / GRID_W};
        for(int d = 0; d < 4; d++){
            Pos q = {p.x + dx[d], p.y + dy[d]};
            if(!(m->cel[p.y][p.x].dirs & bits[d]) || !dentro(q) ||
               m->cel[q.y][q.x].tipo == CEL_FORA) continue;
            int indice = q.y * GRID_W + q.x;
            if(anterior[indice] != -1) continue;
            anterior[indice] = atual;
            fila[fim++] = indice;
        }
    }
    if(anterior[destino] == -1) return 0;
    int n = 0;
    for(int i = destino; i != origem; i = anterior[i]) n++;
    if(n > max) return 0;
    int i = destino;
    for(int j = n - 1; j >= 0; j--){
        rota[j] = (Pos){i % GRID_W, i / GRID_W};
        i = anterior[i];
    }
    return n;
}

int mapa_ocupar(Mapa *m, int id, Pos p){
    if(!m || id < 0 || !dentro(p) || m->cel[p.y][p.x].tipo == CEL_FORA) return 0;
    Celula *c = &m->cel[p.y][p.x];
    if(pthread_mutex_trylock(&c->lock) != 0) return 0;
    int ok = 0;
    if(c->ocupante == -1){
        if(c->tipo != CEL_ANEL){
            c->ocupante = id;
            ok = 1;
        }else if(pthread_mutex_trylock(&m->lock_anel) == 0){
            if(m->anel_ocupadas < m->anel_total - 1){
                c->ocupante = id;
                m->anel_ocupadas++;
                ok = 1;
            }
            pthread_mutex_unlock(&m->lock_anel);
        }
    }
    pthread_mutex_unlock(&c->lock);
    return ok;
}

int mapa_mover(Mapa *m, int id, Pos de, Pos para){
    if(!m || id < 0 || !dentro(de) || !dentro(para)) return 0;
    int direcao = 0;
    for(int d = 0; d < 4; d++){
        if(para.x == de.x + dx[d] && para.y == de.y + dy[d]) direcao = bits[d];
    }
    Celula *a = &m->cel[de.y][de.x], *b = &m->cel[para.y][para.x];
    if(!direcao || !(a->dirs & direcao) || a->tipo == CEL_FORA || b->tipo == CEL_FORA) return 0;
    if(pthread_mutex_trylock(&a->lock) != 0) return 0;
    if(pthread_mutex_trylock(&b->lock) != 0){
        pthread_mutex_unlock(&a->lock);
        return 0;
    }
    int delta = (b->tipo == CEL_ANEL) - (a->tipo == CEL_ANEL);
    int ok = 0, travou_anel = 0;
    if(a->ocupante == id && b->ocupante == -1){
        /* O contador muda junto com a entrada ou saida do anel. */
        if(delta == 0 || (travou_anel = pthread_mutex_trylock(&m->lock_anel) == 0)){
            if(delta <= 0 || m->anel_ocupadas < m->anel_total - 1){
                b->ocupante = id;
                a->ocupante = -1;
                if(delta) m->anel_ocupadas += delta;
                ok = 1;
            }
            if(travou_anel) pthread_mutex_unlock(&m->lock_anel);
        }
    }
    pthread_mutex_unlock(&b->lock);
    pthread_mutex_unlock(&a->lock);
    return ok;
}

void mapa_liberar(Mapa *m, int id, Pos p){
    if(!m || id < 0 || !dentro(p)) return;
    Celula *c = &m->cel[p.y][p.x];
    for(;;){
        pthread_mutex_lock(&c->lock);
        if(c->ocupante != id){
            pthread_mutex_unlock(&c->lock);
            return;
        }
        if(c->tipo != CEL_ANEL || pthread_mutex_trylock(&m->lock_anel) == 0){
            c->ocupante = -1;
            if(c->tipo == CEL_ANEL){
                m->anel_ocupadas--;
                pthread_mutex_unlock(&m->lock_anel);
            }
            pthread_mutex_unlock(&c->lock);
            return;
        }
        pthread_mutex_unlock(&c->lock);
        pausa();
    }
}

void mapa_snapshot(Mapa *m, int ocup[GRID_H][GRID_W]){
    if(!m || !ocup) return;
    for(;;){
        int n = 0;
        /* Se faltar um lock, solta todos antes de tentar de novo. */
        while(n < GRID_H * GRID_W &&
              pthread_mutex_trylock(&m->cel[n / GRID_W][n % GRID_W].lock) == 0) n++;
        int completo = n == GRID_H * GRID_W;
        if(completo){
            for(int y = 0; y < GRID_H; y++){
                for(int x = 0; x < GRID_W; x++) ocup[y][x] = m->cel[y][x].ocupante;
            }
        }
        while(n > 0){
            n--;
            pthread_mutex_unlock(&m->cel[n / GRID_W][n % GRID_W].lock);
        }
        if(completo) return;
        pausa();
    }
}