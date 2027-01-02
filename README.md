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
- Rampa de acrobacias: flechas o A/B/X/Y hacen acrobacias (suman COMBO y velocidad); L + R a la vez remata
- L y R solo sirven para el remate (ya no hay light speed dash ni cambio de pagina abajo)
- SELECT: cambiar zoom (100% -> 75% -> 50%)
- START: (prueba) salta adelante: al siguiente anillo lejano, punto de control o la meta
- Rieles: al caer sobre uno, Sonic se desliza: acelera cuesta abajo, no pierde velocidad al subir y sale con su impulso
  (A para saltar, B para boost)
- Loops obligatorios y con control total: Sonic empieza a subir en la base de la curva; si llega saltando, cae sobre ella.
  Para dar la vuelta hay que ir rapido (toma impulso o usa B). Si sueltas se frena; sin velocidad arriba se cae. A salta.
  No se pueden saltar, y tampoco hay paredes invisibles.
- Rieles: las curvas suben hasta 90 grados, a 13 px/cuadro como minimo
- Curvas empinadas: a mas de ~5 px/cuadro Sonic sube por ellas. Las paredes rectas no se suben.
- Sonic se inclina siguiendo el suelo, las curvas y los rieles. Si se inclina al reves,
  cambiar ROT_SIGN a -1 en source/main.c

Pez gigante y gruas (source/setpieces.c, assets/setpieces_data.c, tools/gen_setpieces.py)
- Big Chopper en x = 25888 (salta delante), 28280 (persigue hasta 31848) y 32712 (ultimo salto). No dana.
- Gruas en x = 16057 y 22737: al tocar el asa sube a Sonic y lo suelta con impulso.
- Para probarlos, llegar caminando: si START salta mas alla del punto, el pez no aparece.

Si Sonic cae al vacio o muere, reaparece en el ultimo punto de control o en suelo firme reciente.
Si el juego se cuelga, la pantalla de abajo muestra "COLGADO en: ..." con el paso donde se detuvo.

Icono de la ROM: icon.bmp (32x32, 16 colores). Fondo inferior: assets/bottom_bg.c (256x192).

Objetos añadidos desde el .gmk (source/extras.c, assets/extras_data.c)
- Super anillos (+10), 3 anillos rojos, monitores (+10 anillos / vida extra, se rompen atacando)
- Rampas de salto, postes resorte (la punta lanza mas alto), aros de color, enemigos Crambeat
- Meta: anillo de meta que frena y se encoge, fundido a blanco y resultados. Arriba "Results" y el rango (D-S);
  abajo tiempo, anillos, puntos y records (sin morir sube un rango). START salta el conteo y reinicia
