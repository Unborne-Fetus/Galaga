/* Ordinary inputs from the title: enter an actual live tractor beam, return in a
 * reserve ship, shoot the moving carrier, then move and fire with both ships. */
#include "galaga_voxel.h"
#include "../recovered/capture.h"
#include <stdio.h>
#include <stdlib.h>

static unsigned seen,frame_limit=15000,mode,policy,initial_reserves,stages,miss_score;
static unsigned before_shots,current_attempt,beam_pixels,native_dual;
static GalagaVoxel *scene;
static const char *image_prefix;
static int x(const GalagaFrame *f,unsigned i) {return f->positions[i];}
static int y(const GalagaFrame *f,unsigned i) {return f->positions[i+1]+256*(f->attributes[i+1]&1);}
enum { SAW_BEAM=1, SAW_PULLED=2, SAW_HELD=4, SAW_RESPAWN=8, SAW_RESCUE=16, SAW_DUAL=32,
       SAW_MOVE=64, SAW_TWIN_FIRE=128, SAW_MISS=256, SAW_ART=512, SAW_TWIN_OVERFLOW=1024 };

static int capture_image(const GalagaFrame *f,int cockpit) {
    const uint32_t *pixels;enum {W=1024,H=480};
    if(!galaga_voxel_render(scene,f,cockpit,W,H,&pixels)) return 0;
    const unsigned pixel_count=galaga_voxel_stats(scene).beam_pixels;
    if(!pixel_count) return 0;
    if(image_prefix) {
        char name[512];
        snprintf(name,sizeof name,"%s-%s.ppm",image_prefix,cockpit?"cockpit":"arcade");
        FILE *file=fopen(name,"wb");
        if(!file)return 0;
        fprintf(file,"P6\n%d %d\n255\n",W,H);
        for(unsigned i=0;i<W*H;++i) {
            const uint32_t c=pixels[i];
            fputc((c>>16)&255,file);fputc((c>>8)&255,file);fputc(c&255,file);
        }
        fclose(file);
    }
    return (int)pixel_count;
}
static int tick(const GalagaFrame *f,void *unused) {
    (void)unused;
    unsigned keys=f->number==180+3*policy?GALAGA_START:0;
    if(f->game_state==GALAGA_PLAYING && f->stage) {
        stages=f->stage;
        int target=96+32*(int)((f->number/(350+(policy%4)*9))&1);
        if(f->capture_stage==CAP_DIVE || f->capture_stage==CAP_BEAM) {
            target=x(f,f->capture_boss);
            if(mode) target=target<120?200:48;
        }
        if(f->capture_stage==CAP_BEAM) {
            if(!(seen&SAW_BEAM)){initial_reserves=f->reserves;current_attempt=(unsigned)f->number;}
            seen|=SAW_BEAM;
            if(!(seen&SAW_ART) && f->capture_beam>=24) {
                galaga_voxel_step(scene,f);
                const int p=capture_image(f,0),q=capture_image(f,1);
                if(p>0&&q==p) {seen|=SAW_ART;beam_pixels=(unsigned)p;}
            }
        }
        if(f->capture_stage==CAP_MISS && mode && (seen&SAW_BEAM)) {
            if(f->reserves==initial_reserves && x(f,SPR_IDX_SHIP)>0 &&
               (unsigned)f->number-current_attempt>=50) seen|=SAW_MISS;
        }
        if(f->capture_stage==CAP_PULL) seen|=SAW_PULLED;
        if(f->capture_stage==CAP_HELD) {
            seen|=SAW_HELD;
            const unsigned boss=f->capture_boss;
            const unsigned carried=boss&7;
            if(f->positions[carried] && f->sprites[carried+1]==7 && f->reserves<initial_reserves &&
               x(f,SPR_IDX_SHIP)>0) seen|=SAW_RESPAWN;
            target=x(f,boss);
            // Pick deliberate two-shot volleys at the carrier. A third stray shot
            // can hit and destroy the held fighter instead of rescuing it.
            if(y(f,boss)>96 && y(f,boss)<271 && (!x(f,0x64)||!x(f,0x66)))
                keys|=GALAGA_AUTO_FIRE;
        }
        if(f->capture_stage==CAP_RESCUE) seen|=SAW_RESCUE;
        if(f->dual_fighter) {
            if(!(seen&SAW_DUAL)) before_shots=f->shots;
            seen|=SAW_DUAL;
            // The right-hand fighter stays 15 pixels from the left and does not move it.
            if(x(f,WING_FIGHTER)-x(f,SPR_IDX_SHIP)==15 && x(f,SPR_IDX_SHIP)>135) seen|=SAW_MOVE;
            if(f->shots>before_shots) for(unsigned i=0x64;i<=0x66;i+=2)
                if(x(f,i) && (f->attributes[i]&8)) {seen|=SAW_TWIN_FIRE;native_dual=1;}
            for(unsigned i=0;i<f->mobile_rocket_count;++i)
                if(f->mobile_rockets[i].attr[0]&8) seen|=SAW_TWIN_OVERFLOW;
            keys|=GALAGA_AUTO_FIRE;
            target=174;
        } else if(f->capture_stage==CAP_FREE) {
            for(unsigned i=0x68;i<=0x76;i+=2) {
                if(!x(f,i)||(f->attributes[i+1]&2)||y(f,i)<245||y(f,i)>295) continue;
                if(abs(target-x(f,i))<13) target+=target<120?14:-14;
            }
        }
        if(x(f,SPR_IDX_SHIP)>target+2) keys|=GALAGA_LEFT;
        if(x(f,SPR_IDX_SHIP)<target-2) keys|=GALAGA_RIGHT;
    } else if(stages) return 0;
    galaga_set_input(keys);
    if(mode && (seen&(SAW_MISS|SAW_ART))==(SAW_MISS|SAW_ART) && f->capture_stage==CAP_FREE) {
        miss_score=(f->reserves==initial_reserves);return 0;
    }
    const unsigned necessary=SAW_BEAM|SAW_PULLED|SAW_HELD|SAW_RESPAWN|SAW_RESCUE|SAW_DUAL|SAW_MOVE|SAW_TWIN_FIRE|SAW_TWIN_OVERFLOW|SAW_ART;
    return (mode || (seen&necessary)!=necessary) && f->number<frame_limit;
}
int main(int argc,char **argv) {
    if(argc>1) mode=(unsigned)atoi(argv[1]);
    if(argc>2) policy=(unsigned)atoi(argv[2]);
    if(argc>3) image_prefix=argv[3];
    scene=galaga_voxel_create();
    if(!scene) return 2;
    galaga_run(tick,NULL);
    galaga_voxel_destroy(scene);
    printf("Capture test: stage=%u events=0x%x beam pixels=%u paired fire=%u missed-beam reserve retained=%u\n",
           stages,seen,beam_pixels,native_dual,miss_score);
    if(mode) return !miss_score;
    return (seen&0x6ffu)!=0x6ffu;
}
