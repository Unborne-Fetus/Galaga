#include "galaga_native.h"
#include <stdio.h>
#include <stdint.h>

static unsigned swaps,last=2,safely_resumed[2],init_seen[2],last_before[2],shots_before[2];
static unsigned errors,ended,active;
static uint64_t local_time[2];

static int tick(const GalagaFrame *f,void *u) {
    (void)u;
    unsigned input=0;
    if(f->number==180) input=GALAGA_START_P2;
    if(f->game_state==GALAGA_PLAYING && f->stage) {
        if(!f->two_player || f->player>1) {++errors;return 0;}
        const unsigned p=f->player;
        if(last!=p) {
            ++swaps;
            last=p;
            active=1;
            if(!init_seen[p]) {
                init_seen[p]=1;
                if(f->stage!=1 || f->reserves!=3 || f->shots) ++errors;
            } else {
                if(f->reserves>=last_before[p] || f->shots<shots_before[p]) ++errors;
                if(f->stage==1 && f->enemies>0 && f->enemies<=40) ++safely_resumed[p];
            }
            last_before[p]=f->reserves;
            printf("Turn %u, player %u, stage %u, reserves %u, remaining enemies %u, prior shots %u\n",
                   swaps,p+1,f->stage,f->reserves,f->enemies,f->shots);
        }
        if(f->positions[0x62]) {
            ++local_time[p];
            // Exercise both players' independent counters before letting the wave return fire.
            if(local_time[p]<450 || (f->number%1800)<320) input|=GALAGA_AUTO_FIRE;
        }
        shots_before[p]=f->shots;
    } else if(active && f->game_state==1) {
        ended=1;
        return 0;
    }
    galaga_set_input(input);
    return f->number<42000;
}
int main(void) {
    galaga_run(tick,NULL);
    if(errors||!ended||swaps<4||!safely_resumed[0]||!safely_resumed[1]||
       !shots_before[0]||!shots_before[1]) {
        fprintf(stderr,"2-player regression: errors %u, ended %u, turns %u, resumed %u/%u, shots %u/%u\n",
                errors,ended,swaps,safely_resumed[0],safely_resumed[1],shots_before[0],shots_before[1]);
        return 1;
    }
    puts("TWO-PLAYER PASS: separate racks, counters and reserves across alternating turns, then attract mode");
    return 0;
}
