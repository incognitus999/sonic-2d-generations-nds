// Sonido: efectos y musica en ADPCM (el hardware de la DS lo reproduce directamente)
#include <nds.h>
#include "sfx.h"
#include "level_config.h"

static int boostChan = -1;

void audio_init(void) {
    soundEnable();
}

void sfx_play(int id) {
    const SfxInfo *s;
    if (id < 0 || id >= NUM_SFX) return;
    s = &sfx_table[id];
    soundPlaySample(s->data, SoundFormat_ADPCM, s->size, s->freq, 100, 64, false, 0);
}

void sfx_boost_loop(int on) {
    if (on) {
        if (boostChan < 0) {
            const SfxInfo *s = &sfx_table[SFX_BOOSTLOOP];
            boostChan = soundPlaySample(s->data, SoundFormat_ADPCM, s->size, s->freq, 70, 64, true, 1);
        }
    } else if (boostChan >= 0) {
        soundKill(boostChan);
        boostChan = -1;
    }
}

// En ADPCM la primera palabra es la cabecera; el bucle vuelve a la palabra 1 (justo despues de ella)
// para que el decodificador recupere su estado inicial y no se oiga ningun clic.
void music_start(void) {
    if (music_size > 0)
        soundPlaySample(music_data, SoundFormat_ADPCM, music_size, music_freq, 75, 64, true, 1);
}
