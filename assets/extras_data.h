#pragma once
/* Objetos del Acto 2 sacados del .gmk: sprites (3 zooms) y posiciones */
#define EX_SUPERRING 0
#define EX_REDRING 1
#define EX_MON_RINGS 2
#define EX_MON_LIFE 3
#define EX_BOOSTRAMP 4
#define EX_COLORRAMP 5
#define EX_POLE_R 6
#define EX_POLE_L 7
#define EX_COLORRING 8
#define EX_CRAMBEAT 9
#define EX_KINDS 10
#define EX_COUNT 25
typedef struct { short dw, dh, bx, by, n; const unsigned char *frames; } ExGfx;
extern const ExGfx ex_gfx[3][EX_KINDS];
extern const short ex_box[EX_KINDS][4];
extern const int ex_items[EX_COUNT][4];
