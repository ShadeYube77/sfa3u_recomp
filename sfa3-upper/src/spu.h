#pragma once
/* PS2 sound-chip sounds (all of SFA3 Upper's voices and effects, front-end menu sounds) from the Anthology's
   Sony sound banks */
int  spu_init(const char *iso);
void spu_set_pack(int port, int xdata_id);              /* a sound bank loaded for a port */
void spu_key_on(int port, int effect, int key, int vol, int pan);
void spu_mix(float *out, int n);      /* add n stereo frames at 48 kHz */
void spu_reset(void);
extern float spu_gain;
extern int spu_debug;
