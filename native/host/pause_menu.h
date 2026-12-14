#ifndef GALAGA_PAUSE_MENU_H
#define GALAGA_PAUSE_MENU_H
#include "galaga_updates.h"

#ifndef __EMSCRIPTEN__
/* A deliberately small original 5x7 menu font, no dependency on SDL_ttf. */
static void pause_text(SDL_Renderer *r,const char *s,int x,int y,int unit) {
    static const unsigned char font[26][7]={
      {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{15,16,16,16,16,16,15},
      {30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
      {15,16,16,23,17,17,15},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},
      {7,2,2,2,2,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
      {17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},
      {30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
      {15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},
      {17,17,17,17,17,10,4},{17,17,17,21,21,27,17},{17,17,10,4,10,17,17},
      {17,17,10,4,4,4,4},{31,1,2,4,8,16,31}
    };
    for(;*s;++s,x+=6*unit) if(*s>='A' && *s<='Z')
        for(int j=0;j<7;++j) for(int i=0;i<5;++i) if(font[*s-'A'][j]&(16>>i)) {
            SDL_Rect p={x+i*unit,y+j*unit,unit,unit};SDL_RenderFillRect(r,&p);
        }
}
static void draw_pause_menu(SDL_Renderer *r,int w,int h,int selection,int cockpit,int muted,int original,int classic_audio,enum GalagaUpdate update) {
    int u=w/142<h/142?w/142:h/142;
    if(u<1) u=1;
    if(u>5) u=5;
    SDL_Rect frame={(w-134*u)/2,(h-134*u)/2,134*u,134*u};
    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r,1,6,14,154);SDL_RenderFillRect(r,NULL);
    SDL_SetRenderDrawColor(r,12,23,41,252);SDL_RenderFillRect(r,&frame);
    SDL_SetRenderDrawColor(r,100,181,224,255);SDL_RenderDrawRect(r,&frame);
    SDL_SetRenderDrawColor(r,178,229,255,255);pause_text(r,"PAUSED",frame.x+10*u,frame.y+8*u,u);
    const char *options[]={"RESUME",cockpit?"ARCADE VIEW":"COCKPIT VIEW",
                          muted?"UNMUTE":"MUTE",update==UPDATE_AVAILABLE?"OPEN RELEASE PAGE":"CHECK FOR UPDATES",
                          original?"USE VOXEL ARCADE":"USE ORIGINAL PIXELS",
                          classic_audio?"USE REMASTER AUDIO":"USE ORIGINAL AUDIO","QUIT"};
    for(int i=0;i<7;++i) {
        SDL_Rect row={frame.x+5*u,frame.y+(22+i*13)*u,124*u,11*u};
        if(i==selection) {
            SDL_SetRenderDrawColor(r,38,77,115,255);SDL_RenderFillRect(r,&row);
        }
        SDL_SetRenderDrawColor(r,235,245,252,255);pause_text(r,options[i],row.x+5*u,row.y+2*u,u);
    }
    SDL_SetRenderDrawColor(r,178,207,224,255);const char *messages[]={"ENTER SELECTS","CHECKING","NO NEW PUBLIC BUILD","UPDATE AVAILABLE","NO PUBLIC RELEASE","UPDATE CHECK FAILED"};
    pause_text(r,messages[update],frame.x+10*u,frame.y+120*u,u);
    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_NONE);
}
#endif
#endif
