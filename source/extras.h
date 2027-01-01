#pragma once
#include "physics.h"
#include "extras_data.h"

typedef struct { int kind, x, y, arg, gone, timer, snapped, x8, dir; } Extra;

extern Extra g_extras[EX_COUNT];
extern int g_redRings;

void extras_init(void);
void extras_update(Player *p);
int  extras_target(int i, int *tx, int *ty);   /* 1 si el objeto i se puede fijar con el homing attack */
int  extras_frame(const Extra *e);             /* cuadro a dibujar */
