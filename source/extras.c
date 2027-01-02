/* Objetos del Acto 2 que faltaban. Comportamiento y valores tomados del .gmk. */
#include "extras.h"
#include "entities.h"
#include "hud.h"

Extra g_extras[EX_COUNT];
int g_redRings = 0;
static int addQueue = 0, addTimer = 0;   /* anillos de los super anillos: entran de uno en uno */

static int absi(int v) { return v < 0 ? -v : v; }

void extras_init(void) {
    for (int i = 0; i < EX_COUNT; i++) {
        Extra *e = &g_extras[i];
        e->kind = ex_items[i][0]; e->x = ex_items[i][1]; e->y = ex_items[i][2]; e->arg = ex_items[i][3];
        e->gone = e->timer = e->snapped = 0; e->x8 = e->x << 8; e->dir = -1;
    }
    g_redRings = 0; addQueue = addTimer = 0;
}

int extras_target(int i, int *tx, int *ty) {
    const Extra *e = &g_extras[i];
    if (e->gone || (e->kind != EX_CRAMBEAT && e->kind != EX_MON_RINGS && e->kind != EX_MON_LIFE)) return 0;
    *tx = e->x; *ty = e->y;
    return 1;
}

int extras_frame(const Extra *e) {
    switch (e->kind) {
    case EX_POLE_R: case EX_POLE_L: return e->timer > 0 ? 1 : 0;
    case EX_CRAMBEAT: return (g_tick / 6) & 3;
    case EX_SUPERRING: case EX_REDRING: return (g_tick >> 3) & 3;
    case EX_BOOSTRAMP: case EX_COLORRAMP: return 0;
    default: return (g_tick >> 3) & 1;
    }
}

/* suelta a Sonic de lo que estuviera haciendo antes de lanzarlo */
static void release(Player *p) {
    p->ground = 0; p->grind = 0; p->boost = 0; p->stomp = 0; p->rolling = 0;
    p->light = 0; p->airAct = 0; p->airUsed = 0; p->dashT = 0; p->trick = 0; p->shoom = 0;
}

static void bounce(Player *p) {           /* rebote al romper algo en el aire */
    if (p->ground) return;
    if (p->airAct == 1) { p->flipT = 1; p->ys = -5 * 256; p->airAct = 0; p->airUsed = 0; p->jumped = 1; }
    else if (p->stomp != 1) p->ys = -4 * 256;
}

static void crambeat(Extra *e, Player *p) {
    int px = p->x >> 8, py = p->y >> 8;
    int foot = ex_box[EX_CRAMBEAT][3];
    if (!lvl_loaded(e->x - 32) || !lvl_loaded(e->x + 32)) return;   /* sin colision cargada */
    if (!e->snapped) {
        int sy = lvl_find_surf(e->x, e->y + foot - 40, e->y + foot + 40);
        if (sy >= 0) e->y = sy - foot;
        e->snapped = 1;
    }
    if (absi(px - e->x) < 100 && absi(py - e->y) < 60) return;   /* Sonic cerca: se queda quieto */
    {
        int ahead = e->x + e->dir * 24, fy = e->y + foot;
        if (lvl_solid(ahead, e->y) || lvl_find_surf(ahead, fy - 10, fy + 8) < 0) e->dir = -e->dir;
        else {
            e->x8 += e->dir * 85;                                   /* 1/3 px por cuadro */
            e->x = e->x8 >> 8;
            int s = lvl_find_surf(e->x, fy - 10, fy + 8);
            if (s >= 0) e->y = s - foot;
        }
    }
}

void extras_update(Player *p) {
    if (addQueue > 0 && --addTimer <= 0) {
        addQueue--; addTimer = 5;
        p->rings++; p->gauge += 2 * 256;
        if (p->gauge > 100 * 256) p->gauge = 100 * 256;
        sfx_play(SFX_RING);
    }
    for (int i = 0; i < EX_COUNT; i++) {
        Extra *e = &g_extras[i];
        int px = p->x >> 8, py = p->y >> 8, touch;
        const short *b = ex_box[e->kind];
        if (e->timer > 0) e->timer--;
        if (e->gone || absi(px - e->x) > 450) continue;
        if (e->kind == EX_CRAMBEAT) crambeat(e, p);
        touch = px + 8 > e->x + b[0] && px - 8 < e->x + b[2] &&
                py + NAT_FOOT > e->y + b[1] && py - NAT_HEAD < e->y + b[3];
        if (!touch) continue;

        switch (e->kind) {
        case EX_SUPERRING:
            e->gone = 1; addQueue += 10; sfx_play(SFX_RING);
            break;
        case EX_REDRING:
            e->gone = 1; g_redRings++; sfx_play(SFX_RING);
            break;
        case EX_MON_RINGS: case EX_MON_LIFE:
            if (!player_attacking(p)) break;
            e->gone = 1; sfx_play(SFX_KILL); bounce(p);
            if (e->kind == EX_MON_RINGS) addQueue += 10; else hud_extra_life();
            break;
        case EX_BOOSTRAMP: case EX_COLORRAMP:
            if (e->timer || p->hurt || p->xs < 0) break;
            release(p); p->faceLeft = 0; p->jumped = 0;
            if (e->kind == EX_COLORRAMP) player_start_trick(p);
            else { p->xs = 11 * 256; p->ys = -6 * 256; p->shoom = 1; }
            e->timer = 30; sfx_play(SFX_SPRING);
            break;
        case EX_POLE_R: case EX_POLE_L: {
            int tip;
            if (e->timer || p->hurt || p->ys < 0) break;
            tip = e->kind == EX_POLE_R ? px <= e->x - 18 : px >= e->x + 18;
            release(p); p->jumped = 0;
            p->ys = (tip ? -10 : -5) * 256;
            e->timer = 20; sfx_play(SFX_SPRING);
            break;
        }
        case EX_COLORRING: {
            int a = (e->arg * 256 / 360) & 255;
            if (e->timer || p->hurt) break;
            release(p);
            p->x = e->x << 8; p->y = e->y << 8;
            p->dvx = sin_tab[(a + 64) & 255] * 9; p->dvy = -sin_tab[a] * 9;   /* velocidad 9 durante 30 cuadros */
            p->xs = p->dvx; p->ys = p->dvy;
            p->dashT = 30; p->airAct = 3; p->jumped = 1;
            e->timer = 60; sfx_play(SFX_BOOST);
            break;
        }
        case EX_CRAMBEAT:
            if (player_attacking(p)) {
                e->gone = 1; p->gauge += 10 * 256;
                if (p->gauge > 100 * 256) p->gauge = 100 * 256;
                sfx_play(SFX_KILL); bounce(p);
            } else hurtPlayer(p, e->x);
            break;
        }
    }
}
