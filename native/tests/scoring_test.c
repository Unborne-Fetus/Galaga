/* Exercise the recovered private score routines against original arcade rules. */
#include <stdio.h>
#include <string.h>
#include "../recovered/game_ctrl.c"
#define CHECK(test) do { if(!(test)) { fprintf(stderr,"Scoring check failed at line %d: %s\n",__LINE__,#test);return 1; } } while(0)
static void score(unsigned value) {
    for(unsigned i=0;i<6;++i) { m_tile_ram[0x3f8+i]=(value || !i)?value%10:0x24;value/=10; }
}
int main(void) {
    memset(m_tile_ram,0x24,1024);
    memset(ds_bug_collsn,0,sizeof(ds_bug_collsn));
    gctl_1uphiscore_displ();
    plyr_actv.plyr_nbr=0;plyr_actv.mcfg_bonus=2;plyr_actv.fghtrs_resv=1;
    mchn_cfg.bonus[1]=7;
    score(19950);
    gctl_score_digit_incr(0x3f9,5);
    gctl_supv_score();
    CHECK(plyr_actv.fghtrs_resv==2 && plyr_actv.mcfg_bonus==7);
    gctl_supv_score();CHECK(plyr_actv.fghtrs_resv==2);
    score(70000);gctl_supv_score();
    CHECK(plyr_actv.fghtrs_resv==3 && plyr_actv.mcfg_bonus==14);
    CHECK(m_tile_ram[0x3f1]==7 && m_tile_ram[0x3f0]==0);
    score(140000);gctl_supv_score();
    CHECK(plyr_actv.fghtrs_resv==4 && plyr_actv.mcfg_bonus==21);
    CHECK(m_tile_ram[0x3f2]==1 && m_tile_ram[0x3f1]==4);
    b_bugs_actv_nbr=39;
    CHECK(gctl_bmbr_enbl_tmrs_set(7,0)==0x07);
    b_bugs_actv_nbr=40;
    CHECK(gctl_bmbr_enbl_tmrs_set(7,0)==0x06);
    CHECK(gctl_bmbr_enbl_tmrs_set(0,8)==0x04);
    CHECK(gctl_bmbr_enbl_tmrs_set(2,8)==0x3a);
    puts("ORIGINAL SCORING PASS: carry, high score, bonus fighters and repeated-threshold suppression");return 0;
}
