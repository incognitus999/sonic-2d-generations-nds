#ifndef PHYSICS_H
#define PHYSICS_H

#define IN_LEFT  1
#define IN_RIGHT 2
#define IN_DOWN  4
#define IN_JUMP  8
#define IN_BOOST 16

#include "sfx.h"

typedef struct {
    int x, y;          /* posicion en pixeles del juego original, punto fijo 8.8 */
    int xs, ys;        /* velocidad, punto fijo 8.8 */
    int ground, rolling, faceLeft, jumped;
    int anim, animPos; /* animacion actual y posicion (8.8) */
    int boost;         /* 1 = usando boost */
    int gauge;         /* energia de boost, 8.8 (0..100) */
    int airAct;        /* 0 nada, 1 homing attack, 2 impulso aereo */
    int airTimer, airUsed, target;
    int stomp, stompTimer; /* 1 = cayendo en picada, 2 = recuperandose */
    int hurt, invinc;  /* cuadros de retroceso / invencibilidad */
    int rings;
    int dead;
    int loop, loopIdx, loopA8, loopDir; /* recorriendo un loop */
    int boostSnd;      /* estado del sonido de boost */
} Player;

void player_init(Player *p);
void player_update(Player *p, unsigned held, unsigned pressed);
int  player_frame(const Player *p);   /* indice de cuadro de sprite */
int  player_attacking(const Player *p);

int lvl_solid(int nx, int ny);                 /* colision en pixeles originales */
int lvl_floor(int nx, int ny);                 /* terreno o borde superior de plataforma */
int lvl_find_surf(int nx, int y0, int y1);     /* primer pixel solido de y0 a y1, o -1 */

#endif
