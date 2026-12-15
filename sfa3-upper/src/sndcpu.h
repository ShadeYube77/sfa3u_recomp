#pragma once
#include <stdint.h>
void sndcpu_init(const uint8_t *program, uint32_t len);   /* Z80 program image (CPS2 layout, banks from 0x10000) */
void sndcpu_reset(void);
int  sndcpu_present(void);
void sndcpu_frame(double fps);
