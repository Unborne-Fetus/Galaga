#include "galaga_media.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned limit=1800, max_stage, max_enemies, max_shots, sound_activity, active_pixels;
static const char *capture;
static uint32_t pixels[GALAGA_WIDTH*GALAGA_HEIGHT];
static int tick(const GalagaFrame *f,void *unused) {
    (void)unused;
    unsigned keys=0;
    if(f->number==180) keys|=GALAGA_START;
    if(f->number>240) keys|=GALAGA_AUTO_FIRE;
    if(f->number>600) keys|=((f->number/120)%2)?GALAGA_LEFT:GALAGA_RIGHT;
    galaga_set_input(keys);
    if(f->stage>max_stage) max_stage=f->stage;
    if(f->enemies>max_enemies) max_enemies=f->enemies;
    if(f->shots>max_shots) max_shots=f->shots;
    int16_t audio[GALAGA_SAMPLES_PER_FRAME];
    galaga_mix_audio(audio,GALAGA_SAMPLES_PER_FRAME);
    for(unsigned i=0;i<GALAGA_SAMPLES_PER_FRAME;++i) if(audio[i]) ++sound_activity;
    if(f->number%60==0 || f->number==limit) {
        galaga_draw(f,pixels);
        for(unsigned i=0;i<GALAGA_WIDTH*GALAGA_HEIGHT;++i) if(pixels[i]!=0xff000000) ++active_pixels;
    }
    if(f->number%300==0) printf("frame=%llu state=%u stage=%u reserves=%u enemies=%u shots=%u hits=%u\n",
        (unsigned long long)f->number,f->game_state,f->stage,f->reserves,f->enemies,f->shots,f->hits);
    return f->number<limit;
}
int main(int argc,char **argv) {
    for(int i=1;i<argc;++i) {
        if(!strcmp(argv[i],"--frames") && i+1<argc) limit=(unsigned)strtoul(argv[++i],0,10);
        else if(!strcmp(argv[i],"--capture") && i+1<argc) capture=argv[++i];
        else { fprintf(stderr,"Usage: galaga_probe [--frames N] [--capture frame.ppm]\n");return 2; }
    }
    galaga_run(tick,0);
    if(capture) {
        FILE *file=fopen(capture,"wb"); if(!file) return 2;
        fprintf(file,"P6\n%d %d\n255\n",GALAGA_WIDTH,GALAGA_HEIGHT);
        for(unsigned i=0;i<GALAGA_WIDTH*GALAGA_HEIGHT;++i) {
            uint8_t p[3]={(uint8_t)(pixels[i]>>16),(uint8_t)(pixels[i]>>8),(uint8_t)pixels[i]};
            if(fwrite(p,1,3,file)!=3) { fclose(file);return 2; }
        }
        if(fclose(file)) return 2;
    }
    if(max_stage<1 || max_enemies<8 || max_shots<2 || sound_activity<1000 || active_pixels<1000) {
        fprintf(stderr,"Native gameplay check failed: stage=%u enemies=%u shots=%u sound=%u\n",max_stage,max_enemies,max_shots,sound_activity); return 1;
    }
    printf("NATIVE GALAGA PASS: recovered C gameplay, graphics and PCM audio; stage=%u enemies=%u shots=%u nonzero_samples=%u pixels=%u\n",max_stage,max_enemies,max_shots,sound_activity,active_pixels);
    return 0;
}
