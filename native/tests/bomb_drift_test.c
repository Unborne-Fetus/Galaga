/* Match the recovered original enemy bomb motion after a normal Arcade start.
 * Fixture drives only cabinet inputs and retains the real formation timer. */
#include "galaga_native.h"
#ifndef LSB_FIRST
#define LSB_FIRST
#endif
#include "../recovered/galag.h"
#include "../recovered/task_man.h"
#include <stdio.h>
static unsigned samples;
static int mismatch;
static int tick(const GalagaFrame *f,void *u) {
    (void)u;
    const unsigned keys=(f->number==279?GALAGA_START:0) |
        (f->number>380?GALAGA_AUTO_FIRE:0) |
        ((f->number/87)%2?GALAGA_LEFT:GALAGA_RIGHT);
    galaga_set_input(keys);
    static const uint8_t x[]={0xcd,0xcd,0xcc,0xcb,0xca,0xc9,0xc9,0xc8,0xc7,0xc6,0xc5,0xc5,0xc4};
    static const uint8_t y[]={0x7e,0x80,0x83,0x85,0x88,0x8a,0x8d,0x8f,0x92,0x94,0x97,0x99,0x9c};
    if(f->number>=1649 && f->number<1649+sizeof(x)) {
        const unsigned i=(unsigned)(f->number-1649);
        if(f->sprites[0x6a]!=0x30 || f->positions[0x6a]!=x[i] || f->positions[0x6b]!=y[i]) {
            fprintf(stderr,"Bomb trajectory step %u: got %u,%u, expected %u,%u\n",
                    i,f->positions[0x6a],f->positions[0x6b],x[i],y[i]);
            mismatch=1;
            return 0;
        }
        ++samples;
    }
    return f->number<1649+sizeof(x);
}
static int test_invisible_slots(void) {
    const unsigned first=SPR_IDX_BOMB0;
    glbls9200.flip_screen=0;
    ds3_92A0_frame_cts[0]=0;
    // Original failure state: the full pool lives at the invisible X marker.
    for (unsigned i=0;i<8;++i) {
        const unsigned slot=first+2*i;
        mrw_sprite.posn[slot].b0=0;
        mrw_sprite.posn[slot].b1=100;
        mrw_sprite.cclr[slot].b0=0x30;
        mrw_sprite.ctrl[slot].b1=0;
        sprt_mctl_objs[slot].state=BOMB;
    }
    f_1EA4();
    for (unsigned i=0;i<8;++i)
        if(sprt_mctl_objs[first+2*i].state!=INACTIVE) return 0;
    // A fresh ordinary shot in a freed slot continues moving normally.
    const unsigned visible=first+2;
    sprt_mctl_objs[visible].state=BOMB;
    mrw_sprite.posn[visible].b0=80;
    bomb_hrates[2].pair.b0=0;
    bomb_hrates[2].pair.b1=0;
    // An ordinary leftward shot can reach the invisible marker in one frame.
    sprt_mctl_objs[first].state=BOMB;
    mrw_sprite.posn[first].b0=1;
    bomb_hrates[0].pair.b0=0xa0;
    bomb_hrates[0].pair.b1=0;
    f_1EA4();
    return sprt_mctl_objs[first].state==INACTIVE &&
           sprt_mctl_objs[visible].state==BOMB &&
           mrw_sprite.posn[visible].b0==80 && mrw_sprite.posn[visible].b1==102;
}
int main(void) {
    galaga_run(tick,NULL);
    if(mismatch||samples!=13) return 1;
    if(!test_invisible_slots()) {
        fputs("Invisible enemy shot slots failed to release\n",stderr);
        return 1;
    }
    puts("BOMB DRIFT PASS: ordinary trajectory and zero-X slot recovery");
    return 0;
}
