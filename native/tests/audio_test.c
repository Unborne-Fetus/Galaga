#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../host/audio.c"
#define CHECK(test) do { if(!(test)) { fprintf(stderr,"Audio failed at line %d: %s\n",__LINE__,#test);return 1; } } while(0)
static void reset_audio(void) {
    memset(phase,0,sizeof phase);memset(filters,0,sizeof filters);
    memset(bursts,0,sizeof bursts);last_mask=0;burst_slot=stereo_level=last_bombs=0;cockpit_scene=0;
}
static uint64_t energy(const int16_t *pcm,unsigned samples,unsigned side) {
    uint64_t n=0;
    for(unsigned i=0;i<samples;++i) { const int a=pcm[i*2+side];n+=(uint64_t)(a*a); }
    return n;
}
int main(void) {
    enum { N=2048 };
    int16_t mono[N],stereo[N*2];
    uint8_t positions[128]={0},attributes[128]={0};
    GalagaFrame frame={0};
    frame.positions=positions;frame.attributes=attributes;
    frame.game_state=GALAGA_PLAYING;
    for(unsigned v=0;v<3;++v) {
        galaga_sound_write(0x11+v*5,2+v*3);
        galaga_sound_write(0x12+v*5,3+v);
        galaga_sound_write(0x15+v*5,13-v);
        galaga_sound_write(5+v*5,v+1);
    }
    galaga_mix_audio(mono,N);
    reset_audio();
    galaga_mix_stereo(&frame,stereo,N,1,-1);
    for(unsigned i=0;i<N;++i) CHECK(stereo[i*2]==mono[i] && stereo[i*2+1]==mono[i]);
    reset_audio();
    galaga_mix_stereo(&frame,stereo,N,0,-1);
    unsigned unequal=0,clipped=0;
    for(unsigned i=0;i<N;++i) {
        if(stereo[i*2]!=stereo[i*2+1]) ++unequal;
        if(abs(stereo[i*2])==32767 || stereo[i*2]==-32768 || abs(stereo[i*2+1])==32767 || stereo[i*2+1]==-32768) ++clipped;
    }
    CHECK(unequal>N/2 && !clipped);
    const uint32_t carry=phase[0];
    galaga_mix_stereo(&frame,stereo,N,1,-1);
    CHECK(stereo_level==0 && phase[0]!=carry);
    for(unsigned i=512;i<N;++i) CHECK(stereo[i*2]==stereo[i*2+1]);

    memset(galaga_sound_registers,0,sizeof galaga_sound_registers);
    reset_audio();frame.blast_mask=1;positions[0]=26;
    galaga_mix_stereo(&frame,stereo,N,0,-1);
    CHECK(energy(stereo,N,0)>4*energy(stereo,N,1) && energy(stereo,N,1)>0);
    galaga_mix_stereo(&frame,stereo,N,0,-1);
    CHECK(burst_slot==1); /* No repeated sound for the same explosion sprite. */
    reset_audio();positions[0]=208;
    galaga_mix_stereo(&frame,stereo,N,0,-1);
    CHECK(energy(stereo,N,1)>4*energy(stereo,N,0));
    for(unsigned j=0;j<5;++j) galaga_mix_stereo(&frame,stereo,N,0,-1);
    CHECK(energy(stereo,N,0)==0 && energy(stereo,N,1)==0);
    reset_audio();
    galaga_mix_stereo(&frame,stereo,N,1,-1);
    CHECK(energy(stereo,N,0)==0 && energy(stereo,N,1)==0);
    // A stationary target moves from one ear to the other as the pilot
    // moves past it. The same bearings yield symmetric left/right gain.
    frame.blast_mask=1;positions[0]=120;positions[1]=192;
    reset_audio();galaga_mix_stereo(&frame,stereo,N,0,190);
    const uint64_t left=energy(stereo,N,0), right=energy(stereo,N,1);
    CHECK(left>4*right && right>0);
    reset_audio();galaga_mix_stereo(&frame,stereo,N,0,34);
    CHECK(energy(stereo,N,0)==right && energy(stereo,N,1)==left);
    reset_audio();galaga_mix_stereo(&frame,stereo,N,0,112);
    CHECK(energy(stereo,N,0)==energy(stereo,N,1) && energy(stereo,N,1)>0);
    reset_audio();frame.blast_mask=UINT64_C(1)<<(0x62/2);positions[0x62]=34;
    galaga_mix_stereo(&frame,stereo,N,0,112);
    CHECK(energy(stereo,N,0)==energy(stereo,N,1) && energy(stereo,N,1)>0);

    frame.blast_mask=0;positions[0x68]=26;positions[0x69]=172;
    reset_audio();galaga_mix_stereo(&frame,stereo,N,0,112);
    CHECK(burst_slot==0);
    positions[0x69]=232;
    galaga_mix_stereo(&frame,stereo,N,0,112);
    CHECK(burst_slot==1 && energy(stereo,N,0)>4*energy(stereo,N,1));
    galaga_mix_stereo(&frame,stereo,N,0,112);
    CHECK(burst_slot==1);
    reset_audio();galaga_mix_stereo(&frame,stereo,N,0,-1);
    CHECK(burst_slot==0 && energy(stereo,N,0)==0 && energy(stereo,N,1)==0);
    reset_audio();galaga_mix_stereo(&frame,stereo,N,1,112);
    CHECK(burst_slot==0 && energy(stereo,N,0)==0 && energy(stereo,N,1)==0);
    puts("AUDIO PASS: exact cabinet PCM, stereo stage and blast direction, no retrigger, no clipping, smooth mode transition");
    return 0;
}
