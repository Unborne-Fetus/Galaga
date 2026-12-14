/* Follow the original scroll latch through a live launch and destruction. */
#include "galaga_native.h"
#include <stdio.h>

static unsigned before,ready,drifting,burst_pause,invalid,started;
static int step(const GalagaFrame *f,void *u) {
    (void)u;
    galaga_set_input(f->number==180?GALAGA_START:0);
    if(f->game_state==GALAGA_PLAYING && f->stage) {
        const unsigned drag=(before+65535u-f->star_phase)%65535u;
        const int ship_active=f->positions[0x62] && f->sprites[0x62]==6 &&
            !(f->blast_mask&(UINT64_C(1)<<(0x62/2)));
        if(started && !ship_active && !drifting && drag==0) ++ready;
        if(started && ship_active) {
            if(drag>1) ++invalid;  // Stage 1 reaches at most one pixel per frame.
            if(drag==1) ++drifting;
        }
        if(started && drifting && (f->blast_mask&(UINT64_C(1)<<(0x62/2))) && drag==0)
            ++burst_pause;
        started=1;
        if(ready>=10 && drifting>=60 && burst_pause>=8) return 0;
    }
    before=f->star_phase;
    return f->number<6000;
}
int main(void) {
    galaga_run(step,NULL);
    printf("Cabinet star timing: ready=%u normal drift=%u frozen in explosion=%u invalid speed=%u\n",
           ready,drifting,burst_pause,invalid);
    return ready<10 || drifting<60 || burst_pause<8 || invalid;
}
