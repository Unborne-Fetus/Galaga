#include "galaga_native.h"
#include <stdio.h>
#include <string.h>

static unsigned at_entry,done,playing;
static int tick(const GalagaFrame *f,void *unused) {
    (void)unused;
    unsigned keys=0;
    if(f->number==180) keys|=GALAGA_START;
    if(f->game_state==GALAGA_PLAYING && f->stage) {
        playing=1;
        if(f->number>650 && f->number<1520) keys|=GALAGA_AUTO_FIRE;
    }
    if(f->initials_entry) {
        ++at_entry;
        keys=0;
        // Cycle and accept Z, then accept A, then B.
        switch(at_entry) {
        case 4: keys=GALAGA_LEFT;break;
        case 7: case 10: case 16: keys=GALAGA_FIRE;break;
        case 13: keys=GALAGA_RIGHT;break;
        }
    }
    if(f->board_revision) { done=1;return 0; }
    if(playing && f->game_state!=GALAGA_PLAYING && !at_entry) return 0;
    galaga_set_input(keys);
    return f->number<20000;
}
int main(void) {
    galaga_run(tick,NULL);
    const GalagaScore *score=galaga_get_score_table();
    if(!done || !score[0].points || strcmp(score[0].initials,"ZAB")) {
        fprintf(stderr,"Initials entry didn't complete: entry=%u done=%u score=%u name=%s\n",
                at_entry,done,score[0].points,score[0].initials);
        return 1;
    }
    printf("ARCADE INITIALS PASS: saved %u as %s after a real run\n",score[0].points,score[0].initials);
    return 0;
}
