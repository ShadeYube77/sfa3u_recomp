/* Arcade sound CPU for SFA3 Upper: a Z80 running Upper's Q-Sound driver (X_DATA 388), with the CPS2 memory map.
   The PS2 Upper never runs it (its module still contains Capcom's translation of the driver, but that is not
   used here); this plays the game's sound commands through the arcade Q-Sound chip instead of PS2 samples.
   Map (as MAME's CPS2): 0000-7FFF ROM, 8000-BFFF banked ROM (16 KB banks from 0x10000, select at D003),
   C000-CFFF RAM shared with the 68000 (its 0x618000, odd bytes: here 0xA60000), D000/D001/D002 Q-Sound
   data high / low / register, D007 Q-Sound status, F000-FFFF RAM. 8 MHz, IRQ at 250 Hz. */
#include "sndcpu.h"
#include "z80.h"
#include "qsound.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

extern uint8_t *g_ram;
#define SHARED 0xa60000u
static const uint8_t *rom; static uint32_t romlen;
static uint8_t ram[0x1000];
static int bank; static uint16_t qdata;
static Z80 cpu; static int ready;
static double irq_acc, cyc_acc;

static uint8_t rd(uint16_t a){
    if(a<0x8000) return a<romlen?rom[a]:0xff;
    if(a<0xc000){ uint32_t o=0x10000u+(uint32_t)bank*0x4000u+(a-0x8000u); return o<romlen?rom[o]:0xff; }
    if(a<0xd000) return g_ram[SHARED+2u*(a-0xc000u)+1u];
    if(a==0xd007) return 0x80;                         /* Q-Sound always ready */
    if(a>=0xf000) return ram[a-0xf000];
    return 0xff;
}
static void wr(uint16_t a,uint8_t v){
    if(a>=0xc000 && a<0xd000){
        /* start-up handshake: the driver writes 0x77 to CFFF and waits for the 68000 to answer 0xFF. The PS2
           Upper's 68000 code never looks (it has no Z80), so answer for it. */
        if(a==0xcfff && v==0x77) v=0xff;
        g_ram[SHARED+2u*(a-0xc000u)+1u]=v; return; }
    switch(a){
    case 0xd000: qdata=(uint16_t)((qdata&0x00ff)|(v<<8)); return;
    case 0xd001: qdata=(uint16_t)((qdata&0xff00)|v); return;
    case 0xd002: qsound_write(v,qdata); return;
    case 0xd003: bank=v&0x0f; return;
    }
    if(a>=0xf000) ram[a-0xf000]=v;
}
static uint8_t in_(uint16_t p){ (void)p; return 0xff; }
static void out_(uint16_t p,uint8_t v){ (void)p; (void)v; }

void sndcpu_init(const uint8_t *program,uint32_t len){
    rom=program; romlen=len;
    cpu.read=rd; cpu.write=wr; cpu.in=in_; cpu.out=out_;
    sndcpu_reset();
    ready = program!=NULL;
}
void sndcpu_reset(void){
    memset(ram,0,sizeof ram); bank=0; qdata=0; irq_acc=cyc_acc=0;
    z80_reset(&cpu);
}
int sndcpu_present(void){ return ready; }
void sndcpu_frame(double fps){
    if(!ready) return;
    /* run one video frame of Z80 time, raising the 250 Hz interrupt at its proper moments */
    double total=8000000.0/fps, irqstep=8000000.0/250.0, t=0;
    while(t<total){
        double next = irqstep-irq_acc; if(next>total-t) next=total-t;
        cyc_acc+=next; int n=(int)cyc_acc; if(n>0){ cyc_acc-=z80_run(&cpu,n); }
        t+=next; irq_acc+=next;
        if(irq_acc>=irqstep-0.5){ irq_acc-=irqstep; cpu.irq=1; }
    }
}
