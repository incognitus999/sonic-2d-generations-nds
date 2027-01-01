/* Pez gigante (Big Chopper) y gruas del Acto 2. Posiciones, formulas y valores tomados del .gmk
   (coordenadas: y de la sala - 3696). El pez es solo espectaculo: en el original tampoco dana. */
#include <nds.h>
#include "setpieces.h"
#include "trick.h"

extern const unsigned short sp_pal[256];
extern const unsigned char sp_fish[], sp_base[], sp_handle[], sp_link[];

#define CHASE_END 31848                    /* objDestroyBigChopper2 */
static const int trigX[3] = { 25888, 28280, 32712 };

typedef struct { int kind, x, y, xs, ys, t, stop; } Fish;   /* 8.8; kind: 0 nada, 1..3 */
static Fish fish;
static int prevX, shownFrame = -1, craneShown = 0;

typedef struct { int x, baseY, startY, y, move; } Crane;
static Crane cranes[2] = { { 16057, 1875, 2062, 2062, 0 }, { 22737, 1491, 1680, 1680, 0 } };

void setpieces_init(void) {
    fish.kind = 0; prevX = 0;
    for (int i = 0; i < 2; i++) { cranes[i].y = cranes[i].startY; cranes[i].move = 0; }
}

int setpieces_chase(void) { return fish.kind != 0; }

void setpieces_palette(void) { dmaCopy(sp_pal, (u16 *)0x06890000 + 1024, 512); }

/* formulas de obj_GreenHill_BigChopper2: salta desde detras de Sonic */
static void chaseJump(const Player *p) {
    int s = p->xs < 0 ? -1 : 1;
    fish.y = p->y + (217 << 8);
    fish.x = p->x - s * (160 << 8);
    fish.xs = p->xs * 9 / 10 + s * (58 << 8) / 30;
    fish.ys = -(29 << 7);                  /* -14.5 */
    fish.t = 0;
}

static void spawn(int kind, const Player *p) {
    fish.kind = kind; fish.t = 0; fish.stop = 0;
    if (kind == 1) {
        fish.x = trigX[0] << 8; fish.y = 1624 << 8;
        fish.xs = 12 * 256 + p->xs / 3; fish.ys = -6 * 256;
    } else if (kind == 2) {
        chaseJump(p);
    } else {
        fish.x = p->x - (130 << 8); fish.y = p->y + (110 << 8);
        fish.xs = p->xs; fish.ys = -10 * 256;
    }
}

static void fishUpdate(const Player *p, int viewBottom) {
    int px = p->x >> 8;
    for (int i = 0; i < 3; i++)            /* solo al cruzar la linea (no al saltar con START) */
        if (prevX < trigX[i] && px >= trigX[i] && px - prevX < 64) spawn(i + 1, p);
    prevX = px;
    if (!fish.kind) return;
    fish.t++;
    if (fish.kind == 3) fish.xs = p->xs > 0 ? p->xs : 10 * 256;
    fish.x += fish.xs; fish.y += fish.ys;
    fish.ys += fish.kind == 1 ? 26 : fish.kind == 2 ? 128 : 51;   /* gravedad 0.1 / 0.5 / 0.2 */
    if (fish.kind == 2 && px >= CHASE_END) fish.stop = 1;
    if (fish.ys > 0 && (fish.y >> 8) > viewBottom + 120) {
        if (fish.kind == 2 && !fish.stop) chaseJump(p);
        else fish.kind = 0;
    }
    if (p->dead || (fish.x >> 8) < px - 900 || (fish.x >> 8) > px + 1800) fish.kind = 0;
}

static void cranesUpdate(Player *p) {
    for (int i = 0; i < 2; i++) {
        Crane *c = &cranes[i];
        int px = p->x >> 8, py = p->y >> 8;
        if (!c->move) {
            if (c->y < c->startY) { c->y += 6; if (c->y > c->startY) c->y = c->startY; continue; }
            if (p->dead || p->hurt || (!p->ground && p->ys < 0)) continue;
            if (px < c->x - 18 || px > c->x + 18 || py < c->y - 40 || py > c->y + 14) continue;
            c->move = 1; sfx_play(SFX_SPRING);
        }
        if (p->dead) { c->move = 0; continue; }
        int release = c->y < c->baseY + 30;
        if (!release) c->y -= 6;
        p->x = c->x << 8; p->y = (c->y + 34) << 8; p->hang = 2;
        p->xs = p->ys = 0; p->ground = 0; p->jumped = 0; p->boost = 0; p->stomp = 0; p->rolling = 0;
        p->airAct = 0; p->airUsed = 0; p->dashT = 0; p->grind = 0; p->light = 0;
        if (release) { c->move = 0; p->ys = -8 * 256; sfx_play(SFX_SPRING); }
    }
}

void setpieces_update(Player *p, int viewBottom) {
    cranesUpdate(p);
    fishUpdate(p, viewBottom);
}

/* pieza con escala: m = 256 / escala. dbl: lienzo doble (para agrandar) */
static int piece(int n, int cx, int cy, SpriteSize sz, int w, int h, u16 *gfx, int mat, int dbl) {
    int x = cx - (dbl ? w : w / 2), y = cy - (dbl ? h : h / 2);
    int bw = dbl ? 2 * w : w, bh = dbl ? 2 * h : h;
    if (n >= 127 || x <= -bw || x >= 256 || y <= -bh || y >= 192) return n;
    oamSet(&oamMain, n, x, y, 0, 4, sz, SpriteColorFormat_256Color, gfx, mat, dbl, false, false, false, false);
    return n + 1;
}

/* Las graficas usan la memoria de los textos de acrobacias (nunca coinciden en el nivel) */
int setpieces_draw(int n, int q, int camx, int camy) {
    if (fish.kind) {
        int tilt = fish.ys < -3 * 256 ? 0 : fish.ys > 3 * 256 ? 2 : 1;
        int anim = fish.ys < 0 ? 0 : (fish.t >> 2) & 3;
        int f = (fish.kind == 1 ? 12 : 0) + tilt * 4 + anim;
        if (f != shownFrame) {
            DC_FlushRange(sp_fish + f * 12288, 12288);
            for (int i = 0; i < 6; i++) dmaCopy(sp_fish + f * 12288 + i * 2048, trick_shared(i), 2048);
            shownFrame = f; craneShown = 0;
        }
        int sc = fish.kind == 1 ? 1 : 2;               /* el grande se dibuja al doble */
        int m = 1024 / (q * sc), dbl = sc * q > 4;
        int ox = (((fish.x >> 8) * q) >> 2) - camx, oy = (((fish.y >> 8) * q) >> 2) - camy;
        oamAffineTransformation(&oamMain, 1, m, 0, 0, m);
        for (int r = 0; r < 3; r++)
            for (int c = 0; c < 2; c++)
                n = piece(n, ox + (c * 64 + 32 - 88) * sc * q / 4, oy + (r * 32 + 16 - 56) * sc * q / 4,
                          SpriteSize_64x32, 64, 32, trick_shared(r * 2 + c), 1, dbl);
        return n;
    }
    for (int i = 0; i < 2; i++) {
        const Crane *c = &cranes[i];
        int sx = ((c->x * q) >> 2) - camx;
        int by = ((c->baseY * q) >> 2) - camy, hy = ((c->y * q) >> 2) - camy;
        if (sx < -64 || sx > 320 || hy < -64 || by > 256) continue;
        if (!craneShown) {
            DC_FlushRange(sp_base, 2048); DC_FlushRange(sp_handle, 1024); DC_FlushRange(sp_link, 64);
            dmaCopy(sp_base, trick_shared(0), 2048);
            dmaCopy(sp_handle, trick_shared(1), 1024);
            dmaCopy(sp_link, trick_shared(2), 64);
            craneShown = 1; shownFrame = -1;
        }
        int m = 1024 / q;
        oamAffineTransformation(&oamMain, 2, m, 0, 0, m);
        /* origenes del original: base (14,13) en 64x32; asa (16,8) en 32x32 */
        n = piece(n, sx, hy + 8 * q / 4, SpriteSize_32x32, 32, 32, trick_shared(1), 2, 0);
        n = piece(n, sx + 18 * q / 4, by + 3 * q / 4, SpriteSize_64x32, 64, 32, trick_shared(0), 2, 0);
        for (int y = by + 4; y < hy - 4; y += 8)
            if (y > -8 && y < 192 && n < 127)
                oamSet(&oamMain, n++, sx - 4, y, 0, 4, SpriteSize_8x8, SpriteColorFormat_256Color, trick_shared(2),
                       -1, false, false, false, false, false);
        return n;
    }
    return n;
}

/* los textos de acrobacias vuelven a su memoria: hay que recargar lo nuestro la proxima vez */
void setpieces_invalidate(void) { shownFrame = -1; craneShown = 0; }
