/* Animaciones extra: se leen de la ROM cuadro a cuadro para no gastar RAM */
#include <stdio.h>
#include "anims.h"
#include "anims_off.h"

static FILE *file;
static int curScale, cur = -1;
static u8 buf[64 * 64] __attribute__((aligned(32)));

void anims_load(int scale) {
    char name[24];
    if (file) fclose(file);
    sprintf(name, "nitro:/anim%d.bin", scale);
    file = fopen(name, "rb");
    curScale = scale; cur = -1;
}

void anims_invalidate(void) { cur = -1; }

void anims_frame(u16 *gfx, int f, int *size, int *bx, int *by) {
    int s = curScale == 2 ? 32 : 64;
    *size = s;
    *bx = anim_off[curScale][f][0]; *by = anim_off[curScale][f][1];
    if (f == cur || !file) return;
    if (fseek(file, (long)f * s * s, SEEK_SET) || fread(buf, 1, s * s, file) != (size_t)(s * s)) return;
    DC_FlushRange(buf, s * s);
    dmaCopy(buf, gfx, s * s);
    cur = f;
}
