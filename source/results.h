#pragma once
/* Meta y resultados: "Results" y el rango arriba; lo demas abajo. */
void results_init(int bottomBg);   /* capa de fondo de la pantalla inferior */
void results_hide(void);
/* anillo de meta: centro en pantalla, zoom en cuartos, cuadro 0..9, tamano 8.8, t = cuadros desde que se detuvo (-1 = girando) */
void results_goal(int x, int y, int q, int frame, int size, int burst);
void results_start(int frames, int rings, int redRings, int perfect);
/* un cuadro; skip = saltar el conteo. Devuelve la pose: -1 esperando, 1..5 = D C B A S */
int  results_update(int skip);
int  results_done(void);
void results_present(void);      /* copiar a video: llamar justo despues del VBlank */
