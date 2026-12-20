#include "galaga_voxel.h"
#include "../recovered/capture.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct { float x,y,z; } Vec;
typedef struct { float x,y,d; } Point;
typedef struct { Vec origin,velocity; uint64_t born; uint32_t color; } Particle;
enum { DEATH_WASH_FRAMES=32 };
enum { PARTICLES=2048, DEBRIS_AGE=49, DEBRIS_COUNT=58, SHOT_SLOTS=10, TAIL_POINTS=10 };
typedef struct { float x,y; } StreakPoint;
typedef struct { uint32_t offset,color; } HudPixel;
typedef struct { StreakPoint points[TAIL_POINTS]; unsigned used; int wide; } Streak;
enum { ARCADE, COCKPIT, HUD, COCKPIT_ACTOR, ARCADE_ACTOR, COCKPIT_HULL };
static const float COCKPIT_EYE_Y=430.f, COCKPIT_EYE_Z=70.f;
typedef struct { float x,y,vx,bank,pitch,turn,idle_blend; int tracked; } Motion;
struct GalagaVoxel {
    uint32_t *rgb;
    float *depth;
    int w,h,view;
    size_t capacity;
    Motion motion[64];
    Streak streaks[SHOT_SLOTS];
    float pivot_x,pivot_y,cos_bank,sin_bank,cos_pitch,sin_pitch,cos_turn,sin_turn;
    float scale, cx, cy, focal, pilot, aim, camera_x, actor_y, actor_z;
    float wing_lift;
    unsigned last_player, last_game_state;
    uint64_t last,blasts;
    unsigned emitted;
    int started, last_pilot, death_wash, reduce_effects;
    uint64_t death_frame;
    Particle debris[PARTICLES];
    uint32_t overlay[GALAGA_WIDTH*GALAGA_HEIGHT];
    HudPixel *hud_pixels;
    size_t hud_used,hud_sparse_capacity;
    int hud_w,hud_h,hud_pilot;
    unsigned hud_visual_pixels;
    uint8_t hud_tiles[1024],hud_colors[1024];
    GalagaVoxelStats stats;
};
GalagaVoxel *galaga_voxel_create(void) { return calloc(1,sizeof(GalagaVoxel)); }
void galaga_voxel_destroy(GalagaVoxel *v) {
    if(v) { free(v->rgb); free(v->depth); free(v->hud_pixels); free(v); }
}
void galaga_voxel_set_reduced_effects(GalagaVoxel *v,int reduce) { if(v)v->reduce_effects=!!reduce; }
GalagaVoxelStats galaga_voxel_stats(const GalagaVoxel *v) { return v->stats; }
static uint32_t hash32(uint32_t x) {
    x^=x>>16; x*=0x7feb352du; x^=x>>15; x*=0x846ca68bu; return x^(x>>16);
}
static float unit(uint32_t x) { return (float)(hash32(x)&0xffffu)/65535.f; }
static uint32_t tint(uint32_t c,unsigned shade) {
    return 0xff000000u|((((c>>16)&255)*shade/255)<<16)|((((c>>8)&255)*shade/255)<<8)|((c&255)*shade/255);
}
/* Preserve readable rows in a level camera by staging arcade lanes at
   different heights. This is a projection only, not a collision change. */
static uint32_t lift_color(uint32_t color,unsigned amount) {
    const unsigned r=(color>>16)&255,g=(color>>8)&255,b=color&255;
    return 0xff000000u|((r+(255-r)*amount/255)<<16)|((g+(255-g)*amount/255)<<8)|(b+(255-b)*amount/255);
}
static float lane_height(float y) {
    float spacing=.0019f*(130.f-y)+.00102f*(80.f-fmaxf(20.f,fminf(132.f,y)));
    return COCKPIT_EYE_Z+fminf(.225f,spacing)*(COCKPIT_EYE_Y-y);
}
/* The cockpit projects every board row at a different elevation. Reverse
   that same monotone surface; pointer coordinates are normalized canvas UV. */
int galaga_voxel_pointer_field(const GalagaVoxel *v,float u,float t,unsigned *x,unsigned *y) {
    if(!v||!x||!y||!v->w||!v->h||v->focal<=0.f||!(u>=0.f&&u<=1.f&&t>=0.f&&t<=1.f))return 0;
    const float sx=u*v->w,sy=t*v->h,cy=v->h*.44f;
    float lo=0.f,hi=253.f;
    for(unsigned i=0;i<16;++i) {
        const float mid=(lo+hi)*.5f,d=COCKPIT_EYE_Y-mid;
        const float projected=cy+(COCKPIT_EYE_Z-lane_height(mid))*v->focal/d;
        if(projected<sy)lo=mid;else hi=mid;
    }
    const float row=(lo+hi)*.5f;
    const float col=v->pilot+(sx-v->w*.5f)*(COCKPIT_EYE_Y-row)/v->focal;
    // Arcade sprite registers store the center with an 8/32-pixel offset.
    *x=(unsigned)lroundf(fminf(238.f,fmaxf(2.f,col+8.f)));
    *y=(unsigned)lroundf(row+32.f);
    return 1;
}
static Vec pivot_ship(const GalagaVoxel *v,Vec p) {
    float x=p.x-v->pivot_x,y=p.y-v->pivot_y,z=p.z;
    float bx=x*v->cos_bank+z*v->sin_bank,bz=z*v->cos_bank-x*v->sin_bank;
    float py=y*v->cos_pitch-bz*v->sin_pitch,pz=y*v->sin_pitch+bz*v->cos_pitch;
    return (Vec){v->pivot_x+bx*v->cos_turn-py*v->sin_turn,
        v->pivot_y+bx*v->sin_turn+py*v->cos_turn,pz};
}
static Point project(const GalagaVoxel *v,Vec p) {
    if(v->view==COCKPIT_HULL && v->wing_lift!=0.f) {
        /* Shared vertices get identical offsets, and the core around the
           wing roots stays rigid. No animation value enters the game core. */
        const float span=fmaxf(0.f,fminf(1.f,(fabsf(p.x-v->pivot_x)-2.7f)/5.5f));
        const float weight=span*span*(3.f-2.f*span);
        p.z+=v->wing_lift*weight;
    }
    if(v->view==COCKPIT_ACTOR || v->view==ARCADE_ACTOR || v->view==COCKPIT_HULL) p=pivot_ship(v,p);
    if(v->view==COCKPIT || v->view==COCKPIT_ACTOR || v->view==COCKPIT_HULL) {
        if(v->view==COCKPIT_ACTOR) {
            // Turn the entire cube mesh ninety degrees: face is upright, depth remains 1 voxel.
            p=(Vec){p.x,v->actor_y+p.z,v->actor_z-(p.y-v->actor_y)};
        } else if(v->view==COCKPIT_HULL) p.z+=v->actor_z;
        float d=COCKPIT_EYE_Y-p.y;
        if(d<8.f) return (Point){0,0,-1};
        float sx=v->focal*(p.x-v->pilot)/d,sy=v->focal*(COCKPIT_EYE_Z-p.z)/d;
        return (Point){v->cx+sx,v->cy+sy,1.f/d};
    }
    // The HUD's front pixel grid stays crisp while the unit cube sides are visible.
    float x=(p.x-112.f+(v->view==HUD?-.88f:.38f)*p.z)*v->scale+v->cx;
    float y=(p.y-144.f+(v->view==HUD?-.69f:-.28f)*p.z)*v->scale+v->cy;
    return (Point){x,y,170.f+p.z};
}
static float edge(Point a,Point b,float x,float y) { return (b.x-a.x)*(y-a.y)-(b.y-a.y)*(x-a.x); }
static void tri(GalagaVoxel *v,Point a,Point b,Point c,uint32_t color) {
    float area=edge(a,b,c.x,c.y);
    if(area<=.00001f || a.d<=0 || b.d<=0 || c.d<=0) return;
    // Projection produces finite coordinates. Reject offscreen/empty
    // subpixel faces before dividing or shading.
    const float ax=a.x<b.x?a.x:b.x, ay=a.y<b.y?a.y:b.y;
    const float bx=a.x>b.x?a.x:b.x, by=a.y>b.y?a.y:b.y;
    const float left=(ax<c.x?ax:c.x)-.5f, top=(ay<c.y?ay:c.y)-.5f;
    const float right=(bx>c.x?bx:c.x)-.5f, bottom=(by>c.y?by:c.y)-.5f;
    if(right<0.f || bottom<0.f || left>v->w-1 || top>v->h-1) return;
    const int x0=left<=0.f?0:(int)ceilf(left);
    const int x1=right>=v->w-1?v->w-1:(int)floorf(right);
    const int y0=top<=0.f?0:(int)ceilf(top);
    const int y1=bottom>=v->h-1?v->h-1:(int)floorf(bottom);
    if(x0>x1 || y0>y1) return;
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
    static const unsigned corner_mask[6]={0xf0,0x0f,0x99,0x66,0x33,0xcc};
    unsigned needed=0;
    for(unsigned k=0;k<6;++k) if(faces&(1u<<k)) needed|=corner_mask[k];
    for(unsigned i=0;i<8;++i) if(needed&(1u<<i)) {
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
static void set_pose(GalagaVoxel *v,const Motion *m,float x,float y) {
    v->pivot_x=x;v->pivot_y=y;
    v->cos_bank=cosf(m->bank);v->sin_bank=sinf(m->bank);
    v->cos_pitch=cosf(m->pitch);v->sin_pitch=sinf(m->pitch);
    v->cos_turn=cosf(m->turn);v->sin_turn=sinf(m->turn);
}
static void motion_step(GalagaVoxel *v,const GalagaFrame *f) {
    for(unsigned i=0;i<64;++i) {
        Motion *m=&v->motion[i];
        if(!(f->ship_mask&(UINT64_C(1)<<i)) || (f->attributes[2*i+1]&2)) {
            memset(m,0,sizeof(*m)); continue;
        }
        float x=(float)f->positions[2*i];
        float y=f->positions[2*i+1]+256.f*(f->attributes[2*i+1]&1);
        float vx=m->tracked?x-m->x:0.f,vy=m->tracked?y-m->y:0.f;
        if(fabsf(vx)>14.f || fabsf(vy)>14.f) { m->bank=m->pitch=m->turn=0.f; vx=vy=0.f; }
        float turn=vx-m->vx;
        m->bank+=.29f*(fmaxf(-.63f,fminf(.63f,vx*.25f+turn*.11f))-m->bank);
        m->pitch+=.22f*(fmaxf(-.34f,fminf(.34f,vy*.084f))-m->pitch);
        m->turn+=.25f*(fmaxf(-.20f,fminf(.20f,vx*.055f))-m->turn);
        const float idle=(f->game_state==GALAGA_PLAYING && (f->formation_idle_mask&(UINT64_C(1)<<i)))?1.f:0.f;
        m->idle_blend+=.25f*(idle-m->idle_blend);
        if(fabsf(idle-m->idle_blend)<.008f) m->idle_blend=idle;
        m->x=x;m->y=y;m->vx=vx;m->tracked=1;
    }
}
static void pixel_layer(GalagaVoxel *v,const uint32_t *p,int x,int y,int w,int h) {
    for(int iy=0;iy<h;++iy) for(int ix=0;ix<w;++ix) {
        uint32_t c=p[iy*w+ix];
        if(!c || (unsigned)(x+ix)>=GALAGA_WIDTH || (unsigned)(y+iy)>=GALAGA_HEIGHT) continue;
        box(v,(float)(x+ix),(float)(y+iy),0.f,1.f,1.f,1.f,c,mask(p,ix,iy,w,h));
    }
}
/* The original opaque texels become the top footprint and materials of a
   shallow body. The shape of the raised parts is derived from the same art:
   narrow fins stay one voxel thick, broad wing panels thicken, and the
   center of the sprite becomes the deepest part of the hull. */
static int hull_ink(const uint32_t *p,int x,int y,int w,int h) {
    return (unsigned)x<(unsigned)w && (unsigned)y<(unsigned)h && (p[y*w+x]&0xffffffu)!=0;
}
static void ship_hull(GalagaVoxel *v,const uint32_t *p,int x,int y,int w,int h) {
    signed char high[1024],low[1024];
    int xmin=w,xmax=-1,ymin=h,ymax=-1;
    for(int iy=0;iy<h;++iy) for(int ix=0;ix<w;++ix) if(hull_ink(p,ix,iy,w,h)) {
        if(ix<xmin) xmin=ix;
        if(ix>xmax) xmax=ix;
        if(iy<ymin) ymin=iy;
        if(iy>ymax) ymax=iy;
    }
    if(xmax<0) { pixel_layer(v,p,x,y,w,h);return; }
    float midx=(xmin+xmax)*.5f,midy=(ymin+ymax)*.5f;
    float radius_x=fmaxf(2.f,(xmax-xmin+1)*.5f),radius_y=fmaxf(2.f,(ymax-ymin+1)*.5f);
    for(int iy=0;iy<h;++iy) for(int ix=0;ix<w;++ix) {
        int j=iy*w+ix;
        high[j]=0;low[j]=1;
        if(!hull_ink(p,ix,iy,w,h)) continue;
        unsigned support=hull_ink(p,ix-1,iy,w,h)+hull_ink(p,ix+1,iy,w,h)+
                         hull_ink(p,ix,iy-1,w,h)+hull_ink(p,ix,iy+1,w,h);
        float nx=fabsf(ix-midx)/radius_x,ny=fabsf(iy-midy)/radius_y;
        int core=nx<.39f && ny<.85f;
        high[j]=(signed char)(core?(support>=3?4:3):(support>=3?2:1));
        low[j]=(signed char)(core?-2:(support>=3?-1:0));
    }
    for(int iy=0;iy<h;++iy) for(int ix=0;ix<w;++ix) {
        int j=iy*w+ix;
        if(!p[j] || (unsigned)(x+ix)>=GALAGA_WIDTH || (unsigned)(y+iy)>=GALAGA_HEIGHT) continue;
        if(high[j]<low[j]) {
            // Match a genuinely black texel too, without making it a raised hull block.
            box(v,(float)(x+ix),(float)(y+iy),0.f,1.f,1.f,1.f,p[j],TOP);
            continue;
        }
        int n[4]={ix?j-1:-1,ix+1<w?j+1:-1,iy?j-w:-1,iy+1<h?j+w:-1};
        unsigned side[4]={LEFT,RIGHT,FRONT,BACK};
        for(int z=low[j];z<=high[j];++z) {
            unsigned faces=(z==high[j]?TOP:0)|(z==low[j]?BOTTOM:0);
            for(int k=0;k<4;++k) if(n[k]<0 || z<low[n[k]] || z>high[n[k]]) faces|=side[k];
            if(faces) box(v,(float)(x+ix),(float)(y+iy),(float)z,1.f,1.f,1.f,p[j],faces);
        }
    }
}
/* Readable zero-pitch silhouettes for the original three enemy families.
   Each symbol selects an actual material from that enemy's arcade frame.
   Depth, taper and wing pose are modeled along the flight axis, not
   painted onto a camera-facing card. The overhead arcade path is unchanged. */
enum { ALIEN_BOSS, ALIEN_BUTTERFLY, ALIEN_BEE, ALIEN_SCOUT, ALIEN_DART, ALIEN_GLIDER, ALIEN_PROFILE_W=17, ALIEN_PROFILE_H=13, ALIEN_DEPTH=14 };
static const char *const fronts[6][ALIEN_PROFILE_H]={
    {".P.............P.",".PS.....S.....SP.",".SSS...SOS...SSS.","..SSS.SSOSSSSSS..","..SSSSSHHHSSSSS..","...SSSHHSHHSSS...","...SSSHSPSHSSS...","..SSSSSHHHSSSSS..","..OSSSSHHHSSSO...","...OSS..O..SSO...","....SS..O..SS....",".....S.....S.....","................."},
    {"..P...........P..","..SO.........OS..","..SS....P....SS..","..SS...HOH...SS..","..SSS.HOHOH.SSS..","...SSSHHHHHSSS...","...OSSOPPPOSSO...","..SSSSSPPPSSSSS..","..SSSSSPHPSSSSS..","...S..OPPPO..S...",".......PPP.......","......P...P......","................."},
    {"......P...P......",".....PO...OP.....","..S...HHOHH...S..",".SS..HHPHPHH..SS.",".SSSSHHHHHHHSSSS.",".SSSSOHHOHHOSSSS.","..SSSSOHHHOSSSS..","....SSOOOOOSS....",".....S.HHH.S.....",".......OOO.......","........O........",".................","................."}
,
    {"........P........",".......PHP.......","..S....HHH....S..","..SS..SOHOS..SS..","..SSSSSSOSSSSSS..","..SOOSSSOSSSOOS..","...SSSSOOSSSSS...", ".....SSSHSSS.....",".......SHS.......","........H........",".................",".................","................."},
    {"..S...........S..","..PS.........SP..","...SP...H...PS...","...SSS.HOH.SSS...","....SSSHHHSSS....","...OSSSOOOSSSO...","..SSSSSOHOSSSSS..","..SSSSSPHPSSSSS..",".......PPP.......",".......S.S.......",".................",".................","................."},
    {"........P........",".......PHP.......",".......HHH.......","....SSSOHOSSS....","..SSHHSSOSSHHSS..","..SOOSSSOSSSOOS..",".SSSSSSOOOSSSSSS.",".SSSSSSSHSSSSSSS.","...SSSSSHSSSSS...","......SSPSS......",".......S.S.......",".................","................."}
};
static uint32_t original_material(const uint32_t *p,int n,uint32_t target) {
    int best=2147483647;
    uint32_t picked=target;
    for(int i=0;i<n;++i) if(p[i]&0xffffffu) {
        int r=(int)((p[i]>>16)&255)-(int)((target>>16)&255);
        int g=(int)((p[i]>>8)&255)-(int)((target>>8)&255);
        int b=(int)(p[i]&255)-(int)(target&255);
        int e=r*r+g*g+b*b;
        if(e<best) {best=e;picked=p[i];}
    }
    return picked;
}
typedef struct { uint8_t ix,d,z,w,h,face,ink,shading; } HullStrip;
enum { HULL_STRIPS=3072, HULL_DEPTH=ALIEN_DEPTH, HULL_Z=ALIEN_PROFILE_H+4, HULL_X=ALIEN_PROFILE_W+2 };
typedef struct { unsigned count; HullStrip strips[HULL_STRIPS]; } HullMesh;
static HullMesh hull_meshes[6][2];

static void bake_hull(HullMesh *mesh,unsigned type,unsigned code) {
    uint8_t cells[ALIEN_DEPTH][ALIEN_PROFILE_H+4][ALIEN_PROFILE_W+2]={{{0}}};
    for(int row=0;row<ALIEN_PROFILE_H;++row) for(int col=1;col<ALIEN_PROFILE_W-1;++col) {
        char feature=fronts[type][row][col];
        if(feature!='S' && feature!='H' && feature!='O' && feature!='P') continue;
        int from,to;
        int span=abs(col-8),throat=span<4;
        if(throat) {
            from=1+(row<3);
            to=12-(row<3?2:row>10?3:0);
            if(feature=='P'||feature=='O') to+=1;
        } else {
            // Swept-back tips and tapered wing roots, not a rectangle extrusion.
            from=2+(span>6);
            to=10-span/3-(row<3);
        }
        unsigned material=feature=='S'?1:feature=='H'?2:feature=='O'?3:4;
        int lift=span>4 && feature=='S' && (code&1)?1:0;
        int vz=ALIEN_PROFILE_H+1-row+lift;
        for(int d=from;d<=to;++d)
            cells[d][vz][col+1]=(uint8_t)material;
    }
    // Recessed chin/wing channels separate the profile into three actual volumes.
    // Highlights use the hull's own sprite colors; only bevels get extra light.
    static const int spars[6]={3,2,4,2,3,2};
    for(int d=5;d<12;++d) for(int sign=-1;sign<=1;sign+=2) {
        const int tooth=9+sign*(4+(d>=9));
        if(type==ALIEN_BOSS) {
            if(d>=8) cells[d][7][tooth]=0;
            if(d<=10 && cells[d][9][tooth]) cells[d][9][tooth]=(uint8_t)spars[type];
        } else if(type==ALIEN_BUTTERFLY) {
            if(d>=8 && cells[d][6][tooth]) cells[d][6][tooth]=(uint8_t)spars[type];
            if(d>=9) cells[d][7][tooth]=0;
        } else if(cells[d][9][tooth]) cells[d][9][tooth]=(uint8_t)spars[type];
    }
    uint8_t exposed[HULL_DEPTH][HULL_Z][HULL_X]={{{0}}};
    uint8_t shading[HULL_DEPTH][HULL_Z][HULL_X]={{{0}}};
    for(int d=1;d<ALIEN_DEPTH;++d) for(int z=1;z<HULL_Z-1;++z) for(int x=1;x<HULL_X-1;++x) {
        if(!cells[d][z][x]) continue;
        unsigned f=0;
        if(!cells[d][z+1][x]) f|=TOP;
        if(!cells[d][z-1][x]) f|=BOTTOM;
        if(!cells[d][z][x-1]) f|=LEFT;
        if(!cells[d][z][x+1]) f|=RIGHT;
        if(!cells[d-1][z][x]) f|=FRONT;
        if(d==HULL_DEPTH-1 || !cells[d+1][z][x]) f|=BACK;
        exposed[d][z][x]=(uint8_t)f;
        shading[d][z][x]=(uint8_t)((f&TOP && f&(LEFT|RIGHT|BACK)?1:0)|(f&BOTTOM && z<8?2:0));
    }
    /* Merge coplanar runs with the same material. This draws the same unit
       faces but avoids recalculating each voxel's transforms every frame. */
    for(int d=1;d<HULL_DEPTH;++d) for(int z=1;z<HULL_Z-1;++z) for(int x=1;x<HULL_X-1;++x) {
        unsigned bits=exposed[d][z][x], ink=cells[d][z][x],tone=shading[d][z][x];
        for(unsigned face=TOP;face<=BACK;face<<=1) if(bits&face) {
            const int along_d=(face==LEFT || face==RIGHT);
            int run=1;
            for(;;++run) {
                const int xx=x+(along_d?0:run),dd=d+(along_d?run:0);
                if(xx>=HULL_X-1 || dd>=HULL_DEPTH || !(exposed[dd][z][xx]&face) ||
                   cells[dd][z][xx]!=ink || shading[dd][z][xx]!=tone) break;
                exposed[dd][z][xx]&=(uint8_t)~face;
            }
            if(mesh->count<HULL_STRIPS)
                mesh->strips[mesh->count++]=(HullStrip){(uint8_t)x,(uint8_t)d,(uint8_t)z,
                    (uint8_t)(along_d?1:run),(uint8_t)(along_d?run:1),(uint8_t)face,(uint8_t)ink,(uint8_t)tone};
        }
    }
}
static void alien_hull(GalagaVoxel *v,const uint32_t *p,int w,int h,unsigned palette,unsigned code) {
    const unsigned type=palette<=1?ALIEN_BOSS:palette==2?ALIEN_BUTTERFLY:palette==3?ALIEN_BEE:palette-1;
    static const uint32_t target[7][4]={
        {0xff0097ae,0xffffff00,0xffde4700,0xff0097ae},
        {0xff0068ff,0xffffff00,0xffde4700,0xff0068ff},
        {0xffff0000,0xffdedeff,0xff0068ff,0xff0068ff},
        {0xff0068ff,0xffffff00,0xffff0000,0xffffff00},
        {0xff23e983,0xffeeffff,0xffff7d34,0xfffeff00},
        {0xffaabff1,0xfff8ffff,0xff1459ed,0xffff4624},
        {0xffef8e34,0xffecdf39,0xffed2f45,0xfffaffcf}
    };
    uint32_t mat[4];
    for(unsigned i=0;i<4;++i) mat[i]=original_material(p,w*h,target[palette][i]);
    HullMesh *mesh=&hull_meshes[type][code&1];
    if(!mesh->count) bake_hull(mesh,type,code);
    for(unsigned i=0;i<mesh->count;++i) {
        const HullStrip *s=&mesh->strips[i];
        uint32_t ink=mat[s->ink-1];
        if(s->shading&1) ink=lift_color(ink,42);
        if(s->shading&2) ink=tint(ink,214);
        box(v,v->pivot_x+s->ix-9.f,v->pivot_y+s->d-7.f,s->z-5.f,
            s->w,s->h,1.f,ink,s->face);
    }
    if(type<3) v->stats.enemy_profiles|=1u<<type;
    else ++v->stats.special_hulls;
}
/* A trail stores only previously visible projectile centers. It cannot lead
 * the shot, draw a new hazard, or connect two different uses of a sprite slot. */
static void streak_step(GalagaVoxel *v,const GalagaFrame *f) {
    for(unsigned j=0;j<SHOT_SLOTS;++j) {
        const unsigned slot=0x64+j*2;
        Streak *s=&v->streaks[j];
        const float x=(float)f->positions[slot]-8.f;
        const float y=(float)f->positions[slot+1]-32.f+256.f*(f->attributes[slot+1]&1);
        const int wide=j<2 && (f->attributes[slot]&8);
        if(!f->positions[slot] || (f->attributes[slot+1]&2) || x<0.f || x>=224.f || y<1.f || y>=287.f) {
            s->used=0;continue;
        }
        if(s->used && (fabsf(x-s->points[0].x)>10.f || fabsf(y-s->points[0].y)>14.f || s->wide!=wide ||
            (j<2 && y>s->points[0].y+2.f) || (j>=2 && y<s->points[0].y-2.f))) s->used=0;
        s->wide=wide;
        if(s->used<TAIL_POINTS) ++s->used;
        for(unsigned i=s->used-1;i>0;--i) s->points[i]=s->points[i-1];
        s->points[0]=(StreakPoint){x,y};
    }
}
void galaga_voxel_step(GalagaVoxel *v,const GalagaFrame *f) {
    if(v->started && v->last==f->number) return;
    const int new_scene=!v->started || f->number<v->last ||
        f->game_state!=v->last_game_state || (f->two_player && f->player!=v->last_player);
    if(new_scene) {
        v->camera_x=112.f; v->emitted=0; v->blasts=0; v->death_wash=0;
        memset(v->motion,0,sizeof(v->motion));
        memset(v->streaks,0,sizeof(v->streaks));
    }
    unsigned ship=f->positions[0x62];
    float target=ship>=16 && ship<=238?ship-8.f:112.f;
    // The camera is attached to the current game position. A delayed follow
    // kept panning the whole enemy field after the fighter stopped moving.
    v->camera_x=target;
    v->last_player=f->player; v->last_game_state=f->game_state;
    v->started=1; v->last=f->number;
    uint64_t new_blasts=f->blast_mask&~v->blasts;
    v->blasts=f->blast_mask;
    if(!new_scene && v->last_pilot && f->stage && f->game_state==GALAGA_PLAYING &&
       (new_blasts&(UINT64_C(1)<<(0x62/2)))) {
        v->death_frame=f->number;
        v->death_wash=1;
    }
    motion_step(v,f);
    streak_step(v,f);
    for(unsigned slot=0;slot<128 && new_blasts;slot+=2) {
        uint64_t bit=UINT64_C(1)<<(slot/2);
        if(!(new_blasts&bit)) continue;
        new_blasts&=~bit;
        uint32_t sprite[1024]; int x,y,w,h;
        if(!galaga_sprite_pixels(f,slot,sprite,&x,&y,&w,&h)) continue;
        static const uint32_t sparks[]={0xfffff6ae,0xffffb046,0xffff6233,0xffef3453,0xff8be2ff};
        for(unsigned i=0;i<DEBRIS_COUNT;++i) {
            uint32_t seed=hash32((uint32_t)f->number^(slot*131u)^(i*6703u));
            float vz=2.f*(i+.5f)/DEBRIS_COUNT-1.f;
            float angle=i*2.39996323f+unit(seed)*.23f;
            float side=sqrtf(1.f-vz*vz),speed=.28f+unit(seed+2u)*.94f;
            Particle p={{x+w*.5f,y+h*.5f,0.f},
                {cosf(angle)*side*speed,sinf(angle)*side*speed,vz*speed},
                f->number,sparks[seed%5]};
            v->debris[(v->emitted++)%PARTICLES]=p;
        }
    }
}
typedef struct { GalagaVoxel *view; int wings; float extent; } Galaxy;
typedef struct { GalagaVoxel *view; uint64_t frame; } Tunnel;
static void tunnel_star(int i,int phase,uint32_t color,void *user) {
    const Tunnel *g=user;
    GalagaVoxel *v=g->view;
    const uint32_t seed=hash32((uint32_t)phase^((uint32_t)i*431u));
    const unsigned cycle=295u+seed%223u;
    const unsigned tick=(unsigned)((g->frame+(seed>>12))%cycle);
    const float progress=(float)tick/(float)cycle;
    const float distance=850.f-802.f*progress;
    const float x=11.f+unit(seed^0x5b167d3bu)*280.f;
    const float z=(unit(seed^0x1a1f96abu)-.5f)*292.f;
    const float px=fabsf(v->focal*x/distance),py=v->focal*z/distance;
    if(px>v->w*.5f+8.f || v->cy-py< -8.f || v->cy-py>v->h+8.f) return;
    // The coordinates perpendicular to the flight axis are fixed. Approaching
    // along depth makes the projection fan out from the vanishing point.
    // Only the near particles develop short, radial streaks.
    const float trailing=distance<186.f?2.f+(186.f-distance)*.058f:1.0f;
    const float width=.6f+unit(seed^0x81af22fdu)*.66f;
    const unsigned shade=(unsigned)(103.f+141.f*progress);
    const int ending=tick>=cycle-14u;
    const uint32_t ink=tint(color,ending?shade*(cycle-tick)/14u:shade);
    for(int side=-1;side<=1;side+=2) {
        const float xx=v->pilot+side*x-width*.5f;
        box(v,xx,COCKPIT_EYE_Y-distance-trailing,COCKPIT_EYE_Z+z,
            width,trailing,width,ink,ALL);
        ++v->stats.cockpit_stars;
        if(tick+1u<cycle) {
            const float next=distance-802.f/(float)cycle;
            if(v->focal*x/next>px) ++v->stats.cockpit_outward_stars;
        }
    }
}
static void galaxy_star(int x,int y,uint32_t color,void *user) {
    const Galaxy *g=user;GalagaVoxel *v=g->view;
    if(!g->wings) {
        box(v,(float)x,(float)y,-.6f,1.f,1.f,1.f,color,ALL);
        return;
    }
    // Tile the original star lattice and palette past the playfield edge.
    for(int i=x-GALAGA_WIDTH;i>=-g->extent;i-=GALAGA_WIDTH)
        box(v,(float)i,(float)y,-.6f,1.f,1.f,1.f,color,ALL);
}
static void starfield(GalagaVoxel *v,const GalagaFrame *f) {
    if(v->view==COCKPIT) {
        Tunnel g={v,f->number};
        galaga_star_seeds(f,tunnel_star,&g);
        // Near stars are part of the distant backdrop, not interceptors or
        // occluders for nearby ship and missile geometry.
        memset(v->depth,0,(size_t)v->w*v->h*sizeof(*v->depth));
        return;
    }
    const float extent=fmaxf(0.f,v->w/(2.f*v->scale)-112.f)+2.f;
    Galaxy g={v,1,extent};
    galaga_star_pixels(f,galaxy_star,&g);
    // Mirror only the backdrop before drawing the original center and actors.
    for(int y=0;y<v->h;++y) for(int x=0;x<v->w/2;++x) {
        size_t lhs=(size_t)y*v->w+x,rhs=(size_t)y*v->w+v->w-1-x;
        v->rgb[rhs]=v->rgb[lhs];v->depth[rhs]=v->depth[lhs];
    }
    g.wings=0;
    galaga_star_pixels(f,galaxy_star,&g);
}
/* The cockpit is a shallow footwell trim, not a windshield frame.
   It reaches both corners without masking the firing lane. */
static void cockpit_trim(GalagaVoxel *v) {
    const float height=fmaxf(8.f,fminf(70.f,v->h*.081f));
    for(int x=0;x<v->w;++x) {
        const int side=x<v->w/2?x:v->w-1-x;
        const float u=(float)side/v->w;
        const float slope=fmaxf(0.f,1.f-u/.35f);
        const int red=u<.338f;
        const float skin=red?height*(.23f+.77f*slope*slope):height*.19f;
        const int span=(int)ceilf(skin);
        for(int j=0;j<span&&j<v->h;++j) {
            const int y=v->h-span+j;
            uint32_t color;
            if(!red) color=j<2?0xfffff9ecu:j<span/2?0xffd7dce3u:j<span-2?0xffa5adb9u:0xff535c68u;
            else if(j<2) color=0xffff3644u;
            else {
                const unsigned noise=((side%13)==((y%5)*3))?13u:0u;
                const unsigned shade=225u-(unsigned)(135.f*j/span)-noise;
                color=tint(0xffc91b29u,shade);
                if(u>.324f&&j>3) color=0xff29151du;
                if(u>.328f&&u<.331f&&j==span/2) color=0xff8e9297u;
            }
            v->rgb[(size_t)y*v->w+x]=color;
        }
    }
}

/* Read the live two-row arcade tile art. Preserve the reserve/flag glyphs,
   including color, during a cockpit-only relocation. Credits remain below. */
static void cockpit_corner_hud(GalagaVoxel *v,const GalagaFrame *f) {
    uint32_t art[2][16][GALAGA_WIDTH] = {{{0}}};
    int lo[2]={GALAGA_WIDTH,GALAGA_WIDTH},hi[2]={-1,-1};
    for(unsigned row=0;row<2;++row) for(unsigned col=0;col<28;++col) {
        const unsigned tile=f->tiles[row*32+29-col];
        int group=tile>=0x4a&&tile<=0x4d&&col<10?0:
                  tile>=0x36&&tile<=0x49&&col>=8?1:-1;
        if(group<0) continue;
        for(int sy=0;sy<8;++sy) for(int sx=0;sx<8;++sx) {
            const int ix=(int)col*8+sx,iy=(int)row*8+sy;
            uint32_t *pix=&v->overlay[(GALAGA_HEIGHT-16+iy)*GALAGA_WIDTH+ix];
            if(*pix) {
                art[group][iy][ix]=*pix;
                if(ix<lo[group])lo[group]=ix;
                if(ix>hi[group])hi[group]=ix;
            }
            *pix=0;
        }
    }
    const int edge=(int)fmaxf(4.f,v->h*.015f);
    // Align with the top score on wide screens. On narrow portrait
    // layouts the original score text uses the same horizontal space.
    const int top=v->w>=v->h*1.35f?edge:(int)fmaxf(14.f,v->h*.069f);
    for(int group=0;group<2;++group) {
        const int width=hi[group]-lo[group]+1;
        if(width<=0)continue;
        const float scale=fminf(v->scale,(float)v->w*.202f/width);
        const int ww=(int)ceilf(width*scale),hh=(int)ceilf(16*scale);
        const int start=group?v->w-edge-ww:edge;
        for(int yy=0;yy<hh&&top+yy<v->h;++yy) for(int xx=0;xx<ww;++xx) {
            const int dx=start+xx,sx=lo[group]+(int)(xx/scale),sy=(int)(yy/scale);
            if(dx<0||dx>=v->w||sx>hi[group]||sy>=16)continue;
            const uint32_t color=art[group][sy][sx];
            if(color) {
                const size_t k=(size_t)(top+yy)*v->w+dx;
                v->rgb[k]=color;
                v->depth[k]=173.f;
            }
        }
    }
}
/* Ship destruction rolls a hot wash across the entire viewport. The
   central plume cools while the outside edges are still tinted. No strobe. */
static void cockpit_death_wash(GalagaVoxel *v,uint64_t frame) {
    if(!v->death_wash||frame<v->death_frame)return;
    unsigned age=(unsigned)(frame-v->death_frame),duration=v->reduce_effects?24u:DEATH_WASH_FRAMES;
    if(age>=duration)return;
    const unsigned weight=v->reduce_effects?(age<5?40u+age*10u:(duration-age)*90u/(duration-5u)):
        age<6?28u+age*33u:(duration-age)*224u/(duration-6u);
    if(!weight)return;
    ++v->stats.cockpit_death_wash_frames;
    const int w=v->w,h=v->h;
    const int block=w<h?w/160:h/160;
    const int cell=block<2?2:block;
    for(int sy=0;sy<h;sy+=cell) {
        for(int sx=0;sx<w;sx+=cell) {
            const unsigned nx=(unsigned)abs(2*sx-w)*96u/(unsigned)w;
            const unsigned ny=(unsigned)abs(sy-h*7/10)*112u/(unsigned)h;
            const unsigned depth=nx+ny;
            unsigned hot=depth<132u?132u-depth:0u;
            unsigned rim=0;
            if(v->reduce_effects)hot=0;
            else {
                const int front=8+(int)age*7;
                const int fuzz=(int)(hash32((unsigned)(sx/cell)*64301u^(unsigned)(sy/cell)*23711u)&15u)-7;
                const int gap=abs((int)depth+fuzz-front);
                if(gap<15)rim=(unsigned)(15-gap)*4u;
            }
            const unsigned glow=hot+rim>163u?163u:hot+rim;
            const unsigned shade_r=90u+glow;
            const unsigned shade_g=21u+hot*3u/4u+rim*2u/3u;
            const unsigned shade_b=17u+hot/2u+rim/3u;
            const size_t xe=(size_t)(sx+cell<w?sx+cell:w),ye=(size_t)(sy+cell<h?sy+cell:h);
            const unsigned keep=255u-weight;
            for(size_t y=(size_t)sy;y<ye;++y) for(size_t x=(size_t)sx;x<xe;++x) {
                uint32_t *p=&v->rgb[y*(size_t)w+x],prev=*p;
                unsigned r=(((prev>>16)&255u)*keep+shade_r*weight+127u)/255u;
                unsigned g=(((prev>>8)&255u)*keep+shade_g*weight+127u)/255u;
                unsigned b=((prev&255u)*keep+shade_b*weight+127u)/255u;
                *p=0xff000000u|(r<<16)|(g<<8)|b;
            }
        }
    }
}
static void beam_voxel(int x,int y,uint32_t color,void *user) {
    GalagaVoxel *v=user;
    if(v->view==COCKPIT_ACTOR) {
        v->actor_y=(float)y;
        v->actor_z=lane_height((float)y)+4.f;
    }
    box(v,(float)x,(float)y,0.f,1.f,1.f,1.f,color,ALL);
    ++v->stats.beam_pixels;
}
/* Use the exact arcade shot art. Turning the same unit depth voxels 90
   degrees stands the shot upright in the cockpit and retains its palette,
   silhouette and paired fighters instead of substituting a glowing diamond. */
static int cockpit_bolts(GalagaVoxel *v,const uint32_t *p,int x,int y,int w,int h) {
    const Motion still={0};
    set_pose(v,&still,x+w*.5f,y+h*.5f);
    v->view=COCKPIT_ACTOR;
    v->actor_y=y+h*.5f;
    v->actor_z=lane_height(v->actor_y);
    int shown=0;
    for(int start=0;start<w;start+=16) {
        int any=0;
        const int end=start+16<w?start+16:w;
        for(int row=0;row<h;++row) for(int col=start;col<end;++col) {
            uint32_t ink=p[row*w+col];
            if(!ink ||
               (unsigned)(x+col)>=GALAGA_WIDTH || (unsigned)(y+row)>=GALAGA_HEIGHT) continue;
            box(v,x+col,y+row,0.f,1.f,1.f,1.f,ink,mask(p,col,row,w,h));
            any=1;
        }
        shown+=any;
    }
    return shown;
}
static void render_streaks(GalagaVoxel *v) {
    const Motion still={0};
    set_pose(v,&still,0,0);
    for(unsigned j=0;j<SHOT_SLOTS;++j) {
        const Streak *s=&v->streaks[j];
        if(s->used<3) continue;
        const int enemy=j>=2;
        uint32_t ink=enemy?0xffed5b39:0xff58c7ff;
        for(unsigned n=1;n<s->used;++n) {
            const StreakPoint p=s->points[n],q=s->points[n-1];
            const uint32_t shade=tint(ink,enemy?112-n*9:135-n*11);
            const float ox=p.x+(q.x-p.x)*.20f,oy=p.y+(q.y-p.y)*.20f;
            const float w=enemy?(n<=3?1.8f:.85f):(n<=3?1.55f:.8f);
            v->view=ARCADE;
            for(unsigned side=0;side<=(unsigned)s->wide;++side)
                box(v,ox-w*.5f+side*16.f,oy,0,w,1.05f,1.5f,shade,ALL);
            ++v->stats.trail_segments;
        }
    }
}
static void render_particles(GalagaVoxel *v,uint64_t frame) {
    unsigned count=v->emitted<PARTICLES?v->emitted:PARTICLES;
    for(unsigned i=0;i<count;++i) {
        const Particle *p=&v->debris[i];
        uint64_t age=frame-p->born;
        if(age>=DEBRIS_AGE) continue;
        float t=(float)age;
        Vec a={p->origin.x+p->velocity.x*t,p->origin.y+p->velocity.y*t,p->origin.z+p->velocity.z*t};
        if(!v->stats.particles || a.z<v->stats.particle_min_z) v->stats.particle_min_z=a.z;
        if(!v->stats.particles || a.z>v->stats.particle_max_z) v->stats.particle_max_z=a.z;
        ++v->stats.particles;
        if(age>=32) ++v->stats.lingering_particles;
        if(v->view==COCKPIT) a.z+=lane_height(p->origin.y);
        float bloom=age<22?1.65f:1.22f;
        unsigned light=(unsigned)(255.f-t*3.85f);
        box(v,a.x,a.y,a.z,bloom,bloom,bloom,tint(p->color,light),ALL);
        if(age>3 && age<32 && i%2==0) {
            const Vec speed=p->velocity;
            box(v,a.x-2.3f*speed.x,a.y-2.3f*speed.y,a.z-2.3f*speed.z,
                1.f,1.f,1.f,tint(p->color,light/2u),ALL);
        }
    }
}
/* Arcade tiles don't change on most display frames. Keep their exact
   projected unit-voxel result, not an approximation rendered at lower res. */
static void tile_layer(GalagaVoxel *v,const GalagaFrame *f,int pilot) {
    const size_t n=(size_t)v->w*v->h;
    const int cache_hit=v->hud_w==v->w && v->hud_h==v->h && v->hud_pilot==pilot &&
        !memcmp(v->hud_tiles,f->tiles,sizeof(v->hud_tiles)) &&
        !memcmp(v->hud_colors,f->colors,sizeof(v->hud_colors));
    if(!cache_hit) {
        v->hud_w=0;
        galaga_tile_pixels(f,v->overlay);
        unsigned visible=0;
        for(size_t i=0;i<GALAGA_WIDTH*GALAGA_HEIGHT;++i) visible+=(v->overlay[i]!=0);
        v->stats.hud_pixels=visible;
        // Draw into the scene with a clean depth buffer. Marked depth values
        // identify the HUD's projected pixels, so caching needs no full-size
        // third surface even on a large ultrawide window.
        memset(v->depth,0,n*sizeof(*v->depth));
        if(pilot) cockpit_corner_hud(v,f);
        pixel_layer(v,v->overlay,0,0,GALAGA_WIDTH,GALAGA_HEIGHT);
        size_t count=0;
        for(size_t i=0;i<n;++i) count+=(v->depth[i]>0.f);
        if(count>v->hud_sparse_capacity) {
            HudPixel *b=realloc(v->hud_pixels,count*sizeof(*b));
            if(b){v->hud_pixels=b;v->hud_sparse_capacity=count;}
        }
        if(count>v->hud_sparse_capacity) return;  // HUD already drawn.
        v->hud_used=0;
        for(uint32_t i=0;i<n;++i) if(v->depth[i]>0.f)
            v->hud_pixels[v->hud_used++]=(HudPixel){i,v->rgb[i]};
        memcpy(v->hud_tiles,f->tiles,sizeof(v->hud_tiles));
        memcpy(v->hud_colors,f->colors,sizeof(v->hud_colors));
        v->hud_visual_pixels=visible;
        v->hud_w=v->w;
        v->hud_h=v->h;
        v->hud_pilot=pilot;
        return; // Fresh layer is already composited.
    }
    v->stats.hud_pixels=v->hud_visual_pixels;
    for(size_t i=0;i<v->hud_used;++i) v->rgb[v->hud_pixels[i].offset]=v->hud_pixels[i].color;
}
/* Cabinet comparison mode: the original raster, integer-scaled when it fits. */
static void original_view(GalagaVoxel *v,const GalagaFrame *f,int w,int h) {
    galaga_draw(f,v->overlay);
    const float fit=fminf(w/(float)GALAGA_WIDTH,h/(float)GALAGA_HEIGHT);
    const float scale=fit>=1.f?floorf(fit):fit;
    int rw=(int)(GALAGA_WIDTH*scale),rh=(int)(GALAGA_HEIGHT*scale);
    if(rw<1) rw=1;
    if(rh<1) rh=1;
    int ox=(w-rw)/2,oy=(h-rh)/2;
    for(int y=0;y<h;++y) for(int x=0;x<w;++x) {
        uint32_t color=0xff000000u;
        if((unsigned)(x-ox)<(unsigned)rw && (unsigned)(y-oy)<(unsigned)rh)
            color=v->overlay[(size_t)((y-oy)*GALAGA_HEIGHT/rh)*GALAGA_WIDTH+(x-ox)*GALAGA_WIDTH/rw];
        v->rgb[(size_t)y*w+x]=color;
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
    if(cockpit==GALAGA_VIEW_ORIGINAL) {
        memset(&v->stats,0,sizeof v->stats);
        original_view(v,f,w,h);
        v->last_pilot=0; v->death_wash=0;
        *pixels=v->rgb;
        return 1;
    }
    v->w=w;v->h=h;v->scale=fminf(w/(float)GALAGA_WIDTH,h/(float)GALAGA_HEIGHT);
    int pilot=cockpit && f->stage && f->game_state==GALAGA_PLAYING;
    v->cx=w*.5f;v->cy=h*(pilot?.44f:.5f);v->focal=fminf(h*1.47f,w*1.23f);
    unsigned ship=f->positions[0x62];
    v->aim=ship>=16 && ship<=238?ship-8.f:112.f;
    float follow=fmaxf(.25f,fminf(1.f,(w/(float)h-.7f)*1.6f));
    v->pilot=112.f+(v->camera_x-112.f)*follow;
    v->view=pilot?COCKPIT:ARCADE;
    memset(&v->stats,0,sizeof(v->stats));
    memset(v->depth,0,n*sizeof(*v->depth));
    for(size_t i=0;i<n;++i) v->rgb[i]=0xff030611;
    starfield(v,f);
    v->view=pilot?COCKPIT_ACTOR:ARCADE;
    const Motion beam_still={0};
    set_pose(v,&beam_still,0.f,0.f);
    galaga_beam_pixels(f,beam_voxel,v);
    if(!pilot) render_streaks(v);
    uint32_t sprite[1024];
    // All formation enemies use one continuous 64-frame phase.
    const float wingbeat=pilot?.65f+2.65f*sinf((float)(f->number%64)*.09817477f):0.f;
    for(unsigned i=0;i<128;i+=2) {
        int x,y,sw,sh;
        if(pilot && (i==0x62 || (i==0x60 && f->dual_fighter)) && !(f->blast_mask&(UINT64_C(1)<<(i/2)))) continue;
        if(!galaga_sprite_pixels(f,i,sprite,&x,&y,&sw,&sh)) continue;
        for(int j=0;j<sw*sh;++j) if(sprite[j]) {
            if(i>=0x68 && i<=0x76) ++v->stats.enemy_shot_pixels;
            if(i==0x64 || i==0x66) ++v->stats.player_shot_pixels;
        }
        ++v->stats.actors;
        if(pilot && i>=0x64 && i<=0x76) {
            const int enemy=i>=0x68;
            const unsigned shown=(unsigned)cockpit_bolts(v,sprite,x,y,sw,sh);
            if(enemy) v->stats.cockpit_enemy_bolts+=shown;
            else v->stats.cockpit_player_bolts+=shown;
            continue;
        }
        const Motion still={0};
        const Motion *m=(f->ship_mask&(UINT64_C(1)<<(i/2)))?&v->motion[i/2]:&still;
        if(fabsf(m->bank)>.06f || fabsf(m->pitch)>.06f) {
            if(i>=0x60) ++v->stats.banked_player;
            else ++v->stats.banked_enemies;
        }
        Motion cockpit_motion=*m;
        if(pilot && m!=&still) {
            // Keep formation sprites level as their authored lanes expand or
            // contract. During real dives the hull still banks, more subtly.
            const float tilt=(f->formation_idle_mask&(UINT64_C(1)<<(i/2)))?0.f:.52f;
            cockpit_motion.bank*=tilt;
            cockpit_motion.pitch*=tilt;
            cockpit_motion.turn*=tilt;
        }
        set_pose(v,pilot?&cockpit_motion:m,x+sw*.5f,y+sh*.5f);
        if(pilot) {
            v->actor_y=y+sh*.5f;
            v->actor_z=lane_height(v->actor_y);
            if(m!=&still) {
                v->view=COCKPIT_HULL;
                ++v->stats.front_hulls;
                unsigned palette=f->sprites[i+1]&63;
                if(i<0x60 && palette<7) {
                    unsigned code=f->sprites[i];
                    if(palette<4 && m->idle_blend>0.f) {
                        const float static_lift=(float)(code&1);
                        v->wing_lift=static_lift*(1.f-m->idle_blend)+wingbeat*m->idle_blend;
                        if(m->idle_blend==1.f) ++v->stats.formation_flaps;
                        code&=~1u;
                    }
                    alien_hull(v,sprite,sw,sh,palette,code);
                    v->wing_lift=0.f;
                }
                else ship_hull(v,sprite,x,y,sw,sh);
                continue;
            }
            v->view=COCKPIT_ACTOR;
        } else v->view=m==&still?ARCADE:ARCADE_ACTOR;
        pixel_layer(v,sprite,x,y,sw,sh);
    }
    for(unsigned i=0;i<f->mobile_rocket_count;++i) {
        int x,y,sw,sh;
        if(!galaga_mobile_rocket_pixels(&f->mobile_rockets[i],sprite,&x,&y,&sw,&sh)) continue;
        for(int j=0;j<sw*sh;++j) if(sprite[j]) ++v->stats.player_shot_pixels;
        ++v->stats.actors;
        if(pilot) v->stats.cockpit_player_bolts+=(unsigned)cockpit_bolts(v,sprite,x,y,sw,sh);
        else {
            const Motion still={0};
            v->view=ARCADE;
            set_pose(v,&still,x+sw*.5f,y+sh*.5f);
            pixel_layer(v,sprite,x,y,sw,sh);
        }
    }
    v->view=pilot?COCKPIT:ARCADE;
    render_particles(v,f->number);
    if(pilot) cockpit_trim(v);
    v->view=HUD;
    v->cy=h*.5f;
    v->scale=fminf(fmaxf(1.f,w-6.f)/(float)GALAGA_WIDTH,fmaxf(1.f,h-8.f)/(float)GALAGA_HEIGHT);
    tile_layer(v,f,pilot);
    if(pilot)cockpit_death_wash(v,f->number);
    else v->death_wash=0;
    v->last_pilot=pilot;
    *pixels=v->rgb;
    return 1;
}
