#pragma once
#include <stdint.h>
#define AUDIO_RATE 48000
/* One video frame of mixed game audio (Q-Sound + arranged music) at 48 kHz.
   Returns the number of stereo frames written to out (max AUDIO_MAX_FRAMES). */
#define AUDIO_MAX_FRAMES 1024
int audio_frame(int16_t *out, double fps);
void audio_load_config(const char *path);
extern float audio_music_gain, audio_sfx_gain, audio_announcer_gain;
extern int audio_arcade;   /* Upper: 1 = arcade Q-Sound effects/voices, 0 = PS2 sound banks */

/* Sound debug log: "sound_log=1" in volume.txt writes sound_log.txt next to the exe (every sound command the
   game sends, where it was routed, PS2 bank / ADX plays). */
#include <stdio.h>
extern FILE *g_soundlog; extern unsigned g_frame;
void slog(const char *fmt, ...);
