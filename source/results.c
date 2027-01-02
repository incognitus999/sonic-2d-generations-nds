// Meta y resultados como en el fan game, repartidos en las dos pantallas.
// ARRIBA: "Results", adorno y rango (capa BG3 transparente sobre el nivel). ABAJO: todo lo demas.
#include <nds.h>
#include <string.h>
#include "results.h"
#include "results_data.h"
#include "sfx.h"

extern const unsigned short bottom_bg_pal[240];
extern const unsigned char bottom_bg_data[];

// umbrales de Green Hill Modern (sala RoomGHZModern del .gmk)
#define ASCORE 38000
#define BSCORE 19000
#define CSCORE 7000
#define ATIME 75
#define BTIME 130
#define CTIME 190
#define MAXTIME 250

static u8 fbTop[256 * 192] __attribute__((aligned(32)));
static u8 fbLow[256 * 192] __attribute__((aligned(32)));
static u8 *fb = fbTop;                     /* lienzo en el que se dibuja */
static int subBg, lowShown;
static u8 oldTop[256 * 192], oldLow[256 * 192];   /* lo que ya hay en video */
static int topY0 = 192, topY1, lowY0 = 192, lowY1;  /* filas pendientes de copiar */
static u32 keyTop, keyLow;                         /* para no redibujar si nada cambia */
static u16 out[256 * 192] __attribute__((aligned(32)));
static int bg3;
static int phase, t, tick, goalCs, ringsLeft, ringsShown, total, bonusSecs, timeCs, rank, perfect, grow;
static int bestTotal, bestRings, bestCs = 1 << 30, newTotal, newRings, newTime;

// dibuja con el origen en (x,y); sc en 8.8
static void blit(const RImg *m, int x, int y, int sc) {
    if (sc <= 0) return;
    int w = (m->w * sc) >> 8, h = (m->h * sc) >> 8;
    x -= (m->ox * sc) >> 8; y -= (m->oy * sc) >> 8;
    int i0 = x < 0 ? -x : 0, i1 = x + w > 256 ? 256 - x : w;
    int j0 = y < 0 ? -y : 0, j1 = y + h > 192 ? 192 - y : h;
    if (i0 >= i1 || j0 >= j1) return;
    u32 step = (256u << 16) / sc;                 /* paso en 16.16: una sola division */
    for (int j = j0; j < j1; j++) {
        u8 *dst = fb + (y + j) * 256 + x;
        if (sc == 256) {
            const u8 *src = m->px + j * m->w;
            for (int i = i0; i < i1; i++) { u8 c = src[i]; if (c) dst[i] = c; }
        } else {
            const u8 *src = m->px + ((j * step) >> 16) * m->w;
            u32 u = i0 * step;
            for (int i = i0; i < i1; i++, u += step) { u8 c = src[u >> 16]; if (c) dst[i] = c; }
        }
    }
}
static void digits(const RImg *f, int x, int y, int v, int n) {
    int d[8];
    for (int i = n - 1; i >= 0; i--) { d[i] = v % 10; v /= 10; }
    for (int i = 0; i < n; i++) { blit(&f[d[i]], x, y, 256); x += f[d[i]].w; }
}
// m:ss y centesimas (la coma del original se dibuja con puntos)
static void dot(int x, int y) {
    for (int j = -1; j < 3; j++)
        for (int i = -1; i < 3; i++) fb[(y + j) * 256 + x + i] = (i >= 0 && i < 2 && j >= 0 && j < 2) ? 255 : 254;
}
static void timeText(int x, int y, int cs) {
    int v[3] = { cs / 6000 % 10, cs / 100 % 60, cs % 100 };
    for (int p = 0; p < 3; p++) {
        int n = p ? 2 : 1;
        digits(res_dtime, x, y, v[p], n);
        x += n * res_dtime[0].w;
        if (p < 2) {
            if (p == 0) dot(x + 1, y - 2);
            dot(x + 1, y + 2);
            x += 5;
        }
    }
}
static void box(int x, int y, int w, int h, u8 c) {
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
            if ((i < 2 || i >= w - 2) && (j < 2 || j >= h - 2) && !((i == 1 || i == w - 2) && (j == 1 || j == h - 2))) continue;
            fb[(y + j) * 256 + x + i] = c;
        }
}
static int rankFor(int s) { return s >= ASCORE ? 4 : s >= BSCORE ? 3 : s >= CSCORE ? 2 : 1; }

/* arriba: Sonic queda libre abajo a la izquierda y el rango a la derecha */
#define RX 188
#define RY 112
static void drawTop(int slide) {
    fb = fbTop;
    memset(fbTop, 0, sizeof fbTop);
    blit(res_title, -slide, 0, 256);
    blit(res_deco, 256 + slide, 48, 256);
    if (phase == 5 && perfect) blit(res_tperfect, 140, 62, 256);
    if (phase >= 4) {
        blit(&res_badge[0], RX, RY, grow);
        blit(&res_ring[(tick / 7) % 3], RX, RY, 256);
        blit(&res_badge[rank], RX, RY, 512 - grow);
        blit(&res_badge[6], RX, RY, grow);
    }
    if (phase == 6 && perfect && t < 200) {           /* puntos ganados por el bono perfecto */
        box(51, 39, 136, 44, 253);
        box(53, 41, 132, 40, 255);
        blit(res_tscore, 59, 47, 256);
        digits(res_tdigits, 101, 52, total, 6);
        for (int i = -3; i <= 3; i++) fb[70 * 256 + 91 + i] = fb[(70 + i) * 256 + 91] = 253;
        digits(res_tdigits, 101, 70, total / 100, 4);
        blit(res_tpts, 155, 65, 256);
    }
}
/* abajo: tiempo, anillos, puntos, records, bono y cuanto falta */
#define LX 30
#define LY 11
#define BY 80                              /* tablero de puntos */
static void drawBottom(int slide) {
    const int BX = 55;                     /* borde izquierdo del tablero */
    fb = fbLow;
    memcpy(fbLow, res_subbg, sizeof fbLow);
    blit(res_labels, LX + slide, LY, 256);
    blit(&res_board[rankFor(total)], BX - slide, BY, 256);
    if (slide) return;
    const RImg *bars[3] = { res_bar_c, res_bar_b, res_bar_a };
    const int thr[3] = { CSCORE, BSCORE, ASCORE };
    for (int i = 2; i >= 0; i--) {
        RImg b = bars[i][0];
        int w = total >= thr[i] ? b.w : b.w * total / thr[i];
        for (int j = 0; j < b.h; j++)
            for (int x = 0; x < w; x++) { u8 c = b.px[j * b.w + x]; if (c) fb[(BY + 20 + j) * 256 + BX + 9 + x] = c; }
    }
    timeText(LX + 73, LY + 17, timeCs);
    digits(res_drings, LX + 73, LY + 57, ringsShown, 3);
    digits(res_dscore, BX + 41, BY + 32, total, 6);
    int blink = (tick / 19) & 1;
    if (phase >= 4) {
        if (newTime) blit(&res_best[blink], 232, LY + 17, 256);
        if (newRings) blit(&res_best[blink], 232, LY + 57, 256);
        if (newTotal) blit(&res_best[blink], BX - 20, BY + 32, 256);
    }
    if (phase == 6 && rank < 5 && perfect && goalCs > ATIME * 100) {   /* cuanto falto */
        blit(res_next, 60, 133, 256);
        timeText(102, 162, goalCs - ATIME * 100);
    }
    if (phase == 6) blit(res_hint, (256 - res_hint[0].w) / 2, 179, 256);
}
static u32 mix(u32 k, u32 v) { return (k ^ v) * 16777619u; }
/* marca las filas de cv que difieren de old */
static void diffRows(const u8 *cv, u8 *old, int *y0, int *y1) {
    for (int y = 0; y < 192; y++) {
        if (!memcmp(cv + y * 256, old + y * 256, 256)) continue;
        memcpy(old + y * 256, cv + y * 256, 256);
        if (y < *y0) *y0 = y;
        if (y + 1 > *y1) *y1 = y + 1;
    }
}
/* pasa el dibujo de arriba de 8 bits a color directo (0 = transparente), solo lo que cambio */
static void convert(void) {
    for (int y = 0; y < 192; y++) {
        const u8 *src = fbTop + y * 256;
        if (!memcmp(src, oldTop + y * 256, 256)) continue;
        memcpy(oldTop + y * 256, src, 256);
        u16 *dst = out + y * 256;
        for (int i = 0; i < 256; i++) { u8 c = src[i]; dst[i] = c ? res_pal[c] : 0; }
        DC_FlushRange(dst, 512);
        if (y < topY0) topY0 = y;
        if (y + 1 > topY1) topY1 = y + 1;
    }
}
static void draw(void) {
    int sc = phase == 0 ? t * 256 / 12 : 256;
    if (sc > 256) sc = 256;
    int slide = (256 - sc) / 2;     /* la interfaz entra desde los lados */
    int shown = phase >= 4, box_ = phase == 6 && t < 200;
    u32 k = mix(mix(mix(mix(2166136261u, slide), phase), total), box_);
    u32 kt = mix(mix(mix(k, shown ? grow : 0), shown ? (tick / 7) % 3 : 0), rank);
    u32 kl = mix(mix(mix(mix(k, timeCs), ringsShown), shown ? (tick / 19) & 1 : 0), rank);
    if (kt != keyTop) { keyTop = kt; drawTop(slide); convert(); }
    if (kl != keyLow) {
        keyLow = kl; drawBottom(slide);
        int y0 = 192, y1 = 0;
        diffRows(fbLow, oldLow, &y0, &y1);
        if (y1 > y0) {
            DC_FlushRange(fbLow + y0 * 256, (y1 - y0) * 256);
            if (y0 < lowY0) lowY0 = y0;
            if (y1 > lowY1) lowY1 = y1;
        }
    }
}
void results_present(void) {
    if (lowY1 > lowY0) {                              /* pantalla de abajo (8 bits) */
        dmaCopy(fbLow + lowY0 * 256, (u8 *)bgGetGfxPtr(subBg) + lowY0 * 256, (lowY1 - lowY0) * 256);
        lowY0 = 192; lowY1 = 0;
    }
    if (topY1 > topY0) {
        dmaCopy(out + topY0 * 256, (u16 *)bgGetGfxPtr(bg3) + topY0 * 256, (topY1 - topY0) * 512);
        topY0 = 192; topY1 = 0;
    }
}
void results_init(int bottomBg) {
    subBg = bottomBg;
    vramSetBankD(VRAM_D_MAIN_BG_0x06040000);
    bg3 = bgInit(3, BgType_Bmp16, BgSize_B16_256x256, 16, 0);
    bgSetPriority(bg3, 0);
    dmaFillWords(0, bgGetGfxPtr(bg3), 256 * 256 * 2);
    bgHide(bg3);
}
void results_hide(void) {
    bgHide(bg3);
    dmaFillWords(0, bgGetGfxPtr(bg3), 256 * 192 * 2);
    memset(oldTop, 0, sizeof oldTop);                 /* la capa quedo vacia */
    memset(out, 0, sizeof out);
    DC_FlushRange(out, sizeof out);
    topY0 = lowY0 = 192; topY1 = lowY1 = 0;
    if (lowShown) {                                   /* devolver el fondo del nivel a la pantalla de abajo */
        dmaCopy(bottom_bg_pal, BG_PALETTE_SUB, 480);
        dmaCopy(bottom_bg_data, bgGetGfxPtr(subBg), 256 * 192);
        lowShown = 0;
    }
}
void results_goal(int x, int y, int q, int frame, int size, int burst) {
    fb = fbTop;
    memset(fbTop, 0, sizeof fbTop);
    if (size > 8) blit(&res_goal[frame % 10], x, y, q * size / 4);
    if (burst >= 0 && burst < 24) {          /* 8 destellos que salen del anillo */
        static const signed char dir[8][2] = { {16,0}, {11,11}, {0,16}, {-11,11}, {-16,0}, {-11,-11}, {0,-16}, {11,-11} };
        int r = (burst * (48 - burst)) / 12;
        for (int k = 0; k < 8; k++) {
            int px = x + dir[k][0] * r * q / 64, py = y + dir[k][1] * r * q / 64, n = 3 - burst / 10;
            for (int i = -n; i <= n; i++) {
                if (px + i >= 0 && px + i < 256 && py >= 0 && py < 192) fb[py * 256 + px + i] = 255;
                if (px >= 0 && px < 256 && py + i >= 0 && py + i < 192) fb[(py + i) * 256 + px] = 255;
            }
        }
    }
    convert();
    bgShow(bg3);
}
static void go(int p) { phase = p; t = 0; }

void results_start(int frames, int rings, int redRings, int isPerfect) {
    (void)redRings;
    goalCs = (int)((u64)frames * 100 / 60);
    ringsLeft = rings; ringsShown = total = tick = timeCs = rank = grow = 0;
    newTotal = newRings = newTime = 0;
    bonusSecs = goalCs / 100; perfect = isPerfect;
    timeCs = 59999;                          /* 9:59.99 mientras se cuentan los anillos */
    go(0);
    memset(oldLow, 0, sizeof oldLow);                 /* la primera vez se copia toda la pantalla de abajo */
    keyTop = keyLow = 0;
    draw();
    videoSetModeSub(MODE_5_2D | DISPLAY_BG3_ACTIVE);  /* sin consola ni sprites */
    dmaCopy(res_subpal, BG_PALETTE_SUB, 512);
    lowShown = 1;
    results_present();
    bgShow(bg3);
}
static void countRing(void) { ringsLeft--; ringsShown++; total += 10; }
static void countSec(void) {
    int s = ++bonusSecs;
    total += s <= ATIME ? 500 : s <= BTIME ? 300 : s <= CTIME ? 200 : 100;
}
static void reveal(void) {
    timeCs = goalCs;
    rank = rankFor(total);
    newTotal = total > bestTotal; newRings = ringsShown > bestRings; newTime = goalCs < bestCs;
    if (newTotal) bestTotal = total;
    if (newRings) bestRings = ringsShown;
    if (newTime) bestCs = goalCs;
    sfx_play(SFX_RESTOTAL);
    go(4);
}
int results_update(int skip) {
    tick++; t++;
    if (skip && phase < 4) {
        while (ringsLeft > 0) countRing();
        while (bonusSecs < MAXTIME) countSec();
        reveal();
    }
    switch (phase) {
    case 0: if (t >= 50) go(1); break;
    case 1:                                        /* anillos: uno por cuadro */
        if (ringsLeft > 0) { countRing(); if (!(tick & 3)) sfx_play(SFX_RESCOUNT); }
        else go(2);
        break;
    case 2:                                        /* bonus de tiempo: el reloj baja hasta tu marca */
        if (t < 10) break;
        if (bonusSecs < MAXTIME) {
            countSec();
            if (timeCs > MAXTIME * 100) timeCs = MAXTIME * 100;
            if (timeCs > goalCs) timeCs -= timeCs / 70;
            if (timeCs < goalCs) timeCs = goalCs;
            if (!(tick & 3)) sfx_play(SFX_RESCOUNT);
        } else { timeCs = goalCs; sfx_play(SFX_RESTOTAL); go(3); }
        break;
    case 3: if (t >= 30) reveal(); break;
    case 4:
        if (grow < 256) grow += 32;
        if (t >= 80) {
            if (perfect) { if (rank < 5) rank++; grow = 0; sfx_play(SFX_RESTOTAL); sfx_play(SFX_PERFECT); }
            go(5);
        }
        break;
    case 5:
        if (grow < 256) grow += 32;
        if (t >= 60) go(6);
        break;
    }
    draw();
    return phase >= 5 ? rank : -1;    /* como el original: posa tras el bono perfecto */
}
int results_done(void) { return phase == 6; }
