/* Golden entries read from the reviewed original program at 2900 and 290e. */
#include <stdio.h>
#include "../recovered/gg1-3.c"
#define CHECK(test) do { if(!(test)) { fprintf(stderr,"Stage check failed at line %d: %s\n",__LINE__,#test);return 1; } } while(0)
int main(void) {
    const uint8 bonus[4][2]={{10,0xb8},{15,0xb9},{20,0xbc},{30,0xbd}};
    const uint8 codes[8]={0x36,0x24,0xd4,0xba,0xe4,0xcc,0xa8,0xf4};
    for(unsigned pass=0;pass<2;++pass) for(unsigned stage=3;stage<256;stage+=4) {
        plyr_actv.stg_ct=(uint8)stage;plyr_actv.not_chllng_stg=0;
        gctl_stg_new_etypes_init();
        unsigned group=stage>=32?3:(stage>>3)&3;
        CHECK(stg_chllg_rnd_attrib[0]==bonus[group][0]);
        CHECK(stg_chllg_rnd_attrib[1]==bonus[group][1]);
        CHECK((mrw_sprite.cclr[8].b0&0x7f)==codes[(stage>>2)&7]/2);
    }
    puts("ORIGINAL STAGE TABLES PASS: all 64 challenging-stage selections and repeated initialization");return 0;
}
