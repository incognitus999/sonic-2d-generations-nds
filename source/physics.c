/* Fisica de Sonic Moderno (valores del fangame original, punto fijo 8.8).
   Todo se calcula en pixeles originales, sin importar el zoom con el que se dibuje. */
#include "anims_cfg.h"
#include "physics.h"
#include "entities.h"
#include "extras.h"
#include "level_config.h"
#include "sfx.h"

#define ACC       17     /* 0.066875 */
#define AIRACC    34
#define FRICTION  12     /* 0.046675 */
#define SKIDDEC   97     /* 0.38 */
#define ROLLFRIC  12     /* deslizamiento: 0.046875 */
#define LIGHTSPD  4096   /* 16 px/cuadro */
#define LIGHTRANGE 100
#define LIGHTCHAIN 90
#define LIGHTEND  3072   /* 12 */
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

/* rampa de acrobacias (valores del .gmk) */
/* rampa roja (del .gmk): Speed = 11 + Boost*2 y Gravity += 0.23 - 6.75/65 por cuadro */
#define SHOOMSPD   2816   /* 11.0 */
#define SHOOMBOOST 512    /* +2.0 con boost */
#define SHOOMGRAV  32     /* 0.126 */
#define TRICKSPD   2048   /* 8.0 horizontal */
#define TRICKMAX   2816   /* 11.0 */
#define TRICKVY    1280   /* 5.0 hacia arriba */
#define TRICKLIFT  36     /* flota mas que en el original (era 30) para que siempre llegue */
#define TRICKSTEP  64     /* +0.25 de velocidad por acrobacia */
#define TRICKLIMIT 30
#define TRICKPAUSE 9      /* cuadros entre acrobacias */

#define WR        9      /* medio ancho */
#define SENS      5      /* sensores de pies a +-5 */
#define UPLIM     10
#define DOWNLIM   6

static int absi(int v) { return v < 0 ? -v : v; }

/* colision del tramo actual (se cambia al pasar de un tramo al siguiente) */
static const unsigned short *cs_start, *cs_runs, *ps_start, *ps_y, *rs_start, *rs_runs;
static int cs_x0 = 0, cs_nx = 0;

void lvl_use_collision(const unsigned short *cs, const unsigned short *cr,
                       const unsigned short *ps, const unsigned short *py,
                       const unsigned short *rs, const unsigned short *rr, int x0, int nx) {
    cs_start = cs; cs_runs = cr; ps_start = ps; ps_y = py; rs_start = rs; rs_runs = rr; cs_x0 = x0; cs_nx = nx;
}

int lvl_rail(int nx, int ny) {
    int c = nx - cs_x0;
    if (nx < 0 || nx >= NAT_W || c < 0 || c >= cs_nx || ny < 0 || ny >= NAT_H) return 0;
    for (int i = rs_start[c]; i < rs_start[c + 1]; i += 2) {
        if (ny < rs_runs[i]) return 0;
        if (ny < rs_runs[i + 1]) return 1;
    }
    return 0;
}

/* 1 si la columna esta en el tramo cargado (fuera de el, lvl_solid responde "pared") */
int lvl_loaded(int nx) { return nx - cs_x0 >= 0 && nx - cs_x0 < cs_nx; }

int lvl_solid(int nx, int ny) {
    int x = nx, y = ny, c;
    if (x < 0 || x >= NAT_W) return 1;
    if (y < 0 || y >= NAT_H) return 0;
    c = x - cs_x0;
    if (c < 0 || c >= cs_nx) return 1;               /* fuera del tramo cargado: como pared */
    /* la colision se guarda por columnas, como tramos solidos [y0, y1) */
    for (int i = cs_start[c]; i < cs_start[c + 1]; i += 2) {
        if (y < cs_runs[i]) return 0;
        if (y < cs_runs[i + 1]) return 1;
    }
    return 0;
}

/* plataformas: solo su borde superior es solido (se atraviesan desde abajo y por los lados) */
static int plat_solid(int x, int y) {
    int c = x - cs_x0;
    if (x < 0 || x >= NAT_W || c < 0 || c >= cs_nx) return 0;
    for (int i = ps_start[c]; i < ps_start[c + 1]; i++) {
        if (ps_y[i] == y) return 1;
        if (ps_y[i] > y) break;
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

static int steepAngle(int gx, int gy, int dir);
static int railSteep(int x, int top, int dir);
static int steepStart(Player *p, int x, int top, int dir);

void player_start_trick(Player *p) {
    p->trick = 1; p->trickN = p->trickWait = p->trickDone = p->trickBonus = 0; p->trickPose = -1;
    p->xs = TRICKSPD; p->ys = -TRICKVY; p->faceLeft = 0; p->jumped = 0;
}

static void trickInput(Player *p, unsigned pressed) {
    if (p->trickWait > 0) p->trickWait--;
    if ((pressed & IN_FINISH) && !p->trickDone) {                  /* remate: un empujon extra */
        p->trickDone = 1; p->trickPose = 0; p->anim = -1;
        p->trickBonus += 256;
        p->ys -= 256; if (p->ys < -TRICKVY) p->ys = -TRICKVY;
        p->gauge += p->trickN * 4 * 256;                           /* premio: boost segun el combo */
        if (p->gauge > 100 * 256) p->gauge = 100 * 256;
        sfx_play(SFX_TRICKEND);
    } else if ((pressed & IN_TRICK) && !p->trickDone && !p->trickWait && p->trickN < TRICKLIMIT) {
        int pose = 1 + (p->trickN + (p->y >> 10)) % 3;             /* nunca dos veces seguidas la misma */
        if (pose == p->trickPose) pose = 1 + pose % 3;
        p->trickPose = pose; p->anim = -1;
        p->trickN++; p->trickBonus += TRICKSTEP; p->trickWait = TRICKPAUSE;
        sfx_play((p->trickN & 1) ? SFX_TRICK1 : SFX_TRICK2);
    }
}

void player_init(Player *p) {
    p->trick = p->trickN = p->trickWait = p->trickDone = p->trickPose = p->trickBonus = 0;
    p->ldone = p->lfree = p->lpend = 0;
    p->x = NAT_START_X << 8;
    p->y = (NAT_START_Y - 90) << 8;
    p->xs = p->ys = 0;
    p->ground = p->rolling = p->faceLeft = p->jumped = 0;
    p->anim = 0; p->animPos = 0;
    p->fallPose = p->shoom = 0;
    p->idleT = p->pushT = p->lastX = p->flipT = p->spinT = p->hang = p->rank = 0;
    p->boost = 0; p->gauge = 50 * 256;
    p->airAct = p->airTimer = p->airUsed = p->target = 0;
    p->stomp = p->stompTimer = 0;
    p->hurt = p->invinc = 0;
    p->rings = 0; p->dead = 0;
    p->boostSnd = 0;
    p->crouch = p->lookup = p->lookTimer = p->look = 0;
    p->light = p->lightTimer = 0;
    p->grind = p->gx = p->gy = p->gf = p->ghand = p->gv = p->gacc = 0; p->gflat = p->gsince = p->gtip = p->gsteps = p->grindCool = p->gdx = p->gdy = 0;
    p->dashT = p->dvx = p->dvy = 0; p->rot = 0; p->ox = p->oy = p->lp = p->lth = p->ldir = 0;
    p->safeX[0] = p->safeX[1] = p->x >> 8; p->safeY[0] = p->safeY[1] = (p->y >> 8) + 40; p->safeT = 0;
}

void player_respawn(Player *p) {
    int sx = p->safeX[0], sy = p->safeY[0], gauge = p->gauge, rings = 0;
    player_init(p);
    p->x = sx << 8; p->y = (sy - 60) << 8;
    p->safeX[0] = p->safeX[1] = sx; p->safeY[0] = p->safeY[1] = sy;
    p->gauge = gauge; p->rings = rings; p->invinc = 120;
}

int player_attacking(const Player *p) {
    return p->light || (!p->ground && p->jumped) || p->rolling || p->boost || p->airAct != 0 || p->stomp == 1;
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
    int sx = px + dir * WR, r = 0;
    if (lvl_solid(sx, py - NAT_HEAD / 2) || lvl_solid(sx, py)) r |= 1;
    if (lvl_solid(sx, py + NAT_FOOT - (air ? 4 : 12))) r |= 1;
    if (!air && !r) {
        /* techo bajo: de pie no se pasa; deslizandose (cuerpo mas bajo) si. Si ya se esta dentro, se puede salir. */
        int hy = p->rolling ? py - 6 : py - NAT_HEAD + 3;
        if (!lvl_solid(px, hy) && lvl_solid(sx, hy)) r |= 2;
    }
    return r;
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

typedef struct { short start, len, loop; } AnimDef;
enum { A_IDLE, A_WALK, A_RUN, A_FAST, A_JUMP, A_FALL, A_SKID, A_SLIDE, A_CROUCH, A_LOOKUP, A_HURT, A_STOMPF, A_STOMPEND, A_LIGHT,
       A_TRICK, A_TRICK1, A_TRICK2, A_TRICK3,
       A_WAIT, A_PUSH, A_AIRFALL, A_RISE, A_GRIND, A_WOBBLEA, A_WOBBLEB, A_DIE, A_FLIP, A_HANG, A_SPIN,
       A_RANKA, A_RANKB, A_RANKC, A_RANKD, A_RANKS, A_RANKWAIT, A_SHOOM };
#define XA(n) { SPR_NFRAMES + 26 + X_##n##_BASE, X_##n##_LEN, X_##n##_LOOP }
static const AnimDef animDefs[] = {
    { ANIM_IDLE_START, ANIM_IDLE_LEN, 0 },   { ANIM_WALK_START, ANIM_WALK_LEN, 0 },
    { ANIM_RUN_START, ANIM_RUN_LEN, 0 },     { ANIM_FAST_START, ANIM_FAST_LEN, 0 },
    { ANIM_JUMP_START, ANIM_JUMP_LEN, 0 },   { ANIM_FALL_START, ANIM_FALL_LEN, 0 },
    { ANIM_SKID_START, ANIM_SKID_LEN, 0 },   { ANIM_SLIDE_START, ANIM_SLIDE_LEN, 2 },
    { ANIM_CROUCH_START, ANIM_CROUCH_LEN, 3 }, { ANIM_LOOKUP_START, ANIM_LOOKUP_LEN, 2 },
    { ANIM_HURT_START, ANIM_HURT_LEN, 2 },   { ANIM_STOMPF_START, ANIM_STOMPF_LEN, 0 },
    { ANIM_STOMPEND_START, ANIM_STOMPEND_LEN, 2 }, { ANIM_LIGHT_START, ANIM_LIGHT_LEN, 0 },
    /* acrobacias: cuadros 0..25 de trick*.bin, se quedan en la ultima pose */
    { SPR_NFRAMES, 8, 7 }, { SPR_NFRAMES + 8, 11, 10 }, { SPR_NFRAMES + 19, 2, 1 }, { SPR_NFRAMES + 21, 5, 4 },
    XA(WAIT), XA(PUSH), XA(AIRFALL), XA(RISE), XA(GRIND), XA(WOBBLEA), XA(WOBBLEB), XA(DIE), XA(FLIP), XA(HANG),
    XA(SPIN), XA(RANKA), XA(RANKB), XA(RANKC), XA(RANKD), XA(RANKS), XA(RANKWAIT), XA(SHOOM)
};

#define SET(n) (a = A_##n, spd = X_##n##_SPD)
static void setAnim(Player *p, int a, int spd) {
    if (a != p->anim) { p->anim = a; p->animPos = 0; }
    p->animPos += spd;
    while ((p->animPos >> 8) >= animDefs[a].len) p->animPos -= (animDefs[a].len - animDefs[a].loop) << 8;
}

void player_die_pose(Player *p) { setAnim(p, A_DIE, 0); p->rot = 0; }

/* 0 = suelo firme, 1 = al borde mirando al vacio, 2 = al borde de espaldas */
static int ledge(const Player *p) {
    int x = p->x >> 8, y = p->y >> 8, f = p->faceLeft ? -10 : 10;
    int front = lvl_find_surf(x + f, y, y + NAT_FOOT + 16) >= 0;
    int back = lvl_find_surf(x - f, y, y + NAT_FOOT + 16) >= 0;
    return front == back ? 0 : (front ? 2 : 1);
}

static void animate(Player *p, int dir) {
    int a, sp = absi(p->xs), spd, still;
    /* la voltereta dura hasta aterrizar o hasta hacer otra cosa (y se queda en la ultima pose) */
    if (p->ground || p->grind || p->airAct || p->stomp || p->hurt || p->hang || !p->jumped) p->flipT = 0;
    if (p->spinT) { p->spinT--; if (!p->ground) p->spinT = 0; }
    if (p->hang) p->hang--;

    /* impulso sin objetivo o boost en el aire: despues Sonic cae con los brazos arriba.
       Se olvida al tocar suelo o riel, o si otra cosa lo lanza (homing, aro, resorte, grua) */
    if (p->ground || p->grind || p->airAct == 1 || p->airAct == 3 || p->stomp || p->hurt || p->hang || p->trick ||
        (!p->boost && p->airAct != 2 && p->ys <= -4 * 256)) p->fallPose = 0;
    else if (p->airAct == 2 || p->boost) p->fallPose = 1;
    if (p->fallPose) p->flipT = 0;

    /* rampa roja: la pose de vuelo dura hasta aterrizar o hacer otra cosa */
    if (p->ground || p->grind || p->airAct || p->stomp || p->hurt || p->hang || p->light) p->shoom = 0;

    /* empujar: se pulsa hacia un lado y Sonic no avanza */
    if (p->ground && !p->grind && dir != 0 && (p->x >> 8) == p->lastX) p->pushT++;
    else p->pushT = 0;
    p->lastX = p->x >> 8;

    still = p->ground && !p->grind && dir == 0 && sp < 38 && !p->boost && !p->rolling && !p->crouch &&
            !p->lookup && !p->hurt && !p->stomp && !p->light;
    if (!still) p->idleT = 0; else if (p->idleT < 1000) p->idleT++;

    if (p->trick && p->trickPose >= 0) {
        static const int sp3[4] = { 46, 115, 102, 115 };
        a = A_TRICK + p->trickPose; spd = sp3[p->trickPose];
    }
    else if (p->hang) SET(HANG);
    else if (p->rank > 0 && still) { a = p->rank == 5 ? A_RANKS : A_RANKD - (p->rank - 1);   /* rank 1..5 = D C B A S */
        spd = p->rank == 5 ? X_RANKS_SPD : X_RANKA_SPD; }
    else if (p->rank && p->ground && sp < 256) SET(RANKWAIT);
    else if (p->grind == 1) SET(GRIND);
    else if (p->grind == 2) { spd = 115; a = A_FAST; }
    else if (p->light || p->airAct == 3) { spd = 51; a = A_LIGHT; }
    else if (p->hurt) { spd = 38; a = A_HURT; }
    else if (p->stomp == 1) { spd = 0; a = A_STOMPF; }
    else if (p->stomp == 2) { spd = 46; a = A_STOMPEND; }
    else if (!p->ground && p->grind != 4) {
        if (p->shoom) SET(SHOOM);
        else if (p->flipT) SET(FLIP);
        else if (p->fallPose && p->airAct != 2) SET(AIRFALL);        /* el impulso en si sigue siendo bola */
        else if (p->jumped || p->airAct) { spd = 90; a = A_JUMP; }   /* bola, tambien en el impulso aereo */
        else if (p->ys < 0) SET(RISE);                               /* resorte, poste o grua */
        else SET(AIRFALL);
    } else if (p->rolling) { spd = 51; a = A_SLIDE; }
    else if (p->spinT) SET(SPIN);
    else if (p->crouch) { spd = 51; a = A_CROUCH; }
    else if (p->lookup) { spd = 38; a = A_LOOKUP; }
    else if (p->pushT > 8) SET(PUSH);
    else if (p->boost) { spd = 115; a = A_FAST; }
    else if (dir != 0 && ((dir > 0 && p->xs < -1024) || (dir < 0 && p->xs > 1024))) { spd = 0; a = A_SKID; }
    else if (sp < 38 && dir == 0) {      /* con direccion pulsada camina ya, sin pasar por el idle */
        int l = still ? ledge(p) : 0;
        if (l == 1) SET(WOBBLEA);
        else if (l == 2) SET(WOBBLEB);
        else if (p->idleT > 180) SET(WAIT);
        else { spd = 0; a = A_IDLE; }
    }
    else if (sp <= 1280) { spd = 44; a = A_WALK; }
    else if (sp <= 2000) { spd = 44; a = A_RUN; }
    else if (sp <= 2560) { spd = 90; a = A_RUN; }
    else { spd = 90; a = A_FAST; }
    /* el primer cuadro de caminar es Sonic de pie: al arrancar desde quieto o desde la espera
       se salta, para pasar directo al primer paso */
    if (a == A_WALK && (p->anim == A_IDLE || p->anim == A_WAIT)) { p->anim = a; p->animPos = 1 << 8; }
    setAnim(p, a, spd);
}

/* objetivo del homing attack: 0..NUM_MOTOS-1 motobugs, despues los demas enemigos */
static int targetInfo(int t, int *x, int *y) {
    if (t < NUM_MOTOS) {
        if (!g_motos[t].alive) return 0;
        *x = g_motos[t].x8 >> 8; *y = g_motos[t].y8 >> 8; return 1;
    }
    t -= NUM_MOTOS;
    if (t >= NUM_BADS) return extras_target(t - NUM_BADS, x, y);
    if (!g_bads[t].alive) return 0;
    *x = g_bads[t].x8 >> 8; *y = g_bads[t].y8 >> 8; return 1;
}

/* light speed dash: salta de anillo en anillo a gran velocidad */
static void endLight(Player *p) {
    p->light = 0;
    p->xs = (p->faceLeft ? -1 : 1) * LIGHTEND; p->ys = 0;
    p->ground = 0; p->airUsed = 0; p->jumped = 0;
}

static void lightStep(Player *p) {
    RingE *r = &g_rings[p->target];
    int px = p->x >> 8, py = p->y >> 8, dx, dy, d;
    if (++p->lightTimer > 200) { endLight(p); return; }
    if (r->taken || (absi(px - r->x) < 14 && absi(py - r->y) < 14)) {
        int cx = r->x, cy = r->y, best = -1, bd = LIGHTCHAIN * LIGHTCHAIN;
        for (int i = 0; i < NUM_RINGS; i++) {
            int ddx, ddy, d2;
            if (i == p->target || g_rings[i].taken) continue;
            ddx = g_rings[i].x - cx; ddy = g_rings[i].y - cy; d2 = ddx * ddx + ddy * ddy;
            if (d2 < bd) { bd = d2; best = i; }
        }
        if (best < 0) { endLight(p); return; }
        p->target = best; r = &g_rings[best];
    }
    dx = r->x - px; dy = r->y - py;
    d = isqrt(dx * dx + dy * dy); if (d < 1) d = 1;
    if (d <= (LIGHTSPD >> 8)) { p->x = r->x << 8; p->y = r->y << 8; }
    else { p->xs = dx * LIGHTSPD / d; p->ys = dy * LIGHTSPD / d; p->x += p->xs; p->y += p->ys; }
    p->faceLeft = dx < 0;
}

/* ---- modo contorno: Sonic recorre el borde de una superficie pixel a pixel ----
   Se usa para correr por paredes y curvas cuando va rapido (los rieles tienen su propia fisica, mas abajo).
   Regla de la mano: la superficie queda siempre al lado `ghand` (+1 derecha, -1 izquierda). */
static const int FDX[4] = { 1, 0, -1, 0 };      /* 0 derecha, 1 abajo, 2 izquierda, 3 arriba */
static const int FDY[4] = { 0, 1, 0, -1 };
#define WALLSPD   1280    /* 5.0: velocidad minima para subir por una pared */
#define GRINDMAX  4000
#define RAILCLIMB 3328    /* 13.0: velocidad al subir por un riel empinado */

static int gsolid(const Player *p, int x, int y) { (void)p; return lvl_solid(x, y); }

static void gSetCenter(Player *p) {
    int n = (p->ghand > 0) ? ((p->gf + 3) & 3) : ((p->gf + 1) & 3);   /* normal: hacia fuera de la superficie */
    p->x = (p->gx + FDX[n] * (NAT_FOOT - 1)) << 8;
    p->y = (p->gy + FDY[n] * (NAT_FOOT - 1)) << 8;
}

static void gRelease(Player *p, int jump) {
    int vx, vy;
    gSetCenter(p);
    /* velocidad: direccion media del ultimo cuadro por la rapidez */
    {
        int m = absi(p->gdx) + absi(p->gdy);
        if (m < 1) { vx = FDX[p->gf] * p->gv; vy = FDY[p->gf] * p->gv; }
        else { vx = p->gdx * p->gv / m; vy = p->gdy * p->gv / m; }
    }
    p->xs = vx; p->ys = vy;
    if (p->xs) p->faceLeft = p->xs < 0;
    p->grind = 0; p->ground = 0; p->grindCool = 20;
    if (jump) { p->ys = -JUMPSPD; p->jumped = 1; p->airUsed = 0; sfx_play(SFX_JUMP); }
}

/* avanza un pixel por el contorno; devuelve 0 si hay que soltarse */
static int gAdvance(Player *p) {
    int hand = p->ghand;
    for (int tries = 0; tries < 4; tries++) {
        int ax = p->gx + FDX[p->gf], ay = p->gy + FDY[p->gf];
        if (gsolid(p, ax, ay)) {                              /* pared delante: giro concavo */
            p->gf = (p->gf - hand) & 3; continue;
        }
        p->gx = ax; p->gy = ay; p->gdx += FDX[p->gf]; p->gdy += FDY[p->gf];
        {
            int hd = (p->gf + hand) & 3;
            if (!gsolid(p, p->gx + FDX[hd], p->gy + FDY[hd])) {   /* se perdio el contacto: giro convexo (rodear la esquina) */
                p->gf = hd;
                p->gx += FDX[p->gf]; p->gy += FDY[p->gf]; p->gdx += FDX[p->gf]; p->gdy += FDY[p->gf];
                if (gsolid(p, p->gx, p->gy)) return 0;
            }
        }
        return 1;
    }
    return 0;
}

/* una pared solo se sube si es una CURVA: se recorre el borde por delante y se cuentan los cambios de direccion
   (una curva da muchos; una pared recta de 90 grados da uno o dos) */
static int wallIsCurve(const Player *p0) {
    Player q = *p0;
    int changes = 0, last = q.gf;
    for (int i = 0; i < 40; i++) {
        if (!gAdvance(&q)) break;
        if (q.gf != last) { changes++; last = q.gf; }
    }
    return changes >= 5;
}

static int gStart(Player *p, int kind, int dir, int fx, int fy) {
    p->grind = kind;
    p->gf = dir > 0 ? 0 : 2; p->ghand = dir > 0 ? 1 : -1;
    p->gacc = 0; p->gflat = 0; p->gsince = 99; p->gsteps = 0; p->gdx = 0; p->gdy = 0;
    /* el borde empieza en la celda libre que toca la superficie: se baja hasta encontrarla */
    for (int k = 0; k < 20 && !gsolid(p, fx, fy + 1); k++) fy++;
    if (gsolid(p, fx, fy) || !gsolid(p, fx, fy + 1)) { p->grind = 0; return 0; }
    p->gx = fx; p->gy = fy;
    p->ground = 0; p->rolling = 0; p->crouch = p->lookup = 0; p->airAct = 0; p->stomp = 0; p->jumped = 0; p->airUsed = 0;
    p->ys = 0;
    return 1;
}

static void grindStep(Player *p, unsigned held, unsigned pressed) {
    int steps, i, ok = 1, dyT = 0, floorOr;
    (void)held; (void)pressed;
    if (p->gv > MAXSPD) p->gv = MAXSPD;
    p->gacc += p->gv; steps = p->gacc >> 8; p->gacc &= 255;
    p->gdx = 0; p->gdy = 0;
    for (i = 0; i < steps; i++) {
        int sy = p->gy;
        if (!gAdvance(p)) { ok = 0; break; }
        dyT += p->gy - sy;
        if (++p->gsteps > GRINDMAX) { ok = 0; break; }
    }
    if (!ok) { gRelease(p, 0); return; }
    if (p->boost) {                                        /* el boost empuja hacia donde mira Sonic: tambien hacia arriba */
        if (p->gv < BOOSTSPD) { p->gv += 96; if (p->gv > BOOSTSPD) p->gv = BOOSTSPD; }
    } else if (steps > 0) {                                /* gravedad: al subir frena la mitad que al bajar acelera */
        p->gv += (GRAV * dyT) / (dyT < 0 ? 2 * steps : steps);
    }
    if (p->gv < 0) p->gv = 0;
    gSetCenter(p);
    p->xs = FDX[p->gf] * p->gv; p->ys = 0;
    if (p->gdx) p->faceLeft = p->gdx < 0;
    {
        floorOr = (p->ghand > 0 && p->gf == 0) || (p->ghand < 0 && p->gf == 2);
        if (floorOr) {
            if (++p->gflat >= 6) {                            /* otra vez en el suelo: vuelve la fisica normal */
                int sgn = (p->gf == 0) ? 1 : -1;
                p->grind = 0; p->ground = 1; p->xs = sgn * p->gv; p->ys = 0; p->faceLeft = sgn < 0;
                p->grindCool = 10;
                snapGround(p);
            }
        } else {
            p->gflat = 0;
            if (p->gv < 3 * 256) gRelease(p, 0);              /* sin velocidad en pared o techo: se cae */
        }
    }
}

/* ---- rieles ----
   Todos los rieles del nivel avanzan siempre en x, asi que se siguen por columnas: la altura se interpola
   entre pixeles y la velocidad se mide A LO LARGO del riel (como en el juego original). */
#define RAIL_SLOPE  77    /* 0.3 * seno de la pendiente: gravedad extra del riel (valor del original) */
#define RAIL_MIN  1280    /* 5.0: nunca se queda parado (el original usa 2.185) */
#define RAIL_PUSH    6    /* izquierda / derecha mientras se desliza */
#define RAIL_SPAN    8    /* pixeles a cada lado para medir la pendiente */

/* borde superior del riel en la columna x, buscando cerca de yref; -1 si no hay */
static int railTop(int x, int yref) {
    for (int d = 0; d <= 6; d++) {
        if (lvl_rail(x, yref - d) && !lvl_rail(x, yref - d - 1)) return yref - d;
        if (d && lvl_rail(x, yref + d) && !lvl_rail(x, yref + d - 1)) return yref + d;
    }
    return -1;
}

/* desnivel entre x - RAIL_SPAN y x + RAIL_SPAN (positivo = baja hacia la derecha); *run = distancia medida */
static int railRise(int x, int y, int *run) {
    int xl = x, xr = x, yl = y, yr = y;
    for (int i = 0; i < RAIL_SPAN; i++) { int t = railTop(xl - 1, yl); if (t < 0) break; xl--; yl = t; }
    for (int i = 0; i < RAIL_SPAN; i++) { int t = railTop(xr + 1, yr); if (t < 0) break; xr++; yr = t; }
    *run = xr > xl ? xr - xl : 1;
    return yr - yl;
}

/* altura exacta (8.8) del riel en la posicion x (8.8) */
static int railY(int x8, int top) {
    int next = railTop((x8 >> 8) + 1, top);
    if (next < 0) next = top;
    return (top << 8) + (next - top) * (x8 & 255);
}

static void railAttach(Player *p, int px, int top) {
    int run, rise = railRise(px, top, &run);
    int len = isqrt(run * run + rise * rise); if (len < 1) len = 1;
    int along = (p->xs * run + (p->ground ? 0 : p->ys) * rise) / len;   /* la caida se convierte en velocidad */
    int dir = p->xs > 256 ? 1 : (p->xs < -256 ? -1 : (p->faceLeft ? -1 : 1));
    int v = absi(along);
    if (v < absi(p->xs)) v = absi(p->xs);
    if (v < RAIL_MIN) v = RAIL_MIN;
    if (v > MAXSPD) v = MAXSPD;
    p->grind = 1; p->gv = v; p->gf = dir > 0 ? 0 : 2; p->gy = top;
    p->ground = 0; p->rolling = 0; p->crouch = p->lookup = 0; p->airAct = 0; p->stomp = 0; p->jumped = 0; p->airUsed = 0;
    p->y = railY(p->x, top) - (NAT_FOOT << 8);
    p->xs = dir * v; p->ys = 0; p->faceLeft = dir < 0;
    sfx_play(SFX_HOMING);
}

static void railStep(Player *p, unsigned held, unsigned pressed) {
    int dir = p->gf == 0 ? 1 : -1;
    int run, rise = railRise(p->x >> 8, p->gy, &run) * dir;        /* positivo = cuesta abajo */
    int len = isqrt((run * run + rise * rise) << 8); if (len < 1) len = 1;   /* 8.4 */
    int cs = (run << 12) / len, sn = (rise << 12) / len;             /* 256 = 1.0 */
    int v = p->gv, vx, vy, left, d;

    if (sn > 0) v += (RAIL_SLOPE * sn) / 256;                        /* bajar acelera; subir no frena */
    if (p->boost) { if (v < BOOSTSPD) { v += v < 8 * 256 ? 96 : 18; if (v > BOOSTSPD) v = BOOSTSPD; } }
    else {
        if (sn >= 0) v -= v >> 8;                                    /* rozamiento suave (no al subir) */
        d = ((held & IN_RIGHT) ? 1 : 0) - ((held & IN_LEFT) ? 1 : 0);
        v += d * dir * RAIL_PUSH;
    }
    if (v < RAIL_MIN) v = RAIL_MIN;
    if (v > MAXSPD) v = MAXSPD;
    p->gv = v;
    vx = dir * ((v * cs) / 256); vy = (v * sn) / 256;

    if (pressed & IN_JUMP) {                                         /* salto: conserva el impulso del riel */
        p->grind = 0; p->grindCool = 12;
        p->xs = vx; p->ys = -JUMPSPD + (vy < 0 ? vy / 2 : 0); p->jumped = 1; p->airUsed = 0;
        sfx_play(SFX_JUMP);
        return;
    }
    for (left = absi(vx); left > 0; left -= 256) {
        int s = left > 256 ? 256 : left;
        int nx = p->x + dir * s;
        int top = railTop(nx >> 8, p->gy);
        if (top < 0) {                                               /* fin del riel: sale en su direccion */
            p->grind = 0; p->grindCool = 12; p->xs = vx; p->ys = vy;
            return;
        }
        p->x = nx; p->gy = top;
        if (railSteep(nx >> 8, top, dir) && steepStart(p, nx >> 8, top, dir)) return;   /* curva hacia arriba */
    }
    p->y = railY(p->x, p->gy) - (NAT_FOOT << 8);
    p->xs = vx; p->ys = 0; p->faceLeft = dir < 0;
}

/* riel bajo los pies (corriendo o al empezar a caer): Sonic se engancha */
static void tryRail(Player *p) {
    int px = p->x >> 8, fy = (p->y >> 8) + NAT_FOOT;
    if (p->grindCool > 0 || p->hurt || p->light || p->stomp) return;
    if (p->ground && absi(p->xs) < 3 * 256) return;
    if (!p->ground && p->ys < 0) return;
    int top = railTop(px, fy);
    if (top >= 0 && top >= fy - 4 && top <= fy + 3) railAttach(p, px, top);
}

/* ---- inclinacion visual de Sonic (sigue la pendiente, la curva, la pared o el riel) ---- */
static const unsigned char atanTab[33] = {0,1,3,4,5,6,8,9,10,11,12,13,15,16,17,18,19,20,21,22,23,24,25,25,26,27,28,29,29,30,31,31,32};
static int atan2_256(int y, int x) {          /* angulo antihorario (y hacia arriba) en 256avos de vuelta */
    int ax = absi(x), ay = absi(y), a;
    if (ax == 0 && ay == 0) return 0;
    if (ay <= ax) a = atanTab[(ay * 32) / ax]; else a = 64 - atanTab[(ax * 32) / ay];
    if (x < 0) a = 128 - a;
    if (y < 0) a = 256 - a;
    return a & 255;
}

static void updateRot(Player *p) {
    int target = 0, diff;
    if (p->grind == 1) {
        int run, rise = railRise(p->x >> 8, p->gy, &run);
        target = atan2_256(-rise, run);
    } else if (p->grind == 3) {
        int dir = p->gf == 0 ? 1 : -1;
        target = steepAngle(p->gx, p->gy, dir) * dir;
    } else if (p->grind == 4) {
        target = (p->lth >> 8) & 255;
    } else if (p->grind) {
        int hx = p->gdx, hy = p->gdy, nx, ny;
        if (hx == 0 && hy == 0) { hx = FDX[p->gf]; hy = FDY[p->gf]; }
        if (p->ghand > 0) { nx = hy; ny = -hx; } else { nx = -hy; ny = hx; }   /* normal: hacia fuera de la superficie */
        target = atan2_256(-nx, -ny);
    } else if (p->ground && !p->light && !p->hurt && !p->rolling) {
        int px = p->x >> 8, foot = (p->y >> 8) + NAT_FOOT;
        int l = lvl_find_surf(px - 8, foot - 16, foot + 16);
        int r = lvl_find_surf(px + 8, foot - 16, foot + 16);
        if (l >= 0 && r >= 0) {
            int dy = r - l;
            if (dy > 24) dy = 24;
            if (dy < -24) dy = -24;
            if (dy >= -3 && dy <= 3) dy = 0;   /* zona muerta: los desniveles pequenos no inclinan (evita el tambaleo) */
            target = atan2_256(-dy, 16);
        }
    }
    diff = ((target - p->rot + 128) & 255) - 128;
    p->rot = (p->rot + (diff * 2) / 5) & 255;
    if (absi(diff) <= 2) p->rot = target & 255;
}

/* ---- rieles empinados (mas de 45 grados, hasta 90): se siguen por filas ----
   grind 3: gx = cara del riel en la fila gy. gf = sentido horizontal con el que se llego (0 derecha, 2 izquierda). */
static int railFace(int y, int xref, int dir) {
    for (int d = 0; d <= 6; d++) {
        int a = xref - d, b = xref + d;
        if (lvl_rail(a, y) && !lvl_rail(a - dir, y)) return a;
        if (d && lvl_rail(b, y) && !lvl_rail(b - dir, y)) return b;
    }
    return -1;
}

/* inclinacion del riel empinado sobre la horizontal (64 = vertical) */
static int steepAngle(int gx, int gy, int dir) {
    int x = gx, y = gy;
    for (int i = 0; i < RAIL_SPAN; i++) { int t = railFace(y - 1, x, dir); if (t < 0) break; x = t; y--; }
    if (y == gy) return 64;
    return atan2_256(gy - y, (x - gx) * dir);
}

/* 1 si desde (x, top) el riel sube a mas de 45 grados */
static int railSteep(int x, int top, int dir) {
    int y = top;
    for (int i = 1; i <= 4; i++) { int t = railTop(x + dir * i, y); if (t < 0) return 1; y = t; }
    return top - y >= 5;
}

static int steepStart(Player *p, int x, int top, int dir) {
    int f = -1;
    for (int i = 0; i <= 12 && f < 0; i++)
        if (lvl_rail(x + dir * i, top - 1) && !lvl_rail(x + dir * (i - 1), top - 1)) f = x + dir * i;
    if (f < 0) return 0;
    p->grind = 3; p->gx = f; p->gy = top - 1; p->gacc = 0;
    p->ox = (x - f) << 8; p->oy = -(NAT_FOOT - 1) << 8;       /* parte de donde estaba: sin saltos */
    return 1;
}

static void steepStep(Player *p, unsigned pressed) {
    int dir = p->gf == 0 ? 1 : -1, v = p->gv;
    int a = steepAngle(p->gx, p->gy, dir);
    int sn = sin_tab[a], cs = sin_tab[(a + 64) & 255];
    if (v < RAILCLIMB) v = RAILCLIMB;                          /* subida con frenesi: sin frenar */
    if (v > MAXSPD) v = MAXSPD;
    p->gv = v;
    if (pressed & IN_JUMP) {                                   /* salto: se separa del riel hacia atras */
        p->grind = 0; p->grindCool = 20;
        p->xs = dir * (v * cs - JUMPSPD * sn) / 256;
        p->ys = -(v * sn) / 256 - (JUMPSPD * cs) / 256;
        p->jumped = 1; p->airUsed = 0;
        sfx_play(SFX_JUMP);
        return;
    }
    for (p->gacc += v; p->gacc >= 256; p->gacc -= 256) {
        int f = railFace(p->gy - 1, p->gx, dir);
        if (f < 0) {                                           /* fin del riel: sale disparado */
            p->grind = 0; p->grindCool = 20;
            if (v < 9 * 256) v = 9 * 256;                      /* alcanza el aro que hay arriba */
            p->xs = dir * (v * cs) / 256; p->ys = -(v * sn) / 256;
            return;
        }
        if (f != p->gx) p->gacc -= 100;                        /* en diagonal el paso es mas largo */
        p->gx = f; p->gy--;
    }
    {   /* el centro se acerca poco a poco a la normal del riel */
        int tx = -dir * sn * NAT_FOOT, ty = -cs * NAT_FOOT, dx = tx - p->ox, dy = ty - p->oy;
        if (dx > 768) dx = 768; if (dx < -768) dx = -768;
        if (dy > 768) dy = 768; if (dy < -768) dy = -768;
        p->ox += dx; p->oy += dy;
    }
    p->x = (p->gx << 8) + p->ox; p->y = (p->gy << 8) + p->oy;
    p->xs = dir * v; p->ys = 0; p->faceLeft = dir < 0;
}

/* ---- loops 360 con fisica: ent_loops = {centro x, centro y, radio del recorrido del centro de Sonic} ---- */
#define LOOPGRAV (GRAV / 2)
#define LOOPFRIC 64        /* 0.25: freno al soltar la direccion, para que no complete la vuelta solo */

/* La curva dibujada no nace en el centro sino a un lado: Sonic sigue corriendo por el suelo y empieza a subir
   al llegar a la base de la curva (LOOPENTRY de 256 de vuelta = 22 grados del circulo). */
#define LOOPENTRY 16
#define LOOPBLEND (24 * 256)          /* tramo en el que se pasa del suelo al circulo sin saltos */

static int loopEntryX(int r) { return (r * sin_tab[LOOPENTRY]) >> 8; }

/* Los loops son obligatorios, pero sin paredes: si Sonic llega por el aire cae sobre la curva con su
   velocidad, y si salta o se cae desde dentro (lpend) vuelve a la curva antes de poder salir por delante. */
static void loopCapture(Player *p, int i, int dir) {
    int cx = ent_loops[i][0], cy = ent_loops[i][1], r = ent_loops[i][2];
    int a = (dir * LOOPENTRY) & 255;
    int tx = (cx << 8) + r * sin_tab[a], ty = (cy << 8) + r * sin_tab[(a + 64) & 255]
             + r * (256 - sin_tab[64 + LOOPENTRY]);
    p->ox = p->x - tx; p->oy = p->y - ty;                 /* se corrige poco a poco: sin tirones */
    p->grind = 4; p->lp = i; p->lth = dir * LOOPENTRY * 256; p->ldir = dir;
    p->gv = p->xs * dir > 0 ? p->xs : 0;
    p->lpend = 0; p->ground = 0; p->jumped = 0; p->airUsed = 0; p->airAct = 0; p->stomp = 0; p->rolling = 0;
    p->crouch = p->lookup = 0;
}

static void loopGate(Player *p, int oldx) {
    if (p->ldone) {                        /* ya se salio de este loop: se rearma al alejarse */
        int i = p->ldone - 1;
        if (absi((p->x >> 8) - ent_loops[i][0]) > loopEntryX(ent_loops[i][2]) + 32) p->ldone = 0;
    }
    if (p->grind || p->hurt || p->light || p->dead) return;
    if (p->lpend) {
        int i = p->lpend - 1, r = ent_loops[i][2];
        int far = ((p->x >> 8) - ent_loops[i][0]) * p->ldir;
        if (far < -r - 32) p->lpend = 0;                   /* se devolvio: sale por donde entro */
        else if (far > r || (far > loopEntryX(r) && (p->ground || p->ys >= 0))) loopCapture(p, i, p->ldir);
        return;
    }
    for (int i = 0; i < NUM_LOOPS; i++) {
        int cx = ent_loops[i][0], cy = ent_loops[i][1], r = ent_loops[i][2], y = p->y >> 8, dir, above = 0;
        int off = loopEntryX(r);
        if (oldx < ((cx + off) << 8) && p->x >= ((cx + off) << 8)) dir = 1;
        else if (oldx > ((cx - off) << 8) && p->x <= ((cx - off) << 8)) dir = -1;
        else continue;
        if (y < cy - r - 120 || y > cy + r + 20) continue;
        for (int k = y; k < cy - r; k++) if (lvl_solid(cx, k)) { above = 1; break; }   /* va por encima del loop */
        if (above) continue;
        if (p->ldone == i + 1 && p->lfree == dir) continue;
        loopCapture(p, i, dir);
        return;
    }
}

/* gv = velocidad sobre la pista CON signo (positiva = hacia la derecha abajo del loop);
   lth = angulo recorrido desde la entrada, tambien con signo. El jugador manda todo el tiempo. */
static void loopStep(Player *p, unsigned held, unsigned pressed) {
    int cx = ent_loops[p->lp][0], cy = ent_loops[p->lp][1], r = ent_loops[p->lp][2];
    int v = p->gv, a, sn, cs, prog;
    int dir = ((held & IN_RIGHT) ? 1 : 0) - ((held & IN_LEFT) ? 1 : 0);
    int mov = v > 0 ? 1 : (v < 0 ? -1 : (p->faceLeft ? -1 : 1));
    a = (p->lth >> 8) & 255; sn = sin_tab[a]; cs = sin_tab[(a + 64) & 255];
    v -= (LOOPGRAV * sn) / 256;                                /* la gravedad siempre tira hacia abajo */
    if (p->boost) {
        if (v * mov < BOOSTSPD) { v += mov * 96; if (v * mov > BOOSTSPD) v = mov * BOOSTSPD; }
    } else if (dir) {
        if (v * dir < 0) v += dir * SKIDDEC;                   /* frenar / devolverse */
        else if (v * dir < TOPSPD) { v += dir * ACC; if (v * dir > TOPSPD) v = dir * TOPSPD; }
    } else {                                                   /* sin tocar nada: se frena */
        if (v > 0) { v -= LOOPFRIC; if (v < 0) v = 0; }
        else if (v < 0) { v += LOOPFRIC; if (v > 0) v = 0; }
    }
    if (v > MAXSPD) v = MAXSPD;
    if (v < -MAXSPD) v = -MAXSPD;
    if (pressed & IN_JUMP) {                                   /* salta hacia el centro */
        p->grind = 0; p->grindCool = 30;
        p->xs = (v * cs - JUMPSPD * sn) / 256;
        p->ys = -(v * sn + JUMPSPD * cs) / 256;
        p->jumped = 1; sfx_play(SFX_JUMP);
        p->lpend = p->lp + 1;
        return;
    }
    p->gv = v;
    if (v) p->faceLeft = v < 0;
    p->lth += v * 41 / r;
    prog = p->lth * p->ldir;
    if (prog >= (256 - LOOPENTRY) * 256 || prog < LOOPENTRY * 256) {   /* vuelta completa, o salio por donde entro */
        int back = prog < LOOPENTRY * 256, off = loopEntryX(r);
        p->x = (cx + (back ? p->ldir : -p->ldir) * off) << 8; p->y = (cy + r) << 8;
        p->ldone = p->lp + 1; p->lfree = back ? -p->ldir : p->ldir;
        p->grind = 0; p->grindCool = 8; p->ground = 1; p->xs = v; p->ys = 0;
        snapGround(p);
        return;
    }
    a = (p->lth >> 8) & 255; sn = sin_tab[a]; cs = sin_tab[(a + 64) & 255];
    p->x = (cx << 8) + r * sn; p->y = (cy << 8) + r * cs;
    {   /* cerca de la entrada y la salida se une con el suelo */
        int d = prog - LOOPENTRY * 256, d2 = (256 - LOOPENTRY) * 256 - prog;
        if (d2 < d) d = d2;
        if (d < LOOPBLEND) p->y += r * (256 - sin_tab[64 + LOOPENTRY]) * ((LOOPBLEND - d) >> 6) / (LOOPBLEND >> 6);
    }
    {   /* resto de la caida o del salto con el que llego */
        int k = 8 * 256;
        p->ox -= p->ox > k ? k : (p->ox < -k ? -k : p->ox);
        p->oy -= p->oy > k ? k : (p->oy < -k ? -k : p->oy);
        p->x += p->ox; p->y += p->oy;
    }
    p->xs = v; p->ys = 0;
    if (cs < 0 && v * v < LOOPGRAV * r * -cs) {                /* sin velocidad arriba: se cae */
        p->grind = 0; p->grindCool = 30;
        p->xs = (v * cs) / 256; p->ys = -(v * sn) / 256;
        p->lpend = p->lp + 1;
    }
}

static void updateInner(Player *p, unsigned held, unsigned pressed) {
    int dir;
    int sgn;

    if (p->invinc > 0) p->invinc--;
    if (p->grindCool > 0) p->grindCool--;
    if (p->hurt > 0) {
        p->trick = 0;
        p->hurt--;
        held &= ~(IN_BOOST | IN_JUMP | IN_DOWN | IN_UP | IN_LIGHT | IN_LEFT | IN_RIGHT);
        pressed = 0;
        p->boost = 0; p->airAct = 0; p->stomp = 0; p->light = 0;
        if (p->grind != 2) { p->grind = 0; p->grindCool = 20; }
        else if (p->grind) gRelease(p, 0);
    }
    if (p->trick) {                       /* en el aire solo cuentan las acrobacias */
        trickInput(p, pressed);
        held = pressed = 0;
    }
    p->look = 0;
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

    if (p->boost && !p->grind && dir && dir != sgn) {          /* direccion contraria: el boost se voltea */
        sgn = dir; p->faceLeft = dir < 0;
        p->xs = dir * (absi(p->xs) > BOOSTSTART ? absi(p->xs) : BOOSTSTART);
    }

    if (p->boost != p->boostSnd) { p->boostSnd = p->boost; sfx_boost_loop(p->boost); }

    if (p->light) { lightStep(p); animate(p, dir); return; }
    if ((pressed & IN_LIGHT) && !p->hurt) {
        int best = -1, bd = LIGHTRANGE * LIGHTRANGE, px = p->x >> 8, py = p->y >> 8;
        for (int i = 0; i < NUM_RINGS; i++) {
            int dx, dy, d2;
            if (g_rings[i].taken) continue;
            dx = g_rings[i].x - px; dy = g_rings[i].y - py; d2 = dx * dx + dy * dy;
            if (d2 < bd) { bd = d2; best = i; }
        }
        if (best >= 0) {
            if (p->grind) p->grind = 0;
            p->light = 1; p->target = best; p->lightTimer = 0;
            p->boost = 0; p->airAct = 0; p->stomp = 0; p->ground = 0; p->jumped = 0; p->rolling = 0;
            p->crouch = p->lookup = 0;
            sfx_play(SFX_HOMING);
            lightStep(p); animate(p, dir); return;
        }
    }

    if (!p->grind) tryRail(p);
    if (p->grind) {
        if (p->grind == 1) railStep(p, held, pressed);
        else if (p->grind == 3) steepStep(p, pressed);
        else if (p->grind == 4) loopStep(p, held, pressed);
        else grindStep(p, held, pressed);
        updateRot(p); animate(p, dir); return;
    }


    if (p->ground) {
        p->jumped = 0; p->airAct = 0; p->airUsed = 0;
        {
            int still = absi(p->xs) < 38;
            if (p->stomp == 0 && !p->boost) {
                if (still && (held & IN_DOWN)) p->crouch = 1;
                else if (!(held & IN_DOWN) || dir != 0) p->crouch = 0;
                if (still && (held & IN_UP) && !(held & IN_DOWN)) p->lookup = 1;
                else if (!(held & IN_UP) || dir != 0) p->lookup = 0;
            } else { p->crouch = p->lookup = 0; }
            if (p->crouch || p->lookup) { p->lookTimer++; dir = 0; pressed &= ~IN_JUMP; }
            else p->lookTimer = 0;
            p->look = (p->lookTimer > 20) ? (p->lookup ? -1 : (p->crouch ? 1 : 0)) : 0;
        }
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
        p->crouch = p->lookup = p->lookTimer = 0;
        /* acciones aereas */
        if ((pressed & IN_DOWN) && !p->stomp && !p->hurt) {
            p->stomp = 1; p->airAct = 0; p->boost = 0; p->xs = 0; sfx_play(SFX_STOMP);
        }
        if ((pressed & IN_JUMP) && p->airAct == 0 && !p->airUsed && !p->stomp && !p->hurt) {
            int best = -1, bd = HOMINGRANGE * HOMINGRANGE;
            int px = p->x >> 8, py = p->y >> 8;
            for (int i = 0; i < NUM_MOTOS + NUM_BADS + EX_COUNT; i++) {
                int tx, ty, dx, dy, d2;
                if (!targetInfo(i, &tx, &ty)) continue;
                dx = tx - px; dy = ty - py;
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
            int tx, ty;
            if (!targetInfo(p->target, &tx, &ty) || ++p->airTimer > 50) { p->airAct = 0; }
            else {
                int dx = tx - (p->x >> 8), dy = ty - (p->y >> 8);
                int d = isqrt(dx * dx + dy * dy); if (d < 1) d = 1;
                p->xs = dx * HOMINGSPD / d; p->ys = dy * HOMINGSPD / d;
                p->faceLeft = dx < 0;
            }
        } else if (p->airAct == 3) {                       /* impulso de un aro: velocidad fija unos cuadros */
            p->xs = p->dvx; p->ys = p->dvy;
            if (p->xs) p->faceLeft = p->xs < 0;
            if (--p->dashT <= 0) { p->airAct = 0; p->airUsed = 0; }
        } else if (p->airAct == 2) {
            p->ys = 0;
            if (--p->airTimer <= 0) p->airAct = 0;
        } else if (p->trick) {
            p->xs = TRICKSPD + p->trickBonus;
            if (p->xs > TRICKMAX) p->xs = TRICKMAX;
            p->ys += GRAV - TRICKLIFT;
            if (p->ys > MAXFALL) p->ys = MAXFALL;
        } else if (p->shoom) {          /* rampa roja: velocidad fija y vuelo largo hasta el palo */
            p->xs = SHOOMSPD + (p->boost ? SHOOMBOOST : 0);
            p->faceLeft = 0;
            p->ys += SHOOMGRAV;
            if (p->ys > MAXFALL) p->ys = MAXFALL;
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
            {
                int wh = wallHit(p, d, !p->ground);
                if (wh) {
                    p->x -= dx;
                    if ((wh & 1) && p->ground && absi(p->xs) >= WALLSPD && p->grindCool == 0 && !p->rolling) {
                        /* a toda velocidad contra una pared o curva empinada: sube por ella */
                        int v = absi(p->xs);
                        if (gStart(p, 2, d, p->x >> 8, (p->y >> 8) + NAT_FOOT - 1)) {
                            if (wallIsCurve(p)) { p->gv = v; break; }
                            p->grind = 0;
                        }
                    }
                    p->xs = 0; p->boost = 0;
                    if (p->airAct == 1) p->airAct = 0;
                    break;
                }
            }
            if (p->ground && !snapGround(p)) { p->ground = 0; p->ys = 0; }
            /* rieles de lado: un riel que sube puede cruzarse avanzando en horizontal (boost, air dash) */
            if (!p->ground && p->grindCool == 0 && !p->hurt && !p->stomp && p->airAct != 1) {
                int px = p->x >> 8, fy = (p->y >> 8) + NAT_FOOT;
                int top = railTop(px, fy);
                if (top >= 0 && top <= fy) {                       /* los pies ya estan en el riel o debajo... */
                    int prev = railTop((p->x - dx) >> 8, top);
                    if (prev >= 0 && fy <= prev) {                 /* ...y antes del paso estaban encima */
                        railAttach(p, px, top);
                        break;
                    }
                }
            }
        }
    }

    /* movimiento vertical en el aire, 1 px por paso */
    if (!p->ground && p->grind != 4) {
        int steps = (absi(p->ys) >> 8) + 1;
        int dy = p->ys / steps;
        for (int i = 0; i < steps; i++) {
            int px, py;
            p->y += dy;
            px = p->x >> 8; py = p->y >> 8;
            if (dy > 0) {
                /* rieles: se revisa cada pixel de la caida para no atravesarlos a gran velocidad */
                if (p->grindCool == 0 && !p->hurt && p->stomp != 1 && lvl_rail(px, py + NAT_FOOT) && !lvl_rail(px, py + NAT_FOOT - 1)) {
                    railAttach(p, px, py + NAT_FOOT);
                    break;
                }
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

    if (p->trick && (p->ground || p->grind)) p->trick = 0;   /* aterrizo: controles normales */

    /* caer al vacio */
    if ((p->y >> 8) > NAT_H + 120) p->dead = 1;

    if (p->ground && !p->light && !p->hurt && p->stomp == 0) {
        if (++p->safeT >= 50) {
            p->safeT = 0;
            p->safeX[0] = p->safeX[1]; p->safeY[0] = p->safeY[1];
            p->safeX[1] = p->x >> 8; p->safeY[1] = p->y >> 8;
        }
    }

    updateRot(p);
    animate(p, dir);
}

void player_update(Player *p, unsigned held, unsigned pressed) {
    int oldx = p->x, inLoop = p->grind == 4;
    updateInner(p, held, pressed);
    if (!inLoop) loopGate(p, oldx);     /* al salir de la vuelta no se vuelve a capturar */
}

int player_frame(const Player *p) {
    return animDefs[p->anim].start + (p->animPos >> 8);
}
