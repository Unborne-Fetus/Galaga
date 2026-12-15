#include "galaga_voxel.h"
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
uint8_t galaga_glyph_row(char letter,unsigned y) {
    unsigned code;
    if(y>=8) return 0;
    if(letter>='A' && letter<='Z') code=(unsigned)(letter-'A')+10;
    else if(letter>='0' && letter<='9') code=(unsigned)(letter-'0');
    else if(letter=='.') code=0x2a;
    else if(letter=='!') code=0x2c;
    else if(letter=='%') code=0x29;
    else return 0;
    uint8_t row=0;
    for(unsigned x=0;x<8;++x)
        row|=(uint8_t)((pen(galaga_characters,code,x,y,0)!=0)<<(7-x));
    return row;
}
static void draw_tile(uint32_t *pixels,int width,int height,unsigned code,unsigned color,int sx,int sy,int sprite,int flipx,int flipy) {
    unsigned n=sprite?16:8;
    const uint8_t *data=sprite?galaga_sprites:galaga_characters;
    const uint8_t *lookup=sprite?galaga_sprite_colors:galaga_character_colors;
    code&=sprite?127:255; color&=63;
    for(unsigned y=0;y<n;++y) for(unsigned x=0;x<n;++x) {
        int dx=sx+(int)x,dy=sy+(int)y;
        if((unsigned)dx>=(unsigned)width || (unsigned)dy>=(unsigned)height) continue;
        unsigned p=pen(data,code,flipx?n-1-x:x,flipy?n-1-y:y,sprite);
        unsigned index=lookup[color*4+p]&15;
        if(index!=15) pixels[dy*width+dx]=palette[index+(sprite?0:16)];
    }
}
static void draw_hud(const GalagaFrame *f,uint32_t *pixels);
static void flat_star(int x,int y,uint32_t color,void *user) {
    ((uint32_t *)user)[y*GALAGA_WIDTH+x]=color;
}
void galaga_star_pixels(const GalagaFrame *f, GalagaStarPixel draw, void *user) {
    if(!initialized) initialize();
    if(!(f->stars[5]&1)) return;
    const unsigned phase=f->star_phase%65535u;
    for(unsigned i=0;i<star_count;++i) {
        Star s=stars[i]; unsigned sample=(s.phase+65535-phase)%65535;
        if(sample>=224*256 || (s.set!=(f->stars[3]&1) && s.set!=2+(f->stars[4]&1))) continue;
        draw(223-(int)(sample>>8),(int)(sample&255)+16,star_palette[s.color],user);
    }
}
void galaga_star_seeds(const GalagaFrame *f, GalagaStarPixel draw, void *user) {
    if(!initialized) initialize();
    if(!(f->stars[5]&1)) return;
    for(unsigned i=0;i<star_count;++i) {
        const Star s=stars[i];
        if(s.set==(f->stars[3]&1) || s.set==2+(f->stars[4]&1))
            draw((int)i,(int)s.phase,star_palette[s.color],user);
    }
}
/* The arcade beam is ten rows of six character tiles (ROM d_23A1). */
void galaga_beam_pixels(const GalagaFrame *f,GalagaStarPixel draw,void *user) {
    static const uint8_t glyph[10][6]={
        {0x24,0x4e,0x4f,0x50,0x51,0x24},{0x24,0x52,0x53,0x54,0x55,0x24},
        {0x24,0x56,0x57,0x58,0x59,0x24},{0x24,0x5a,0x5b,0x5c,0x5d,0x24},
        {0x24,0x5e,0x5f,0x60,0x61,0x24},{0x62,0x63,0x64,0x65,0x66,0x67},
        {0x68,0x69,0x6a,0x6b,0x6c,0x6d},{0x6e,0x6f,0x70,0x71,0x72,0x73},
        {0x74,0x75,0x76,0x77,0x78,0x79},{0x7a,0x7b,0x7c,0x7d,0x7e,0x7f}
    };
    if(!f->capture_beam || f->capture_boss>=126) return;
    if(!initialized) initialize();
    const unsigned rows=f->capture_beam/8;
    const unsigned shift=(unsigned)((f->number>>2)&3);
    const int left=(f->positions[f->capture_boss]&~7)-32;
    for(unsigned r=0;r<rows && r<10;++r) for(unsigned c=0;c<6;++c) {
        if(glyph[r][c]==0x24) continue;
        for(unsigned j=0;j<8;++j) for(unsigned i=0;i<8;++i) {
            const unsigned p=pen(galaga_characters,glyph[r][c],i,j,0);
            const unsigned idx=galaga_character_colors[(0x17+(shift?shift:1))*4+p]&15;
            const int xx=left+(int)(c*8+i),yy=176+(int)(r*8+j);
            if(idx!=15 && (palette[16+idx]&0xffffffu) && (unsigned)xx<GALAGA_WIDTH && (unsigned)yy<GALAGA_HEIGHT)
                draw(xx,yy,palette[16+idx],user);
        }
    }
}
void galaga_draw(const GalagaFrame *f,uint32_t pixels[GALAGA_WIDTH*GALAGA_HEIGHT]) {
    if(!initialized) initialize();
    for(unsigned i=0;i<GALAGA_WIDTH*GALAGA_HEIGHT;++i) pixels[i]=0xff000000;
    galaga_star_pixels(f,flat_star,pixels);
    galaga_beam_pixels(f,flat_star,pixels);
    uint32_t sprite[1024];
    for(unsigned i=0;i<128;i+=2) {
        int x,y,w,h;
        if(!galaga_sprite_pixels(f,i,sprite,&x,&y,&w,&h)) continue;
        for(int sy=0;sy<h;++sy) for(int sx=0;sx<w;++sx) {
            if(sprite[sy*w+sx] && (unsigned)(x+sx)<GALAGA_WIDTH && (unsigned)(y+sy)<GALAGA_HEIGHT)
                pixels[(y+sy)*GALAGA_WIDTH+x+sx]=sprite[sy*w+sx];
        }
    }
    for(unsigned i=0;i<f->mobile_rocket_count;++i) {
        int x,y,w,h;
        if(!galaga_mobile_rocket_pixels(&f->mobile_rockets[i],sprite,&x,&y,&w,&h)) continue;
        for(int sy=0;sy<h;++sy) for(int sx=0;sx<w;++sx)
            if(sprite[sy*w+sx] && (unsigned)(x+sx)<GALAGA_WIDTH && (unsigned)(y+sy)<GALAGA_HEIGHT)
                pixels[(y+sy)*GALAGA_WIDTH+x+sx]=sprite[sy*w+sx];
    }
    draw_hud(f,pixels);
}
int galaga_mobile_rocket_pixels(const GalagaMobileRocket *rocket,uint32_t out[1024],int *x,int *y,int *w,int *h) {
    const GalagaFrame tile={.sprites=rocket->code,.positions=rocket->pos,.attributes=rocket->attr};
    return galaga_sprite_pixels(&tile,0,out,x,y,w,h);
}
int galaga_sprite_pixels(const GalagaFrame *f,unsigned i,uint32_t out[1024],int *x,int *y,int *w,int *h) {
    if(i>=128 || (i&1) || (f->attributes[i+1]&2)) return 0;
    if(!initialized) initialize();
    unsigned code=f->sprites[i],color=f->sprites[i+1],flags=f->attributes[i];
    *x=(int)f->positions[i]-16; *y=(int)f->positions[i+1]-40+256*(f->attributes[i+1]&1);
    int wide=(flags&8)!=0,high=(flags&4)!=0,flipx=(flags&2)!=0,flipy=(flags&1)!=0;
    *w=16*(wide+1); *h=16*(high+1);
    if(*x>=GALAGA_WIDTH || *x+*w<=0 || *y>=GALAGA_HEIGHT || *y+*h<=0) return 0;
    memset(out,0,(size_t)(*w)*(size_t)(*h)*sizeof(*out));
    for(int row=0;row<=high;++row) for(int col=0;col<=wide;++col) {
        unsigned tile=code+(wide?2*(1-(col^flipx)):0)+(high?(row^flipy):0);
        draw_tile(out,*w,*h,tile,color,col*16,row*16,1,flipx,flipy);
    }
    return 1;
}
static void draw_hud(const GalagaFrame *f,uint32_t *pixels) {
    for(unsigned i=0;i<1024;++i) {
        unsigned mx=i/32,my=i%32;int x,y;
        if(mx<2) { x=29-(int)my; y=(int)mx+34; }
        else if(mx>=30) { x=29-(int)my; y=(int)mx-30; }
        else { x=29-(int)mx; y=(int)my+2; }
        draw_tile(pixels,GALAGA_WIDTH,GALAGA_HEIGHT,f->tiles[i],f->colors[i],x*8,y*8,0,0,0);
    }
}

void galaga_tile_pixels(const GalagaFrame *f,uint32_t out[GALAGA_WIDTH*GALAGA_HEIGHT]) {
    if(!initialized) initialize();
    memset(out,0,GALAGA_WIDTH*GALAGA_HEIGHT*sizeof(*out));
    draw_hud(f,out);
}
