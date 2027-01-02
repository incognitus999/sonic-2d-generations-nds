// Sonic Generations 2D (DS) - Acto 2 (Green Hill, Sonic Moderno), nivel completo por tramos
// SELECT cambia el zoom: 100% -> 75% -> 50%
#include <nds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fat.h>
#include <filesystem.h>
#include "segment.h"
#include "physics.h"
#include "entities.h"
#include "level_config.h"
#include "extras.h"
#include "trick.h"
#include "anims.h"
#include "setpieces.h"

extern const unsigned short bottom_bg_pal[240];
extern const unsigned char bottom_bg_data[256 * 192];
extern void audio_init(void);
extern void music_start(void);

static u16 *mapPtr[3];
static int bgId[3];
static u16 *gfxSonic, *gfxRing[8], *gfxMoto[1], *gfxSpring[2], *gfxAura[1], *gfxChopper[2], *gfxBuzzer[2], *gfxSpinner[4];
static int scaleIdx = 0;
static int curFrame = -1;
static int prevTx = -9999, prevTy = -9999;
static int oamN;
#include "hud.h"
#include "results.h"
static int camLook = 0;
static int finished = 0;
// ---- secuencia de meta: 1 = anillo frenando, 2 = fundido a blanco, 3 = resultados ----
#define GOAL_SPIN   120     // cuadros que el anillo tarda en detenerse
#define GOAL_WHITE  132     // el anillo queda quieto un instante y empieza el destello
#define FLASH_UP    20      // destello medido en el video: sube en 0,33 s...
#define FLASH_DOWN  24      // ...y baja en 0,40 s, sin pausa en blanco
#define RES_ZOOM    0       // los resultados se ven al 100% (Sonic a tamano real)
static int goalT = 0, goalAng = 0, playZoom = 0, musicOn = 1;
static int dieT = 0;

// ---- sprites de los objetos extra: 4 huecos de 2 KB que se rellenan con lo que se ve ----
#define EX_SLOTS 4
static u16 *exGfxMem[EX_SLOTS];
static int exKey[EX_SLOTS], exUsed[EX_SLOTS], exTick = 0;
static void exInvalidate(void) { for (int i = 0; i < EX_SLOTS; i++) { exKey[i] = -1; exUsed[i] = 0; } }

// ---- camara que se adelanta hacia donde mira Sonic (igual en los 3 zooms) ----
#define CAM_AHEAD     64      // pixeles de pantalla: Sonic queda a 1/4 del borde que deja atras (0 = centrado)
#define CAM_MAXSTEP   4       // velocidad maxima del paneo, en pixeles por cuadro
#define CAM_WAIT      8       // cuadros que debe mirar al otro lado antes de girar la camara
#define CAM_IDLE      36      // adelanto al estar quieto (mas cerca del centro, sin llegar a centrar)
#define CAM_IDLE_WAIT 20      // cuadros quieto antes de empezar a acercarse al centro
static int camStill = 0;
static int camAhead = CAM_AHEAD << 8;       // desplazamiento actual (8.8)
static int camDir = 1, camTurn = 0;

static void camSnap(int faceLeft) {
    camDir = faceLeft ? -1 : 1;
    camTurn = camStill = 0;
    camAhead = camDir * (CAM_AHEAD << 8);
}

static void camFollow(int faceLeft, int still) {
    int want = faceLeft ? -1 : 1;
    if (want == camDir) camTurn = 0;
    else if (++camTurn >= CAM_WAIT) { camDir = want; camTurn = 0; }
    if (!still) camStill = 0;
    else if (camStill < CAM_IDLE_WAIT) camStill++;
    int idle = camStill >= CAM_IDLE_WAIT;
    int diff = camDir * ((idle ? CAM_IDLE : CAM_AHEAD) << 8) - camAhead;
    int maxStep = idle ? 1 << 8 : CAM_MAXSTEP << 8;     // quieto: se acomoda despacio
    int step = diff / 16;                               // frena suave al llegar
    if (step >  maxStep) step =  maxStep;
    if (step < -maxStep) step = -maxStep;
    if (step == 0) step = diff;                         // ultimo resto
    camAhead += step;
}

// ---- pantalla inferior: pagina 0 = progreso del nivel, pagina 1 = controles e informacion (resultados) ----
static int hudPage = 0;
static int subBgId;                       // fondo bitmap de la pantalla inferior
static u16 consolePalSaved[16];
#define HUD_TEXT_COLOR RGB15(1, 2, 9)      // texto oscuro sobre el fondo claro de la pagina 0
static const char *zoomNames[3] = { "100% (tamano real)", "75% (intermedio)  ", "50% (mitad)       " };
// si Sonic se ve inclinado hacia el lado contrario a la superficie, cambiar este valor a -1
#define ROT_SIGN 1

// ---- vigilante: si el juego se cuelga, escribe en pantalla en que paso estaba ----
static volatile int hbCount = 0, hbSeen = 0, hbStall = 0;
static const char *volatile dbgStage = "inicio";
static void vblankWatch(void) {
    if (hbCount == hbSeen) {
        if (++hbStall == 150) iprintf("\x1b[18;0HCOLGADO en: %s      ", dbgStage);
    } else { hbSeen = hbCount; hbStall = 0; }
}
#define STAGE(s) (dbgStage = (s))
static int stepRow = 14;

// ---- tramos del nivel (se leen de la ROM mientras se juega) ----
#define PRELOAD 900                    // empezar a cargar el tramo vecino a esta distancia del cambio
static Seg segCur, segNext;
static SegLoader loader;
static int curSeg = 0, nextSeg = -1, nextReady = 0, pendingSwap = -1;
static int segTx0 = 0;                 // inicio del tramo actual, en tiles de la escala
static int lastCamX = 0, lastCamY = 0;

#ifdef DEBUG_STEPS
#define STEP(msg) do { iprintf("\x1b[%d;0H[ok] %s", stepRow++, msg); } while (0)
#else
#define STEP(msg) do { (void)stepRow; } while (0)
#endif

// cada celda del mapa va en una sola de las 3 capas; en las otras queda el tile transparente 0
static inline void writeCell(int tx, int ty, u16 e) {
    int rx = tx & 63, ry = ty & 63;
    int sb = ((ry >> 5) << 1) | (rx >> 5);
    int off = sb * 1024 + (ry & 31) * 32 + (rx & 31);
    int id = e & 0x0FFF;
    int L = id / 1023;
    u16 hw = (u16)((id - L * 1023 + 1) | (((e >> 12) & 1) << 10) | (((e >> 13) & 1) << 11));
    mapPtr[0][off] = (L == 0) ? hw : 0;
    mapPtr[1][off] = (L == 1) ? hw : 0;
    mapPtr[2][off] = (L == 2) ? hw : 0;
}

static void redrawMap(int camx, int camy);

// sube los tiles del tramo a la memoria de video (3 capas de hasta 1023 tiles; el tile 0 de cada capa queda vacio)
static void uploadTiles(const Seg *s) {
    int n = s->ntiles;
    for (int L = 0; L < 3; L++) {
        int first = L * 1023, cnt;
        if (first >= n) break;
        cnt = n - first; if (cnt > 1023) cnt = 1023;
        dmaCopy(s->tiles + first * 64, (u8 *)bgGetGfxPtr(bgId[L]) + 64, cnt * 64);
    }
}

static void fatalMsg(const char *msg) {
    iprintf("\x1b[16;0H%s\n", msg);
    while (1) swiWaitForVBlank();
}

// deja listo el tramo `next` como tramo actual (tiles a video, colision a la fisica)
static void makeCurrent(int idx) {
    uploadTiles(&segNext);
    seg_free_tiles(&segNext);
    seg_free(&segCur);
    segCur = segNext;
    seg_init(&segNext);
    nextSeg = -1; nextReady = 0; pendingSwap = -1;
    curSeg = idx;
    segTx0 = segCur.sx0 >> 3;
    lvl_use_collision(segCur.cstart, segCur.cruns, segCur.pstart, segCur.py, segCur.rstart, segCur.rruns, segCur.cx0, segCur.cnx);
    prevTx = prevTy = -9999;
}

// carga completa y bloqueante de un tramo (inicio, cambio de zoom, reaparicion)
static void activateSegment(int idx) {
    segload_abort(&loader);
    seg_free(&segNext);
    nextSeg = -1; nextReady = 0;
    if (!seg_load_all(&segNext, scaleIdx, idx)) fatalMsg("Error al leer el nivel (NitroFS)");
    makeCurrent(idx);
}

static SpriteSize szEnum(int w, int h) {
    if (w == 8)  return h == 8 ? SpriteSize_8x8 : (h == 16 ? SpriteSize_8x16 : SpriteSize_8x32);
    if (w == 16) return h == 8 ? SpriteSize_16x8 : (h == 16 ? SpriteSize_16x16 : SpriteSize_16x32);
    if (w == 32) return h == 8 ? SpriteSize_32x8 : (h == 16 ? SpriteSize_32x16 : (h == 32 ? SpriteSize_32x32 : SpriteSize_32x64));
    return h == 32 ? SpriteSize_64x32 : SpriteSize_64x64;
}

// copia un cuadro guardado (solo sus tiles utiles) a la memoria de sprites de la DS
static void loadFrame(u16 *gfx, const SprGroup *g, int f) {
    int tw = g->tw, th = g->th, tb = g->dw >> 3;
    const u8 *src = g->frames + f * tw * th * 64;
    for (int ty = 0; ty < th; ty++)
        dmaCopy(src + ty * tw * 64, (u8 *)gfx + ty * tb * 64, tw * 64);
}

static void loadGroup(u16 **gfxs, int n, const SprGroup *g) {
    for (int i = 0; i < n; i++) {
        dmaFillWords(0, gfxs[i], g->dw * g->dh);
        loadFrame(gfxs[i], g, i);
    }
}

static void applyScale(int k) {
    const ScaleInfo *s = &scales[k];
    dmaCopy(s->pal, BG_PALETTE, 512);
    dmaCopy(s->sprPal, SPRITE_PALETTE, 512);
    trick_load(k);
    anims_load(k);
    hud_palette(s->sprPal);
    loadGroup(gfxRing, 8, &s->g[G_RING]);
    loadGroup(gfxMoto, 1, &s->g[G_MOTO]);
    loadGroup(gfxSpring, 2, &s->g[G_SPRING]);
    loadGroup(gfxAura, 1, &s->g[G_AURA]);
    loadGroup(gfxChopper, 2, &s->g[G_CHOPPER]);
    loadGroup(gfxBuzzer, 2, &s->g[G_BUZZER]);
    loadGroup(gfxSpinner, 4, &s->g[G_SPINNER]);
    dmaFillWords(0, gfxSonic, s->g[G_SONIC].dw * s->g[G_SONIC].dh);
    curFrame = -1;
    exInvalidate();
    prevTx = prevTy = -9999;
    (void)k;                                     // el zoom se muestra en updatePage()
}

// la pagina 0 muestra el fondo ilustrado (capa 3) y el texto oscuro; la pagina 1, fondo negro y texto claro
static void applyPageVideo(void) {
    videoSetModeSub(MODE_5_2D | DISPLAY_BG0_ACTIVE | (hudPage == 0 ? DISPLAY_BG3_ACTIVE | DISPLAY_SPR_ACTIVE | DISPLAY_SPR_1D_LAYOUT : 0));
    for (int i = 0; i < 16; i++)
        BG_PALETTE_SUB[240 + i] = (hudPage == 0) ? HUD_TEXT_COLOR : consolePalSaved[i];
}

static void drawPage(void) {
    applyPageVideo();
    iprintf("\x1b[2J");
    if (hudPage == 1) {
        iprintf("Sonic Generations 2D (DS)\nActo 2 - Green Hill (Modern)\n\n");
        iprintf("Cruz: mover  A: saltar\nB (mantener): boost\nA en el aire: homing/impulso\nAbajo en el aire: stomp\nAbajo corriendo: deslizar\nArriba/Abajo quieto: mirar\nRampa: flechas/ABXY, remate L+R\nSELECT: zoom  START: saltar\n");
    }
}

static void updatePage(const Player *pl) {
    if (hudPage == 0) {
        /* la pagina 0 se dibuja con graficos (hud_bottom) */
    } else if (hudPage == 1) {
        iprintf("\x1b[11;0HZoom: %s", zoomNames[scaleIdx]);
        iprintf("\x1b[13;0HAnillos: %2d   Boost: %3d%%  ", pl->rings, pl->gauge >> 8);
        iprintf("\x1b[14;0Hvel: %4d   x: %5d   ", pl->xs >> 4, pl->x >> 8);
        iprintf("\x1b[15;0HTramo: %2d / %2d  ", curSeg + 1, NUM_SEGS);
    }
}

static void redrawMap(int camx, int camy) {
    const ScaleInfo *s = &scales[scaleIdx];
    int tx0 = camx >> 3, ty0 = camy >> 3;
    for (int ty = ty0; ty <= ty0 + 24; ty++) {
        for (int tx = tx0; tx <= tx0 + 32; tx++) {
            u16 t = (u16)segCur.sky;
            int lx = tx - segTx0;
            int ly = ty - segCur.ty0;
            if (lx >= 0 && lx < segCur.tw && ly >= 0 && ly < segCur.th)
                t = segCur.map[ly * segCur.tw + lx];
            writeCell(tx, ty, t);
        }
    }
    (void)s;
}

// dibuja un sprite con su origen en la posicion (wx,wy) en pixeles originales
static void drawSprite(const SprGroup *g, u16 *gfx, int wx, int wy, int q, int camx, int camy, int flip) {
    int sx = ((wx * q) >> 2) - camx, sy = ((wy * q) >> 2) - camy;
    int ox = flip ? (sx - g->bx0 - g->dw + 1) : (sx + g->bx0);
    int oy = sy + g->by0;
    if (ox <= -g->dw || ox >= 256 || oy <= -g->dh || oy >= 192 || oamN >= 127) return;
    oamSet(&oamMain, oamN++, ox, oy, 0, 0, szEnum(g->dw, g->dh), SpriteColorFormat_256Color, gfx,
           -1, false, false, flip ? true : false, false, false);
}

static void drawExtra(const Extra *e, int q, int camx, int camy) {
    const ExGfx *g = &ex_gfx[scaleIdx][e->kind];
    int ox = ((e->x * q) >> 2) - camx + g->bx, oy = ((e->y * q) >> 2) - camy + g->by;
    if (ox <= -g->dw || ox >= 256 || oy <= -g->dh || oy >= 192 || oamN >= 127) return;
    int f = extras_frame(e) % g->n, key = e->kind * 16 + f, slot = -1;
    for (int i = 0; i < EX_SLOTS; i++) if (exKey[i] == key) slot = i;
    if (slot < 0) {                                  // el hueco que lleve mas tiempo sin usarse
        slot = 0;
        for (int i = 1; i < EX_SLOTS; i++) if (exUsed[i] < exUsed[slot]) slot = i;
        if (exUsed[slot] == exTick) return;          // todos ocupados en este cuadro
        DC_FlushRange(g->frames + f * g->dw * g->dh, g->dw * g->dh);
        dmaCopy(g->frames + f * g->dw * g->dh, exGfxMem[slot], g->dw * g->dh);
        exKey[slot] = key;
    }
    exUsed[slot] = exTick;
    oamSet(&oamMain, oamN++, ox, oy, 0, 0, szEnum(g->dw, g->dh), SpriteColorFormat_256Color, exGfxMem[slot],
           -1, false, false, false, false, false);
}

// ---- resultados al cruzar la meta (ver results.c) ----
static int died = 0;                     // sin muertes hay bono perfecto
// tramo que le toca a una posicion (con los cambios en la mitad de las zonas compartidas)
static int segFor(int nx) {
    for (int i = 0; i < NUM_SEGS - 1; i++) if (nx < seg_swap[i]) return i;
    return NUM_SEGS - 1;
}

// prueba: salta hacia delante hasta el primer anillo que quede mas alla de 1800 px;
// si ya no hay anillos, al siguiente punto de control y por ultimo a la meta
static void warpAhead(Player *pl) {
    int px = pl->x >> 8, tx = -1, ty = 0;
    for (int i = 0; i < NUM_RINGS && tx < 0; i++)
        if (g_rings[i].x > px + 1800) { tx = g_rings[i].x; ty = g_rings[i].y; }
    if (tx < 0) {
        for (int i = 0; i < NUM_WAYPOINTS && tx < 0; i++)
            if (ent_checks[i][0] > px + 300) { tx = ent_checks[i][0]; ty = ent_checks[i][1] - 40; }
    }
    if (tx < 0) return;
    pl->x = tx << 8; pl->y = ty << 8;
    pl->xs = pl->ys = 0; pl->ground = 0; pl->light = pl->boost = pl->grind = pl->ldone = pl->lpend = 0; pl->airAct = 0; pl->stomp = 0; pl->trick = 0;
    pl->invinc = 60;
    pl->safeX[0] = pl->safeX[1] = tx; pl->safeY[0] = pl->safeY[1] = ty;
    activateSegment(segFor(tx));
}

int main(int argc, char **argv) {
    consoleDemoInit();   // pantalla de abajo: texto
    {   // fondo ilustrado de la pantalla inferior: bitmap de 8 bits en la capa 3, con la consola de texto encima
        int subBg;
        for (int i = 0; i < 16; i++) consolePalSaved[i] = BG_PALETTE_SUB[240 + i];
        videoSetModeSub(MODE_5_2D | DISPLAY_BG0_ACTIVE | DISPLAY_BG3_ACTIVE);
        subBg = subBgId = bgInitSub(3, BgType_Bmp8, BgSize_B8_256x256, 4, 0);
        dmaCopy(bottom_bg_pal, BG_PALETTE_SUB, 480);                 // entradas 0..239 (240..255 son de la consola)
        dmaCopy(bottom_bg_data, bgGetGfxPtr(subBg), 256 * 192);
    }

    STEP("1 consola");
    videoSetMode(MODE_3_2D | DISPLAY_BG0_ACTIVE | DISPLAY_BG1_ACTIVE | DISPLAY_BG2_ACTIVE |
                 DISPLAY_SPR_ACTIVE | DISPLAY_SPR_1D_LAYOUT);
    vramSetBankA(VRAM_A_MAIN_BG_0x06000000);   // fondos: bancos A y B (256 KB)
    vramSetBankB(VRAM_B_MAIN_BG_0x06020000);
    vramSetBankE(VRAM_E_MAIN_SPRITE);          // sprites: banco E (64 KB)

    STEP("2 video");
    for (int L = 0; L < 3; L++) {
        bgId[L] = bgInit(L, BgType_Text8bpp, BgSize_T_512x512, L * 4, 2 + L * 4);
        mapPtr[L] = (u16 *)bgGetMapPtr(bgId[L]);
        bgSetPriority(bgId[L], 1);          // la capa 3 (meta y resultados) queda delante
    }
    results_init(subBgId);

    STEP("3 fondos");
    oamInit(&oamMain, SpriteMapping_1D_128, true);   /* paso de 128 bytes (bancos E y G), paletas extendidas */
#define ALLOC(gi) oamAllocateGfx(&oamMain, szEnum(scales[0].g[gi].dw, scales[0].g[gi].dh), SpriteColorFormat_256Color)
    gfxSonic = ALLOC(G_SONIC);
    for (int i = 0; i < 8; i++) gfxRing[i] = ALLOC(G_RING);
    gfxMoto[0] = ALLOC(G_MOTO);
    for (int i = 0; i < 2; i++) gfxSpring[i] = ALLOC(G_SPRING);
    gfxAura[0] = ALLOC(G_AURA);
    for (int i = 0; i < 2; i++) gfxChopper[i] = ALLOC(G_CHOPPER);
    for (int i = 0; i < 2; i++) gfxBuzzer[i] = ALLOC(G_BUZZER);
    for (int i = 0; i < 4; i++) gfxSpinner[i] = ALLOC(G_SPINNER);

    hud_init();
    trick_init();
    for (int i = 0; i < EX_SLOTS; i++) exGfxMem[i] = oamAllocateGfx(&oamMain, SpriteSize_64x32, SpriteColorFormat_256Color);
    exInvalidate();
    STEP("4 sprites");
    audio_init();
    STEP("5 audio");

    {   // los tramos del nivel viven dentro de la ROM
        bool nfs = false;
        fatInitDefault();
        if (argc > 0 && argv && argv[0]) nfs = nitroFSInit(argv);
        if (!nfs) nfs = nitroFSInit(NULL);
        if (!nfs) fatalMsg("No se pudo abrir NitroFS");
        for (int L = 0; L < 3; L++) dmaFillWords(0, bgGetGfxPtr(bgId[L]), 64);   // tile 0 vacio
    }
    applyScale(scaleIdx);
    activateSegment(segFor(NAT_START_X));
    drawPage();
    STEP("6 zoom");
    music_start();
    STEP("7 musica");

    Player pl;
    player_init(&pl);
    entities_init();
    extras_init();
    setpieces_init();
    irqSet(IRQ_VBLANK, vblankWatch);
    irqEnable(IRQ_VBLANK);

    while (1) {
        hbCount++; STAGE("teclas");
        scanKeys();
        u32 h = keysHeld(), d = keysDown();
        unsigned in = 0, pr = 0;
        int resStart = (d & KEY_START) != 0;
        if (h & KEY_LEFT)  in |= IN_LEFT;
        if (h & KEY_RIGHT) in |= IN_RIGHT;
        if (h & KEY_DOWN)  in |= IN_DOWN;
        if (h & KEY_UP)    in |= IN_UP;
        if (h & (KEY_A | KEY_X)) in |= IN_JUMP;
        if (h & (KEY_B | KEY_Y)) in |= IN_BOOST;
        if (d & (KEY_A | KEY_X)) pr |= IN_JUMP;
        if (d & (KEY_B | KEY_Y)) pr |= IN_BOOST;
        if (d & KEY_DOWN) pr |= IN_DOWN;
        if (pl.trick) {              // flechas y A B X Y: acrobacias; L + R a la vez: remate
            if (d & (KEY_LEFT | KEY_RIGHT | KEY_UP | KEY_DOWN | KEY_A | KEY_B | KEY_X | KEY_Y)) pr |= IN_TRICK;
            if ((h & KEY_L) && (h & KEY_R) && (d & (KEY_L | KEY_R))) pr |= IN_FINISH;
        }
        if (finished) {                                  // en la meta Sonic frena solo
            in = pr = 0;
            if ((d & KEY_START) && finished == 3 && results_done()) {
                finished = 0;
                results_hide();
                if (scaleIdx != playZoom) { scaleIdx = playZoom; applyScale(scaleIdx); }
                if (!musicOn) { music_start(); musicOn = 1; }
                player_init(&pl); entities_init(); extras_init(); setpieces_init(); hud_reset();
                camLook = 0; camSnap(0); hudPage = 0; died = 0;
                hud_redraw_bar(); drawPage();
                activateSegment(segFor(NAT_START_X));
            }
            d = 0;
        }
        if (d & KEY_SELECT) { scaleIdx = (scaleIdx + 1) % NUM_SCALES; applyScale(scaleIdx); activateSegment(curSeg); }
        if (!finished && (d & KEY_START)) warpAhead(&pl);

        STAGE("fisica");
        if (finished) {
            player_update(&pl, 0, 0);
            if (finished < 3) {                          // frena y se queda pasado el anillo
                int stop = (ent_checks[NUM_WAYPOINTS - 1][0] + 130) << 8;
                if (pl.ground) pl.xs -= pl.xs / 12;
                if (pl.x > stop) { pl.x = stop; pl.xs = 0; }
            }
        } else if (!pl.dead) {
            player_update(&pl, in, pr);
            STAGE("entidades");
            entities_update(&pl);
            extras_update(&pl);
            setpieces_update(&pl, (lastCamY + 192) * 4 / scales[scaleIdx].q);
        }
        if (!finished && !pl.dead && (pl.x >> 8) >= ent_checks[NUM_WAYPOINTS - 1][0] - 24) {
            finished = 1; goalT = 0; playZoom = scaleIdx; d = 0;
            goalAng = 0;                         // el giro termina justo con el anillo de frente
            for (int k = 1; k < GOAL_SPIN; k++) goalAng -= 16 + k * 48 / GOAL_SPIN;
            pl.boost = 0; sfx_boost_loop(0); sfx_goal_loop(1);
        }
        if (pl.dead && ++dieT < 45) player_die_pose(&pl); // se ve la pose de derrota antes de reaparecer
        else if (pl.dead) {                              // reaparece en una posicion segura reciente
            dieT = 0; died = 1; hud_death(); player_respawn(&pl); camLook = 0; camSnap(pl.faceLeft);
            activateSegment(segFor(pl.x >> 8));
        }

        if (finished && finished < 3) {
            if (++goalT == GOAL_SPIN) { sfx_goal_loop(0); sfx_play(SFX_GOALRING); }
            if (goalT == GOAL_WHITE) { finished = 2; music_stop(); musicOn = 0; }
            if (goalT >= GOAL_WHITE) setBrightness(3, (goalT - GOAL_WHITE) * 16 / FLASH_UP);
            if (goalT == GOAL_WHITE + FLASH_UP) {            // todo blanco: se cambia la escena sin que se note
                finished = 3; goalT = 0;
                results_hide();
                if (scaleIdx != RES_ZOOM) { scaleIdx = RES_ZOOM; applyScale(scaleIdx); }
                int gx = ent_checks[NUM_WAYPOINTS - 1][0], gy = ent_checks[NUM_WAYPOINTS - 1][1];
                pl.x = (gx - 88) << 8; pl.y = (gy + 20) << 8;     // objEngineFinishPosition del .gmk
                pl.xs = pl.ys = 0; pl.faceLeft = 0; pl.rot = 0; pl.look = 0; pl.grind = pl.trick = 0; pl.invinc = 0;
                activateSegment(segFor(gx));
                results_start(hud_frames(), pl.rings, g_redRings, !died);
                pl.rank = -1;
            }
        } else if (finished == 3) {
            if (goalT <= FLASH_DOWN) { setBrightness(3, 16 - goalT * 16 / FLASH_DOWN); goalT++; }
            pl.rank = results_update(resStart);     // la interfaz entra mientras se apaga el destello
        }

        STAGE("tramos");
        // ---- cambio / precarga de tramos ----
        {
            int nx = pl.x >> 8, cur = segFor(nx), target = -1;
            if (cur != curSeg) {
                if (nextSeg != cur) activateSegment(cur);                              // no estaba en camino: carga de emergencia
                else {
                    if (!nextReady) {                                                  // aun cargando: se termina de golpe
                        while (!segload_step(&loader, 1 << 20)) {}
                        if (loader.error) fatalMsg("Error al leer el nivel (NitroFS)");
                        nextReady = 1;
                    }
                    pendingSwap = cur;                                                 // se cambia en el siguiente VBlank
                }
            }
            if (curSeg < NUM_SEGS - 1 && nx > seg_swap[curSeg] - PRELOAD) target = curSeg + 1;
            else if (curSeg > 0 && nx < seg_swap[curSeg - 1] + PRELOAD) target = curSeg - 1;
            if (target >= 0 && target != nextSeg) {
                segload_abort(&loader);
                seg_free(&segNext);
                nextSeg = target; nextReady = 0;
                segload_start(&loader, &segNext, scaleIdx, target);
            }
            if (nextSeg >= 0 && !nextReady && segload_step(&loader, 24576)) {
                if (loader.error) { seg_free(&segNext); nextSeg = -1; }
                else nextReady = 1;
            }
        }

        const ScaleInfo *s = &scales[scaleIdx];
        int q = s->q;
        // posicion del jugador en pixeles de esta escala
        int sx = ((pl.x >> 8) * q) >> 2;
        int sy = ((pl.y >> 8) * q) >> 2;

        camLook += ((pl.look * 56 * q / 4) - camLook) >> 3;   // mirar arriba/abajo con suavidad
        camFollow(pl.faceLeft, pl.ground && !pl.grind && pl.xs == 0);
        static int chase = 0;                    // con el pez detras, la camara mira hacia atras
        chase += ((setpieces_chase() ? 256 : 0) - chase) / 12;
        int ahead = camAhead >> 8;
        ahead += ((-70 * q / 4 - ahead) * chase) >> 8;
        int camx = sx - 128 + ahead, camy = sy - 96 + camLook;
        if (camx > s->w - 256) camx = s->w - 256;
        if (camx < 0) camx = 0;
        if (camy > s->h - 192) camy = s->h - 192;
        if (camy < 0) camy = 0;
        {   // en la meta la camara se fija en el anillo; en los resultados, en un encuadre fijo
            static int lockX;
            int gx = ent_checks[NUM_WAYPOINTS - 1][0], gy = ent_checks[NUM_WAYPOINTS - 1][1];
            if (!finished) lockX = camx;
            else if (finished < 3) {            // en vertical sigue a Sonic
                int tx = ((gx * q) >> 2) - 120;
                if (tx > s->w - 256) tx = s->w - 256;
                lockX += (tx - lockX) / 8; camx = lockX;
            } else {
                camx = (((gx - 88) * q) >> 2) - 64;              // Sonic queda en la columna 64
                camy = (((gy + 22 + NAT_FOOT) * q) >> 2) - 166;  // el suelo queda en la fila 166
                if (camx > s->w - 256) camx = s->w - 256;
                if (camy > s->h - 192) camy = s->h - 192;
            }
            if (finished && finished < 3) {
                int stopT = goalT - GOAL_SPIN;
                if (stopT < 0) goalAng += 16 + (-stopT) * 48 / GOAL_SPIN;        // gira cada vez mas lento
                else goalAng = 0;                                                 // quieto y de frente
                int size = 256;
                for (int i = 0; i < goalT - GOAL_WHITE - 8; i++) size = size * 239 / 256;   // se encoge ya en el destello
                results_goal(((gx * q) >> 2) - camx, ((gy * q) >> 2) - camy, q,
                             stopT < 0 ? ((goalAng + 64000) >> 6) % 10 : 0, size, stopT);
            }
        }

        int tx0 = camx >> 3, ty0 = camy >> 3;
        if (tx0 != prevTx || ty0 != prevTy) {
            redrawMap(camx, camy);
            prevTx = tx0; prevTy = ty0;
        }
        lastCamX = camx; lastCamY = camy;
        for (int L = 0; L < 3; L++) bgSetScroll(bgId[L], camx, camy);

        STAGE("dibujo");
        // ---- Sonic (sprite 0) ----
        {
            const SprGroup *g = &s->g[G_SONIC];
            int f = player_frame(&pl);
            int dw = g->dw, dh = g->dh, bx0 = g->bx0, by0 = g->by0;
            if (f >= SPR_NFRAMES + 26) {             // animaciones extra
                int size;
                anims_frame(gfxSonic, f - SPR_NFRAMES - 26, &size, &bx0, &by0);
                dw = dh = size;
                curFrame = -2;
            } else if (f >= SPR_NFRAMES) {           // acrobacia: otro tamano y origen
                int size;
                trick_frame(gfxSonic, f - SPR_NFRAMES, &size, &bx0, &by0);
                dw = dh = size;
                curFrame = -1; anims_invalidate();
            } else if (f != curFrame) {
                anims_invalidate();
                if (curFrame < 0) dmaFillWords(0, gfxSonic, scales[scaleIdx].g[G_SONIC].dw * scales[scaleIdx].g[G_SONIC].dh);
                loadFrame(gfxSonic, g, f);
                curFrame = f;
            }
            int scx = sx - camx, scy = sy - camy;
            if (pl.ground && !pl.grind) scy += 2;   // en el suelo se dibuja 2 px mas abajo para que los pies apoyen
            int ox = pl.faceLeft ? (scx - bx0 - dw + 1) : (scx + bx0);
            int oy = scy + by0;
            bool hide = (ox <= -dw || ox >= 256 || oy <= -dh || oy >= 192) ||
                        (pl.invinc > 0 && (g_tick & 2));
            int rot = pl.trick ? 0 : pl.rot & 255;
            if (!hide && rot >= 3 && rot <= 253) {
                // Sonic inclinado: sprite con matriz afin, girado alrededor de su origen
                int c = sin_tab[(rot + 64) & 255], sn = sin_tab[rot] * ROT_SIGN;
                int vx = -bx0 - dw / 2, vy = -by0 - dh / 2;                // origen respecto al centro del sprite
                int cx, cy;
                if (pl.faceLeft) vx = -vx;
                cx = scx - ((c * vx + sn * vy) >> 8);                      // centro del sprite en pantalla
                cy = scy - ((-sn * vx + c * vy) >> 8);
                if (pl.faceLeft) oamAffineTransformation(&oamMain, 0, -c, sn, sn, c);
                else             oamAffineTransformation(&oamMain, 0, c, sn, -sn, c);
                oamSet(&oamMain, 0, cx - dw, cy - dh, 0, 0, szEnum(dw, dh), SpriteColorFormat_256Color, gfxSonic,
                       0, true, false, false, false, false);
            } else {
                oamSet(&oamMain, 0, ox, oy, 0, 0, szEnum(dw, dh), SpriteColorFormat_256Color, gfxSonic,
                       -1, false, hide, pl.faceLeft ? true : false, false, false);
            }
        }

        // ---- entidades ----
        {   // HUD: tiempo, anillos y boost arriba; progreso y vidas abajo
            int goal = ent_checks[NUM_WAYPOINTS - 1][0], pct = goal > 0 ? (pl.x >> 8) * 100 / goal : 0;
            if (pct < 0) pct = 0;
            if (pct > 100) pct = 100;
            hud_tick(finished);
            if (finished == 3) oamN = 1;                 // resultados: solo Sonic
            else {
                oamN = hud_draw(1, pl.rings, pl.gauge, pl.boost);
                oamN = trick_draw(oamN, &pl);
            }
            if (finished != 3) hud_bottom(hudPage == 0, pct);   // en resultados la pantalla de abajo es de results.c
        }
        if (pl.boost || pl.grind == 3) {   // aura del boost (o de la subida por riel), detras de Sonic
            const SprGroup *g = &s->g[G_AURA];
            u16 *gfx = gfxAura[0];
            int rot = pl.rot & 255;
            if (rot >= 3 && rot <= 253) {  // inclinada igual que Sonic (misma matriz afin 0)
                int scx = sx - camx, scy = sy - camy;
                int c = sin_tab[(rot + 64) & 255], sn = sin_tab[rot] * ROT_SIGN;
                int vx = -g->bx0 - g->dw / 2, vy = -g->by0 - g->dh / 2;
                if (pl.faceLeft) vx = -vx;
                int ax = scx - ((c * vx + sn * vy) >> 8) - g->dw;
                int ay = scy - ((-sn * vx + c * vy) >> 8) - g->dh;
                if (ax > -2 * g->dw && ax < 256 && ay > -2 * g->dh && ay < 192)
                    oamSet(&oamMain, oamN++, ax, ay, 0, 0, szEnum(g->dw, g->dh), SpriteColorFormat_256Color, gfx,
                           0, true, false, false, false, false);
            } else
                drawSprite(g, gfx, pl.x >> 8, pl.y >> 8, q, camx, camy, pl.faceLeft);
        }
        if (finished != 3) {
            for (int i = 0; i < NUM_RINGS; i++)
                if (!g_rings[i].taken)
                    drawSprite(&s->g[G_RING], gfxRing[(g_tick >> 2) & 7], g_rings[i].x, g_rings[i].y, q, camx, camy, 0);
            for (int i = 0; i < NUM_SPRINGS; i++)
                drawSprite(&s->g[G_SPRING], gfxSpring[g_springs[i].timer > 0 ? 1 : 0], g_springs[i].x, g_springs[i].y, q, camx, camy, 0);
            for (int i = 0; i < NUM_MOTOS; i++)
                if (g_motos[i].alive)
                    drawSprite(&s->g[G_MOTO], gfxMoto[0], g_motos[i].x8 >> 8, g_motos[i].y8 >> 8, q, camx, camy, g_motos[i].xs < 0);
            for (int i = 0; i < NUM_BADS; i++) {
                const BadE *b = &g_bads[i];
                if (!b->alive) continue;
                if (b->type == 0) drawSprite(&s->g[G_CHOPPER], gfxChopper[(b->ys != 0) ? 1 : 0], b->x8 >> 8, b->y8 >> 8, q, camx, camy, 0);
                else if (b->type == 1) drawSprite(&s->g[G_BUZZER], gfxBuzzer[(g_tick >> 2) & 1], b->x8 >> 8, b->y8 >> 8, q, camx, camy, b->dir < 0);
                else drawSprite(&s->g[G_SPINNER], gfxSpinner[(g_tick >> 3) & 3], b->x8 >> 8, b->y8 >> 8, q, camx, camy, 0);
            }
            exTick++;
            for (int i = 0; i < EX_COUNT; i++)
                if (!g_extras[i].gone) drawExtra(&g_extras[i], q, camx, camy);
            oamN = setpieces_draw(oamN, q, camx, camy);   // al final: queda detras de Sonic y objetos
        }
        oamClear(&oamMain, oamN, 128 - oamN);

        if (!finished && (g_tick & 3) == 0) {
            updatePage(&pl);
        }

        STAGE("vblank");
        swiWaitForVBlank();
        results_present();
        bgUpdate();
        oamUpdate(&oamMain);
        oamUpdate(&oamSub);
        loadFrame(gfxMoto[0], &scales[scaleIdx].g[G_MOTO], (g_tick / 3) % 6);
        loadFrame(gfxAura[0], &scales[scaleIdx].g[G_AURA], (g_tick >> 1) & 3);

        if (pendingSwap >= 0 && nextSeg == pendingSwap && nextReady) {   // aun dentro del VBlank: no se nota
            makeCurrent(pendingSwap);
            redrawMap(lastCamX, lastCamY);
            prevTx = lastCamX >> 3; prevTy = lastCamY >> 3;
        }
        pendingSwap = -1;
    }
    return 0;
}
