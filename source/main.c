// Sonic Generations 2D (DS) - Acto 2 (Green Hill, Sonic Moderno), primer tramo
// SELECT cambia el zoom: 100% -> 75% -> 50%
#include <nds.h>
#include <stdio.h>
#include "physics.h"
#include "level_config.h"

static u16 *mapPtr;
static int bg;
static u16 *gfx;
static int scaleIdx = 0;
static int curFrame = -1;
static int prevTx = -9999, prevTy = -9999;

static inline void writeCell(int tx, int ty, u16 t) {
    int rx = tx & 63, ry = ty & 63;
    int sb = ((ry >> 5) << 1) | (rx >> 5);
    mapPtr[sb * 1024 + (ry & 31) * 32 + (rx & 31)] = t;
}

static void applyScale(int k) {
    const ScaleInfo *s = &scales[k];
    dmaCopy(s->pal, BG_PALETTE, 512);
    dmaCopy(s->tiles, bgGetGfxPtr(bg), s->ntiles * 64);
    dmaCopy(s->sprPal, SPRITE_PALETTE, 512);
    curFrame = -1;
    prevTx = prevTy = -9999;
    static const char *names[3] = { "100% (tamano real)", "75% (intermedio)  ", "50% (mitad)       " };
    iprintf("\x1b[8;0HZoom: %s", names[k]);
}

int main(void) {
    consoleDemoInit();   // pantalla de abajo: texto
    iprintf("Sonic Generations 2D (DS)\nActo 2 - Green Hill (Modern)\n\n");
    iprintf("Cruz: mover   A/B: saltar\nAbajo + correr: rodar\nSELECT: cambiar zoom\n");

    videoSetMode(MODE_0_2D | DISPLAY_BG0_ACTIVE | DISPLAY_SPR_ACTIVE | DISPLAY_SPR_1D_LAYOUT);
    vramSetBankA(VRAM_A_MAIN_BG);
    vramSetBankB(VRAM_B_MAIN_SPRITE);

    bg = bgInit(0, BgType_Text8bpp, BgSize_T_512x512, 0, 1);
    mapPtr = (u16 *)bgGetMapPtr(bg);

    oamInit(&oamMain, SpriteMapping_1D_32, false);
    gfx = oamAllocateGfx(&oamMain, SpriteSize_64x64, SpriteColorFormat_256Color);

    applyScale(scaleIdx);

    Player pl;
    player_init(&pl);
    int tick = 0;

    while (1) {
        scanKeys();
        u32 h = keysHeld(), d = keysDown();
        unsigned in = 0, pr = 0;
        if (h & KEY_LEFT)  in |= IN_LEFT;
        if (h & KEY_RIGHT) in |= IN_RIGHT;
        if (h & KEY_DOWN)  in |= IN_DOWN;
        if (h & (KEY_A | KEY_B)) in |= IN_JUMP;
        if (d & (KEY_A | KEY_B)) pr |= IN_JUMP;
        if (d & KEY_SELECT) { scaleIdx = (scaleIdx + 1) % NUM_SCALES; applyScale(scaleIdx); }

        player_update(&pl, in, pr);

        const ScaleInfo *s = &scales[scaleIdx];
        // posicion del jugador en pixeles de esta escala
        int sx = ((pl.x >> 8) * s->q) >> 2;
        int sy = ((pl.y >> 8) * s->q) >> 2;

        int camx = sx - 128, camy = sy - 96;
        if (camx > s->w - 256) camx = s->w - 256;
        if (camx < 0) camx = 0;
        if (camy > s->h - 192) camy = s->h - 192;
        if (camy < 0) camy = 0;

        int tx0 = camx >> 3, ty0 = camy >> 3;
        if (tx0 != prevTx || ty0 != prevTy) {
            for (int ty = ty0; ty <= ty0 + 24; ty++) {
                for (int tx = tx0; tx <= tx0 + 32; tx++) {
                    u16 t = s->skytile;
                    if (tx >= 0 && tx < s->tw && ty >= 0 && ty < s->th)
                        t = s->map[ty * s->tw + tx];
                    writeCell(tx, ty, t);
                }
            }
            prevTx = tx0; prevTy = ty0;
        }
        bgSetScroll(bg, camx, camy);

        int f = player_frame(&pl);
        int dim = s->sprDim;
        if (f != curFrame) {
            dmaCopy(s->sprFrames + f * dim * dim, gfx, dim * dim);
            curFrame = f;
        }
        int scx = sx - camx, scy = sy - camy;
        int ox = pl.faceLeft ? (scx - s->sprBx0 - dim + 1) : (scx + s->sprBx0);
        int oy = scy + s->sprBy0;
        bool hide = (ox <= -dim || ox >= 256 || oy <= -dim || oy >= 192);
        oamSet(&oamMain, 0, ox, oy, 0, 0,
               dim == 64 ? SpriteSize_64x64 : SpriteSize_32x32,
               SpriteColorFormat_256Color, gfx,
               -1, false, hide, pl.faceLeft ? true : false, false, false);

        if ((++tick & 7) == 0) {
            iprintf("\x1b[11;0Hvel: %4d   x: %5d   ", pl.xs >> 4, pl.x >> 8);
        }

        swiWaitForVBlank();
        bgUpdate();
        oamUpdate(&oamMain);
    }
    return 0;
}
