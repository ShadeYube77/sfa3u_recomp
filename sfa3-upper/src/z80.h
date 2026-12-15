#pragma once
#include <stdint.h>
/* Z80 interpreter (arcade sound CPU) */
typedef struct {
    uint8_t a,f,b,c,d,e,h,l, a_,f_,b_,c_,d_,e_,h_,l_, i,r;
    uint16_t ix,iy,sp,pc;
    int iff1,iff2,im,halted,irq,ei_delay;
    uint8_t (*read)(uint16_t a); void (*write)(uint16_t a,uint8_t v);
    uint8_t (*in)(uint16_t port); void (*out)(uint16_t port,uint8_t v);
} Z80;
void z80_reset(Z80 *cpu);                 /* keeps the callbacks */
int  z80_run(Z80 *cpu, int cycles);       /* returns cycles actually run */
int  z80_step_one(void);                  /* internal */
