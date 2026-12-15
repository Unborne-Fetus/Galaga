#include "galaga_native.h"
#include <stdio.h>

typedef struct {
    unsigned peak,first,last,steady,shots,hits,desktop_peak;
    int left,right;
} Stats;

static int tick(const GalagaFrame *f,void *user) {
    Stats *s=user;
    const unsigned n=(unsigned)f->number;
    galaga_set_input(n==180?GALAGA_START:0);
    galaga_set_touch_target(n>=550 && n<640?18:n>=640 && n<820?160:-1);
    if(n>=551 && n<640 && f->positions[0x62]==18) s->left=1;
    if(n>=641 && n<820 && f->positions[0x62]==160) s->right=1;
    if(f->mobile_rocket_count>s->peak)s->peak=f->mobile_rocket_count;
    if(n==550)s->first=f->shots;
    if(n==830)s->steady=f->shots;
    if(n==960){s->last=f->mobile_rocket_count;s->shots=f->shots;s->hits=f->hits;}
    unsigned stock=(f->positions[0x64]!=0)+(f->positions[0x66]!=0);
    if(stock>s->desktop_peak)s->desktop_peak=stock;
    return n<960;
}

int main(void) {
    Stats s={0};
    galaga_run(tick,&s);
    printf("drag left=%d right=%d peak mobile=%u legacy slots=%u shots=%u (%u at release) hits=%u final active=%u\n",
        s.left,s.right,s.peak,s.desktop_peak,s.shots,s.steady,s.hits,s.last);
    return !(s.left&&s.right&&s.peak>2&&!s.desktop_peak&&s.shots>=s.first+12&&s.shots==s.steady&&s.hits&&!s.last);
}
