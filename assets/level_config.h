#ifndef LEVEL_CONFIG_H
#define LEVEL_CONFIG_H
typedef struct {
    int q;                       /* escala en cuartos: 4 = 100%, 3 = 75%, 2 = 50% */
    int w, h, tw, th, ntiles, skytile;
    int sprDim, sprW, sprH, sprBx0, sprBy0;
    const unsigned short *pal;
    const unsigned char *tiles;
    const unsigned short *map;
    const unsigned short *sprPal;
    const unsigned char *sprFrames;
} ScaleInfo;
#define NUM_SCALES 3
extern const ScaleInfo scales[NUM_SCALES];
/* colision y fisica siempre en resolucion original */
#define NAT_W 4504
#define NAT_H 1000
#define LVL_COLSTRIDE 563
#define NAT_START_X 632
#define NAT_START_Y 588
#define NAT_FOOT 14
#define NAT_HEAD 21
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
#endif
