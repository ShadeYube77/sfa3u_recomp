/* PS2 sound-chip sounds for SFA3 Upper: all voices and effects (Upper has no arcade sound CPU in the PS2
   Anthology). The Anthology plays them through Sony's sound banks (HD header + BD sample data, "MOMO" packs in
   X_DATA) on the IOP. The game loads a pack for a sound port through the shell loader (0x154D20 -> spu_set_pack)
   and queues commands (port, effect, key, volume, pan) with 0x147570; we play the samples ourselves. */
#include "spu.h"
#include "disc.h"
#include "audio.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { int16_t *pcm; uint32_t len; int rate; } Smp;
typedef struct { int id; uint8_t *hd; uint32_t hdlen; uint8_t *bd; uint32_t bdlen; int nset; Smp *cache; } Bank;
#define NPACK 32
static Bank packs[NPACK];               /* loaded packs, by X_DATA id */
static int port_pack[16];               /* port -> index into packs, -1 = none */
static char iso_path[1024];
typedef struct { const Smp *s; double pos, step; float gl, gr; int on; } Voice;
#define NVOICE 24
static Voice vo[NVOICE];
float spu_gain=0.75f;  /* all of Upper's voices and effects: a little over the music (measured median 4750 vs 3400 at unity) */

static uint32_t le32(const uint8_t *p){ return (uint32_t)p[0]|p[1]<<8|p[2]<<16|(uint32_t)p[3]<<24; }
static uint16_t le16(const uint8_t *p){ return (uint16_t)(p[0]|p[1]<<8); }


int spu_init(const char *iso){
    snprintf(iso_path,sizeof iso_path,"%s",iso);
    for(int i=0;i<16;i++) port_pack[i]=-1;
    return 1;
}
static int load_pack(int id);
/* The Anthology loads its two common packs for every game: port 0 = 345 (fight effects, 124 sounds),
   port 1 = 346 (menu sounds). Character voice packs come later through spu_set_pack (ports 2 and 3 = P1 / P2). */
static void common_packs(void){ if(port_pack[0]<0) port_pack[0]=load_pack(345); if(port_pack[1]<0) port_pack[1]=load_pack(346); }
static int load_pack(int id){
    for(int i=0;i<NPACK;i++) if(packs[i].hd && packs[i].id==id) return i;
    int slot=-1; for(int i=0;i<NPACK;i++) if(!packs[i].hd){ slot=i; break; }
    if(slot<0) return -1;
    Disc d; if(!disc_open(&d,iso_path)) return -1;
    uint64_t xo; uint32_t xs; int ok=-1;
    if(disc_find(&d,"X_DATA.BIN",&xo,&xs)){
        uint64_t o; uint32_t s;
        if(afs_entry(&d,xo,id,&o,&s)){
            uint8_t *m=disc_read(&d,o,s);
            if(m && !memcmp(m,"MOMO",4) && le32(m+4)>=3){
                uint32_t h0=le32(m+8), h1=le32(m+12), b0=le32(m+16), b1=le32(m+20);
                if(le32(m+4)<4) b1=s;
                if(h1>h0 && b1>b0 && b1<=s){
                    Bank *k=&packs[slot]; k->id=id;
                    k->hdlen=h1-h0; k->hd=malloc(k->hdlen); memcpy(k->hd,m+h0,k->hdlen);
                    k->bdlen=b1-b0; k->bd=malloc(k->bdlen); memcpy(k->bd,m+b0,k->bdlen);
                    uint32_t sset=le32(k->hd+0x28);
                    k->nset = (sset+16<=k->hdlen) ? (int)le32(k->hd+sset+12)+1 : 0;
                    k->cache=calloc(k->nset>0?k->nset:1,sizeof(Smp));
                    ok=slot;
                }
            }
            free(m);
        }
    }
    disc_close(&d);
    return ok;
}
void spu_set_pack(int port,int id){
    if(port<0||port>=16) return;
    port_pack[port]=load_pack(id);
    fprintf(stderr,"[spu] port %d = pack %d (%s)\n",port,id,port_pack[port]>=0?"ok":"not a sound pack");
}

/* PS-ADPCM (VAG) decode from 'off' until the end flag */
static void decode_vag(const uint8_t *bd, uint32_t bdlen, uint32_t off, Smp *out){
    static const int f0[5]={0,60,115,98,122}, f1[5]={0,0,-52,-55,-60};
    uint32_t nb=0; while(off+16*(nb+1)<=bdlen){ uint8_t fl=bd[off+16*nb+1]; nb++; if(fl&1) break; if(nb>200000) break; }
    out->pcm=malloc((size_t)nb*28*2); out->len=0;
    int s1=0,s2=0;
    for(uint32_t b=0;b<nb;b++){
        const uint8_t *p=bd+off+16*b; int sh=p[0]&15, fi=(p[0]>>4)&7; if(fi>4) fi=0; if(sh>12) sh=9;
        for(int i=0;i<28;i++){
            int n=(p[2+i/2]>>((i&1)*4))&15; if(n&8) n-=16;
            int v=((n<<12)>>sh) + ((s1*f0[fi]+s2*f1[fi]+32)>>6);
            if(v>32767) v=32767; if(v<-32768) v=-32768;
            s2=s1; s1=v; out->pcm[out->len++]=(int16_t)v;
        }
        if(p[1]&1) break;
    }
}

static const Smp *get_sample(int b, int set){
    if(b<0) return NULL; Bank *k=&packs[b]; if(!k->hd||set<0||set>=k->nset) return NULL;
    Smp *c=&k->cache[set]; if(c->pcm) return c;
    const uint8_t *hd=k->hd; uint32_t L=k->hdlen;
    uint32_t sset=le32(hd+0x28), smpl=le32(hd+0x2c), vagi=le32(hd+0x30);
    uint32_t so=le32(hd+sset+16+4*set); if(so==0xffffffffu||sset+so+6>L) return NULL;
    const uint8_t *ss=hd+sset+so; if(ss[3]==0) return NULL;
    int sidx=le16(ss+4);
    if(smpl+16+4*sidx+4>L) return NULL;
    uint32_t mo=le32(hd+smpl+16+4*sidx); if(mo==0xffffffffu||smpl+mo+2>L) return NULL;
    int vidx=le16(hd+smpl+mo);
    if(vagi+16+4*vidx+4>L) return NULL;
    uint32_t vo_=le32(hd+vagi+16+4*vidx); if(vo_==0xffffffffu||vagi+vo_+6>L) return NULL;
    uint32_t boff=le32(hd+vagi+vo_); int rate=le16(hd+vagi+vo_+4);
    if(boff>=k->bdlen) return NULL;
    decode_vag(k->bd,k->bdlen,boff,c); c->rate=rate>0?rate:24000;
    return c;
}

/* program 'prog' of the pack, key 'key' -> sample set, through the program's key splits (Sony HD "Prog" chunk:
   +0 offset of the splits, +4 split count, +5 split size; split: u16 sample set, u8 low key, u8 -, u8 high key) */
static int resolve(int b,int prog,int key){
    Bank *k=&packs[b]; const uint8_t *hd=k->hd; uint32_t L=k->hdlen;
    uint32_t pc=le32(hd+0x24); if(pc+16>L) return -1;
    int np=(int)le32(hd+pc+12)+1; if(prog<0||prog>=np) return -1;
    uint32_t po=le32(hd+pc+16+4*prog); if(po==0xffffffffu||pc+po+6>L) return -1;
    const uint8_t *p=hd+pc+po; uint32_t so=le32(p); int ns=p[4], sz=p[5]; if(sz<6) return -1;
    for(int i=0;i<ns;i++){ const uint8_t *sp=p+so+sz*i; if(sp+sz>hd+L) break;
        if(key>=sp[2] && key<=sp[4]) return le16(sp); }
    return -1;
}
int spu_debug;
/* Character voice packs (Sony HD program 0, one sample set per key from key 12, set 23 unused): request
   9 and up = set (request - 5); the low requests are 0 = KO, 1 = light hit, 2 = second KO, 3 = heavy hit.
   Worked out by ear on SFA2 Gold's Cammy pack (344), which is one of these SFA3 packs. */
static int voice_set(int e){
    if(e==0) return 0; if(e==1) return 2; if(e==2) return 1; if(e==3) return 3;
    if(e<9) return -1;
    int key=e+7; if(key<12||key>37) return -1;
    int set=key-12; if(set>=23) set++;
    return set;
}
void spu_key_on(int port, int effect, int key, int vol, int pan){
    if(port<0||port>=16) return;
    slog("  ps2 bank: port %d prog %d key %d%s",port,effect,key,(audio_arcade && port!=1)?" (muted: arcade mode)":"");
    if(audio_arcade && port!=1) return;     /* arcade sound mode: only the menu sounds come from the PS2 banks */
    common_packs();
    if(port_pack[port]<0){ if(spu_debug) fprintf(stderr,"[se] port %d (no pack) prog %d key %d vol %d pan %d\n",port,effect,key,vol,pan); return; }
    int b=port_pack[port];
    int set = port<2 ? effect : voice_set(effect);
    if(spu_debug) fprintf(stderr,"[se] port %d pack %d prog %d key %d -> set %d vol %d pan %d\n",port,packs[b].id,effect,key,set,vol,pan);
    const Smp *s=get_sample(b,set);
    if(!s||!s->len) return;
    int v=0; for(int i=0;i<NVOICE;i++) if(!vo[i].on){ v=i; break; } else if(vo[i].pos>vo[v].pos) v=i;
    float g=(vol<0?0:vol>127?127:vol)/127.0f;
    float p=(pan<0?0:pan>127?127:pan)/127.0f;               /* 0 = left, 64 = centre, 127 = right */
    vo[v].s=s; vo[v].pos=0; vo[v].step=(double)s->rate/48000.0;
    vo[v].gl=g*(p<0.5f?1.0f:2.0f*(1.0f-p)); vo[v].gr=g*(p>0.5f?1.0f:2.0f*p); vo[v].on=1;
}

void spu_mix(float *out, int n){
    for(int k=0;k<NVOICE;k++){ Voice *v=&vo[k]; if(!v->on) continue;
        for(int i=0;i<n;i++){
            uint32_t ip=(uint32_t)v->pos; if(ip+1>=v->s->len){ v->on=0; break; }
            float t=(float)(v->pos-ip), x=v->s->pcm[ip]+(v->s->pcm[ip+1]-v->s->pcm[ip])*t;
            out[2*i]+=x*v->gl*spu_gain; out[2*i+1]+=x*v->gr*spu_gain; v->pos+=v->step;
        }
    }
}
void spu_reset(void){ memset(vo,0,sizeof vo); }
