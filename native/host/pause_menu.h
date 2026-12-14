#ifndef GALAGA_PAUSE_MENU_H
#define GALAGA_PAUSE_MENU_H
#include "galaga_updates.h"

#ifndef __EMSCRIPTEN__
#include "galaga_media.h"
#include <string.h>

/* Use the same character tiles as the title, READY prompt and score HUD. */
static void pause_text(SDL_Renderer *r,const char *s,int x,int y,int unit) {
    for(;*s;++s,x+=8*unit) for(unsigned j=0;j<8;++j) {
        const unsigned mask=galaga_glyph_row(*s,j);
        for(int i=0;i<8;) {
            if(!(mask&(128u>>i))) {++i;continue;}
            const int start=i++;
            while(i<8 && (mask&(128u>>i))) ++i;
            SDL_Rect rect={x+start*unit,y+(int)j*unit,(i-start)*unit,unit};
            SDL_RenderFillRect(r,&rect);
        }
    }
}
static void pause_center(SDL_Renderer *r,const char *s,const SDL_Rect *frame,int y,int u) {
    pause_text(r,s,frame->x+(frame->w-(int)strlen(s)*8*u)/2,y,u);
}
static void draw_pause_menu(SDL_Renderer *r,int w,int h,int selection,int cockpit,int muted,int original,int classic_audio,enum GalagaUpdate update) {
    enum { CARD_W=192, CARD_H=144 };
    /* Keep the option lettering on the cabinet HUD's integer grid. */
    int u=w/GALAGA_WIDTH<h/GALAGA_HEIGHT?w/GALAGA_WIDTH:h/GALAGA_HEIGHT;
    if(u<1) u=1;
    if(u>5) u=5;
    SDL_Rect frame={(w-CARD_W*u)/2,(h-CARD_H*u)/2,CARD_W*u,CARD_H*u};
    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r,0,0,0,142);SDL_RenderFillRect(r,NULL);
    SDL_SetRenderDrawColor(r,0,0,0,247);SDL_RenderFillRect(r,&frame);
    SDL_SetRenderDrawColor(r,255,0,0,255);
    pause_center(r,"PAUSED",&frame,frame.y+9*u,2*u);
    SDL_Rect line={frame.x+12*u,frame.y+28*u,frame.w-24*u,u};
    SDL_RenderFillRect(r,&line);
    const char *options[]={"RESUME",cockpit?"ARCADE VIEW":"COCKPIT VIEW",
                          muted?"UNMUTE":"MUTE",update==UPDATE_AVAILABLE?"OPEN RELEASE PAGE":"CHECK FOR UPDATES",
                          original?"USE VOXEL ARCADE":"USE ORIGINAL PIXELS",
                          classic_audio?"USE REMASTER AUDIO":"USE ORIGINAL AUDIO","QUIT"};
    for(int i=0;i<7;++i) {
        const int y=frame.y+(37+i*13)*u;
        if(i==selection) {
            SDL_SetRenderDrawColor(r,255,255,0,255);
            // A pixel pointer beside the selected cabinet row.
            for(int dy=0;dy<7;++dy) {
                const int len=4-(dy>3?dy-3:3-dy);
                SDL_Rect marker={frame.x+12*u,y+dy*u,len*u,u};
                SDL_RenderFillRect(r,&marker);
            }
        } else SDL_SetRenderDrawColor(r,222,222,255,255);
        pause_text(r,options[i],frame.x+24*u,y,u);
    }
    SDL_SetRenderDrawColor(r,0,222,255,255);
    const char *messages[]={"ENTER SELECTS","CHECKING","NO NEW PUBLIC BUILD","UPDATE AVAILABLE","NO PUBLIC RELEASE","UPDATE CHECK FAILED"};
    pause_center(r,messages[update],&frame,frame.y+132*u,u);
    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_NONE);
}
#endif
#endif
