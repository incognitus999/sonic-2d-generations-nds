# Sonic Generations 2D (DS) - Acto 2, primer tramo

Un solo juego: sonic2d.nds (ARM7 "maine"; si hiciera falta: make ARM7NAME=ragdoll)

El nivel vive en la carpeta nitrofiles/ (dentro de la ROM) y se carga por tramos mientras se juega.
Los tramos se solapan; el juego carga el siguiente cuando Sonic se acerca y cambia sin que se note.

Controles
- Cruz: mover. Arriba / Abajo quieto: mirar arriba / agacharse (la camara se desplaza)
- A / X: saltar. A otra vez en el aire: homing attack (si hay enemigo cerca) o impulso aereo
- B / Y (mantener): boost (con aura)
- Abajo en el aire: stomp. Abajo corriendo: deslizarse
- R / L: light speed dash (salta de anillo en anillo si hay anillos cerca)
- SELECT: cambiar zoom (100% -> 75% -> 50%)
- Loop: correr con suficiente velocidad (tambien con boost)
