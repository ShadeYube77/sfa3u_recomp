#pragma once
#include <stdint.h>
/* Arranged music (CRI ADX streams from Y_DATA.BIN) */
int  adx_init(const char *iso);
void adx_start(uint32_t handle, int fid);
void adx_start_mem(uint32_t handle, const uint8_t *data, uint32_t size, int tag);  /* clip in memory */
int  adx_status(uint32_t handle);             /* 0 stopped, 3 playing, 5 finished (CRI ADXT_GetStat) */
void adx_stop(uint32_t handle);
void adx_pause(uint32_t handle, int on);
void adx_set_vol(uint32_t handle, int vol);   /* 0.1 dB units, 0 = full, -960 = silent */
void adx_mix(float *music, float *voice, int n);   /* add n stereo frames at 48 kHz: soundtrack, announcer */
void adx_reset(void);                         /* stop everything (soft reset) */
