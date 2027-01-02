#include <nds.h>
#include <string.h>
#include "hud.h"
#include "hud_data.h"
#include "trick.h"
#include "setpieces.h"
static u16 *gTop[2], *gTime[22], *gRing[10], *gBoost[2], *gShade[2];
static u16 *sLife[10], *sMark, *sStar;
static unsigned frames;
static int lives = 5, lastX = -1, anim = -1, bg;
static unsigned runT;                       /* reloj propio del icono que corre */

void hud_death(void) { if (lives > 0) lives--; }
void hud_extra_life(void) { if (lives < 9) lives++; }
void hud_reset(void) { frames = 0; lives = 5; }
unsigned hud_frames(void) { return frames; }
void hud_redraw_bar(void) { lastX = -1; }
void hud_tick(int finished) { if (!finished) frames++; }

static void put(u16 *dst, const u8 *src, int n) { dmaCopy(src, dst, n); }

/* Barra de boost: en vez de 11 imagenes fijas, se compone en vivo mezclando la barra
   vacia (nivel 0) y la llena (nivel 10), pixel a pixel, siguiendo el borde inclinado. */
#define BOOST_BYTES 8192
static u8 boostBuf[BOOST_BYTES] __attribute__((aligned(32)));
static u16 bPos[4096], bKey[4096];          /* pixeles que forman el relleno */
static int bN, kMin, kMax;
extern const unsigned char bottom_bg_data[256 * 192];
static int shown = -1, ghost, lastSig = -1;
static u8 cWhite, cGold, cLight;
static unsigned btick;

static u8 nearest(int r, int g, int b) {
    int best = 1, bd = 1 << 30;
    for (int i = 1; i < HUD_MAIN_NCOL; i++) {
        int c = hud_main_pal[i];
        int dr = (c & 31) - (r >> 3), dg = ((c >> 5) & 31) - (g >> 3), db = ((c >> 10) & 31) - (b >> 3);
        int d = dr * dr + dg * dg + db * db;
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}
/* posicion dentro de los dos sprites de 64x64 (tiles de 8x8) */
static int boostOff(int x, int y) {
    return (x >> 6) * 4096 + ((y >> 3) * 8 + ((x & 63) >> 3)) * 64 + (y & 7) * 8 + (x & 7);
}
static void boostSetup(void) {
    bN = 0; kMin = 1 << 30; kMax = 0;
    for (int y = 0; y < 64; y++)
        for (int x = 0; x < 128; x++) {
            int o = boostOff(x, y);
            if (hud_boost[o] == hud_boost[10 * BOOST_BYTES + o]) continue;
            int k = x * 32 + y * 9;              /* 9/32 = inclinacion del borde */
            if (bN < 4096) { bPos[bN] = y << 7 | x; bKey[bN] = k; bN++; }
            if (k < kMin) kMin = k;
            if (k > kMax) kMax = k;
        }
    cWhite = nearest(255, 255, 255); cGold = nearest(226, 184, 70); cLight = nearest(150, 250, 255);
}
static int limitFor(int v) {                     /* v: 0..100*256 */
    return v <= 0 ? 0 : kMin + (int)((long long)(kMax + 1 - kMin) * v / (100 * 256));
}
static void boostUpdate(int gauge, int boosting) {
    btick++;
    if (gauge < 0) gauge = 0;
    if (gauge > 100 * 256) gauge = 100 * 256;
    if (shown < 0) shown = ghost = gauge;
    if (gauge > shown + 512) shown += 512;       /* al recargar sube de forma fluida */
    else shown = gauge;
    if (ghost <= shown) ghost = shown;
    else {                                   /* al soltar, el amarillo termina de vaciarse */
        ghost -= (ghost - shown) / 32 + 8; if (ghost < shown) ghost = shown; }
    int lim = limitFor(shown), glim = limitFor(ghost);
    int sig = boosting || ghost > shown ? -1 : lim * 8192 + glim; /* sin cambios no se vuelve a copiar */
    if (sig >= 0 && sig == lastSig) return;
    lastSig = sig;
    memcpy(boostBuf, hud_boost, BOOST_BYTES);
    for (int i = 0; i < bN; i++) {
        int x = bPos[i] & 127, y = bPos[i] >> 7, k = bKey[i], o = boostOff(x, y);
        u8 c;
        if (k < lim) {
            c = hud_boost[10 * BOOST_BYTES + o];
            if (boosting) {
                if (lim - k < 96) c = (btick & 2) ? cWhite : cGold;          /* punta chispeante */
                else {
                    int f = (x + y - (int)btick * 3) & 15;                    /* energia que fluye */
                    if (f < 2) c = cWhite; else if (f < 6) c = cLight;
                }
            }
        } else if (k < glim) c = (btick & 4) ? cWhite : cGold;
        else continue;
        boostBuf[o] = c;
    }
    DC_FlushRange(boostBuf, BOOST_BYTES);
    for (int h = 0; h < 2; h++) dmaCopy(boostBuf + h * 4096, gBoost[h], 4096);
}
/* paletas extendidas: la 0 es la del juego, la 1 la del HUD (colores exactos) */
void hud_palette(const unsigned short *sprPal) {
    vramSetBankF(VRAM_F_LCD);
    dmaCopy(sprPal, (u16 *)0x06890000, 512);
    dmaCopy(hud_main_pal, (u16 *)0x06890000 + 256, HUD_MAIN_NCOL * 2);
    dmaCopy(hud_hd_pal, (u16 *)0x06890000 + 512, HUD_HD_NCOL * 2);   /* paleta 2: reloj, anillo y tiempo */
    trick_palette();
    setpieces_palette();
    vramSetBankF(VRAM_F_SPRITE_EXT_PALETTE);
    for (int i = 0; i < 2; i++) put(gTop[i], hud_top + i * 1024, 1024);
    for (int i = 0; i < 22; i++) put(gTime[i], hud_time + i * 512, 512);
    for (int i = 0; i < 10; i++) put(gRing[i], hud_ring + i * 256, 256);
    {   /* franja oscura: 18 px de alto; la primera pieza es redonda a la izquierda, como el anillo */
        static u8 shade[1024] __attribute__((aligned(32)));
        u8 black = nearest(0, 0, 0);
        for (int cap = 0; cap < 2; cap++) {
            memset(shade, 0, sizeof shade);
            for (int y = 0; y < 18; y++)
                for (int x = 0; x < 32; x++) {
                    int dx = 2 * x - 17, dy = 2 * y - 17;          /* circulo de radio 9 */
                    if (cap && x < 9 && dx * dx + dy * dy > 18 * 18) continue;
                    shade[((y >> 3) * 4 + (x >> 3)) * 64 + (y & 7) * 8 + (x & 7)] = black;
                }
            DC_FlushRange(shade, sizeof shade);
            put(gShade[cap], shade, sizeof shade);
        }
    }
    lastSig = -1;
}
static u16 *subGfx(const u8 *src, SpriteSize sz, int bytes) {
    u16 *g = oamAllocateGfx(&oamSub, sz, SpriteColorFormat_256Color);
    dmaCopy(src, g, bytes);
    return g;
}
void hud_init(void) {
    vramSetBankG(VRAM_G_MAIN_SPRITE_0x06410000);      /* 16 KB extra de sprites arriba */
    for (int i = 0; i < 2; i++) gTop[i] = oamAllocateGfx(&oamMain, SpriteSize_32x32, SpriteColorFormat_256Color);
    for (int i = 0; i < 22; i++) gTime[i] = oamAllocateGfx(&oamMain, SpriteSize_16x32, SpriteColorFormat_256Color);
    for (int i = 0; i < 10; i++) gRing[i] = oamAllocateGfx(&oamMain, SpriteSize_16x16, SpriteColorFormat_256Color);
    for (int i = 0; i < 2; i++) gShade[i] = oamAllocateGfx(&oamMain, SpriteSize_32x32, SpriteColorFormat_256Color);
    for (int i = 0; i < 2; i++) gBoost[i] = oamAllocateGfx(&oamMain, SpriteSize_64x64, SpriteColorFormat_256Color);

    vramSetBankI(VRAM_I_SUB_SPRITE);
    oamInit(&oamSub, SpriteMapping_1D_32, false);
    dmaCopy(hud_sub_pal, SPRITE_PALETTE_SUB, HUD_SUB_NCOL * 2);
    for (int i = 0; i < 10; i++) sLife[i] = subGfx(hud_life + i * 512, SpriteSize_16x32, 512);
    sMark = oamAllocateGfx(&oamSub, SpriteSize_32x32, SpriteColorFormat_256Color);
    sStar = subGfx(hud_star, SpriteSize_32x32, 1024);
    boostSetup();
    bg = 7;   /* id de libnds para BG3 de la pantalla de ABAJO (3 seria el BG3 de arriba) */
}
static int spr(OamState *o, int n, int x, int y, SpriteSize sz, u16 *g) {
    oamSet(o, n, x, y, 0, o == &oamMain ? 1 : 0, sz, SpriteColorFormat_256Color, g, -1, false, false, false, false, false);
    return n + 1;
}
int hud_draw(int n, int rings, int gauge, int boosting) {
    for (int i = 0; i < 128; i++) oamMain.oamMemory[i].blendMode = OBJMODE_NORMAL;
    REG_BLDCNT = BLEND_DST_BG0 | BLEND_DST_BG1 | BLEND_DST_BG2 | BLEND_DST_BG3 | BLEND_DST_BACKDROP;
    REG_BLDALPHA = 7 | (9 << 8);                  /* 7/16 negro + 9/16 fondo */
    unsigned cs = (unsigned)((u64)frames * 100 / 60);
    int m = (cs / 6000) % 10, s = (cs / 100) % 60, c = cs % 100;
    /* minutos : segundos en grande, centesimas en chico, como en el original */
    int txt[7] = { m, 10, s / 10, s % 10, 11, 12 + c / 10, 12 + c % 10 };
    n = spr(&oamMain, n, -4, -1, SpriteSize_32x32, gTop[1]);          /* reloj */
    oamMain.oamMemory[n - 1].palette = 2;
    for (int i = 0, tx = 23; i < 7; i++) {
        n = spr(&oamMain, n, tx, 2, SpriteSize_16x32, gTime[txt[i]]);
        oamMain.oamMemory[n - 1].palette = 2;
        tx += hud_time_w[txt[i]];
    }
    n = spr(&oamMain, n, -4, 18, SpriteSize_32x32, gTop[0]);          /* anillo */
    oamMain.oamMemory[n - 1].palette = 2;
    if (rings > 999) rings = 999;
    /* 1-2 cifras: la ultima queda en x=46. Con 3 cifras, la decena ocupa ese lugar
       (donde va un numero solo) para que el contador quede centrado.
       El 1 es mas angosto: tras el se avanza 8 px en vez de 10. */
    int h = rings / 100, t = rings / 10 % 10, u = rings % 10;
    int tx = rings >= 100 ? 46 : 46 - (t == 1 ? 8 : 10);
    int ux = rings >= 100 ? 46 + (t == 1 ? 8 : 10) : 46;
    if (h) n = spr(&oamMain, n, tx - (h == 1 ? 8 : 10), 26, SpriteSize_16x16, gRing[h]);
    if (rings >= 10) n = spr(&oamMain, n, tx, 26, SpriteSize_16x16, gRing[t]);
    n = spr(&oamMain, n, ux, 26, SpriteSize_16x16, gRing[u]);
    /* franja semitransparente: va despues en la OAM para quedar detras del anillo y los numeros */
    static const int shadeX[3] = { 3, 35, 58 };
    for (int i = 0; i < 3; i++) {
        int s = n;
        n = spr(&oamMain, n, shadeX[i], 25, SpriteSize_32x32, gShade[i == 0]);
        oamMain.oamMemory[s].blendMode = OBJMODE_BLENDED;
    }
    boostUpdate(gauge, boosting);
    for (int h = 0; h < 2; h++) n = spr(&oamMain, n, 4 + h * 64, 128, SpriteSize_64x64, gBoost[h]);
    return n;
}
/* barra START-GOAL: celeste (color 1) hasta el marcador, blanco (color 2) despues */
static void bar(int mx) {
    u16 *v = bgGetGfxPtr(bg);
    /* de START (x=53) a GOAL (x=198), sin pisar sus bordes; filas 70 y 76 = borde amarillo */
    for (int y = 70; y <= 76; y++)
        for (int x = 53; x <= 198; x++) {
            u8 c;
            if (y == 70 || y == 76) { if (x > 55) continue; c = bottom_bg_data[y * 256 + 100]; }
            else c = x < mx ? 1 : 2;
            u16 *d = &v[(y * 256 + x) >> 1];
            *d = (x & 1) ? (*d & 0x00FF) | (c << 8) : (*d & 0xFF00) | c;
        }
}
void hud_bottom(int show, int pct) {
    oamClear(&oamSub, 0, 16);
    if (show) {
        int mx = 66 + pct * 120 / 100;          /* en la meta el icono queda justo antes de GOAL */
        if (mx != lastX) { bar(mx); lastX = mx; }
        int f = (++runT >> 2) & 7;                   /* corre siempre: un cuadro cada 4 */
        if (f != anim) { anim = f; dmaCopy(hud_mark + anim * 1024, sMark, 1024); }
        spr(&oamSub, 0, mx - 16, 57, SpriteSize_32x32, sMark);
        spr(&oamSub, 1, mx - 16, 59, SpriteSize_32x32, sStar);
        spr(&oamSub, 2, 128, 24, SpriteSize_16x32, sLife[0]);
        spr(&oamSub, 3, 144, 24, SpriteSize_16x32, sLife[lives]);
    }
}
