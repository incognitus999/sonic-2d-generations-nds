// Sonic Generations 2D (DS) - Acto 2 (Green Hill, Sonic Moderno), primer tramo
// SELECT cambia el zoom: 100% -> 75% -> 50%
#include <nds.h>
#include <stdio.h>
#include "physics.h"
#include "entities.h"
#include "level_config.h"

extern void audio_init(void);
extern void music_start(void);

static u16 *mapPtr[3];
static int bgId[3];
static u16 *gfxSonic, *gfxRing[8], *gfxMoto[6], *gfxSpring[2], *gfxAura[4];
static int scaleIdx = 0;
static int curFrame = -1;
static int prevTx = -9999, prevTy = -9999;
static int oamN;

// cada celda del mapa va en una sola de las 3 capas; en las otras queda el tile transparente 0
static inline void writeCell(int tx, int ty, u16 e) {
    int rx = tx & 63, ry = ty & 63;
    int sb = ((ry >> 5) << 1) | (rx >> 5);
    int off = sb * 1024 + (ry & 31) * 32 + (rx & 31);
    int L = (e >> 12) & 3;
    u16 hw = e & 0x0FFF;
    mapPtr[0][off] = (L == 0) ? hw : 0;
    mapPtr[1][off] = (L == 1) ? hw : 0;
    mapPtr[2][off] = (L == 2) ? hw : 0;
}

static SpriteSize szEnum(int dim) {
    return dim == 16 ? SpriteSize_16x16 : (dim == 32 ? SpriteSize_32x32 : SpriteSize_64x64);
}

static void applyScale(int k) {
    const ScaleInfo *s = &scales[k];
    int d;
    dmaCopy(s->pal, BG_PALETTE, 512);
    for (int L = 0; L < 3; L++) dmaCopy(s->tiles[L], bgGetGfxPtr(bgId[L]), s->ntiles[L] * 64);
    dmaCopy(s->sprPal, SPRITE_PALETTE, 512);
    d = s->g[G_RING].dim;
    for (int i = 0; i < 8; i++) dmaCopy(s->g[G_RING].frames + i * d * d, gfxRing[i], d * d);
    d = s->g[G_MOTO].dim;
    for (int i = 0; i < 6; i++) dmaCopy(s->g[G_MOTO].frames + i * d * d, gfxMoto[i], d * d);
    d = s->g[G_SPRING].dim;
    for (int i = 0; i < 2; i++) dmaCopy(s->g[G_SPRING].frames + i * d * d, gfxSpring[i], d * d);
    d = s->g[G_AURA].dim;
    for (int i = 0; i < 4; i++) dmaCopy(s->g[G_AURA].frames + i * d * d, gfxAura[i], d * d);
    curFrame = -1;
    prevTx = prevTy = -9999;
    static const char *names[3] = { "100% (tamano real)", "75% (intermedio)  ", "50% (mitad)       " };
    iprintf("\x1b[9;0HZoom: %s", names[k]);
}

// dibuja un sprite con su origen en la posicion (wx,wy) en pixeles originales
static void drawSprite(const SprGroup *g, u16 *gfx, int wx, int wy, int q, int camx, int camy, int flip) {
    int sx = ((wx * q) >> 2) - camx, sy = ((wy * q) >> 2) - camy;
    int ox = flip ? (sx - g->bx0 - g->dim + 1) : (sx + g->bx0);
    int oy = sy + g->by0;
    if (ox <= -g->dim || ox >= 256 || oy <= -g->dim || oy >= 192 || oamN >= 127) return;
    oamSet(&oamMain, oamN++, ox, oy, 0, 0, szEnum(g->dim), SpriteColorFormat_256Color, gfx,
           -1, false, false, flip ? true : false, false, false);
}

int main(void) {
    consoleDemoInit();   // pantalla de abajo: texto
    iprintf("Sonic Generations 2D (DS)\nActo 2 - Green Hill (Modern)\n\n");
    iprintf("Cruz: mover  A: saltar\nB (mantener): boost\nA en el aire: homing/impulso\nAbajo en el aire: stomp\nAbajo corriendo: rodar\nSELECT: cambiar zoom\n");

    videoSetMode(MODE_0_2D | DISPLAY_BG0_ACTIVE | DISPLAY_BG1_ACTIVE | DISPLAY_BG2_ACTIVE |
                 DISPLAY_SPR_ACTIVE | DISPLAY_SPR_1D_LAYOUT);
    vramSetBankA(VRAM_A_MAIN_BG_0x06000000);   // fondos: bancos A y B (256 KB)
    vramSetBankB(VRAM_B_MAIN_BG_0x06020000);
    vramSetBankE(VRAM_E_MAIN_SPRITE);          // sprites: banco E (64 KB)

    for (int L = 0; L < 3; L++) {
        bgId[L] = bgInit(L, BgType_Text8bpp, BgSize_T_512x512, L * 4, 2 + L * 4);
        mapPtr[L] = (u16 *)bgGetMapPtr(bgId[L]);
    }

    oamInit(&oamMain, SpriteMapping_1D_32, false);
    gfxSonic = oamAllocateGfx(&oamMain, SpriteSize_64x64, SpriteColorFormat_256Color);
    for (int i = 0; i < 8; i++) gfxRing[i] = oamAllocateGfx(&oamMain, SpriteSize_16x16, SpriteColorFormat_256Color);
    for (int i = 0; i < 6; i++) gfxMoto[i] = oamAllocateGfx(&oamMain, SpriteSize_64x64, SpriteColorFormat_256Color);
    for (int i = 0; i < 2; i++) gfxSpring[i] = oamAllocateGfx(&oamMain, SpriteSize_32x32, SpriteColorFormat_256Color);
    for (int i = 0; i < 4; i++) gfxAura[i] = oamAllocateGfx(&oamMain, SpriteSize_64x64, SpriteColorFormat_256Color);

    audio_init();

    applyScale(scaleIdx);
    music_start();

    Player pl;
    player_init(&pl);
    entities_init();

    while (1) {
        scanKeys();
        u32 h = keysHeld(), d = keysDown();
        unsigned in = 0, pr = 0;
        if (h & KEY_LEFT)  in |= IN_LEFT;
        if (h & KEY_RIGHT) in |= IN_RIGHT;
        if (h & KEY_DOWN)  in |= IN_DOWN;
        if (h & (KEY_A | KEY_X)) in |= IN_JUMP;
        if (h & (KEY_B | KEY_Y)) in |= IN_BOOST;
        if (d & (KEY_A | KEY_X)) pr |= IN_JUMP;
        if (d & (KEY_B | KEY_Y)) pr |= IN_BOOST;
        if (d & KEY_DOWN) pr |= IN_DOWN;
        if (d & KEY_SELECT) { scaleIdx = (scaleIdx + 1) % NUM_SCALES; applyScale(scaleIdx); }

        player_update(&pl, in, pr);
        entities_update(&pl);
        if (pl.dead) { player_init(&pl); entities_init(); prevTx = prevTy = -9999; }

        const ScaleInfo *s = &scales[scaleIdx];
        int q = s->q;
        // posicion del jugador en pixeles de esta escala
        int sx = ((pl.x >> 8) * q) >> 2;
        int sy = ((pl.y >> 8) * q) >> 2;

        int camx = sx - 128, camy = sy - 96;
        if (camx > s->w - 256) camx = s->w - 256;
        if (camx < 0) camx = 0;
        if (camy > s->h - 192) camy = s->h - 192;
        if (camy < 0) camy = 0;

        int tx0 = camx >> 3, ty0 = camy >> 3;
        if (tx0 != prevTx || ty0 != prevTy) {
            for (int ty = ty0; ty <= ty0 + 24; ty++) {
                for (int tx = tx0; tx <= tx0 + 32; tx++) {
                    u16 t = s->skyEntry;
                    if (tx >= 0 && tx < s->tw && ty >= 0 && ty < s->th)
                        t = s->map[ty * s->tw + tx];
                    writeCell(tx, ty, t);
                }
            }
            prevTx = tx0; prevTy = ty0;
        }
        for (int L = 0; L < 3; L++) bgSetScroll(bgId[L], camx, camy);

        // ---- Sonic (sprite 0) ----
        {
            const SprGroup *g = &s->g[G_SONIC];
            int f = player_frame(&pl);
            int dim = g->dim;
            if (f != curFrame) {
                dmaCopy(g->frames + f * dim * dim, gfxSonic, dim * dim);
                curFrame = f;
            }
            int scx = sx - camx, scy = sy - camy;
            int ox = pl.faceLeft ? (scx - g->bx0 - dim + 1) : (scx + g->bx0);
            int oy = scy + g->by0;
            bool hide = (ox <= -dim || ox >= 256 || oy <= -dim || oy >= 192) ||
                        (pl.invinc > 0 && (g_tick & 2));
            oamSet(&oamMain, 0, ox, oy, 0, 0, szEnum(dim), SpriteColorFormat_256Color, gfxSonic,
                   -1, false, hide, pl.faceLeft ? true : false, false, false);
        }

        // ---- entidades ----
        oamN = 1;
        if (pl.boost)   // aura del boost, detras de Sonic
            drawSprite(&s->g[G_AURA], gfxAura[(g_tick >> 1) & 3], pl.x >> 8, pl.y >> 8, q, camx, camy, pl.faceLeft);
        for (int i = 0; i < NUM_RINGS; i++)
            if (!g_rings[i].taken)
                drawSprite(&s->g[G_RING], gfxRing[(g_tick >> 2) & 7], g_rings[i].x, g_rings[i].y, q, camx, camy, 0);
        for (int i = 0; i < NUM_SPRINGS; i++)
            drawSprite(&s->g[G_SPRING], gfxSpring[g_springs[i].timer > 0 ? 1 : 0], g_springs[i].x, g_springs[i].y, q, camx, camy, 0);
        for (int i = 0; i < NUM_MOTOS; i++)
            if (g_motos[i].alive)
                drawSprite(&s->g[G_MOTO], gfxMoto[(g_tick / 3) % 6], g_motos[i].x8 >> 8, g_motos[i].y8 >> 8, q, camx, camy, g_motos[i].xs < 0);
        oamClear(&oamMain, oamN, 128 - oamN);

        if ((g_tick & 3) == 0) {
            iprintf("\x1b[11;0HAnillos: %2d   Boost: %3d%%  ", pl.rings, pl.gauge >> 8);
            iprintf("\x1b[12;0Hvel: %4d   x: %5d   ", pl.xs >> 4, pl.x >> 8);
        }

        swiWaitForVBlank();
        bgUpdate();
        oamUpdate(&oamMain);
    }
    return 0;
}
