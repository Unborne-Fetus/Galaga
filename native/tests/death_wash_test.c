#include "galaga_voxel.h"
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum { SLOTS=128, CELLS=1024 };
static uint8_t tiles[CELLS], colors[CELLS], sprite[SLOTS], pos[SLOTS], attr[SLOTS], stars[6];
static uint64_t hash(const uint32_t *p, size_t n) {
    uint64_t h=1469598103934665603ull;
    for(size_t k=0;k<n;++k) h=(h^p[k])*1099511628211ull;
    return h;
}
static GalagaFrame scene(void) {
    memset(tiles,0x24,sizeof(tiles));
    return (GalagaFrame){.number=100,.game_state=GALAGA_PLAYING,.stage=1,.tiles=tiles,.colors=colors,
        .sprites=sprite,.positions=pos,.attributes=attr,.stars=stars};
}
static unsigned luma(uint32_t c) { return ((c>>16)&255)*3+((c>>8)&255)*6+(c&255); }
static void vary(int w,int h,int reduced){
    GalagaVoxel *v=galaga_voxel_create(),*plain=galaga_voxel_create();
    assert(v&&plain);
    GalagaFrame f=scene(),g=f;
    const uint32_t *a,*b;
    galaga_voxel_set_reduced_effects(v,reduced);
    galaga_voxel_step(v,&f); galaga_voxel_step(plain,&g);
    assert(galaga_voxel_render(v,&f,GALAGA_VIEW_COCKPIT,w,h,&a));
    assert(galaga_voxel_render(plain,&g,GALAGA_VIEW_COCKPIT,w,h,&b));
    assert(galaga_voxel_stats(v).cockpit_death_wash_frames==0);
    f.number++; f.blast_mask=UINT64_C(1)<<(0x62/2);
    galaga_voxel_step(v,&f);
    f.number+=6; g.number=f.number;
    galaga_voxel_step(v,&f); galaga_voxel_step(plain,&g);
    assert(galaga_voxel_render(v,&f,GALAGA_VIEW_COCKPIT,w,h,&a));
    assert(galaga_voxel_render(plain,&g,GALAGA_VIEW_COCKPIT,w,h,&b));
    assert(galaga_voxel_stats(v).cockpit_death_wash_frames==1);
    size_t len=(size_t)w*h,edges[]={0,(size_t)w-1,len-w,len-1,len/2+(size_t)w/2};
    for(size_t i=0;i<sizeof(edges)/sizeof(edges[0]);++i) {
        assert(a[edges[i]]!=b[edges[i]]);
        if(reduced) assert(luma(a[edges[i]])<1100);
    }
    assert(galaga_voxel_render(v,&f,GALAGA_VIEW_VOXEL,w,h,&a));
    assert(galaga_voxel_render(plain,&g,GALAGA_VIEW_VOXEL,w,h,&b));
    assert(hash(a,len)==hash(b,len));
    assert(galaga_voxel_stats(v).cockpit_death_wash_frames==0);
    f.number+=33;galaga_voxel_step(v,&f);
    assert(galaga_voxel_render(v,&f,GALAGA_VIEW_COCKPIT,w,h,&a));
    assert(galaga_voxel_stats(v).cockpit_death_wash_frames==0);
    f.number++;f.blast_mask=0;galaga_voxel_step(v,&f);
    f.number++;f.blast_mask=1;galaga_voxel_step(v,&f);
    assert(galaga_voxel_render(v,&f,GALAGA_VIEW_COCKPIT,w,h,&a));
    assert(galaga_voxel_stats(v).cockpit_death_wash_frames==0);
    galaga_voxel_destroy(v);galaga_voxel_destroy(plain);
}
int main(void){
    vary(224,288,0);vary(384,216,0);vary(850,320,0);vary(384,216,1);
    puts("Full-viewport ship death and reduced motion passed; classic and enemy events unchanged.");
    return 0;
}
