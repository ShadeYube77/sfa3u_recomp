/* Small Zilog Z80 interpreter for the arcade sound CPU (Q-Sound driver).
   Complete documented instruction set (incl. CB / ED / DD / FD / DDCB / FDCB prefixes), IM 0/1/2,
   cycle counts per instruction. Memory and I/O go through callbacks (z80.h). */
#include "z80.h"
#include <string.h>

#define FC 0x01
#define FN 0x02
#define FP 0x04
#define F3 0x08
#define FH 0x10
#define F5 0x20
#define FZ 0x40
#define FS 0x80

static Z80 *z;
static uint8_t szp[256];
static int tables_ok;
static void init_tables(void){
    for(int i=0;i<256;i++){ int p=0; for(int b=0;b<8;b++) p^=(i>>b)&1;
        szp[i]=(uint8_t)((i&0x80?FS:0)|(i==0?FZ:0)|(p?0:FP)|(i&(F3|F5))); }
    tables_ok=1;
}
#define A z->a
#define F z->f
#define B z->b
#define C z->c
#define D z->d
#define E z->e
#define H z->h
#define L z->l
#define BC ((uint16_t)(B<<8|C))
#define DE ((uint16_t)(D<<8|E))
#define HL ((uint16_t)(H<<8|L))
#define SETBC(v) do{ uint16_t _v=(v); B=_v>>8; C=(uint8_t)_v; }while(0)
#define SETDE(v) do{ uint16_t _v=(v); D=_v>>8; E=(uint8_t)_v; }while(0)
#define SETHL(v) do{ uint16_t _v=(v); H=_v>>8; L=(uint8_t)_v; }while(0)

static inline uint8_t rd(uint16_t a){ return z->read(a); }
static inline void wr(uint16_t a,uint8_t v){ z->write(a,v); }
static inline uint8_t fetch(void){ return rd(z->pc++); }
static inline uint16_t fetch16(void){ uint8_t l=fetch(); return (uint16_t)(l|fetch()<<8); }
static inline uint16_t rd16(uint16_t a){ return (uint16_t)(rd(a)|rd((uint16_t)(a+1))<<8); }
static inline void wr16(uint16_t a,uint16_t v){ wr(a,(uint8_t)v); wr((uint16_t)(a+1),v>>8); }
static inline void push(uint16_t v){ z->sp-=2; wr16(z->sp,v); }
static inline uint16_t pop(void){ uint16_t v=rd16(z->sp); z->sp+=2; return v; }

/* 8-bit ALU */
static inline void add8(uint8_t v,int cy){ int r=A+v+cy;
    F=(uint8_t)((r&0xff?0:FZ)|(r&0x80?FS:0)|(r&(F3|F5))|(((A^v^r)&0x10)?FH:0)|(((A^~v)&(A^r)&0x80)?FP:0)|(r>0xff?FC:0)); A=(uint8_t)r; }
static inline void sub8(uint8_t v,int cy,int store){ int r=A-v-cy;
    uint8_t f=(uint8_t)((r&0xff?0:FZ)|(r&0x80?FS:0)|FN|(((A^v^r)&0x10)?FH:0)|(((A^v)&(A^r)&0x80)?FP:0)|(r&0x100?FC:0));
    if(store){ F=(uint8_t)(f|(r&(F3|F5))); A=(uint8_t)r; } else F=(uint8_t)(f|(v&(F3|F5))); }
static inline void and8(uint8_t v){ A&=v; F=(uint8_t)(szp[A]|FH); }
static inline void xor8(uint8_t v){ A^=v; F=szp[A]; }
static inline void or8(uint8_t v){ A|=v; F=szp[A]; }
static inline uint8_t inc8(uint8_t v){ uint8_t r=(uint8_t)(v+1);
    F=(uint8_t)((F&FC)|(szp[r]&~FP)|((v&0xf)==0xf?FH:0)|(v==0x7f?FP:0)); return r; }
static inline uint8_t dec8(uint8_t v){ uint8_t r=(uint8_t)(v-1);
    F=(uint8_t)((F&FC)|FN|(szp[r]&~FP)|((v&0xf)==0?FH:0)|(v==0x80?FP:0)); return r; }
static inline void alu(int op,uint8_t v){
    switch(op){ case 0: add8(v,0); break; case 1: add8(v,F&FC); break; case 2: sub8(v,0,1); break; case 3: sub8(v,F&FC,1); break;
        case 4: and8(v); break; case 5: xor8(v); break; case 6: or8(v); break; default: sub8(v,0,0); break; } }
static inline uint16_t add16(uint16_t a,uint16_t b){ uint32_t r=(uint32_t)a+b;
    F=(uint8_t)((F&(FS|FZ|FP))|((r>>8)&(F3|F5))|(((a^b^r)>>8)&FH)|(r>0xffff?FC:0)); return (uint16_t)r; }
static inline void adc16(uint16_t v){ uint16_t a=HL; uint32_t r=(uint32_t)a+v+(F&FC);
    F=(uint8_t)(((r>>8)&(FS|F3|F5))|((r&0xffff)?0:FZ)|(((a^v^r)>>8)&FH)|(((~(a^v))&(a^r)&0x8000)?FP:0)|(r>0xffff?FC:0)); SETHL(r); }
static inline void sbc16(uint16_t v){ uint16_t a=HL; uint32_t r=(uint32_t)a-v-(F&FC);
    F=(uint8_t)(((r>>8)&(FS|F3|F5))|((r&0xffff)?0:FZ)|FN|(((a^v^r)>>8)&FH)|(((a^v)&(a^r)&0x8000)?FP:0)|(r&0x10000?FC:0)); SETHL(r); }

/* CB-prefix rotate/shift on a value */
static inline uint8_t rot(int op,uint8_t v){
    uint8_t r,c;
    switch(op){
    case 0: c=v>>7; r=(uint8_t)(v<<1|c); break;               /* RLC */
    case 1: c=v&1; r=(uint8_t)(v>>1|c<<7); break;              /* RRC */
    case 2: c=v>>7; r=(uint8_t)(v<<1|(F&FC)); break;           /* RL */
    case 3: c=v&1; r=(uint8_t)(v>>1|(F&FC)<<7); break;         /* RR */
    case 4: c=v>>7; r=(uint8_t)(v<<1); break;                  /* SLA */
    case 5: c=v&1; r=(uint8_t)((v>>1)|(v&0x80)); break;        /* SRA */
    case 6: c=v>>7; r=(uint8_t)(v<<1|1); break;                /* SLL (undocumented) */
    default: c=v&1; r=v>>1; break;                             /* SRL */
    }
    F=(uint8_t)(szp[r]|c); return r;
}

static uint8_t *r8ptr(int i){ switch(i){ case 0: return &B; case 1: return &C; case 2: return &D; case 3: return &E; case 4: return &H; case 5: return &L; default: return &A; } }
static uint16_t getrp(int i){ switch(i){ case 0: return BC; case 1: return DE; case 2: return HL; default: return z->sp; } }
static void setrp(int i,uint16_t v){ switch(i){ case 0: SETBC(v); break; case 1: SETDE(v); break; case 2: SETHL(v); break; default: z->sp=v; } }
static int cond(int c){ switch(c){ case 0: return !(F&FZ); case 1: return F&FZ; case 2: return !(F&FC); case 3: return F&FC;
    case 4: return !(F&FP); case 5: return F&FP; case 6: return !(F&FS); default: return F&FS; } }

static int exec_cb(void){
    uint8_t op=fetch(); int x=op>>6, y=(op>>3)&7, r=op&7;
    if(r==6){ uint8_t v=rd(HL);
        if(x==0){ wr(HL,rot(y,v)); return 15; }
        if(x==1){ F=(uint8_t)((F&FC)|FH|(szp[v&(1<<y)]&~(F3|F5))|(v&(F3|F5))); return 12; }
        wr(HL,x==2?(uint8_t)(v&~(1<<y)):(uint8_t)(v|(1<<y))); return 15; }
    uint8_t *p=r8ptr(r);
    if(x==0) *p=rot(y,*p);
    else if(x==1) F=(uint8_t)((F&FC)|FH|(szp[*p&(1<<y)]&~(F3|F5))|(*p&(F3|F5)));
    else if(x==2) *p&=(uint8_t)~(1<<y); else *p|=(uint8_t)(1<<y);
    return 8;
}

/* DD/FD: index register ix (pointer to z->ix or z->iy) */
static int exec_idx(uint16_t *ix){
    uint8_t op=fetch();
    #define IXH ((uint8_t)(*ix>>8))
    #define IXL ((uint8_t)*ix)
    switch(op){
    case 0x09: *ix=add16(*ix,BC); return 15;
    case 0x19: *ix=add16(*ix,DE); return 15;
    case 0x29: *ix=add16(*ix,*ix); return 15;
    case 0x39: *ix=add16(*ix,z->sp); return 15;
    case 0x21: *ix=fetch16(); return 14;
    case 0x22: wr16(fetch16(),*ix); return 20;
    case 0x2a: *ix=rd16(fetch16()); return 20;
    case 0x23: (*ix)++; return 10;
    case 0x2b: (*ix)--; return 10;
    case 0x24: *ix=(uint16_t)((inc8(IXH)<<8)|IXL); return 8;
    case 0x25: *ix=(uint16_t)((dec8(IXH)<<8)|IXL); return 8;
    case 0x2c: *ix=(uint16_t)((*ix&0xff00)|inc8(IXL)); return 8;
    case 0x2d: *ix=(uint16_t)((*ix&0xff00)|dec8(IXL)); return 8;
    case 0x26: *ix=(uint16_t)((fetch()<<8)|IXL); return 11;
    case 0x2e: *ix=(uint16_t)((*ix&0xff00)|fetch()); return 11;
    case 0x34: { uint16_t a=(uint16_t)(*ix+(int8_t)fetch()); wr(a,inc8(rd(a))); return 23; }
    case 0x35: { uint16_t a=(uint16_t)(*ix+(int8_t)fetch()); wr(a,dec8(rd(a))); return 23; }
    case 0x36: { uint16_t a=(uint16_t)(*ix+(int8_t)fetch()); wr(a,fetch()); return 19; }
    case 0xe1: *ix=pop(); return 14;
    case 0xe5: push(*ix); return 15;
    case 0xe3: { uint16_t t=rd16(z->sp); wr16(z->sp,*ix); *ix=t; return 23; }
    case 0xe9: z->pc=*ix; return 8;
    case 0xf9: z->sp=*ix; return 10;
    case 0xcb: { uint16_t a=(uint16_t)(*ix+(int8_t)fetch()); uint8_t o=fetch(); int x=o>>6,y=(o>>3)&7,r=o&7; uint8_t v=rd(a);
        if(x==1){ F=(uint8_t)((F&FC)|FH|(szp[v&(1<<y)]&~(F3|F5))|((a>>8)&(F3|F5))); return 20; }
        uint8_t res = x==0 ? rot(y,v) : x==2 ? (uint8_t)(v&~(1<<y)) : (uint8_t)(v|(1<<y));
        wr(a,res); if(r!=6) *r8ptr(r)=res; return 23; }
    default: break;
    }
    int x=op>>6, y=(op>>3)&7, r=op&7;
    if(x==1 && op!=0x76){                        /* LD r,r' with IXH/IXL/(IX+d) */
        if(r==6){ uint16_t a=(uint16_t)(*ix+(int8_t)fetch()); *r8ptr(y)=rd(a); return 19; }
        if(y==6){ uint16_t a=(uint16_t)(*ix+(int8_t)fetch()); wr(a,*r8ptr(r)); return 19; }
        uint8_t v = r==4?IXH : r==5?IXL : *r8ptr(r);
        if(y==4) *ix=(uint16_t)((v<<8)|IXL); else if(y==5) *ix=(uint16_t)((*ix&0xff00)|v); else *r8ptr(y)=v;
        return 8;
    }
    if(x==2){
        if(r==6){ uint16_t a=(uint16_t)(*ix+(int8_t)fetch()); alu(y,rd(a)); return 19; }
        alu(y, r==4?IXH : r==5?IXL : *r8ptr(r)); return 8;
    }
    /* no index meaning: execute as the unprefixed opcode */
    z->pc--; return 4 + z80_step_one();
    #undef IXH
    #undef IXL
}

static int exec_ed(void){
    uint8_t op=fetch();
    int x=op>>6, y=(op>>3)&7, zz=op&7, p=y>>1, q=y&1;
    if(x==1){
        switch(zz){
        case 0: { uint8_t v=z->in(BC); if(y!=6) *r8ptr(y)=v; F=(uint8_t)((F&FC)|szp[v]); return 12; }
        case 1: z->out(BC, y==6?0:*r8ptr(y)); return 12;
        case 2: if(q) adc16(getrp(p)); else sbc16(getrp(p)); return 15;
        case 3: if(q) setrp(p,rd16(fetch16())); else wr16(fetch16(),getrp(p)); return 20;
        case 4: { uint8_t v=A; A=0; sub8(v,0,1); return 8; }           /* NEG */
        case 5: z->pc=pop(); z->iff1=z->iff2; return 14;                 /* RETN / RETI */
        case 6: z->im = (y&3)==2?1 : (y&3)==3?2 : 0; return 8;
        default:
            switch(y){
            case 0: z->i=A; return 9;
            case 1: z->r=A; return 9;
            case 2: A=z->i; F=(uint8_t)((F&FC)|(szp[A]&~FP)|(z->iff2?FP:0)); return 9;
            case 3: A=z->r; F=(uint8_t)((F&FC)|(szp[A]&~FP)|(z->iff2?FP:0)); return 9;
            case 4: { uint8_t m=rd(HL); wr(HL,(uint8_t)((A<<4)|(m>>4))); A=(uint8_t)((A&0xf0)|(m&0x0f)); F=(uint8_t)((F&FC)|szp[A]); return 18; } /* RRD */
            case 5: { uint8_t m=rd(HL); wr(HL,(uint8_t)((m<<4)|(A&0x0f))); A=(uint8_t)((A&0xf0)|(m>>4)); F=(uint8_t)((F&FC)|szp[A]); return 18; } /* RLD */
            default: return 8;
            }
        }
    }
    if(x==2 && y>=4 && zz<=3){                   /* block instructions */
        int inc = (y&1)==0 ? 1 : -1, rep = y>=6;
        switch(zz){
        case 0: { uint8_t v=rd(HL); wr(DE,v); SETHL(HL+inc); SETDE(DE+inc); SETBC(BC-1);
            uint8_t n=(uint8_t)(v+A); F=(uint8_t)((F&(FS|FZ|FC))|(BC?FP:0)|(n&F3)|((n<<4)&F5));
            if(rep && BC){ z->pc-=2; return 21; } return 16; }
        case 1: { uint8_t v=rd(HL); uint8_t r=(uint8_t)(A-v); SETHL(HL+inc); SETBC(BC-1);
            F=(uint8_t)((F&FC)|FN|(szp[r]&~(FP|F3|F5))|(((A^v^r)&0x10)?FH:0)|(BC?FP:0));
            { uint8_t n=(uint8_t)(r-((F&FH)?1:0)); F=(uint8_t)(F|(n&F3)|((n<<4)&F5)); }
            if(rep && BC && r){ z->pc-=2; return 21; } return 16; }
        case 2: { uint8_t v=z->in(BC); wr(HL,v); SETHL(HL+inc); B--; F=(uint8_t)((F&FC)|FN|(B?0:FZ));
            if(rep && B){ z->pc-=2; return 21; } return 16; }
        default: { uint8_t v=rd(HL); B--; z->out(BC,v); SETHL(HL+inc); F=(uint8_t)((F&FC)|FN|(B?0:FZ));
            if(rep && B){ z->pc-=2; return 21; } return 16; }
        }
    }
    return 8;                                    /* undefined ED opcodes: NOP */
}

int z80_step_one(void){
    uint8_t op=fetch(); z->r=(uint8_t)((z->r&0x80)|((z->r+1)&0x7f));
    int x=op>>6, y=(op>>3)&7, zz=op&7, p=y>>1, q=y&1;
    switch(x){
    case 0:
        switch(zz){
        case 0:
            switch(y){
            case 0: return 4;
            case 1: { uint8_t t; t=A; A=z->a_; z->a_=t; t=F; F=z->f_; z->f_=t; return 4; }
            case 2: { int8_t d=(int8_t)fetch(); if(--B){ z->pc=(uint16_t)(z->pc+d); return 13; } return 8; }
            case 3: { int8_t d=(int8_t)fetch(); z->pc=(uint16_t)(z->pc+d); return 12; }
            default: { int8_t d=(int8_t)fetch(); if(cond(y-4)){ z->pc=(uint16_t)(z->pc+d); return 12; } return 7; }
            }
        case 1: if(q){ SETHL(add16(HL,getrp(p))); return 11; } setrp(p,fetch16()); return 10;
        case 2:
            switch(y){
            case 0: wr(BC,A); return 7;
            case 1: A=rd(BC); return 7;
            case 2: wr(DE,A); return 7;
            case 3: A=rd(DE); return 7;
            case 4: wr16(fetch16(),HL); return 16;
            case 5: SETHL(rd16(fetch16())); return 16;
            case 6: wr(fetch16(),A); return 13;
            default: A=rd(fetch16()); return 13;
            }
        case 3: if(q) setrp(p,(uint16_t)(getrp(p)-1)); else setrp(p,(uint16_t)(getrp(p)+1)); return 6;
        case 4: if(y==6){ wr(HL,inc8(rd(HL))); return 11; } *r8ptr(y)=inc8(*r8ptr(y)); return 4;
        case 5: if(y==6){ wr(HL,dec8(rd(HL))); return 11; } *r8ptr(y)=dec8(*r8ptr(y)); return 4;
        case 6: if(y==6){ wr(HL,fetch()); return 10; } *r8ptr(y)=fetch(); return 7;
        default:
            switch(y){
            case 0: { uint8_t c=A>>7; A=(uint8_t)(A<<1|c); F=(uint8_t)((F&(FS|FZ|FP))|(A&(F3|F5))|c); return 4; }
            case 1: { uint8_t c=A&1; A=(uint8_t)(A>>1|c<<7); F=(uint8_t)((F&(FS|FZ|FP))|(A&(F3|F5))|c); return 4; }
            case 2: { uint8_t c=A>>7; A=(uint8_t)(A<<1|(F&FC)); F=(uint8_t)((F&(FS|FZ|FP))|(A&(F3|F5))|c); return 4; }
            case 3: { uint8_t c=A&1; A=(uint8_t)(A>>1|(F&FC)<<7); F=(uint8_t)((F&(FS|FZ|FP))|(A&(F3|F5))|c); return 4; }
            case 4: { int a=A, c=F&FC, h=F&FH, n=F&FN, d=0;      /* DAA */
                if(h || (a&0xf)>9) d|=0x06; if(c || a>0x99){ d|=0x60; c=FC; }
                A = n ? (uint8_t)(a-d) : (uint8_t)(a+d);
                F=(uint8_t)(szp[A]|c|n|((a^A)&FH)); return 4; }
            case 5: A=(uint8_t)~A; F=(uint8_t)((F&(FS|FZ|FP|FC))|FH|FN|(A&(F3|F5))); return 4;
            case 6: F=(uint8_t)((F&(FS|FZ|FP))|FC|(A&(F3|F5))); return 4;
            default: F=(uint8_t)((F&(FS|FZ|FP))|((F&FC)?FH:0)|((F&FC)^FC)|(A&(F3|F5))); return 4;
            }
        }
    case 1:
        if(op==0x76){ z->halted=1; return 4; }
        if(zz==6){ *r8ptr(y)=rd(HL); return 7; }
        if(y==6){ wr(HL,*r8ptr(zz)); return 7; }
        *r8ptr(y)=*r8ptr(zz); return 4;
    case 2:
        if(zz==6){ alu(y,rd(HL)); return 7; }
        alu(y,*r8ptr(zz)); return 4;
    default:
        switch(zz){
        case 0: if(cond(y)){ z->pc=pop(); return 11; } return 5;
        case 1:
            if(!q){ uint16_t v=pop(); if(p==3){ A=v>>8; F=(uint8_t)v; } else setrp(p,v); return 10; }
            switch(p){
            case 0: z->pc=pop(); return 10;
            case 1: { uint8_t t; t=B; B=z->b_; z->b_=t; t=C; C=z->c_; z->c_=t; t=D; D=z->d_; z->d_=t;
                      t=E; E=z->e_; z->e_=t; t=H; H=z->h_; z->h_=t; t=L; L=z->l_; z->l_=t; return 4; }
            case 2: z->pc=HL; return 4;
            default: z->sp=HL; return 6;
            }
        case 2: { uint16_t a=fetch16(); if(cond(y)) z->pc=a; return 10; }
        case 3:
            switch(y){
            case 0: z->pc=fetch16(); return 10;
            case 1: return exec_cb();
            case 2: z->out((uint16_t)(fetch()|A<<8),A); return 11;
            case 3: A=z->in((uint16_t)(fetch()|A<<8)); return 11;
            case 4: { uint16_t t=rd16(z->sp); wr16(z->sp,HL); SETHL(t); return 19; }
            case 5: { uint16_t t=DE; SETDE(HL); SETHL(t); return 4; }
            case 6: z->iff1=z->iff2=0; return 4;
            default: z->iff1=z->iff2=1; z->ei_delay=1; return 4;
            }
        case 4: { uint16_t a=fetch16(); if(cond(y)){ push(z->pc); z->pc=a; return 17; } return 10; }
        case 5:
            if(!q){ uint16_t v = p==3 ? (uint16_t)(A<<8|F) : getrp(p); push(v); return 11; }
            switch(p){
            case 0: { uint16_t a=fetch16(); push(z->pc); z->pc=a; return 17; }
            case 1: return exec_idx(&z->ix);
            case 2: return exec_ed();
            default: return exec_idx(&z->iy);
            }
        case 6: alu(y,fetch()); return 7;
        default: push(z->pc); z->pc=(uint16_t)(y*8); return 11;
        }
    }
}

void z80_reset(Z80 *cpu){
    if(!tables_ok) init_tables();
    uint8_t (*r)(uint16_t)=cpu->read; void (*w)(uint16_t,uint8_t)=cpu->write;
    uint8_t (*i)(uint16_t)=cpu->in; void (*o)(uint16_t,uint8_t)=cpu->out;
    memset(cpu,0,sizeof *cpu);
    cpu->read=r; cpu->write=w; cpu->in=i; cpu->out=o;
    cpu->sp=0xffff; cpu->a=cpu->f=0xff;
}

static int take_irq(void){
    if(!z->iff1 || z->ei_delay) return 0;
    z->irq=0; z->halted=0;
    z->iff1=z->iff2=0;
    if(z->im==2){ push(z->pc); z->pc=rd16((uint16_t)(z->i<<8|0xff)); return 19; }
    push(z->pc); z->pc=0x38; return 13;           /* IM 0 with RST 38h on the bus, or IM 1 */
}

int z80_run(Z80 *cpu,int cycles){
    z=cpu; int done=0;
    while(done<cycles){
        if(z->irq){ int t=take_irq(); if(t){ done+=t; continue; } }
        if(z->halted){ done+=4; continue; }
        z->ei_delay=0;
        done+=z80_step_one();
    }
    return done;
}
