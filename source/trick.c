/* Acrobacias: graficos (generados por tools/gen_tricks.py desde el .gmk) */
#include <stdio.h>
#include <stdlib.h>
#include "trick.h"
#include "setpieces.h"
#include "segment.h"

#define TRICK_FRAMES 26
#define HUD_BYTES (512 + 3 * 4096 + 31 * 1024)

static const struct { int size, bx, by; } geo[3] = { {64, -32, -36}, {64, -32, -32}, {32, -16, -18} };
static u8 *frames, *hudData;
static int curScale, curDigit = -1;
static u16 *gWord[3][2], *gDigit;

static u8 *readFile(const char *name, int bytes) {
    char path[64];
    u8 *buf = (u8 *)malloc(bytes);
#ifdef HOST_TEST
    sprintf(path, "nitrofiles/%s", name);
#else
    sprintf(path, "nitro:/%s", name);
#endif
    FILE *f = fopen(path, "rb");
    if (!buf || !f || fread(buf, 1, bytes, f) != (size_t)bytes) { free(buf); buf = NULL; }
    if (f) fclose(f);
    return buf;
}

void trick_init(void) {
    for (int w = 0; w < 3; w++)
        for (int h = 0; h < 2; h++) gWord[w][h] = oamAllocateGfx(&oamMain, SpriteSize_64x32, SpriteColorFormat_256Color);
    gDigit = oamAllocateGfx(&oamMain, SpriteSize_32x32, SpriteColorFormat_256Color);
}

u16 *trick_shared(int i) { return gWord[i / 2][i % 2]; }

void trick_load(int scale) {
    char name[16];
    int s = geo[scale].size;
    curScale = scale;
    free(frames);
    sprintf(name, "trick%d.bin", scale);
    frames = readFile(name, TRICK_FRAMES * s * s);
    if (frames) DC_FlushRange(frames, TRICK_FRAMES * s * s);
    if (!hudData) {
        hudData = readFile("trickhud.bin", HUD_BYTES);
        if (hudData) {
            DC_FlushRange(hudData, HUD_BYTES);
            for (int w = 0; w < 3; w++)
                for (int h = 0; h < 2; h++) dmaCopy(hudData + 512 + w * 4096 + h * 2048, gWord[w][h], 2048);
        }
    }
    curDigit = -1;
}

void trick_palette(void) {
    if (hudData) dmaCopy(hudData, (u16 *)0x06890000 + 768, 512);
}

void trick_frame(u16 *gfx, int f, int *size, int *bx, int *by) {
    int s = geo[curScale].size;
    *size = s; *bx = geo[curScale].bx; *by = geo[curScale].by;
    if (frames) dmaCopy(frames + f * s * s, gfx, s * s);
}

static int spr(int n, int x, int y, SpriteSize sz, u16 *gfx) {
    oamSet(&oamMain, n, x, y, 0, 3, sz, SpriteColorFormat_256Color, gfx, -1, false, false, false, false, false);
    return n + 1;
}

static int word(int n, int w, int x, int y) {
    for (int h = 0; h < 2; h++) n = spr(n, x + h * 64, y, SpriteSize_64x32, gWord[w][h]);
    return n;
}

int trick_draw(int n, const Player *p) {
    static int wasTrick = 0;
    if (!p->trick || !hudData) { wasTrick = 0; return n; }
    if (!wasTrick) {            /* el pez y las gruas usan esta memoria: se restauran los textos */
        for (int w = 0; w < 3; w++)
            for (int h = 0; h < 2; h++) dmaCopy(hudData + 512 + w * 4096 + h * 2048, gWord[w][h], 2048);
        setpieces_invalidate();
        wasTrick = 1;
    }
    if (p->trickDone) return word(n, 1, 96, 34);            /* FINISH!!!! */
    if (p->trickN != curDigit) {
        curDigit = p->trickN;
        dmaCopy(hudData + 512 + 3 * 4096 + curDigit * 1024, gDigit, 1024);
    }
    n = word(n, 0, 80, 34);                                 /* COMBO */
    n = spr(n, 206, 34, SpriteSize_32x32, gDigit);
    return word(n, 2, 122, 118);                            /* L+R y flechas */
}
