#ifndef SFX_H
#define SFX_H
typedef struct { const unsigned char *data; int size, freq, loop; } SfxInfo;
#define SFX_JUMP 0
#define SFX_RING 1
#define SFX_SPRING 2
#define SFX_HOMING 3
#define SFX_STOMP 4
#define SFX_STOMPLAND 5
#define SFX_BOOST 6
#define SFX_BOOSTLOOP 7
#define SFX_KILL 8
#define SFX_HURT 9
#define SFX_TRICK1 10
#define SFX_TRICK2 11
#define SFX_TRICKEND 12
#define SFX_RESCOUNT 13
#define SFX_RESTOTAL 14
#define SFX_PERFECT 15
#define SFX_GOALLOOP 16
#define SFX_GOALRING 17
#define NUM_SFX 18
extern const SfxInfo sfx_table[NUM_SFX];
void sfx_play(int id);          /* implementado en audio.c (DS) o en el simulador */
void sfx_boost_loop(int on);
void sfx_goal_loop(int on);
void music_start(void);
void music_stop(void);
#endif
