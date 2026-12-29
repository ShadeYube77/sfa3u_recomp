/* Hand-written replacements for Anthology functions that use syscalls or PS2 hardware. */
#include "audio.h"
#include "../gen/runtime.h"
#include <stdio.h>
void sys_CreateThread(CPU*); void sys_DeleteThread(CPU*); void sys_StartThread(CPU*); void sys_ExitDeleteThread(CPU*);
void sys_TerminateThread(CPU*); void sys_GetThreadId(CPU*); void sys_ReferThreadStatus(CPU*); void sys_SleepThread(CPU*);
void sys_WakeupThread(CPU*); void sys_CreateSema(CPU*); void sys_DeleteSema(CPU*); void sys_SignalSema(CPU*);
void sys_WaitSema(CPU*); void sys_PollSema(CPU*);
static int seen[64];
static void once(int k,const char *what,CPU *c){ if(!seen[k]++) fprintf(stderr,"[hle] %s (a0=%x a1=%x a2=%x)\n",what,(unsigned)c->r[4],(unsigned)c->r[5],(unsigned)c->r[6]); }
#define RET(v) (c->r[2]=(uint64_t)(int64_t)(int32_t)(v))
void ext_001033e0(CPU *c){ sys_CreateThread(c); }
void ext_001033f0(CPU *c){ sys_DeleteThread(c); }
void ext_00103400(CPU *c){ sys_StartThread(c); }
void ext_00103420(CPU *c){ sys_ExitDeleteThread(c); }
void ext_00103430(CPU *c){ sys_TerminateThread(c); }
void ext_001034d0(CPU *c){ sys_GetThreadId(c); }
void ext_001034e0(CPU *c){ sys_ReferThreadStatus(c); }
void ext_00103500(CPU *c){ sys_SleepThread(c); }
void ext_00103510(CPU *c){ sys_WakeupThread(c); }
void ext_001035e0(CPU *c){ sys_CreateSema(c); }
void ext_001035f0(CPU *c){ sys_DeleteSema(c); }
void ext_00103600(CPU *c){ sys_SignalSema(c); }
void ext_00103610(CPU *c){ sys_SignalSema(c); }   /* iSignalSema */
void ext_00103620(CPU *c){ sys_WaitSema(c); }
void ext_00103630(CPU *c){ sys_PollSema(c); }
/* SIF (talking to the sound processor): ignored for now */
void ext_00103980(CPU *c){ once(1,"SIF syscall 0x76",c); RET(1); }
void ext_001039a0(CPU *c){ once(2,"SIF syscall 0x77",c); RET(1); }
void ext_001039b0(CPU *c){ once(3,"SIF syscall -0x77",c); RET(1); }
void ext_001039e0(CPU *c){ once(4,"SIF syscall 0x79",c); RET(0); }
void ext_001039f0(CPU *c){ once(5,"SIF syscall 0x7a",c); RET(0); }
/* kernel library helpers */
void ext_00103ce0(CPU *c){ once(6,"kernel helper 103ce0",c); RET(0); }
void ext_00104018(CPU *c){ once(7,"kernel helper 104018",c); RET(0); }
void ext_001040b0(CPU *c){ RET(0); }                 /* "in interrupt handler?" -> no */
void ext_001044a8(CPU *c){ sys_GetThreadId(c); }      /* GetThreadId wrapper */
void ext_00104658(CPU *c){ once(8,"kernel helper 104658",c); RET(0); }
void ext_001065c8(CPU *c){ once(9,"kernel helper 1065c8",c); RET(0); }
void ext_0010d820(CPU *c){ RET(1); }                 /* DIntr: report interrupts were enabled */
void ext_0010d870(CPU *c){ RET(1); }                 /* EIntr */
/* graphics packet builders (replaced by the PC renderer) */
void ext_0014a450(CPU *c){ once(10,"GS 14a450",c); }
void ext_0014a550(CPU *c){ once(11,"GS 14a550",c); }
void ext_0014a740(CPU *c){ once(12,"GS 14a740",c); }
void ext_00151730(CPU *c){ once(13,"hw 151730",c); RET(0); }
void sys_ChangeThreadPriority(CPU*); void sys_SuspendThread(CPU*); void sys_ResumeThread(CPU*);
void ext_00103470(CPU *c){ sys_ChangeThreadPriority(c); }
void ext_00103550(CPU *c){ sys_SuspendThread(c); }
void ext_00103570(CPU *c){ sys_ResumeThread(c); }
/* sceSifCallRpc(client, fno, mode, send, ssize, recv, rsize, endfunc, endparam) */
void ext_001076b0(CPU *c){
    static int n=0;
    uint32_t client=(uint32_t)c->r[4], fno=(uint32_t)c->r[5], mode=(uint32_t)c->r[6], send=(uint32_t)c->r[7], ssize=(uint32_t)c->r[8], recv=(uint32_t)c->r[9], rsize=(uint32_t)c->r[10];
    if(n++<40) fprintf(stderr,"[rpc] client %08x fno %u mode %u send %08x+%u recv %08x+%u  first words %08x %08x %08x\n",
        client,fno,mode,send,ssize,recv,rsize, send?RW(send):0, send?RW(send+4):0, send?RW(send+8):0);
    if(recv&&rsize) memset(g_ram+(recv&0x1ffffff),0,rsize);
    RET(0);
}

/* Q-Sound register write: data word was set by 0x1594F0/0x159510 (ports 0xD000/0xD001), a1 = register */
#include "qsound.h"
void ext_00159530(CPU *c){ uint32_t d=RW(0x1a4f80); qsound_write((int)(c->r[5]&0xff),(uint16_t)d); }

/* CRI ADX player (arranged music): replaced by src/adx.c */
#include "adx.h"
int game_music_override(int fid);
void ext_00134808(CPU *c){ slog("  ADX afs part %d file %d",(int)c->r[5],(int)c->r[6]); if((int)c->r[5]==1) adx_start((uint32_t)c->r[4],game_music_override((int)c->r[6])); else fprintf(stderr,"ADXT_StartAfs partition %d file %d (ignored)\n",(int)c->r[5],(int)c->r[6]); RET(0); }
void ext_00131c68(CPU *c){ adx_stop((uint32_t)c->r[4]); RET(0); }
void ext_001339f8(CPU *c){ adx_pause((uint32_t)c->r[4],(int)c->r[5]); RET(0); }
void ext_00132a70(CPU *c){ adx_set_vol((uint32_t)c->r[4],(int)(int32_t)c->r[5]); RET(0); }
void ext_00132750(CPU *c){ RET(0); }
void ext_0012aab0(CPU *c){ slog("  ADXT_StartSeamless (not handled)"); fprintf(stderr,"ADXT_StartSeamless %08x (not handled)\n",(uint32_t)c->r[4]); RET(0); }
/* ADXT_StartMemIdx(handle, acx, n): play clip n of an ACX archive in memory (big-endian: u32 0, u32 count,
   then offset/size pairs). SFA3 Upper keeps its announcer / voice clips this way (X_DATA 313 at 0x15D4800). */
static uint32_t be32m(uint32_t a){ const uint8_t *p=g_ram+(a&0x1ffffff); return (uint32_t)p[0]<<24|p[1]<<16|p[2]<<8|p[3]; }
void ext_00134c48(CPU *c){
    uint32_t h=(uint32_t)c->r[4], acx=(uint32_t)c->r[5]&0x1ffffff; int n=(int)c->r[6];
    uint32_t cnt=be32m(acx+4);
    slog("  ADX clip %d of archive %07x (%u clips)%s",n,acx,cnt,(n>=0&&(uint32_t)n<cnt)?"":" (out of range!)");
    if(n>=0 && (uint32_t)n<cnt){
        uint32_t off=be32m(acx+8+8*n), size=be32m(acx+12+8*n);
        if(acx+off+size<=0x2000000) adx_start_mem(h,g_ram+acx+off,size,0x10000+n);
    }
    RET(0);
}

/* Anthology front-end text (option / pause menus): src/overlay.c */
#include "overlay.h"
void ext_00150250(CPU *c){ overlay_size((int)c->r[4],(int)c->r[5]); }
void ext_00150270(CPU *c){ overlay_pos((int)(int32_t)c->r[4],(int)(int32_t)c->r[5]); }
void ext_00150290(CPU *c){ overlay_color((uint32_t)c->r[4]); }
void ext_00150340(CPU *c){ overlay_print((uint32_t)c->r[4]); }
void ext_0014aee0(CPU *c){ overlay_icon((int)c->r[4],(int)(int32_t)c->r[5],(int)(int32_t)c->r[6],(int)c->r[7],(int)c->r[8]); }

/* PS2 sound-effect commands (normally sent to the IOP sound driver): src/spu.c */
#include "spu.h"
void ext_00147570(CPU *c){ uint32_t code=(uint32_t)c->r[4]; int fl=(int)(code>>24);
    if(fl==0) spu_key_on((int)((code>>16)&0xff),(int)((code>>8)&0x7f),(int)(code&0x7f),(int)(int8_t)c->r[5],(int)(int8_t)c->r[6]);
    RET(0); }


/* Anthology file loader (queue at 0x19D7000, serviced by the shell's main loop at 0x154DB0 through CRI ADXF):
   the game asks for stage / character banks and sound banks while it runs, then polls 0x155070 until the
   queue is empty. Here each request is read straight from the ISO when it is made, so the queue never
   fills and the game never waits. */
#include "disc.h"
#include "spu.h"
uint32_t game_afs_load(int part,int id,uint32_t addr);
void ext_00154c10(CPU *c){   /* load(part, id, dest) */
    int part=(int)c->r[4]&0xffff, id=(int)c->r[5]&0xffff; uint32_t dst=(uint32_t)c->r[6];
    uint32_t n=game_afs_load(part,id,dst);
    fprintf(stderr,"[load] %s %d -> %08x (%u bytes)\n",part?"Y_DATA":"X_DATA",id,dst,n);
    RET(0);
}
void ext_00154c90(CPU *c){   /* load(part, id, temp) then unpack (word LZ) to dest */
    int part=(int)c->r[4]&0xffff, id=(int)c->r[5]&0xffff; uint32_t tmp=(uint32_t)c->r[6], dst=(uint32_t)c->r[7];
    uint32_t n=game_afs_load(part,id,tmp); size_t u=0;
    if(n){ dst&=0x1ffffff; u=unlz_words(g_ram+(tmp&0x1ffffff),n,g_ram+dst,0x2000000-dst); }
    fprintf(stderr,"[load] %s %d -> %08x, unpacked to %08x (%u -> %u bytes)\n",part?"Y_DATA":"X_DATA",id,tmp,dst,n,(unsigned)u);
    RET(0);
}
void ext_00154d20(CPU *c){   /* load(part, id, dest, sound port): a sound bank for 'port' */
    int part=(int)c->r[4]&0xffff, id=(int)c->r[5]&0xffff; uint32_t dst=(uint32_t)c->r[6]; int port=(int)c->r[7]&0xffff;
    uint32_t n=game_afs_load(part,id,dst);
    if(n && part==0) spu_set_pack(port,id);
    fprintf(stderr,"[load] sound bank %s %d -> %08x for port %d (%u bytes)\n",part?"Y_DATA":"X_DATA",id,dst,port,n);
    RET(0);
}
void ext_001520e0(CPU *c){ RET(0); }   /* sound driver busy? no: banks are loaded synchronously (spu.c) */
void ext_00131d58(CPU *c){ RET(adx_status((uint32_t)c->r[4])); }   /* ADXT_GetStat (the shell's music fades step only while playing) */
