#include "galaga_media.h"
#include <string.h>

static uint32_t palette[32], star_palette[64];
typedef struct Star { unsigned phase,color,set; } Star;
static Star stars[512];
static unsigned star_count;
static int initialized;

static unsigned channel(unsigned bits,unsigned shift,unsigned count,int pulldown) {
    const double conductance[3]={1.0/1000.0,1.0/470.0,1.0/220.0};
    double on=0,total=pulldown?1.0/1000.0:0;
    for(unsigned n=0;n<count;++n) {
        double c=conductance[n+(3-count)]; total+=c;
        if(bits&(1u<<(shift+n))) on+=c;
    }
    return (unsigned)(255.0*on/total+0.5);
}
static uint32_t rgb(unsigned r,unsigned g,unsigned b) { return 0xff000000u|(r<<16)|(g<<8)|b; }
static void initialize(void) {
    for(unsigned i=0;i<32;++i) { unsigned p=galaga_palette[i];palette[i]=rgb(channel(p,0,3,0),channel(p,3,3,0),channel(p,6,2,0)); }
    for(unsigned i=0;i<64;++i) star_palette[i]=rgb(channel(i,0,2,1),channel(i,2,2,1),channel(i,4,2,0));
    unsigned state=0x7fff;
    for(unsigned i=0;i<65535;++i) {
        if((state&0xfa14)==0x7800 && star_count<512) {
            Star s={i,(~(((state>>5)&7)|((state<<3)&24)|((state<<2)&32)))&63,((state>>9)&2)|((state>>8)&1)};
            stars[star_count++]=s;
        }
        unsigned bit=(state^(state>>3)^(state>>5)^(state>>10))&1;
        state=(state>>1)|(bit<<15);
    }
    initialized=1;
}
static unsigned bit(const uint8_t *bytes,unsigned address) { return (bytes[address>>3]>>(7-(address&7)))&1; }
static unsigned pen(const uint8_t *bytes,unsigned code,unsigned x,unsigned y,int sprite) {
    unsigned n=sprite?16:8, bx=y, by=n-1-x;
    unsigned offset=sprite?(bx>>2)*8+(by&7)+(by>>3)*32:(1-(bx>>2))*8+by;
    unsigned address=(code*(sprite?64:16)+offset)*8+(bx&3);
    return (bit(bytes,address)<<1)|bit(bytes,address+4);
}
static void draw_tile(uint32_t *pixels,unsigned code,unsigned color,int sx,int sy,int sprite,int flipx,int flipy) {
    unsigned n=sprite?16:8;
    const uint8_t *data=sprite?galaga_sprites:galaga_characters;
    const uint8_t *lookup=sprite?galaga_sprite_colors:galaga_character_colors;
    code&=sprite?127:255; color&=63;
    for(unsigned y=0;y<n;++y) for(unsigned x=0;x<n;++x) {
        int dx=sx+(int)x,dy=sy+(int)y;
        if((unsigned)dx>=GALAGA_WIDTH || (unsigned)dy>=GALAGA_HEIGHT) continue;
        unsigned p=pen(data,code,flipx?n-1-x:x,flipy?n-1-y:y,sprite);
        unsigned index=lookup[color*4+p]&15;
        if(index!=15) pixels[dy*GALAGA_WIDTH+dx]=palette[index+(sprite?0:16)];
    }
}
void galaga_draw(const GalagaFrame *f,uint32_t pixels[GALAGA_WIDTH*GALAGA_HEIGHT]) {
    if(!initialized) initialize();
    for(unsigned i=0;i<GALAGA_WIDTH*GALAGA_HEIGHT;++i) pixels[i]=0xff000000;
    if(f->stars[5]&1) {
        unsigned phase=(unsigned)((22*256+f->number)%65535);
        for(unsigned i=0;i<star_count;++i) {
            Star s=stars[i]; unsigned sample=(s.phase+65535-phase)%65535;
            if(sample>=224*256 || (s.set!=(f->stars[3]&1) && s.set!=2+(f->stars[4]&1))) continue;
            unsigned y=(sample&255)+16,x=223-(sample>>8);
            pixels[y*GALAGA_WIDTH+x]=star_palette[s.color];
        }
    }
    for(unsigned i=0;i<128;i+=2) {
        if(f->attributes[i+1]&2) continue;
        unsigned code=f->sprites[i],color=f->sprites[i+1],flags=f->attributes[i];
        int sx=(int)f->positions[i]-16,sy=(int)f->positions[i+1]-40+256*(f->attributes[i+1]&1);
        int wide=(flags&8)!=0,high=(flags&4)!=0,flipx=(flags&2)!=0,flipy=(flags&1)!=0;
        for(int row=0;row<=high;++row) for(int col=0;col<=wide;++col) {
            unsigned tile=code+(wide?2*(1-(col^flipx)):0)+(high?(row^flipy):0);
            draw_tile(pixels,tile,color,sx+col*16,sy+row*16,1,flipx,flipy);
        }
    }
    for(unsigned i=0;i<1024;++i) {
        unsigned mx=i/32,my=i%32;int x,y;
        if(mx<2) { x=29-(int)my; y=(int)mx+34; }
        else if(mx>=30) { x=29-(int)my; y=(int)mx-30; }
        else { x=29-(int)mx; y=(int)my+2; }
        draw_tile(pixels,f->tiles[i],f->colors[i],x*8,y*8,0,0,0);
    }
}
