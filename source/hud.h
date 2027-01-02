#pragma once
void hud_init(void);
void hud_palette(const unsigned short *sprPal);       /* tras cargar la paleta de una escala */
int  hud_draw(int oamN, int rings, int gauge, int boosting);  /* gauge en 8.8 */ /* pantalla de arriba; devuelve el siguiente sprite libre */
void hud_bottom(int show, int pct);                   /* pantalla de abajo */
void hud_tick(int finished);
void hud_death(void);
void hud_extra_life(void);
void hud_reset(void);
void hud_redraw_bar(void);
unsigned hud_frames(void);
