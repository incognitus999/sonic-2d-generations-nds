/* Fisica de Sonic Moderno (valores del fangame original, punto fijo 8.8).
   Todo se calcula en pixeles originales, sin importar el zoom con el que se dibuje. */
#include "physics.h"
#include "level_config.h"

#define ACC       17     /* 0.066875 */
#define AIRACC    34
#define FRICTION  12     /* 0.046675 */
#define SKIDDEC   97     /* 0.38 */
#define ROLLFRIC  8      /* 0.03 */
#define TOPSPD    2816   /* 11.0 */
#define GRAV      59     /* 0.23 */
#define JUMPSPD   1728   /* 6.75 */
#define JUMPCUT   1024   /* 4.0 */
#define SLOPE     36     /* 0.14 */
#define MAXSPD    4096
#define MAXFALL   4096

#define WR        9      /* medio ancho */
#define SENS      5      /* sensores de pies a +-5 */
#define UPLIM     10
#define DOWNLIM   6

static int absi(int v) { return v < 0 ? -v : v; }

static int lvlSolid(int nx, int ny) {
    int x = nx, y = ny;
    if (x < 0 || x >= NAT_W) return 1;
    if (y < 0 || y >= NAT_H) return 0;
    return (level_col[y * LVL_COLSTRIDE + (x >> 3)] >> (x & 7)) & 1;
}

static int findSurf(int nx, int y0, int y1) {
    for (int y = y0; y <= y1; y++) if (lvlSolid(nx, y)) return y;
    return -1;
}

void player_init(Player *p) {
    p->x = NAT_START_X << 8;
    p->y = (NAT_START_Y - 90) << 8;
    p->xs = p->ys = 0;
    p->ground = p->rolling = p->faceLeft = p->jumped = 0;
    p->anim = 0; p->animPos = 0;
}

/* Ajusta la altura a la superficie bajo los pies. Devuelve 1 si hay suelo. */
static int snapGround(Player *p) {
    int px = p->x >> 8, py = p->y >> 8;
    int foot = py + NAT_FOOT;
    int a = findSurf(px - SENS, foot - UPLIM, foot + DOWNLIM);
    int b = findSurf(px + SENS, foot - UPLIM, foot + DOWNLIM);
    int s;
    if (a < 0 && b < 0) return 0;
    if (a < 0) s = b; else if (b < 0) s = a; else s = a < b ? a : b;
    p->y = (s - NAT_FOOT) << 8;
    return 1;
}

static int wallHit(const Player *p, int dir, int air) {
    int px = p->x >> 8, py = p->y >> 8;
    int sx = px + dir * WR;
    if (lvlSolid(sx, py - NAT_HEAD / 2) || lvlSolid(sx, py)) return 1;
    if (lvlSolid(sx, py + NAT_FOOT - (air ? 4 : 12))) return 1;
    return 0;
}

/* pendiente aproximada: positiva = baja hacia la derecha (-256..256) */
static int slopeAt(const Player *p) {
    int px = p->x >> 8, foot = (p->y >> 8) + NAT_FOOT;
    int l = findSurf(px - 8, foot - 16, foot + 16);
    int r = findSurf(px + 8, foot - 16, foot + 16);
    if (l < 0 || r < 0) return 0;
    int dy = r - l;
    return (dy * 256) / (absi(dy) + 16);
}

void player_update(Player *p, unsigned held, unsigned pressed) {
    int dir = ((held & IN_RIGHT) ? 1 : 0) - ((held & IN_LEFT) ? 1 : 0);

    if (p->ground) {
        p->jumped = 0;
        p->rolling = (held & IN_DOWN) && absi(p->xs) >= 256;
        if (p->rolling) {
            if (p->xs > 0) { p->xs -= ROLLFRIC; if (p->xs < 0) p->xs = 0; }
            else if (p->xs < 0) { p->xs += ROLLFRIC; if (p->xs > 0) p->xs = 0; }
        } else if (dir > 0) {
            if (p->xs < 0) p->xs += SKIDDEC;
            else if (p->xs < TOPSPD) { p->xs += ACC; if (p->xs > TOPSPD) p->xs = TOPSPD; }
            if (p->xs >= 0) p->faceLeft = 0;
        } else if (dir < 0) {
            if (p->xs > 0) p->xs -= SKIDDEC;
            else if (p->xs > -TOPSPD) { p->xs -= ACC; if (p->xs < -TOPSPD) p->xs = -TOPSPD; }
            if (p->xs <= 0) p->faceLeft = 1;
        } else {
            if (p->xs > 0) { p->xs -= FRICTION; if (p->xs < 0) p->xs = 0; }
            else if (p->xs < 0) { p->xs += FRICTION; if (p->xs > 0) p->xs = 0; }
        }
        p->xs += (SLOPE * slopeAt(p)) >> 8;
        if (p->xs > MAXSPD) p->xs = MAXSPD;
        if (p->xs < -MAXSPD) p->xs = -MAXSPD;

        if (pressed & IN_JUMP) {
            p->ys = -JUMPSPD; p->ground = 0; p->jumped = 1; p->rolling = 0;
        }
    } else {
        if (dir > 0 && p->xs < TOPSPD) { p->xs += AIRACC; p->faceLeft = 0; }
        if (dir < 0 && p->xs > -TOPSPD) { p->xs -= AIRACC; p->faceLeft = 1; }
        if (p->jumped && !(held & IN_JUMP) && p->ys < -JUMPCUT) p->ys = -JUMPCUT;
        p->ys += GRAV;
        if (p->ys > MAXFALL) p->ys = MAXFALL;
    }

    /* movimiento horizontal, 1 px por paso */
    {
        int steps = (absi(p->xs) >> 8) + 1;
        int dx = p->xs / steps;
        for (int i = 0; i < steps; i++) {
            int d = dx > 0 ? 1 : (dx < 0 ? -1 : 0);
            if (!d) break;
            p->x += dx;
            if (wallHit(p, d, !p->ground)) { p->x -= dx; p->xs = 0; break; }
            if (p->ground && !snapGround(p)) { p->ground = 0; p->ys = 0; }
        }
    }

    /* movimiento vertical en el aire, 1 px por paso */
    if (!p->ground) {
        int steps = (absi(p->ys) >> 8) + 1;
        int dy = p->ys / steps;
        for (int i = 0; i < steps; i++) {
            int px, py;
            p->y += dy;
            px = p->x >> 8; py = p->y >> 8;
            if (dy > 0) {
                if (lvlSolid(px - SENS, py + NAT_FOOT) || lvlSolid(px + SENS, py + NAT_FOOT)) {
                    p->ground = 1; p->ys = 0;
                    snapGround(p);
                    break;
                }
            } else if (dy < 0) {
                if (lvlSolid(px - SENS, py - NAT_HEAD) || lvlSolid(px + SENS, py - NAT_HEAD)) {
                    p->y -= dy; p->ys = 0; break;
                }
            }
        }
    }

    /* reaparecer si cae al vacio */
    if ((p->y >> 8) > (NAT_H + 120)) player_init(p);

    /* ---- animacion ---- */
    {
        int a, sp = absi(p->xs), spd, start, len;
        if (!p->ground) {
            if (p->jumped) { start = ANIM_JUMP_START; len = ANIM_JUMP_LEN; spd = 77; a = 4; }
            else { start = ANIM_FALL_START; len = ANIM_FALL_LEN; spd = 0; a = 5; }
        } else if (p->rolling) {
            start = ANIM_JUMP_START; len = ANIM_JUMP_LEN; spd = 77; a = 4;
        } else if (dir != 0 && ((dir > 0 && p->xs < -1024) || (dir < 0 && p->xs > 1024))) {
            start = ANIM_SKID_START; len = ANIM_SKID_LEN; spd = 0; a = 6;
        } else if (sp < 38) {
            start = ANIM_IDLE_START; len = ANIM_IDLE_LEN; spd = 0; a = 0;
        } else if (sp <= 1280) {
            start = ANIM_WALK_START; len = ANIM_WALK_LEN; spd = 44; a = 1;
        } else if (sp <= 2000) {
            start = ANIM_RUN_START; len = ANIM_RUN_LEN; spd = 44; a = 2;
        } else if (sp <= 2560) {
            start = ANIM_RUN_START; len = ANIM_RUN_LEN; spd = 90; a = 2;
        } else {
            start = ANIM_FAST_START; len = ANIM_FAST_LEN; spd = 90; a = 3;
        }
        if (a != p->anim) { p->anim = a; p->animPos = 0; }
        p->animPos += spd;
        p->animPos = (p->animPos % (len << 8)) + 0;
        p->animPos &= 0x7fffffff;
        (void)start;
    }
}

int player_frame(const Player *p) {
    static const int start[7] = { ANIM_IDLE_START, ANIM_WALK_START, ANIM_RUN_START, ANIM_FAST_START,
                                  ANIM_JUMP_START, ANIM_FALL_START, ANIM_SKID_START };
    return start[p->anim] + (p->animPos >> 8);
}
