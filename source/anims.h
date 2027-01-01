#pragma once
#include <nds.h>
#include "anims_cfg.h"

void anims_load(int scale);   /* abre los cuadros de ese zoom (NitroFS) */
/* carga el cuadro f en gfx (se lee de la ROM solo cuando cambia) */
void anims_frame(u16 *gfx, int f, int *size, int *bx, int *by);
void anims_invalidate(void);  /* otro dibujo uso la memoria de Sonic */
