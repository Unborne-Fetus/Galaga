/* Golden entries read from the reviewed original program at 2900 and 290e. */
#include <stdio.h>
#include <string.h>
#include "../recovered/gg1-3.c"
#include "../recovered/task_man.h"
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
    // Each DIP-switch rank uses the cabinet's 26-row table and four-stage loop.
    for(unsigned rank=0;rank<4;++rank) for(unsigned stage=1;stage<256;++stage) {
        unsigned normalized=stage;
        while(normalized>=27) normalized-=4;
        mchn_cfg.rank=(uint8)rank;
        plyr_actv.stg_ct=(uint8)normalized;
        stg_bombr_setparms();
        uint8 expected[10];
        memcpy(expected,ds_new_stage_parms,sizeof expected);
        plyr_actv.stg_ct=(uint8)stage;
        stg_bombr_setparms();
        CHECK(!memcmp(expected,ds_new_stage_parms,sizeof expected));
        CHECK(ds_new_stage_parms[0x0a]==(stage<3 || (stage&3)==3?0:10));
    }
    // Formation changeover remains active for the whole slide and then clears.
    memset(sprt_mctl_objs,0x80,sizeof(sprt_mctl_objs[0])*0x80);
    glbls9200.flip_screen=0;
    task_actv_tbl_0[0x0e]=1;
    fmtn_mv_tmr=0x7d;
    fmtn_hpos.spcoords[20].word=0x100;
    f_1D32();
    CHECK(task_actv_tbl_0[0x0e]==1 && fmtn_mv_tmr==0x7e);
    CHECK(fmtn_hpos.spcoords[20].word==0xff);
    f_1D32();
    CHECK(task_actv_tbl_0[0x0e]==0 && fmtn_mv_tmr==0x7e);
    puts("ORIGINAL STAGE TABLES PASS: all 64 challenging-stage selections and repeated initialization");return 0;
}
