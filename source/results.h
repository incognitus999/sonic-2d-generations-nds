#pragma once
void results_start(int frames, int rings, int redRings, int perfect);
/* un cuadro; skip = saltar el conteo. Devuelve la pose: -1 esperando, 1..5 = D C B A S */
int  results_update(int skip);
int  results_done(void);
