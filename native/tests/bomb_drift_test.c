/* Match the recovered original enemy bomb motion after a normal Arcade start.
 * Fixture drives only cabinet inputs and retains the real formation timer. */
#include "galaga_native.h"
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
int main(void) {
    galaga_run(tick,NULL);
    if(mismatch||samples!=13) return 1;
    puts("BOMB DRIFT PASS: 13 consecutive fixed-point positions through ordinary play");
    return 0;
}
