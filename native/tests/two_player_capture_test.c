/* A real local game: capture P1, stay on P1 while a reserve launches, lose
 * that fighter, give P2 a clean board, then return to P1's held ship. */
#include "galaga_native.h"
#include "capture.h"
#include <stdlib.h>
#include <stdio.h>

static unsigned policy, captured, replacement, p2, restored, rescued, dual, errors;
static unsigned before_capture, owner_boss, before_death, saw_p1_ship;
static unsigned which=2;
static int sx(const GalagaFrame *f,unsigned i) {return f->positions[i];}
static int sy(const GalagaFrame *f,unsigned i) {return f->positions[i+1]+256*(f->attributes[i+1]&1);}
static int fighter(const GalagaFrame *f) {return sx(f,SPR_IDX_SHIP)>0 && f->sprites[SPR_IDX_SHIP]==6;}
static int tick(const GalagaFrame *f,void *u) {
    (void)u;
    unsigned input=f->number==180+3*policy?GALAGA_START_P2:0;
    if(f->game_state==GALAGA_PLAYING && f->stage && f->two_player) {
        if(which!=f->player) {
            which=f->player;
            if(captured && !replacement && which==1) {++errors;return 0;}
        }
        if(which==1 && captured) {
            if(!p2) {
                if(f->capture_stage!=CAP_FREE || f->dual_fighter) { ++errors; return 0; }
                p2=1;
            }
        } else if(which==0) {
            const int center=72+(policy/4%7)*16;
            int target=center+32*(int)((f->number/(280+(policy%4)*40))&1);
            if(!captured && (f->capture_stage==CAP_DIVE || f->capture_stage==CAP_BEAM)) {
                if(f->capture_stage==CAP_BEAM) before_capture=f->reserves;
                if(f->reserves<2) return 0;
                target=sx(f,f->capture_boss);
            }
            if(f->capture_stage==CAP_PULL) {
                captured=1;
                owner_boss=f->capture_boss;
            }
            if(f->capture_stage==CAP_HELD && f->capture_boss==owner_boss) {
                const unsigned held=owner_boss&7;
                if(!p2 && fighter(f) && f->reserves+1==before_capture) {
                    replacement=1;
                    before_death=f->reserves;
                }
                if(p2 && fighter(f) && sx(f,held) && f->sprites[held+1]==7) {
                    if(f->reserves+1!=before_death) { ++errors; return 0; }
                    restored=1;
                    if(sy(f,owner_boss)>96 && sy(f,owner_boss)<271) {
                        target=sx(f,owner_boss);
                    } else target=84+(policy%6)*12+40*(int)((f->number/190)&1);
                    for(unsigned i=0x68;i<=0x76;i+=2) {
                        const int by=sy(f,i), bx=sx(f,i);
                        if(!bx || (f->attributes[i+1]&2) || by<225 || by>298) continue;
                        const int x0=sx(f,SPR_IDX_SHIP);
                        if(abs(x0-bx)<23 || abs(target-bx)<14) target=bx<120?bx+35:bx-35;
                    }
                }
            }
            if(replacement && !p2) target=122;
            if(restored && f->capture_stage==CAP_RESCUE) rescued=1;
            if(rescued && f->dual_fighter && sx(f,WING_FIGHTER)-sx(f,SPR_IDX_SHIP)==15) {
                dual=1; return 0;
            }
            if(!captured && f->capture_stage==CAP_FREE) {
                for(unsigned i=0x68;i<=0x76;i+=2) {
                    if(!sx(f,i)||(f->attributes[i+1]&2)||sy(f,i)<245||sy(f,i)>295) continue;
                    if(abs(target-sx(f,i))<13) target+=target<120?14:-14;
                }
            }
            // Replay presses two ticks earlier to match the 13-tick cadence.
            // Continuous fire used to produce these pulses silently when the
            // two object slots were free. Explicit input does not depend on
            // the old cap and still runs real capture, turn and rescue logic.
            static const unsigned fire_frames[]={
                870,1198,1206,1246,1254,1598,1606,1646,1654,1670,1998,
                2006,2030,2038,2062,4398,4406,4430,4454,
                7030,7038,7070,7086,7102,7134,7150,7166,7182,7190,7198
            };
            for(unsigned i=0;i<sizeof fire_frames/sizeof fire_frames[0];++i)
                if(f->number==fire_frames[i]) input|=GALAGA_FIRE;
            if(sx(f,SPR_IDX_SHIP)>target+2) input|=GALAGA_LEFT;
            if(sx(f,SPR_IDX_SHIP)<target-2) input|=GALAGA_RIGHT;
            saw_p1_ship|=fighter(f);
        }
    } else if(saw_p1_ship && f->game_state==1) return 0;
    galaga_set_input(input);
    return f->number<42000;
}
int main(int argc,char **argv) {
    if(argc>1) policy=(unsigned)atoi(argv[1]);
    galaga_run(tick,NULL);
    printf("2P capture: captured=%u replacement=%u switched=%u restored=%u rescued=%u dual=%u errors=%u\n",
           captured,replacement,p2,restored,rescued,dual,errors);
    return errors || !dual;
}
