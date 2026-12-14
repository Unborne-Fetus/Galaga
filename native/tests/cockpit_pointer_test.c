#include "galaga_voxel.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

enum { W=1100,H=512,FIRE=1200,END=1260,RIGHT_ENEMY=70 };
typedef struct {GalagaVoxel *v;int aim,roundtrip,shift,correct_hit;unsigned shots,hits,score;} Replay;
static unsigned score(const GalagaFrame *f) {
    unsigned n=0;
    for(int i=5;i>=0;--i) {
        const uint8_t digit=f->tiles[0x3f8+i];
        if(digit>9&&digit!=0x24)return 0;
        n=n*10+(digit==0x24?0:digit);
    }
    return n;
}
static int tick(const GalagaFrame *f,void *user) {
    Replay *r=user;
    galaga_voxel_step(r->v,f);
    galaga_set_input(f->number==180?GALAGA_START:0);
    galaga_set_pointer_aim(0,0);
    if(f->number==FIRE) {
        const uint32_t *pixels;
        if(!galaga_voxel_render(r->v,f,GALAGA_VIEW_COCKPIT,W,H,&pixels))return 0;
        const int x=f->positions[RIGHT_ENEMY],y=f->positions[RIGHT_ENEMY+1]+256*(f->attributes[RIGHT_ENEMY+1]&1);
        const float depth=430.f-(y-32.f),row=y-32.f,col=x-8.f;
        const float focal=fminf(H*1.47f,W*1.23f),camera=f->positions[0x62]-8.f;
        const float slope=fminf(.225f,.0019f*(130.f-row)+.00102f*(80.f-fmaxf(20.f,fminf(132.f,row))));
        const float u=.5f+focal*(col-camera)/(depth*W),v=.44f-focal*slope/H;
        unsigned ax,ay;
        r->roundtrip=galaga_voxel_pointer_field(r->v,u,v,&ax,&ay) &&
                    abs((int)ax-x)<=1 && abs((int)ay-y)<=1 && x>f->positions[0x62]+50;
        if(r->aim && r->roundtrip)galaga_set_pointer_aim(ax,ay);
        galaga_set_input(GALAGA_FIRE);
    }
    if(f->number>FIRE) {
        for(unsigned i=0x64;i<=0x66;i+=2)if(f->positions[i] &&
           abs((int)f->positions[i]-(int)f->positions[0x62])>20)r->shift=1;
        if(f->blast_mask&(UINT64_C(1)<<(RIGHT_ENEMY/2)))r->correct_hit=1;
    }
    r->shots=f->shots;r->hits=f->hits;r->score=score(f);
    return f->number<END;
}
static Replay replay(int aim) {
    Replay r={0};r.aim=aim;r.v=galaga_voxel_create();
    if(r.v){galaga_run(tick,&r);galaga_voxel_destroy(r.v);}
    return r;
}
int main(void) {
    const Replay classic=replay(0),pointer=replay(1);
    printf("classic shots=%u hits=%u score=%u angled=%d intended=%d\n",classic.shots,classic.hits,classic.score,classic.shift,classic.correct_hit);
    printf("pointer shots=%u hits=%u score=%u angled=%d intended=%d\n",pointer.shots,pointer.hits,pointer.score,pointer.shift,pointer.correct_hit);
    if(!classic.roundtrip||classic.shots!=1||classic.shift||classic.correct_hit ||
       !pointer.roundtrip||pointer.shots!=1||!pointer.shift||!pointer.correct_hit||
       pointer.hits<1||pointer.score<1)return 1;
    return 0;
}
