/* Anillos, resortes y Motobugs del tramo. Todo en pixeles originales. */
#include "entities.h"

RingE   g_rings[NUM_RINGS + 1];
MotoE   g_motos[NUM_MOTOS + 1];
SpringE g_springs[NUM_SPRINGS + 1];
int g_tick = 0;

static int absi(int v) { return v < 0 ? -v : v; }

void entities_init(void) {
    for (int i = 0; i < NUM_RINGS; i++) {
        g_rings[i].x = ent_rings[i][0]; g_rings[i].y = ent_rings[i][1]; g_rings[i].taken = 0;
    }
    for (int i = 0; i < NUM_MOTOS; i++) {
        MotoE *m = &g_motos[i];
        m->x8 = ent_motos[i][0] << 8; m->y8 = ent_motos[i][1] << 8;
        m->xs = 141; m->alive = 1; m->mode = 0; m->timer = 0; m->snapped = 0;
    }
    for (int i = 0; i < NUM_SPRINGS; i++) {
        g_springs[i].x = ent_springs[i][0]; g_springs[i].y = ent_springs[i][1]; g_springs[i].timer = 0; g_springs[i].strength = ent_springs[i][2];
    }
}

static void gaugeUp(Player *p, int v) {
    p->gauge += v;
    if (p->gauge > 100 * 256) p->gauge = 100 * 256;
}

void entities_update(Player *p) {
    int px = p->x >> 8, py = p->y >> 8;
    g_tick++;

    /* anillos */
    for (int i = 0; i < NUM_RINGS; i++) {
        RingE *r = &g_rings[i];
        if (r->taken) continue;
        if (absi(px - r->x) < 20 && absi(py - r->y) < 28) {
            r->taken = 1; p->rings++; gaugeUp(p, 2 * 256); sfx_play(SFX_RING);
        }
    }

    /* resortes */
    for (int i = 0; i < NUM_SPRINGS; i++) {
        SpringE *s = &g_springs[i];
        if (s->timer > 0) s->timer--;
        if (absi(px - s->x) < 20 && p->ys >= 0 &&
            py + NAT_FOOT >= s->y - 16 && py + NAT_FOOT <= s->y + 12) {
            p->ys = -s->strength * 256; p->ground = 0; sfx_play(SFX_SPRING); p->jumped = 0; p->airAct = 0; p->airUsed = 0;
            p->stomp = 0; s->timer = 20;
        }
    }

    /* motobugs */
    for (int i = 0; i < NUM_MOTOS; i++) {
        MotoE *m = &g_motos[i];
        int dir, ahead, fy, s, mx, my;
        if (!m->alive) continue;
        if (absi(px - (m->x8 >> 8)) > 450) continue;     /* lejos: no se simula (ni hay colision cargada) */
        if (!m->snapped) {                               /* al activarse se pega al suelo */
            int sy = lvl_find_surf(m->x8 >> 8, (m->y8 >> 8) + MOTO_FOOT - 40, (m->y8 >> 8) + MOTO_FOOT + 40);
            if (sy >= 0) m->y8 = (sy - MOTO_FOOT) << 8;
            m->snapped = 1;
        }
        dir = m->xs >= 0 ? 1 : -1;
        mx = m->x8 >> 8; my = m->y8 >> 8;

        if (m->mode == 0) {
            if (absi(px - mx) < 50 && absi(py - my) < 30 && ((dir > 0) == (px >= mx))) {
                m->mode = 1; m->timer = 45; m->xs = dir;   /* se detiene un instante */
            }
        } else if (m->mode == 1) {
            if (--m->timer <= 0) { m->mode = 2; m->xs = dir * 9 * 256; }
        } else {
            m->xs = m->xs * 31 / 32;
            if (absi(m->xs) < 154) { m->mode = 0; m->xs = dir * 141; }
        }

        dir = m->xs >= 0 ? 1 : -1;
        ahead = mx + dir * 14;
        fy = my + MOTO_FOOT;
        if (lvl_solid(ahead, my) || lvl_find_surf(ahead, fy - 10, fy + 8) < 0) {
            m->xs = -m->xs; if (m->mode == 2) { m->mode = 0; m->xs = -dir * 141; }
        } else {
            m->x8 += m->xs;
        }
        mx = m->x8 >> 8; fy = (m->y8 >> 8) + MOTO_FOOT;
        s = lvl_find_surf(mx, fy - 10, fy + 8);
        if (s >= 0) m->y8 = (s - MOTO_FOOT) << 8;
        my = m->y8 >> 8;

        /* contacto con Sonic */
        if (absi(px - mx) < 20 && absi(py - my) < 28) {
            if (player_attacking(p)) {
                m->alive = 0; gaugeUp(p, 10 * 256); sfx_play(SFX_KILL);
                if (!p->ground) {
                    if (p->airAct == 1) { p->ys = -5 * 256; p->airAct = 0; p->airUsed = 0; p->jumped = 1; }
                    else if (p->stomp != 1) p->ys = -4 * 256;
                }
            } else if (p->invinc == 0 && p->hurt == 0) {
                if (p->rings > 0) {
                    p->rings = 0; p->hurt = 40; p->invinc = 120; sfx_play(SFX_HURT);
                    p->ys = -4 * 256; p->xs = (px < mx ? -2 : 2) * 256; p->ground = 0;
                    p->airAct = 0; p->boost = 0; p->stomp = 0;
                } else p->dead = 1;
            }
        }
    }
}
