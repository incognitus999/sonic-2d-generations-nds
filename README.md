# Sonic Generations 2D (DS) - Acto 2, nivel completo por tramos

Un solo juego: sonic2d.nds (ARM7 "maine"; si hiciera falta: make ARM7NAME=ragdoll)

El nivel (44 200 px) vive en nitrofiles/ (dentro de la ROM): 18 tramos que se solapan,
cada uno en 3 zooms, mas su colision (terreno, plataformas y rieles).

Controles
- Cruz: mover. Arriba / Abajo quieto: mirar arriba / agacharse (la camara se desplaza)
- A / X: saltar. A otra vez en el aire: homing attack (si hay enemigo cerca) o impulso aereo
- B / Y (mantener): boost (con aura). Sigue la direccion de Sonic: la direccion contraria lo voltea,
  sube con el por curvas y paredes, y el aura se inclina igual que Sonic
- Abajo en el aire: stomp. Abajo corriendo: deslizarse (necesario para pasar bajo techos bajos)
- R: light speed dash (salta de anillo en anillo si hay anillos cerca)
- L: cambia la pantalla inferior entre el progreso del nivel (con fondo ilustrado) y los controles/informacion
- SELECT: cambiar zoom (100% -> 75% -> 50%)
- START: (prueba) salta adelante: al siguiente anillo lejano, punto de control o la meta
- Rieles: al caer sobre uno, Sonic se desliza: acelera cuesta abajo, no pierde velocidad al subir y sale con su impulso
  (A para saltar, B para boost)
- Loops obligatorios y con control total: se entra a cualquier velocidad y no se pueden saltar.
  Para dar la vuelta hay que ir rapido (toma impulso o usa B). Si sueltas se frena; sin velocidad arriba se cae. A salta.
- Rieles: las curvas suben hasta 90 grados, a 13 px/cuadro como minimo
- Por encima de los loops se puede caminar; a ras de suelo siguen siendo obligatorios
- Curvas empinadas: a mas de ~5 px/cuadro Sonic sube por ellas. Las paredes rectas no se suben.
- Sonic se inclina siguiendo el suelo, las curvas y los rieles. Si se inclina al reves,
  cambiar ROT_SIGN a -1 en source/main.c

Si Sonic cae al vacio o muere, reaparece en el ultimo punto de control o en suelo firme reciente.
Si el juego se cuelga, la pantalla de abajo muestra "COLGADO en: ..." con el paso donde se detuvo.

Icono de la ROM: icon.bmp (32x32, 16 colores). Fondo inferior: assets/bottom_bg.c (256x192).
