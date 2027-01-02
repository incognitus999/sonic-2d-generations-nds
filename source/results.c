// Pantalla de resultados como la del fan game: se compone en RAM y se copia al fondo de abajo.
#include <nds.h>
#include <string.h>
#include "results.h"
#include "results_data.h"
#include "sfx.h"

// umbrales de Green Hill Modern (sala RoomGHZModern del .gmk)
#define ASCORE 38000
#define BSCORE 19000
#define CSCORE 7000
#define ATIME 75
#define BTIME 130
#define CTIME 190
#define MAXTIME 250
#define K(v) ((v) * 8 / 15)          /* 480 -> 256 */
#define Y(v) (K(v) + 23)

static u8 fb[256 * 192] __attribute__((aligned(32)));
static int phase, t, tick, goalCs, ringsLeft, ringsShown, total, bonusSecs, timeCs, rank, perfect, grow;
static int bestTotal, bestRings, bestCs = 1 << 30, newTotal, newRings, newTime;

// dibuja con el origen en (x,y); sc en 8.8
static void blit(const RImg *m, int x, int y, int sc) {
    if (sc <= 0) return;
    int w = (m->w * sc) >> 8, h = (m->h * sc) >> 8;
    x -= (m->ox * sc) >> 8; y -= (m->oy * sc) >> 8;
    for (int j = 0; j < h; j++) {
        int dy = y + j;
        if (dy < 0 || dy >= 192) continue;
        const u8 *src = m->px + ((j << 8) / sc) * m->w;
        for (int i = 0; i < w; i++) {
            int dx = x + i;
            u8 c = src[(i << 8) / sc];
            if (c && dx >= 0 && dx < 256) fb[dy * 256 + dx] = c;
        }
    }
}
static void digits(const RImg *f, int x, int y, int v, int n) {
    int d[8];
    for (int i = n - 1; i >= 0; i--) { d[i] = v % 10; v /= 10; }
    for (int i = 0; i < n; i++) { blit(&f[d[i]], x, y, 256); x += f[d[i]].w + 1; }
}
// m:ss y centesimas (la coma del original se dibuja con puntos)
static void timeText(int x, int y, int cs) {
    int v[3] = { cs / 6000 % 10, cs / 100 % 60, cs % 100 };
    for (int p = 0; p < 3; p++) {
        int n = p ? 2 : 1;
        digits(res_dtime, x, y, v[p], n);
        x += n * (res_dtime[0].w + 1);
        if (p < 2) {
            for (int k = 0; k < 2; k++) { int py = y + (p ? 5 + k * 2 : 2 + k * 4); fb[py * 256 + x] = fb[py * 256 + x + 1] = 1; }
            x += 4;
        }
    }
}
static int rankFor(int s) { return s >= ASCORE ? 4 : s >= BSCORE ? 3 : s >= CSCORE ? 2 : 1; }

static void draw(void) {
    memcpy(fb, res_bg[0].px, sizeof fb);
    int sc = phase == 0 ? t * 256 / 12 : 256;
    if (sc > 256) sc = 256;
    blit(res_title, 0, Y(0), sc);
    blit(res_deco, K(480), Y(76), sc);
    blit(res_labels, K(204), Y(18), sc);
    blit(&res_board[rankFor(total)], K(206), Y(93), sc);
    if (sc < 256) return;
    const RImg *bars[3] = { res_bar_c, res_bar_b, res_bar_a };
    const int thr[3] = { CSCORE, BSCORE, ASCORE };
    for (int i = 2; i >= 0; i--) {
        RImg b = bars[i][0];
        int w = total >= thr[i] ? b.w : b.w * total / thr[i];
        for (int j = 0; j < b.h; j++)
            for (int x = 0; x < w; x++) { u8 c = b.px[j * b.w + x]; if (c) fb[(Y(116) + j) * 256 + K(215) + x] = c; }
    }
    timeText(K(272), Y(35), timeCs);
    digits(res_drings, K(272), Y(75), ringsShown, 3);
    digits(res_dscore, K(252), Y(131), total, 6);
    int blink = (tick / 19) & 1;
    if (phase >= 4) {
        if (rank < 5 && perfect && goalCs > ATIME * 100 && phase >= 5) {   /* cuanto falto */
            blit(res_next, K(239), Y(167), 256);
            timeText(K(289), Y(202), goalCs - ATIME * 100);
        }
        blit(&res_badge[0], K(371), Y(148), grow);
        blit(&res_ring[(tick / 7) % 3], K(371), Y(148), 256);
        blit(&res_badge[rank], K(371), Y(148), 512 - grow);
        blit(&res_badge[6], K(371), Y(148), grow);
        if (newTime) blit(&res_best[blink], K(190), Y(30), 256);
        if (newRings) blit(&res_best[blink], K(190), Y(70), 256);
        if (newTotal) blit(&res_best[blink], K(190), Y(121), 256);
    }
    if (phase == 5 && perfect) blit(res_perfect, 129, 96, 256);
    if (phase == 6) blit(res_hint, (256 - res_hint[0].w) / 2, 176, 256);
}
static void show(void) {
    DC_FlushRange(fb, sizeof fb);
    swiWaitForVBlank();
    dmaCopy(fb, bgGetGfxPtr(7), sizeof fb);
}
static void go(int p) { phase = p; t = 0; }

void results_start(int frames, int rings, int redRings, int isPerfect) {
    (void)redRings;
    goalCs = (int)((u64)frames * 100 / 60);
    ringsLeft = rings; ringsShown = total = tick = timeCs = rank = grow = 0;
    newTotal = newRings = newTime = 0;
    bonusSecs = goalCs / 100; perfect = isPerfect;
    go(0);
    videoSetModeSub(MODE_5_2D | DISPLAY_BG3_ACTIVE);
    dmaFillWords(0, bgGetGfxPtr(7), 256 * 192);
    dmaCopy(res_pal, BG_PALETTE_SUB, 512);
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
        else { timeCs = MAXTIME * 100; go(2); }
        break;
    case 2:                                        /* bonus de tiempo: el reloj baja hasta tu marca */
        if (t < 10) break;
        if (bonusSecs < MAXTIME) {
            countSec();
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
    show();
    return phase >= 5 ? rank : -1;    /* como el original: posa tras el bono perfecto */
}
int results_done(void) { return phase == 6; }
