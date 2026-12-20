#include "galaga_voxel.h"
#include <assert.h>
#include <math.h>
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

static void vary(int w,int h,int reduced){
    GalagaVoxel *v=galaga_voxel_create(),*plain=galaga_voxel_create();
    assert(v&&plain);
    GalagaFrame f=scene(),g=f;
    const uint32_t *a,*b;
    galaga_voxel_set_reduced_effects(v,reduced);
    galaga_voxel_step(v,&f); galaga_voxel_step(plain,&g);
    assert(galaga_voxel_render(v,&f,GALAGA_VIEW_COCKPIT,w,h,&a));
    assert(galaga_voxel_render(plain,&g,GALAGA_VIEW_VOXEL,w,h,&b));
    assert(galaga_voxel_stats(v).cockpit_death_sprite_frames==0);
    f.number++; f.blast_mask=UINT64_C(1)<<(0x62/2);
    // The actual first ship explosion cel, copied into both render paths.
    sprite[0x62]=0x20; sprite[0x63]=0x0b; attr[0x62]=0x0c;
    pos[0x62]=128;pos[0x63]=250;
    g.blast_mask=f.blast_mask;g.number=f.number;
    galaga_voxel_step(plain,&g);
    galaga_voxel_step(v,&f);
    f.number+=6; g.number=f.number;
    galaga_voxel_step(v,&f); galaga_voxel_step(plain,&g);
    assert(galaga_voxel_render(v,&f,GALAGA_VIEW_COCKPIT,w,h,&a));
    assert(galaga_voxel_render(plain,&g,GALAGA_VIEW_COCKPIT,w,h,&b));
    assert(galaga_voxel_stats(v).cockpit_death_sprite_frames==1);
    size_t len=(size_t)w*h, changed=0;unsigned red=0,blue=0,white=0;
    uint32_t cel[1024];int x,y,sw,sh;
    assert(galaga_sprite_pixels(&f,0x62,cel,&x,&y,&sw,&sh));
    const float fill=fmaxf((float)w/sw,(float)h/sh),small=fminf((float)w/sw,(float)h/sh);
    const int step=(int)fmaxf(1.f,ceilf(reduced?small*.52f:fill*1.15f));
    const int left=(w-sw*step)/2,top=(h-sh*step)/2;
    unsigned filled=0, exposed=0;
    for(int row=0;row<sh;++row)for(int col=0;col<sw;++col) {
        const int px=left+col*step+step/2,py=top+row*step+step/2;
        if(px<0||px>=w||py<0||py>=h)continue;
        const uint32_t orig=cel[row*sw+col],got=a[py*w+px];
        if(orig)assert(got==orig);
        else {
            int before=0,after=0;
            for(int k=0;k<col;++k)before|=cel[row*sw+k]!=0;
            for(int k=col+1;k<sw;++k)after|=cel[row*sw+k]!=0;
            if(before&&after){assert(got==0xffff0000u);++filled;}
            else {assert(got!=0xffff0000u);++exposed;}
        }
    }
    assert(filled>0);
    if(reduced)assert(exposed>0);
    for(size_t i=0;i<len;++i)if(a[i]!=b[i]){
        int known=0;for(int k=0;k<sw*sh;++k)known|=cel[k]==a[i];
        // Removed microscopic foreground-sprite pixels are allowed near its world footprint.
        if(!known)continue;
        ++changed;unsigned rr=(a[i]>>16)&255,gg=(a[i]>>8)&255,bb=a[i]&255;
        red+=rr>gg+50&&rr>bb+50;blue+=bb>rr+50;white+=rr>200&&gg>200&&bb>200;
    }
    fprintf(stderr,"%d x %d reduction %d: %zu changes, %u red %u blue %u white\n",w,h,reduced,changed,red,blue,white);assert(changed>len/(reduced?130:18));assert(red&&blue&&white);
    for(unsigned next=0x24;next<=0x28;next+=4) {
        sprite[0x62]=(uint8_t)next;
        f.number+=10;g.number=f.number;
        galaga_voxel_step(v,&f);galaga_voxel_step(plain,&g);
        assert(galaga_voxel_render(v,&f,GALAGA_VIEW_COCKPIT,w,h,&a));
        assert(galaga_voxel_render(plain,&g,GALAGA_VIEW_COCKPIT,w,h,&b));
        assert(galaga_sprite_pixels(&f,0x62,cel,&x,&y,&sw,&sh));
        for(int row=0;row<sh;++row)for(int col=0;col<sw;++col) {
            const int px=left+col*step+step/2,py=top+row*step+step/2;
            if(px<0||px>=w||py<0||py>=h)continue;
            const uint32_t ink=cel[row*sw+col];
            if(ink)assert(a[py*w+px]==ink);
            else assert(a[py*w+px]!=0xffff0000u);
        }
    }
    assert(galaga_voxel_render(v,&f,GALAGA_VIEW_VOXEL,w,h,&a));
    assert(galaga_voxel_render(plain,&g,GALAGA_VIEW_VOXEL,w,h,&b));
    assert(hash(a,len)==hash(b,len));
    assert(galaga_voxel_stats(v).cockpit_death_sprite_frames==0);
    f.number+=33;f.blast_mask=0;galaga_voxel_step(v,&f);
    assert(galaga_voxel_render(v,&f,GALAGA_VIEW_COCKPIT,w,h,&a));
    assert(galaga_voxel_stats(v).cockpit_death_sprite_frames==0);
    f.number++;f.blast_mask=0;galaga_voxel_step(v,&f);
    f.number++;f.blast_mask=1;galaga_voxel_step(v,&f);
    assert(galaga_voxel_render(v,&f,GALAGA_VIEW_COCKPIT,w,h,&a));
    assert(galaga_voxel_stats(v).cockpit_death_sprite_frames==0);
    galaga_voxel_destroy(v);galaga_voxel_destroy(plain);
}
int main(void){
    vary(224,288,0);vary(384,216,0);vary(850,320,0);vary(384,216,1);
    puts("Original red, blue, and white ship explosion art scales across viewports; classic and enemy events unchanged.");
    return 0;
}
