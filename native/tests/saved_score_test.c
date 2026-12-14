#include "galaga_native.h"
#include <stdio.h>
static unsigned seen;
static int frame(const GalagaFrame *f,void *unused) {
    (void)unused;
    galaga_set_input((f->number==180?GALAGA_START:0)|(f->number>250?GALAGA_AUTO_FIRE:0));
    if(f->number==180 && f->arcade_best==73450) seen|=1;
    if(f->game_state==GALAGA_PLAYING && f->stage && f->arcade_best==73450 && f->hits) seen|=2;
    return f->number<1800 && seen!=3;
}
int main(void) {
    galaga_set_saved_best(73450);
    galaga_run(frame,0);
    if(seen!=3) { fprintf(stderr,"Saved score wasn't stable across real title/gameplay: %u\n",seen);return 1; }
    puts("SAVED SCORE PASS: seed visible on cabinet title; scoring does not wipe it");
    return 0;
}
