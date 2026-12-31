#include <nds.h>
#include "hud.h"
#include "hud_data.h"
static u16 *gTop[2], *gTime[13], *gRing[10], *gBoost[2];
static u16 *sLife[10], *sMark, *sStar;
static unsigned frames;
static int lives = 5, boostLv = -1, lastX = -1, anim, bg;

void hud_death(void) { if (lives > 0) lives--; }
void hud_tick(int finished) { if (!finished) frames++; }

static void put(u16 *dst, const u8 *src, int n) { dmaCopy(src, dst, n); }
static void loadBoost(int lv) {
    for (int h = 0; h < 2; h++) put(gBoost[h], hud_boost + (lv * 2 + h) * 4096, 4096);
}
/* paletas extendidas: la 0 es la del juego, la 1 la del HUD (colores exactos) */
void hud_palette(const unsigned short *sprPal) {
    vramSetBankF(VRAM_F_LCD);
    dmaCopy(sprPal, (u16 *)0x06890000, 512);
    dmaCopy(hud_main_pal, (u16 *)0x06890000 + 256, HUD_MAIN_NCOL * 2);
    vramSetBankF(VRAM_F_SPRITE_EXT_PALETTE);
    for (int i = 0; i < 2; i++) put(gTop[i], hud_top + i * 256, 256);
    for (int i = 0; i < 13; i++) put(gTime[i], hud_time + i * 256, 256);
    for (int i = 0; i < 10; i++) put(gRing[i], hud_ring + i * 128, 128);
    boostLv = -1;
}
static u16 *subGfx(const u8 *src, SpriteSize sz, int bytes) {
    u16 *g = oamAllocateGfx(&oamSub, sz, SpriteColorFormat_256Color);
    dmaCopy(src, g, bytes);
    return g;
}
void hud_init(void) {
    vramSetBankG(VRAM_G_MAIN_SPRITE_0x06410000);      /* 16 KB extra de sprites arriba */
    for (int i = 0; i < 2; i++) gTop[i] = oamAllocateGfx(&oamMain, SpriteSize_16x16, SpriteColorFormat_256Color);
    for (int i = 0; i < 13; i++) gTime[i] = oamAllocateGfx(&oamMain, SpriteSize_16x16, SpriteColorFormat_256Color);
    for (int i = 0; i < 10; i++) gRing[i] = oamAllocateGfx(&oamMain, SpriteSize_8x16, SpriteColorFormat_256Color);
    for (int i = 0; i < 2; i++) gBoost[i] = oamAllocateGfx(&oamMain, SpriteSize_64x64, SpriteColorFormat_256Color);

    vramSetBankI(VRAM_I_SUB_SPRITE);
    oamInit(&oamSub, SpriteMapping_1D_32, false);
    dmaCopy(hud_sub_pal, SPRITE_PALETTE_SUB, HUD_SUB_NCOL * 2);
    for (int i = 0; i < 10; i++) sLife[i] = subGfx(hud_life + i * 512, SpriteSize_16x32, 512);
    sMark = oamAllocateGfx(&oamSub, SpriteSize_32x32, SpriteColorFormat_256Color);
    sStar = subGfx(hud_star, SpriteSize_32x32, 1024);
    bg = 3;                                           /* capa del fondo ilustrado */
}
static int spr(OamState *o, int n, int x, int y, SpriteSize sz, u16 *g) {
    oamSet(o, n, x, y, 0, o == &oamMain ? 1 : 0, sz, SpriteColorFormat_256Color, g, -1, false, false, false, false, false);
    return n + 1;
}
int hud_draw(int n, int rings, int gauge) {
    unsigned cs = (unsigned)((u64)frames * 100 / 60);
    int m = (cs / 6000) % 10, s = (cs / 100) % 60, c = cs % 100;
    int txt[7] = { m, 10, s / 10, s % 10, 11, c / 10, c % 10 };
    n = spr(&oamMain, n, 3, 3, SpriteSize_16x16, gTop[0]);
    for (int i = 0; i < 7; i++) n = spr(&oamMain, n, 21 + i * 10 - 3, 3, SpriteSize_16x16, gTime[txt[i]]);
    n = spr(&oamMain, n, 3, 21, SpriteSize_16x16, gTop[1]);
    if (rings > 999) rings = 999;
    int x = 22;
    if (rings >= 100) { n = spr(&oamMain, n, x, 21, SpriteSize_8x16, gRing[rings / 100]); x += 8; }
    if (rings >= 10)  { n = spr(&oamMain, n, x, 21, SpriteSize_8x16, gRing[rings / 10 % 10]); x += 8; }
    n = spr(&oamMain, n, x, 21, SpriteSize_8x16, gRing[rings % 10]);
    int lv = gauge / 10;
    if (lv < 0) lv = 0;
    if (lv > 10) lv = 10;
    if (lv != boostLv) { boostLv = lv; loadBoost(lv); }
    for (int h = 0; h < 2; h++) n = spr(&oamMain, n, 4 + h * 64, 128, SpriteSize_64x64, gBoost[h]);
    return n;
}
/* barra START-GOAL: celeste (color 1) hasta el marcador, blanco (color 2) despues */
static void bar(int mx) {
    u16 *v = bgGetGfxPtr(bg);
    for (int y = 71; y < 76; y++)
        for (int x = 56; x < 204; x += 2) v[(y * 256 + x) >> 1] = (x < mx) ? 0x0101 : 0x0202;
}
void hud_bottom(int show, int pct) {
    oamClear(&oamSub, 0, 16);
    if (show) {
        int mx = 66 + pct * 128 / 100;
        if (mx != lastX) { bar(mx); anim = (anim + 1) & 7; lastX = mx; dmaCopy(hud_mark + anim * 1024, sMark, 1024); }
        else if (anim == 0) dmaCopy(hud_mark, sMark, 1024);
        spr(&oamSub, 0, mx - 16, 57, SpriteSize_32x32, sMark);
        spr(&oamSub, 1, mx - 16, 59, SpriteSize_32x32, sStar);
        spr(&oamSub, 2, 128, 24, SpriteSize_16x32, sLife[0]);
        spr(&oamSub, 3, 144, 24, SpriteSize_16x32, sLife[lives]);
    }
}
