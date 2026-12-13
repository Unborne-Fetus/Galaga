#include "galaga_media.h"
static uint32_t phase[3];
void galaga_mix_audio(int16_t *samples,size_t count) {
    unsigned frequency[3],volume[3],wave[3];
    for(unsigned v=0;v<3;++v) {
        unsigned f=0;
        for(int n=4;n>=1;--n) f=(f<<4)|galaga_sound_registers[0x10+v*5+n];
        frequency[v]=(f<<4)|(v?0:galaga_sound_registers[0x10]);
        volume[v]=galaga_sound_registers[0x15+v*5];
        wave[v]=galaga_sound_registers[5+v*5]&7;
    }
    for(size_t i=0;i<count;++i) {
        int sum=0;
        for(unsigned v=0;v<3;++v) {
            phase[v]=(phase[v]+frequency[v]*2)&0xfffff;
            if(frequency[v]) sum+=((int)(galaga_waveforms[wave[v]*32+(phase[v]>>15)]&15)-8)*(int)volume[v]*80;
        }
        samples[i]=(int16_t)sum;
    }
}
