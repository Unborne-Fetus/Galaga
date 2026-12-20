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

typedef struct { unsigned shots,stock,overflow,active; int pointed; } DesktopStats;
static int desktop_tick(const GalagaFrame *f,void *user) {
    DesktopStats *s=user;
    const unsigned n=(unsigned)f->number;
    galaga_set_input(n==180?GALAGA_START:n>=550&&n<820?GALAGA_AUTO_FIRE:0);
    // A separate mouse click while both board projectile slots are in use
    // must launch from the overflow pool and retain its own aimed path.
    if(n>=560&&n<740&&f->positions[0x64]&&f->positions[0x66]&&!s->pointed)
        galaga_set_pointer_aim(38,145);
    const unsigned stock=(f->positions[0x64]!=0)+(f->positions[0x66]!=0);
    const unsigned live=stock+f->mobile_rocket_count;
    if(live>s->active)s->active=live;
    if(stock>s->stock)s->stock=stock;
    if(f->mobile_rocket_count>s->overflow)s->overflow=f->mobile_rocket_count;
    for(unsigned i=0;i<f->mobile_rocket_count;++i) {
        const GalagaMobileRocket *r=f->mobile_rockets+i;
        if(r->aim.dy>0&&r->pos[0]!=r->aim.x0)s->pointed=1;
    }
    s->shots=f->shots;
    return n<960;
}

typedef struct { unsigned mode,last,seen,exact,too_fast; } Cadence;
static int cadence_tick(const GalagaFrame *f,void *user) {
    Cadence *s=user;
    const unsigned n=(unsigned)f->number;
    unsigned keys=n==180?GALAGA_START:0;
    if(n==550) s->seen=f->shots; // Ignore the previous cabinet session and pre-game animation.
    if(n>=550 && n<720) {
        if(s->mode==0) keys|=GALAGA_AUTO_FIRE;
        if(s->mode==1 && !(n&1)) keys|=GALAGA_FIRE;
        if(s->mode==2 && n%3==0) galaga_set_pointer_aim(112,145);
        if(s->mode==3) galaga_set_touch_target(112);
    } else galaga_set_touch_target(-1);
    galaga_set_input(keys);
    if(f->shots>s->seen) {
        if(s->last) {
            const unsigned gap=n-s->last;
            s->exact+=gap==GALAGA_FIRE_COOLDOWN_TICKS;
            s->too_fast+=gap<GALAGA_FIRE_COOLDOWN_TICKS;
        }
        s->last=n;
        s->seen=f->shots;
    }
    return n<800;
}
int main(void) {
    Stats s={0};
    galaga_run(tick,&s);
    printf("drag left=%d right=%d peak mobile=%u legacy slots=%u shots=%u (%u at release) hits=%u final active=%u\n",
        s.left,s.right,s.peak,s.desktop_peak,s.shots,s.steady,s.hits,s.last);
    const int touch=s.left&&s.right&&s.peak>2&&!s.desktop_peak&&s.shots>=s.first+12&&s.shots==s.steady&&s.hits&&!s.last;
    DesktopStats d={0};
    galaga_run(desktop_tick,&d);
    printf("desktop live=%u stock=%u overflow=%u shots=%u angled overflow=%d\n",
        d.active,d.stock,d.overflow,d.shots,d.pointed);
    int timing=1;
    for(unsigned mode=0;mode<4;++mode) {
        Cadence c={.mode=mode};
        galaga_run(cadence_tick,&c);
        printf("cadence mode=%u: %u launches, %u exact %u-tick gaps, %u too fast\n",
               c.mode,c.seen,c.exact,GALAGA_FIRE_COOLDOWN_TICKS,c.too_fast);
        timing&=c.seen>=10 && c.exact>=8 && !c.too_fast;
    }
    return !(touch && d.stock==2 && d.active>2 && d.overflow && d.shots>=16 && d.pointed && timing);
}
