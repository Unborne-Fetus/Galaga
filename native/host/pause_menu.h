#ifndef GALAGA_PAUSE_MENU_H
#define GALAGA_PAUSE_MENU_H
#include "galaga_updates.h"

#ifndef __EMSCRIPTEN__
#include "galaga_media.h"
#include <string.h>

/* Oblique projection: front faces stay on the cabinet pixel grid; the two
 * exposed edges of a solid project right/down toward its back plane. */
enum { PAUSE_QUADS=384 };
typedef struct {
    SDL_Renderer *renderer;
    SDL_Vertex vertex[PAUSE_QUADS*4];
    int index[PAUSE_QUADS*6], used;
} PauseMesh;

static SDL_Color pause_color(unsigned rgb) {
    return (SDL_Color){(Uint8)(rgb>>16),(Uint8)(rgb>>8),(Uint8)rgb,255};
}
static void pause_flush(PauseMesh *m) {
    if(!m->used) return;
    SDL_RenderGeometry(m->renderer,NULL,m->vertex,m->used*4,m->index,m->used*6);
    m->used=0;
}
static void pause_face(PauseMesh *m,float x0,float y0,float x1,float y1,
                       float x2,float y2,float x3,float y3,unsigned rgb) {
    if(m->used==PAUSE_QUADS) pause_flush(m);
    const int v=m->used*4,t=m->used*6;
    const SDL_Color c=pause_color(rgb);
    const SDL_Vertex verts[]={{{x0,y0},c,{0,0}},{{x1,y1},c,{0,0}},
                              {{x2,y2},c,{0,0}},{{x3,y3},c,{0,0}}};
    memcpy(m->vertex+v,verts,sizeof verts);
    const int indices[]={v,v+1,v+2,v,v+2,v+3};
    memcpy(m->index+t,indices,sizeof indices);
    ++m->used;
}
static void pause_rect(PauseMesh *m,float x,float y,float w,float h,unsigned color) {
    pause_face(m,x,y,x+w,y,x+w,y+h,x,y+h,color);
}
static void pause_solid(PauseMesh *m,float x,float y,float w,float h,float dx,float dy,
                        unsigned front,unsigned right,unsigned bottom) {
    const float r=x+w,b=y+h;
    pause_face(m,r,y,r+dx,y+dy,r+dx,b+dy,r,b,right);
    pause_face(m,x,b,r,b,r+dx,b+dy,x+dx,b+dy,bottom);
    pause_rect(m,x,y,w,h,front);
}
static void pause_bevel(PauseMesh *m,float x,float y,float w,float h,float bevel) {
    const float r=x+w,b=y+h,i=x+bevel,j=y+bevel,k=r-bevel,l=b-bevel;
    pause_face(m,x,y,r,y,k,j,i,j,0x293a4d);
    pause_face(m,r,y,r,b,k,l,k,j,0x0f1927);
    pause_face(m,r,b,x,b,i,l,k,l,0x0b1320);
    pause_face(m,x,b,x,y,i,j,i,l,0x182536);
    pause_rect(m,i,j,k-i,l-j,0x060b12);
}
typedef struct {
    unsigned front, right, bottom;
} PauseInk;

/* Each occupied tile texel describes a small solid. Cull hidden shared
 * edges and merge adjoining exposed spans into coplanar polygon faces. */
static void pause_bitmap(PauseMesh *m,const uint8_t rows[8],float x,float y,float unit,
                         float dx,float dy,PauseInk ink) {
    for(int j=0;j<8;++j) {
        const unsigned mask=rows[j],below=j<7?rows[j+1]:0;
        const float top=y+j*unit,bottom=top+unit;
        for(int i=0;i<8;) {
            if(!(mask&(128u>>i))) {++i;continue;}
            const int start=i++;
            while(i<8 && (mask&(128u>>i))) ++i;
            const float right=x+i*unit;
            pause_face(m,right,top,right+dx,top+dy,right+dx,bottom+dy,right,bottom,ink.right);
            for(int k=start;k<i;) {
                if(below&(128u>>k)) {++k;continue;}
                const int begin=k++;
                while(k<i && !(below&(128u>>k))) ++k;
                const float l=x+begin*unit,r=x+k*unit;
                pause_face(m,l,bottom,r,bottom,r+dx,bottom+dy,l+dx,bottom+dy,ink.bottom);
            }
        }
    }
    /* Front lettering is drawn last and remains perfectly face-on. */
    for(int j=0;j<8;++j) for(int i=0;i<8;) {
        if(!(rows[j]&(128u>>i))) {++i;continue;}
        const int start=i++;
        while(i<8 && (rows[j]&(128u>>i))) ++i;
        pause_rect(m,x+start*unit,y+j*unit,(i-start)*unit,unit,ink.front);
    }
}
static void pause_text(PauseMesh *m,const char *s,float x,float y,float unit,
                       float dx,float dy,PauseInk ink) {
    for(;*s;++s,x+=8*unit) {
        if(*s==' ') continue;
        uint8_t rows[8];
        for(unsigned j=0;j<8;++j) rows[j]=galaga_glyph_row(*s,j);
        pause_bitmap(m,rows,x,y,unit,dx,dy,ink);
    }
}
static float pause_text_x(const char *s,float x,float w,float unit) {
    return x+(w-(float)strlen(s)*8.f*unit)*.5f;
}
static void draw_pause_menu(SDL_Renderer *r,int w,int h,int selection,int cockpit,int muted,int original,int classic_audio,enum GalagaUpdate update) {
    enum { CARD_W=192, CARD_H=144 };
    int u=w/GALAGA_WIDTH<h/GALAGA_HEIGHT?w/GALAGA_WIDTH:h/GALAGA_HEIGHT;
    if(u<1) u=1;
    if(u>5) u=5;
    const float x=(float)((w-(CARD_W+8)*u)/2),y=(float)((h-(CARD_H+7)*u)/2);
    const float width=CARD_W*u,height=CARD_H*u;
    PauseMesh m;
    m.renderer=r;m.used=0;
    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r,0,0,0,142);SDL_RenderFillRect(r,NULL);
    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_NONE);
    pause_solid(&m,x,y,width,height,8*u,7*u,0x060b12,0x192638,0x101925);
    pause_bevel(&m,x,y,width,height,2*u);
    const PauseInk red={0xff0000,0x991a24,0x630e18};
    const PauseInk white={0xdedeff,0x686891,0x3d3f65};
    const PauseInk yellow={0xffff00,0x999312,0x5f5c13};
    const PauseInk cyan={0x00deff,0x136f90,0x10485e};
    pause_text(&m,"PAUSED",pause_text_x("PAUSED",x,width,2*u),y+9*u,2*u,1.7f*u,1.5f*u,red);
    pause_solid(&m,x+12*u,y+28*u,width-24*u,u,1.4f*u,1.2f*u,0xff3134,0x991c27,0x681321);
    const char *options[]={"RESUME",cockpit?"ARCADE VIEW":"COCKPIT VIEW",
                          muted?"UNMUTE":"MUTE",update==UPDATE_AVAILABLE?"OPEN RELEASE PAGE":"CHECK FOR UPDATES",
                          original?"USE VOXEL ARCADE":"USE ORIGINAL PIXELS",
                          classic_audio?"USE REMASTER AUDIO":"USE ORIGINAL AUDIO","QUIT"};
    for(int i=0;i<7;++i) {
        const float row=y+(37+i*13)*u;
        if(i==selection) {
            const uint8_t pointer[8]={128,192,224,240,224,192,128,0};
            pause_solid(&m,x+8*u,row-2*u,width-19*u,11*u,1.5f*u,1.2f*u,0x121f31,0x273b57,0x0a1120);
            pause_rect(&m,x+9*u,row-2*u,width-21*u,u,0x26374a);
            pause_bitmap(&m,pointer,x+12*u,row,u,1.15f*u,1.05f*u,yellow);
        }
        pause_text(&m,options[i],x+24*u,row,u,1.15f*u,1.05f*u,i==selection?yellow:white);
    }
    const char *messages[]={"ENTER SELECTS","CHECKING","NO NEW PUBLIC BUILD","UPDATE AVAILABLE","NO PUBLIC RELEASE","UPDATE CHECK FAILED"};
    const char *message=messages[update];
    pause_text(&m,message,pause_text_x(message,x,width,u),y+132*u,u,1.15f*u,1.05f*u,cyan);
    pause_flush(&m);
}
#endif
#endif
