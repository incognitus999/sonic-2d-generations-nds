#pragma once
#include <nds.h>
#include "physics.h"

u16 *trick_shared(int i);   /* 6 bloques de 64x32, libres fuera de las acrobacias */
void trick_init(void);                       /* reserva memoria de sprites (tras oamInit) */
void trick_load(int scale);                  /* cuadros de Sonic de ese zoom (requiere NitroFS) */
void trick_palette(void);                    /* paleta 3: textos (llamar con el banco F en modo LCD) */
/* carga el cuadro f (0..25) en gfx; devuelve tamano y origen */
void trick_frame(u16 *gfx, int f, int *size, int *bx, int *by);
int  trick_draw(int oamN, const Player *p);  /* COMBO, botones y FINISH en la pantalla de arriba */
