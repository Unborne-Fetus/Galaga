#include "galaga_voxel.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct { float x,y,z; } Vec;
typedef struct { float x,y,d; } Point;
typedef struct { Vec origin,velocity; uint64_t born; uint32_t color; } Particle;
enum { PARTICLES=1536 };
struct GalagaVoxel {
    uint32_t *rgb;
    float *depth;
    int w,h,view;
    size_t capacity;
    float scale, cx, cy, focal, pilot;
    uint64_t last,blasts;
    unsigned emitted;
    int started;
    Particle debris[PARTICLES];
    uint32_t overlay[GALAGA_WIDTH*GALAGA_HEIGHT];
    GalagaVoxelStats stats;
};
GalagaVoxel *galaga_voxel_create(void) { return calloc(1,sizeof(GalagaVoxel)); }
void galaga_voxel_destroy(GalagaVoxel *v) {
    if(v) { free(v->rgb); free(v->depth); free(v); }
}
GalagaVoxelStats galaga_voxel_stats(const GalagaVoxel *v) { return v->stats; }
static uint32_t hash32(uint32_t x) {
    x^=x>>16; x*=0x7feb352du; x^=x>>15; x*=0x846ca68bu; return x^(x>>16);
}
static float unit(uint32_t x) { return (float)(hash32(x)&0xffffu)/65535.f; }
static uint32_t tint(uint32_t c,unsigned shade) {
    return 0xff000000u|((((c>>16)&255)*shade/255)<<16)|((((c>>8)&255)*shade/255)<<8)|((c&255)*shade/255);
}
static Point project(const GalagaVoxel *v,Vec p) {
    if(v->view==1) {
        float y=p.y-330.f,z=p.z-111.f;
        float d=-.9079594f*y-.4190582f*z;
        if(d<8.f) return (Point){0,0,-1};
        return (Point){v->cx+v->focal*(p.x-v->pilot)/d,v->cy+v->focal*(.4190582f*y-.9079594f*z)/d,1.f/d};
    }
    float x=(p.x-112.f+(v->view==2?0.f:.38f*p.z))*v->scale+v->cx;
    float y=(p.y-144.f+(v->view==2?0.f:-.28f*p.z))*v->scale+v->cy;
    return (Point){x,y,170.f+p.z};
}
static float edge(Point a,Point b,float x,float y) { return (b.x-a.x)*(y-a.y)-(b.y-a.y)*(x-a.x); }
static void tri(GalagaVoxel *v,Point a,Point b,Point c,uint32_t color) {
    float area=edge(a,b,c.x,c.y);
    if(area<=.00001f || a.d<=0 || b.d<=0 || c.d<=0) return;
    int x0=(int)fmaxf(0.f,ceilf(fminf(a.x,fminf(b.x,c.x))-.5f));
    int x1=(int)fminf(v->w-1,floorf(fmaxf(a.x,fmaxf(b.x,c.x))-.5f));
    int y0=(int)fmaxf(0.f,ceilf(fminf(a.y,fminf(b.y,c.y))-.5f));
    int y1=(int)fminf(v->h-1,floorf(fmaxf(a.y,fmaxf(b.y,c.y))-.5f));
    float recip=1.f/area;
    for(int y=y0;y<=y1;++y) for(int x=x0;x<=x1;++x) {
        float e0=edge(b,c,x+.5f,y+.5f),e1=edge(c,a,x+.5f,y+.5f),e2=edge(a,b,x+.5f,y+.5f);
        if(e0<-.0001f || e1<-.0001f || e2<-.0001f) continue;
        float d=(e0*a.d+e1*b.d+e2*c.d)*recip;
        size_t i=(size_t)y*v->w+x;
        if(d>v->depth[i]) { v->depth[i]=d; v->rgb[i]=color; }
    }
}
enum { TOP=1, BOTTOM=2, LEFT=4, RIGHT=8, FRONT=16, BACK=32, ALL=63 };
static void box(GalagaVoxel *v,float x,float y,float z,float w,float h,float depth,uint32_t color,unsigned faces) {
    static const unsigned index[6][4]={{4,5,6,7},{3,2,1,0},{0,4,7,3},{1,2,6,5},{0,1,5,4},{3,7,6,2}};
    static const unsigned light[6]={255,122,134,188,153,207};
    Point p[8];
    for(unsigned i=0;i<8;++i) {
        unsigned corner=i&3;
        p[i]=project(v,(Vec){x+((corner==1 || corner==2)?w:0),y+((corner>=2)?h:0),z-((i<4)?depth:0)});
    }
    for(unsigned k=0;k<6;++k) if(faces&(1u<<k)) {
        const unsigned *q=index[k]; uint32_t c=tint(color,light[k]);
        tri(v,p[q[0]],p[q[1]],p[q[2]],c);
        tri(v,p[q[0]],p[q[2]],p[q[3]],c);
    }
}
static unsigned mask(const uint32_t *p,int x,int y,int w,int h) {
    return TOP|BOTTOM|((x==0 || !p[y*w+x-1])?LEFT:0)|
        ((x+1==w || !p[y*w+x+1])?RIGHT:0)|
        ((y==0 || !p[(y-1)*w+x])?FRONT:0)|((y+1==h || !p[(y+1)*w+x])?BACK:0);
}
static void pixel_layer(GalagaVoxel *v,const uint32_t *p,int x,int y,int w,int h) {
    for(int iy=0;iy<h;++iy) for(int ix=0;ix<w;++ix) {
        uint32_t c=p[iy*w+ix];
        if(!c || (unsigned)(x+ix)>=GALAGA_WIDTH || (unsigned)(y+iy)>=GALAGA_HEIGHT) continue;
        box(v,(float)(x+ix),(float)(y+iy),0.f,1.f,1.f,1.f,c,mask(p,ix,iy,w,h));
    }
}
void galaga_voxel_step(GalagaVoxel *v,const GalagaFrame *f) {
    if(v->started && v->last==f->number) return;
    if(v->started && f->number<v->last) { v->emitted=0; v->blasts=0; }
    v->started=1; v->last=f->number;
    uint64_t new_blasts=f->blast_mask&~v->blasts;
    v->blasts=f->blast_mask;
    for(unsigned slot=0;slot<128 && new_blasts;slot+=2) {
        uint64_t bit=UINT64_C(1)<<(slot/2);
        if(!(new_blasts&bit)) continue;
        new_blasts&=~bit;
        uint32_t sprite[1024]; int x,y,w,h;
        if(!galaga_sprite_pixels(f,slot,sprite,&x,&y,&w,&h)) continue;
        static const uint32_t sparks[]={0xfffff6ae,0xffffb046,0xffff6233,0xffef3453,0xff8be2ff};
        for(unsigned i=0;i<40;++i) {
            uint32_t seed=hash32((uint32_t)f->number^(slot*131u)^(i*6703u));
            float vz=2.f*(i+.5f)/40.f-1.f;
            float angle=i*2.39996323f+unit(seed)*.23f;
            float side=sqrtf(1.f-vz*vz),speed=.48f+unit(seed+2u)*1.7f;
            Particle p={{x+w*.5f,y+h*.5f,0.f},
                {cosf(angle)*side*speed,sinf(angle)*side*speed,vz*speed},
                f->number,sparks[seed%5]};
            v->debris[(v->emitted++)%PARTICLES]=p;
        }
    }
}
static void voxel_star(int x,int y,uint32_t color,void *user) {
    GalagaVoxel *v=user;
    float z=v->view==1?-7.f:-.6f;
    box(v,(float)x,(float)y,z,1.f,1.f,1.f,color,ALL);
}
static void starfield(GalagaVoxel *v,const GalagaFrame *f) {
    float span=fmaxf(224.f,v->w/v->scale);
    galaga_star_pixels(f,voxel_star,v);
    for(unsigned i=0;i<330;++i) {
        float x=112.f+(unit(i*13u+919u)-.5f)*(v->view==1?900.f:span);
        float y=fmodf(unit(i*13u+920u)*370.f+f->number*(.05f+.11f*unit(i+11u)),370.f)-65.f;
        float z=-8.f-67.f*unit(i*13u+921u);
        if(v->view==1) {
            y-=83.f;
            z+=192.f*unit(i*13u+922u);
            if(y>125.f && z>90.f) y-=72.f;
        } else if(x>=-1.f && x<=225.f) continue;
        uint32_t c=(i%6==0)?0xff6988ad:(i%7==0)?0xff986c88:(i%3==0)?0xff4e626b:0xff415674;
        box(v,x,y,z,1.f,1.f,1.f,c,ALL);
    }
}
static void console(GalagaVoxel *v) {
    float old=v->scale, old_w=v->cx;
    v->scale=fminf(v->w/224.f,v->h/288.f);
    v->cx=v->w*.5f;
    float edge_x=(float)v->w/v->scale*.5f+1.f;
    float length=edge_x-49.f;
    v->view=0;
    // Stepped dashboard volume: mirrored structural ribs, inset electronics and status lamps.
    for(int side=0;side<2;++side) {
        float x=side?161.f:112.f-edge_x;
        box(v,x,263.f,1.f,length,28.f,4.f,0xff101d31,ALL);
        float console_x=side?168.f:16.f;
        box(v,console_x,264.f,3.f,40.f,15.f,3.f,0xff31465a,ALL);
        box(v,console_x+2.f,266.f,4.f,36.f,9.f,1.f,0xff070f22,ALL);
        for(int j=0;j<9;++j) {
            float bar=(float)((19*j+11*(int)v->pilot+7*side)%6+1);
            box(v,console_x+4.f+j*3.5f,274.f-bar,5.f,1.4f,bar,1.f,j>6?0xffff943c:0xff54b7ad,ALL);
        }
        // Raised outer canopy supports. They frame the flight lane without blocking it.
        for(int j=0;j<30;++j) {
            float px=side?221.f+j*2.1f:3.f-(j+1)*2.1f;
            float py=261.f-j*.98f;
            box(v,px,py,3.f,2.2f,3.f,2.f,0xff344b69,ALL);
            box(v,px,py,3.6f,2.2f,1.f,1.f,0xff7197ad,ALL);
            box(v,px,py+2.9f,2.f,2.2f,261.f-py,1.f,0xff142033,ALL);
        }
        box(v,x,261.f,2.f,length,1.f,1.f,0xff4e6b84,ALL);
        for(int i=0;i<12;++i) {
            float px=side?161.f+i*1.5f:63.f-(i+1)*1.5f;
            box(v,px,262.f-i*.86f,1.f,1.5f,27.f,3.f,i%4==0?0xff293d57:0xff1b2a42,ALL);
            box(v,px,261.f-i*.86f,2.f,1.5f,1.f,1.f,0xff63849a,ALL);
        }
        for(int i=0;i<8;++i) {
            float px=side?167.f+i*3.5f:55.f-i*3.5f;
            box(v,px,281.f,3.f,2.f,2.f,1.f,i%3==0?0xffffa355:0xff51a8ac,ALL);
        }
    }
    box(v,66.f,280.f,1.f,92.f,12.f,3.f,0xff15243b,ALL);
    box(v,93.f,276.f,2.f,38.f,1.f,1.f,0xff3d697c,ALL);
    v->scale=old; v->cx=old_w;
}
static void render_particles(GalagaVoxel *v,uint64_t frame) {
    unsigned count=v->emitted<PARTICLES?v->emitted:PARTICLES;
    for(unsigned i=0;i<count;++i) {
        const Particle *p=&v->debris[i];
        uint64_t age=frame-p->born;
        if(age>=28) continue;
        float t=(float)age;
        Vec a={p->origin.x+p->velocity.x*t,p->origin.y+p->velocity.y*t,p->origin.z+p->velocity.z*t};
        if(!v->stats.particles || a.z<v->stats.particle_min_z) v->stats.particle_min_z=a.z;
        if(!v->stats.particles || a.z>v->stats.particle_max_z) v->stats.particle_max_z=a.z;
        ++v->stats.particles;
        box(v,a.x,a.y,a.z,1.f,1.f,1.f,tint(p->color,(unsigned)(255.f-t*7.f)),ALL);
    }
}
int galaga_voxel_render(GalagaVoxel *v,const GalagaFrame *f,int cockpit,int w,int h,const uint32_t **pixels) {
    if(!v || !pixels || w<1 || h<1 || w>2048 || h>768) return 0;
    size_t n=(size_t)w*h;
    if(n>v->capacity) {
        uint32_t *rgb=malloc(n*sizeof(*rgb)); float *d=malloc(n*sizeof(*d));
        if(!d || !rgb) { free(d); free(rgb); return 0; }
        free(v->rgb); free(v->depth); v->rgb=rgb; v->depth=d; v->capacity=n;
    }
    v->w=w;v->h=h;v->scale=fminf(w/(float)GALAGA_WIDTH,h/(float)GALAGA_HEIGHT);
    v->cx=w*.5f;v->cy=h*.5f;v->focal=fminf(h*1.19f,w*1.31f);
    unsigned ship=f->positions[0x62];
    int pilot=cockpit && f->stage && f->game_state==3;
    v->pilot=ship>=16 && ship<=238?ship-8.f:112.f;
    v->view=pilot;
    memset(&v->stats,0,sizeof(v->stats));
    memset(v->depth,0,n*sizeof(*v->depth));
    for(size_t i=0;i<n;++i) v->rgb[i]=0xff030611;
    starfield(v,f);
    uint32_t sprite[1024];
    for(unsigned i=0;i<128;i+=2) {
        int x,y,sw,sh;
        if(pilot && i==0x62 && !(f->blast_mask&(UINT64_C(1)<<(i/2)))) continue;
        if(!galaga_sprite_pixels(f,i,sprite,&x,&y,&sw,&sh)) continue;
        for(int j=0;j<sw*sh;++j) if(sprite[j]) {
            if(i>=0x68 && i<=0x76) ++v->stats.enemy_shot_pixels;
            if(i==0x64 || i==0x66) ++v->stats.player_shot_pixels;
        }
        ++v->stats.actors;
        pixel_layer(v,sprite,x,y,sw,sh);
    }
    render_particles(v,f->number);
    if(pilot) {
        // Bracket the flight lane ahead without changing the projectile or collision plane.
        for(int side=-1;side<=1;side+=2) {
            float x=v->pilot+side*5.f;
            for(int j=0;j<3;++j) box(v,x,112.f+j,1.f,1.f,1.f,1.f,0xff458e91,ALL);
            box(v,x-side,113.f,1.f,1.f,1.f,1.f,0xff458e91,ALL);
        }
    }
    // The cabinet's text and life icons stay readable in both modes.
    memset(v->depth,0,n*sizeof(*v->depth));
    if(pilot) console(v);
    memset(v->depth,0,n*sizeof(*v->depth));
    v->view=2;
    galaga_tile_pixels(f,v->overlay);
    for(size_t i=0;i<GALAGA_WIDTH*GALAGA_HEIGHT;++i) if(v->overlay[i]) ++v->stats.hud_pixels;
    pixel_layer(v,v->overlay,0,0,GALAGA_WIDTH,GALAGA_HEIGHT);
    *pixels=v->rgb;
    return 1;
}
