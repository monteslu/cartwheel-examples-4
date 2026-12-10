/* rainfield's sound (sound.c): synthesised effects, a rain loop and a slow dusk piece. */
#ifndef RF_SOUND_H
#define RF_SOUND_H
#include <stdbool.h>
#include "sim.h"
void rf_sound_init(void);
void rf_sound_events(const rf_game *g);
void rf_sound_menu(void);
void rf_sound_music(bool on);
/* once a frame: the rain loop's loudness (0..1) and the music's schedule */
void rf_sound_update(float rain);
#endif
