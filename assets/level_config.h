#ifndef LEVEL_CONFIG_H
#define LEVEL_CONFIG_H
typedef struct { int dim, w, h, bx0, by0, n; const unsigned char *frames; } SprGroup;
#define G_SONIC 0
#define G_RING 1
#define G_MOTO 2
#define G_SPRING 3
typedef struct {
    int q;                       /* escala en cuartos: 4 = 100%, 3 = 75%, 2 = 50% */
    int w, h, tw, th, ntiles, skytile;
    const unsigned short *pal;
    const unsigned char *tiles;
    const unsigned short *map;
    const unsigned short *sprPal;
    SprGroup g[4];
} ScaleInfo;
#define NUM_SCALES 3
extern const ScaleInfo scales[NUM_SCALES];
/* colision y fisica siempre en resolucion original */
#define NAT_W 6000
#define NAT_H 984
#define LVL_COLSTRIDE 750
#define NAT_START_X 632
#define NAT_START_Y 552
#define NAT_FOOT 14
#define NAT_HEAD 21
#define NUM_RINGS 24
#define NUM_MOTOS 4
#define NUM_SPRINGS 1
extern const short ent_rings[][2], ent_motos[][2], ent_springs[][2];
#define ANIM_IDLE_START 0
#define ANIM_IDLE_LEN 1
#define ANIM_WALK_START 1
#define ANIM_WALK_LEN 8
#define ANIM_RUN_START 9
#define ANIM_RUN_LEN 8
#define ANIM_FAST_START 17
#define ANIM_FAST_LEN 8
#define ANIM_JUMP_START 25
#define ANIM_JUMP_LEN 8
#define ANIM_FALL_START 33
#define ANIM_FALL_LEN 1
#define ANIM_SKID_START 34
#define ANIM_SKID_LEN 1
#define SPR_NFRAMES 35
extern const unsigned char level_col[];
extern const unsigned short pcol_start[], pcol_y[];
#endif
