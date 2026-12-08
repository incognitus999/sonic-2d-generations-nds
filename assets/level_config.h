#ifndef LEVEL_CONFIG_H
#define LEVEL_CONFIG_H
typedef struct { int dim, w, h, bx0, by0, n, tw, th; const unsigned char *frames; } SprGroup;   /* tw, th: tiles guardados por cuadro */
#define G_SONIC 0
#define G_RING 1
#define G_MOTO 2
#define G_SPRING 3
#define G_AURA 4
typedef struct {
    int q;                       /* escala en cuartos: 4 = 100%, 3 = 75%, 2 = 50% */
    int w, h, tw, th;            /* tamano de todo el nivel en esa escala */
    const unsigned short *pal;   /* paleta de fondo (global para todo el nivel) */
    const unsigned short *sprPal;
    SprGroup g[5];
} ScaleInfo;
#define NUM_SCALES 3
#define NUM_SEGS 2
extern const ScaleInfo scales[NUM_SCALES];
extern const int seg_x0[NUM_SEGS], seg_x1[NUM_SEGS], seg_swap[];
/* colision y fisica siempre en resolucion original */
#define NAT_W 6000
#define NAT_H 984
#define NAT_START_X 632
#define NAT_START_Y 552
#define NAT_FOOT 14
#define NAT_HEAD 21
#define NUM_RINGS 24
#define NUM_MOTOS 4
#define NUM_SPRINGS 1
#define NUM_LOOPS 1
extern const short ent_rings[][2], ent_motos[][2], ent_springs[][3], ent_loops[][3], sin_tab[257];
extern const int music_size, music_freq;
extern const unsigned char music_data[];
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
#define ANIM_SLIDE_START 35
#define ANIM_SLIDE_LEN 4
#define ANIM_CROUCH_START 39
#define ANIM_CROUCH_LEN 4
#define ANIM_LOOKUP_START 43
#define ANIM_LOOKUP_LEN 4
#define ANIM_HURT_START 47
#define ANIM_HURT_LEN 3
#define ANIM_STOMPF_START 50
#define ANIM_STOMPF_LEN 1
#define ANIM_STOMPEND_START 51
#define ANIM_STOMPEND_LEN 3
#define ANIM_LIGHT_START 54
#define ANIM_LIGHT_LEN 4
#define SPR_NFRAMES 58
#endif
