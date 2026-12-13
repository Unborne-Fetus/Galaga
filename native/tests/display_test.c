#include "galaga_display.h"
#include <stdio.h>
#include <stdlib.h>

static void verify(int ok,const char *reason) {
    if(!ok) { fprintf(stderr,"%s\n",reason); exit(1); }
}
static void layout(int w,int h,int integer_scale,int expected_w,int expected_h) {
    GalagaViewport vp=galaga_fit_viewport(w,h,integer_scale);
    verify(vp.w==expected_w && vp.h==expected_h,"wrong playfield dimensions");
    verify(vp.w*9==vp.h*7,"portrait source was stretched");
    verify(vp.x==(w-vp.w)/2 && vp.y==(h-vp.h)/2,"playfield was not centered");
}
int main(void) {
    layout(672,864,1,672,864);
    layout(3440,1440,1,1120,1440);
    layout(5120,1440,1,1120,1440);
    layout(2560,1080,1,672,864);
    layout(2560,1080,0,840,1080);
    layout(180,240,1,175,225);
    unsigned render_count=0;
    for(unsigned i=0;i<2000;i++) render_count+=galaga_render_tick(i);
    verify(render_count==1980,"display pace changed from 60 FPS");
    puts("DISPLAY PASS: portrait fit at 21:9 and 32:9, small window, 60 FPS cadence");
}
