#pragma once
#include "physics.h"

void setpieces_init(void);                 /* reinicia pez y gruas */
void setpieces_update(Player *p, int viewBottom);   /* viewBottom: borde inferior de la camara (px originales) */
int  setpieces_chase(void);                /* 1 mientras el pez gigante persigue */
void setpieces_palette(void);              /* se llama con el banco F en modo LCD */
int  setpieces_draw(int n, int q, int camx, int camy);
void setpieces_invalidate(void);
