#ifndef PHYSICS_H
#define PHYSICS_H

#define IN_LEFT  1
#define IN_RIGHT 2
#define IN_DOWN  4
#define IN_JUMP  8

typedef struct {
    int x, y;          /* posicion en pixeles del juego original, punto fijo 8.8 */
    int xs, ys;        /* velocidad, punto fijo 8.8 */
    int ground, rolling, faceLeft, jumped;
    int anim, animPos; /* animacion actual y posicion (8.8) */
} Player;

void player_init(Player *p);
void player_update(Player *p, unsigned held, unsigned pressed);
int  player_frame(const Player *p);   /* indice de cuadro de sprite */

#endif
