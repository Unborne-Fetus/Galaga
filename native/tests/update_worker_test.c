#include "galaga_updates.h"
#include <SDL.h>
#include <stdio.h>
#include <string.h>
int main(void) {
    SDL_SetMainReady();
    if(SDL_Init(SDL_INIT_TIMER)<0)return 1;
    galaga_update_start();
    if(galaga_update_status()!=UPDATE_CHECKING)return 1;
    galaga_update_start();
    if(galaga_update_status()!=UPDATE_CHECKING)return 1;
    Uint32 start=SDL_GetTicks();
    int ticks=0;
    while(galaga_update_status()==UPDATE_CHECKING && SDL_GetTicks()-start<2000){++ticks;SDL_Delay(10);}
    if(ticks<2 || galaga_update_status()!=UPDATE_AVAILABLE || strcmp(galaga_update_tag(),"native-v99.0.0"))return 1;
    SDL_Quit();
    puts("UPDATE WORKER PASS: simulated delayed response leaves main loop responsive");
    return 0;
}
