/* Fisica de Sonic Moderno (valores del fangame original, punto fijo 8.8).
   Todo se calcula en pixeles originales, sin importar el zoom con el que se dibuje. */
#include "physics.h"
#include "entities.h"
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
#define MAXSPD    3584   /* 14.0 */
#define MAXFALL   4096

#define BOOSTSPD  3328   /* 13.0 */
#define BOOSTSTART 2816  /* 11.0 */
#define BOOSTDRAIN 48    /* 0.1875 por cuadro */
#define HOMINGSPD 3328   /* 13.0 */
#define HOMINGRANGE 220
#define AIRDASHSPD 2304  /* 9.0 */
#define STOMPSPD  2560   /* 10.0 */

#define LOOPMIN   1280   /* 5.0: velocidad minima para entrar a un loop */

#define WR        9      /* medio ancho */
#define SENS      5      /* sensores de pies a +-5 */
#define UPLIM     10
#define DOWNLIM   6

static int absi(int v) { return v < 0 ? -v : v; }

int lvl_solid(int nx, int ny) {
    int x = nx, y = ny;
    if (x < 0 || x >= NAT_W) return 1;
    if (y < 0 || y >= NAT_H) return 0;
    /* la colision se guarda por columnas, como tramos solidos [y0, y1) */
    for (int i = col_start[x]; i < col_start[x + 1]; i += 2) {
        if (y < col_runs[i]) return 0;
        if (y < col_runs[i + 1]) return 1;
    }
    return 0;
}

/* plataformas: solo su borde superior es solido (se atraviesan desde abajo y por los lados) */
static int plat_solid(int x, int y) {
    if (x < 0 || x >= NAT_W) return 0;
    for (int i = pcol_start[x]; i < pcol_start[x + 1]; i++) {
        if (pcol_y[i] == y) return 1;
        if (pcol_y[i] > y) break;
    }
    return 0;
}

int lvl_floor(int nx, int ny) { return lvl_solid(nx, ny) || plat_solid(nx, ny); }

int lvl_find_surf(int nx, int y0, int y1) {
    for (int y = y0; y <= y1; y++) if (lvl_floor(nx, y)) return y;
    return -1;
}

static int isqrt(int v) {
    int r = 0, b = 1 << 28;
    if (v <= 0) return 0;
    while (b > v) b >>= 2;
    while (b) {
        if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1;
        b >>= 2;
    }
    return r;
}

void player_init(Player *p) {
    p->x = NAT_START_X << 8;
    p->y = (NAT_START_Y - 90) << 8;
    p->xs = p->ys = 0;
    p->ground = p->rolling = p->faceLeft = p->jumped = 0;
    p->anim = 0; p->animPos = 0;
    p->boost = 0; p->gauge = 50 * 256;
    p->airAct = p->airTimer = p->airUsed = p->target = 0;
    p->stomp = p->stompTimer = 0;
    p->hurt = p->invinc = 0;
    p->rings = 0; p->dead = 0;
    p->loop = p->loopIdx = p->loopA8 = p->loopDir = 0;
    p->boostSnd = 0;
}

int player_attacking(const Player *p) {
    return p->loop || (!p->ground && p->jumped) || p->rolling || p->boost || p->airAct != 0 || p->stomp == 1;
}

/* Ajusta la altura a la superficie bajo los pies. Devuelve 1 si hay suelo. */
static int snapGround(Player *p) {
    int px = p->x >> 8, py = p->y >> 8;
    int foot = py + NAT_FOOT;
    int a = lvl_find_surf(px - SENS, foot - UPLIM, foot + DOWNLIM);
    int b = lvl_find_surf(px + SENS, foot - UPLIM, foot + DOWNLIM);
    int s;
    if (a < 0 && b < 0) return 0;
    if (a < 0) s = b; else if (b < 0) s = a; else s = a < b ? a : b;
    p->y = (s - NAT_FOOT) << 8;
    return 1;
}

static int wallHit(const Player *p, int dir, int air) {
    int px = p->x >> 8, py = p->y >> 8;
    int sx = px + dir * WR;
    if (lvl_solid(sx, py - NAT_HEAD / 2) || lvl_solid(sx, py)) return 1;
    if (lvl_solid(sx, py + NAT_FOOT - (air ? 4 : 12))) return 1;
    return 0;
}

/* pendiente aproximada: positiva = baja hacia la derecha (-256..256) */
static int slopeAt(const Player *p) {
    int px = p->x >> 8, foot = (p->y >> 8) + NAT_FOOT;
    int l = lvl_find_surf(px - 8, foot - 16, foot + 16);
    int r = lvl_find_surf(px + 8, foot - 16, foot + 16);
    if (l < 0 || r < 0) return 0;
    int dy = r - l;
    return (dy * 256) / (absi(dy) + 16);
}

static void animate(Player *p, int dir) {
    int a, sp = absi(p->xs), spd, len;
    if (p->loop) { len = ANIM_JUMP_LEN; spd = 115; a = 4; }
    else if (p->hurt || p->stomp) { len = ANIM_FALL_LEN; spd = 0; a = 5; }
    else if (!p->ground) {
        if (p->jumped || p->airAct) { len = ANIM_JUMP_LEN; spd = 90; a = 4; }
        else { len = ANIM_FALL_LEN; spd = 0; a = 5; }
    } else if (p->rolling) {
        len = ANIM_JUMP_LEN; spd = 77; a = 4;
    } else if (p->boost) {
        len = ANIM_FAST_LEN; spd = 115; a = 3;
    } else if (dir != 0 && ((dir > 0 && p->xs < -1024) || (dir < 0 && p->xs > 1024))) {
        len = ANIM_SKID_LEN; spd = 0; a = 6;
    } else if (sp < 38) {
        len = ANIM_IDLE_LEN; spd = 0; a = 0;
    } else if (sp <= 1280) {
        len = ANIM_WALK_LEN; spd = 44; a = 1;
    } else if (sp <= 2000) {
        len = ANIM_RUN_LEN; spd = 44; a = 2;
    } else if (sp <= 2560) {
        len = ANIM_RUN_LEN; spd = 90; a = 2;
    } else {
        len = ANIM_FAST_LEN; spd = 90; a = 3;
    }
    if (a != p->anim) { p->anim = a; p->animPos = 0; }
    p->animPos += spd;
    p->animPos = p->animPos % (len << 8);
}

/* recorrido de un loop: sigue una circunferencia a la velocidad actual (sin fallar con el boost) */
static void loopStep(Player *p) {
    const short *L = ent_loops[p->loopIdx];
    int cx = L[0], cy = L[1], R = L[2];
    int dir = p->loopDir;
    int sp = absi(p->xs);
    int C = R * 6283 / 1000;
    int i, fr, j, sn, cs;
    if (p->boost) { sp += (sp < 8 * 256) ? 96 : 18; if (sp > BOOSTSPD) sp = BOOSTSPD; }
    if (sp < 1024) sp = 1024;
    p->xs = dir * sp; p->ys = 0;
    p->loopA8 += dir * (sp * 256 / C);
    if ((dir > 0 && p->loopA8 >= 65536) || (dir < 0 && p->loopA8 <= 0)) {
        p->loop = 0; p->ground = 1; p->jumped = 0;
        p->x = (cx + dir * 6) << 8; p->y = (cy + R) << 8;
        snapGround(p);
        p->faceLeft = dir < 0;
        return;
    }
    i = (p->loopA8 >> 8) & 255; fr = p->loopA8 & 255; j = (i + 64) & 255;
    sn = sin_tab[i] + (((sin_tab[i + 1] - sin_tab[i]) * fr) >> 8);
    cs = sin_tab[j] + (((sin_tab[j + 1] - sin_tab[j]) * fr) >> 8);
    p->x = (cx + ((R * sn) >> 8)) << 8;
    p->y = (cy + ((R * cs) >> 8)) << 8;
}

void player_update(Player *p, unsigned held, unsigned pressed) {
    int dir;
    int sgn;
    int x0;

    if (p->invinc > 0) p->invinc--;
    if (p->hurt > 0) {
        p->hurt--;
        held &= ~(IN_BOOST | IN_JUMP | IN_DOWN | IN_LEFT | IN_RIGHT);
        pressed = 0;
        p->boost = 0; p->airAct = 0; p->stomp = 0;
    }
    dir = ((held & IN_RIGHT) ? 1 : 0) - ((held & IN_LEFT) ? 1 : 0);
    sgn = p->xs ? (p->xs > 0 ? 1 : -1) : (p->faceLeft ? -1 : 1);

    /* ---- boost ---- */
    if ((pressed & IN_BOOST) && p->gauge > 0 && !p->boost && !p->stomp && !p->hurt) {
        p->boost = 1; sfx_play(SFX_BOOST);
        if (absi(p->xs) < BOOSTSTART) p->xs = sgn * BOOSTSTART;
    }
    if (p->boost) {
        if (!(held & IN_BOOST) || p->gauge <= 0) p->boost = 0;
        else { p->gauge -= BOOSTDRAIN; if (p->gauge < 0) p->gauge = 0; }
    }

    if (p->boost != p->boostSnd) { p->boostSnd = p->boost; sfx_boost_loop(p->boost); }

    if (p->loop) {
        loopStep(p);
        animate(p, dir);
        return;
    }
    x0 = p->x >> 8;

    if (p->ground) {
        p->jumped = 0; p->airAct = 0; p->airUsed = 0;
        if (p->stomp == 1) { p->stomp = 2; p->stompTimer = 18; p->xs = 0; sfx_play(SFX_STOMPLAND); }

        if (p->stomp == 2) {
            p->xs = 0; p->rolling = 0;
            if (--p->stompTimer <= 0) p->stomp = 0;
        } else if (p->boost) {
            int acc = absi(p->xs) < 8 * 256 ? 96 : 18;
            p->rolling = 0;
            p->xs += sgn * acc;
            if (absi(p->xs) > BOOSTSPD) p->xs = sgn * BOOSTSPD;
            p->faceLeft = sgn < 0;
        } else {
            p->rolling = (held & IN_DOWN) && absi(p->xs) >= 256;
            if (p->rolling) {
                if (p->xs > 0) { p->xs -= ROLLFRIC; if (p->xs < 0) p->xs = 0; }
                else if (p->xs < 0) { p->xs += ROLLFRIC; if (p->xs > 0) p->xs = 0; }
            } else if (dir > 0) {
                if (p->xs < 0) p->xs += SKIDDEC;
                else if (p->xs < TOPSPD) { p->xs += ACC; if (p->xs > TOPSPD) p->xs = TOPSPD; }
                else p->xs -= 12;
                if (p->xs >= 0) p->faceLeft = 0;
            } else if (dir < 0) {
                if (p->xs > 0) p->xs -= SKIDDEC;
                else if (p->xs > -TOPSPD) { p->xs -= ACC; if (p->xs < -TOPSPD) p->xs = -TOPSPD; }
                else p->xs += 12;
                if (p->xs <= 0) p->faceLeft = 1;
            } else {
                if (p->xs > 0) { p->xs -= FRICTION; if (p->xs < 0) p->xs = 0; }
                else if (p->xs < 0) { p->xs += FRICTION; if (p->xs > 0) p->xs = 0; }
            }
        }
        if (p->stomp != 2) p->xs += (SLOPE * slopeAt(p)) >> 8;
        if (p->xs > MAXSPD) p->xs = MAXSPD;
        if (p->xs < -MAXSPD) p->xs = -MAXSPD;

        if ((pressed & IN_JUMP) && p->stomp != 2) {
            p->ys = -JUMPSPD; p->ground = 0; p->jumped = 1; p->rolling = 0;
            sfx_play(SFX_JUMP);
        }
    } else {
        /* acciones aereas */
        if ((pressed & IN_DOWN) && !p->stomp && !p->hurt) {
            p->stomp = 1; p->airAct = 0; p->boost = 0; p->xs = 0; sfx_play(SFX_STOMP);
        }
        if ((pressed & IN_JUMP) && p->airAct == 0 && !p->airUsed && !p->stomp && !p->hurt) {
            int best = -1, bd = HOMINGRANGE * HOMINGRANGE;
            int px = p->x >> 8, py = p->y >> 8;
            for (int i = 0; i < NUM_MOTOS; i++) {
                int dx, dy, d2;
                if (!g_motos[i].alive) continue;
                dx = (g_motos[i].x8 >> 8) - px; dy = (g_motos[i].y8 >> 8) - py;
                d2 = dx * dx + dy * dy;
                if (d2 < bd) { bd = d2; best = i; }
            }
            p->airUsed = 1;
            if (best >= 0) { p->airAct = 1; p->target = best; p->airTimer = 0; p->boost = 0; sfx_play(SFX_HOMING); }
            else { p->airAct = 2; p->airTimer = 15; p->xs = (p->faceLeft ? -1 : 1) * AIRDASHSPD; p->ys = 0; sfx_play(SFX_HOMING); }
        }

        if (p->stomp == 1) {
            p->xs = 0; p->ys = STOMPSPD;
        } else if (p->airAct == 1) {
            MotoE *m = &g_motos[p->target];
            if (!m->alive || ++p->airTimer > 50) { p->airAct = 0; }
            else {
                int dx = (m->x8 >> 8) - (p->x >> 8), dy = (m->y8 >> 8) - (p->y >> 8);
                int d = isqrt(dx * dx + dy * dy); if (d < 1) d = 1;
                p->xs = dx * HOMINGSPD / d; p->ys = dy * HOMINGSPD / d;
                p->faceLeft = dx < 0;
            }
        } else if (p->airAct == 2) {
            p->ys = 0;
            if (--p->airTimer <= 0) p->airAct = 0;
        } else {
            if (p->boost) {
                int acc = absi(p->xs) < 8 * 256 ? 96 : 18;
                p->xs += sgn * acc;
                if (absi(p->xs) > BOOSTSPD) p->xs = sgn * BOOSTSPD;
            } else {
                if (dir > 0 && p->xs < TOPSPD) { p->xs += AIRACC; p->faceLeft = 0; }
                if (dir < 0 && p->xs > -TOPSPD) { p->xs -= AIRACC; p->faceLeft = 1; }
            }
            if (p->jumped && !(held & IN_JUMP) && p->ys < -JUMPCUT) p->ys = -JUMPCUT;
            p->ys += GRAV;
            if (p->ys > MAXFALL) p->ys = MAXFALL;
        }
    }

    /* movimiento horizontal, 1 px por paso */
    {
        int steps = (absi(p->xs) >> 8) + 1;
        int dx = p->xs / steps;
        for (int i = 0; i < steps; i++) {
            int d = dx > 0 ? 1 : (dx < 0 ? -1 : 0);
            if (!d) break;
            p->x += dx;
            if (wallHit(p, d, !p->ground)) {
                p->x -= dx; p->xs = 0; p->boost = 0;
                if (p->airAct == 1) p->airAct = 0;
                break;
            }
            if (p->ground && !snapGround(p)) { p->ground = 0; p->ys = 0; }
        }
    }

    /* entrada a un loop: cruzar su centro, en el suelo y con velocidad suficiente */
    if (p->ground && !p->hurt && absi(p->xs) >= LOOPMIN) {
        int x1 = p->x >> 8, py = p->y >> 8;
        for (int i = 0; i < NUM_LOOPS; i++) {
            int cx = ent_loops[i][0], cy = ent_loops[i][1], R = ent_loops[i][2];
            int cross = (p->xs > 0 && x0 < cx && x1 >= cx) || (p->xs < 0 && x0 > cx && x1 <= cx);
            if (cross && absi(py - (cy + R)) < 24) {
                p->loop = 1; p->loopIdx = i; p->loopDir = p->xs > 0 ? 1 : -1;
                p->loopA8 = p->xs > 0 ? 0 : 65536;
                p->rolling = 0; p->boost = p->boost;
                break;
            }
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
                if (lvl_floor(px - SENS, py + NAT_FOOT) || lvl_floor(px + SENS, py + NAT_FOOT)) {
                    p->ground = 1; p->ys = 0;
                    snapGround(p);
                    if (p->hurt > 0) p->hurt = 0;
                    break;
                }
            } else if (dy < 0) {
                if (lvl_solid(px - SENS, py - NAT_HEAD) || lvl_solid(px + SENS, py - NAT_HEAD)) {
                    p->y -= dy; p->ys = 0;
                    if (p->airAct == 1) p->airAct = 0;
                    break;
                }
            }
        }
    }

    /* caer al vacio */
    if ((p->y >> 8) > NAT_H + 120) p->dead = 1;

    animate(p, dir);
}

int player_frame(const Player *p) {
    static const int start[7] = { ANIM_IDLE_START, ANIM_WALK_START, ANIM_RUN_START, ANIM_FAST_START,
                                  ANIM_JUMP_START, ANIM_FALL_START, ANIM_SKID_START };
    return start[p->anim] + (p->animPos >> 8);
}
