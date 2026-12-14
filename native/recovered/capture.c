/* Native host integration for the recovered capture routines.
 * The retreat and dock paths are an approximation; core rules and sprite
 * register positions follow the original gg1-3 / gg1-2_fx routines. */
#include "capture.h"

#define SLOT_NONE 0xff
static uint8 boss_slot=SLOT_NONE, motion_slot=SLOT_NONE, state;
static int destination_x, start_x, start_y, link_start_y, beam_length;
static int span, frame, spin;
static uint8 carried_sprite=SLOT_NONE;
static uint8 suspended_carriers[2]={SLOT_NONE,SLOT_NONE};

static int y_at(unsigned slot) {
    return mrw_sprite.posn[slot].b1+256*(mrw_sprite.ctrl[slot].b1&1);
}
static void set_pos(unsigned slot,int x,int y) {
    mrw_sprite.posn[slot].b0=(uint8)x;
    mrw_sprite.posn[slot].b1=(uint8)y;
    mrw_sprite.ctrl[slot].b1=(uint8)((y>>8)&1);
}
static void put_ship(unsigned slot,int x,int y,uint8 art,uint8 color) {
    set_pos(slot,x,y);
    mrw_sprite.cclr[slot].b0=art;
    mrw_sprite.cclr[slot].b1=color;
    mrw_sprite.ctrl[slot].b0=0;
}
static int blend(int from,int to,int time,int total) {
    return (from*(total-time)+to*time)/total;
}
static int clamp(int v,int lo,int hi) {return v<lo?lo:v>hi?hi:v;}
static int home_x(void) {
    return fmtn_hpos.spcoords[sprt_fmtn_hpos_ord_lut[boss_slot+1]].pair.b0;
}
static int home_y(void) {
    return fmtn_hpos.spcoords[sprt_fmtn_hpos_ord_lut[boss_slot]].word&0x1ff;
}
static int controls_on(void) {return task_actv_tbl_0[0x14] && task_actv_tbl_0[0x15];}
static void controls(int on) {
    task_actv_tbl_0[0x14]=task_actv_tbl_0[0x15]=cpu1_task_en[0x05]=(uint8)on;
}
static void finish_capture(void) {
    boss_slot=motion_slot=carried_sprite=SLOT_NONE;
    state=CAP_FREE;
    beam_length=0;
    plyr_actv.bmbr_boss_cflag=0;
    plyr_actv.bmbr_boss_captr=1;
    b_9AA0[5]=b_9AA0[6]=b_9AA0[0x11]=0;
}
void capture_reset(void) {
    if(state!=CAP_FREE && carried_sprite!=SLOT_NONE) {
        mrw_sprite.posn[carried_sprite].b0=0;
        sprt_mctl_objs[carried_sprite].state=INACTIVE;
    }
    finish_capture();
}
void capture_new_game(void) {
    suspended_carriers[0]=suspended_carriers[1]=SLOT_NONE;
    capture_reset();
}
void capture_suspend(void) {
    suspended_carriers[plyr_actv.plyr_nbr&1]=
        state==CAP_HELD && plyr_actv.fghtrs_resv!=SLOT_NONE?boss_slot:SLOT_NONE;
    // The held fighter is reconstructed from its owner, not a normal enemy rack entry.
    capture_reset();
}
void capture_resume(void) {
    const unsigned p=plyr_actv.plyr_nbr&1;
    const uint8 boss=suspended_carriers[p];
    suspended_carriers[p]=SLOT_NONE;
    if(boss>=0x60 || sprt_mctl_objs[boss].state!=STAND_BY) return;
    capture_on_launch(boss);
    state=CAP_HELD;
    motion_slot=SLOT_NONE;
    carried_sprite=(uint8)(boss&7);
    frame=121; // do not replay or clear the original capture announcement
    sprt_mctl_objs[carried_sprite].state=STAND_BY;
}
int capture_can_launch(void) {
    return state==CAP_FREE && !plyr_actv.dblfghtr && glbls9200.game_state==IN_GAME_MODE &&
           glbls9200.glbl_enemy_enbl && controls_on();
}
void capture_on_launch(uint8 boss) {
    boss_slot=boss;
    plyr_actv.bmbr_boss_captr=boss;
    plyr_actv.bmbr_boss_cflag=1;
}
void capture_begin_dive(uint8 pool) {
    if(pool>=12 || mctl_mpool[pool].b10!=boss_slot || boss_slot>=0x60) return;
    motion_slot=pool;
    state=CAP_DIVE;
    destination_x=clamp(((mrw_sprite.posn[SPR_IDX_SHIP].b0+3)&0xf8)+1,0x29,0xc9);
    start_x=mrw_sprite.posn[boss_slot].b0;
    start_y=y_at(boss_slot);
    span=48;
    frame=0;
    // Keep the motion-pool entry busy until the boss rejoins the formation.
    sprt_mctl_objs[boss_slot].state=HOMING;
}
int capture_owns_motion(uint8 pool) {
    return pool==motion_slot && state>=CAP_DIVE && state<=CAP_CARRY;
}
static void go_home(int carrying) {
    state=carrying?CAP_CARRY:CAP_MISS;
    beam_length=0;
    start_x=mrw_sprite.posn[boss_slot].b0;
    start_y=y_at(boss_slot);
    frame=0;
    span=88;
    b_9AA0[5]=b_9AA0[6]=0;
}
static void put_held(int x,int y) {
    put_ship(carried_sprite,x,clamp(y-24,40,300),7,7);
}
void capture_on_hit(uint8 target,int shot,int flying) {
    if(state==CAP_FREE) {
        if(target==boss_slot) finish_capture(); // shot before the dive token.
        return;
    }
    if(state==CAP_HELD && target==carried_sprite) {
        mrw_sprite.posn[target].b0=0;
        sprt_mctl_objs[target].state=INACTIVE;
        finish_capture();
        return;
    }
    if(target!=boss_slot) return;
    if(state==CAP_HELD && shot && flying && controls_on() && mrw_sprite.posn[carried_sprite].b0) {
        start_x=mrw_sprite.posn[carried_sprite].b0;
        start_y=y_at(carried_sprite);
        frame=0;
        spin=0;
        state=CAP_RESCUE;
        b_9AA0[0x11]=1;
        // Leave the player in control during the spin, then take over for docking.
        return;
    }
    if(state==CAP_HELD && carried_sprite!=SLOT_NONE) {
        // Killing the carrier in formation does not recover the fighter.
        if(carried_sprite!=SLOT_NONE) {
            mrw_sprite.posn[carried_sprite].b0=0;
            sprt_mctl_objs[carried_sprite].state=INACTIVE;
        }
        finish_capture();
        return;
    }
    if(state==CAP_PULL || state==CAP_CARRY) {
        put_ship(SPR_IDX_SHIP,0x7a,0x129,6,9);
        controls(1);
    }
    finish_capture();
}
void capture_update_pair(void) {
    if(plyr_actv.dblfghtr && mrw_sprite.posn[SPR_IDX_SHIP].b0) {
        put_ship(WING_FIGHTER,mrw_sprite.posn[SPR_IDX_SHIP].b0+15,y_at(SPR_IDX_SHIP),6,9);
        sprt_mctl_objs[WING_FIGHTER].state=INACTIVE;
    }
}
void capture_frame(unsigned *phase,unsigned *boss,unsigned *length) {
    *phase=state;
    *boss=boss_slot;
    *length=(unsigned)beam_length;
}
void capture_tick(void) {
    if(state==CAP_FREE) return;
    if(glbls9200.game_state!=IN_GAME_MODE) {capture_reset();return;}
    ++frame;
    switch(state) {
    case CAP_DIVE:
        set_pos(boss_slot,blend(start_x,destination_x,frame,span),blend(start_y,0xd1,frame,span));
        if(frame==span) {
            state=CAP_BEAM;frame=0;span=64;beam_length=8;
            b_9AA0[5]=1;
        }
        break;
    case CAP_BEAM: {
        beam_length=clamp(1+frame/4,1,10)*8;
        const int fighter=mrw_sprite.posn[SPR_IDX_SHIP].b0;
        if(frame>=17 && controls_on() && fighter>0 && fighter>=destination_x-27 && fighter<destination_x+27) {
            controls(0);
            state=CAP_PULL;
            frame=0;
            span=76;
            link_start_y=y_at(SPR_IDX_SHIP);
            start_x=fighter;
            b_9AA0[6]=1;
            carried_sprite=(uint8)(boss_slot&7);
            return;
        }
        if(frame>=span || glbls9200.restart_stage) go_home(0);
        break;
    }
    case CAP_PULL:
        beam_length=clamp(span-frame,0,10)*8;
        put_ship(SPR_IDX_SHIP,blend(start_x,destination_x,frame,span),
                 blend(link_start_y,0xdf,frame,span),(uint8)((frame/3)%7),frame>span/2?7:9);
        if(frame>=span) go_home(1);
        break;
    case CAP_MISS:
    case CAP_CARRY: {
        const int x=blend(start_x,home_x(),frame,span),y=blend(start_y,home_y(),frame,span);
        set_pos(boss_slot,x,y);
        if(state==CAP_CARRY) {
            put_held(x,y);
            mrw_sprite.posn[SPR_IDX_SHIP].b0=0;
        }
        if(frame>=span) {
            sprt_mctl_objs[boss_slot].state=STAND_BY;
            mrw_sprite.cclr[boss_slot].b0=(mrw_sprite.cclr[boss_slot].b0&0xf8)|6;
            mrw_sprite.ctrl[boss_slot].b0=0;
            mctl_mpool[motion_slot].b13=0;
            motion_slot=SLOT_NONE;
            if(state==CAP_CARRY) {
                sprt_mctl_objs[carried_sprite].state=STAND_BY;
                glbls9200.restart_stage=GALAGA_RESTART_CAPTURED;
                state=CAP_HELD;
                frame=0;
                j_string_out_pe(1,(uint16)-1,0x0A); // FIGHTER CAPTURED
            } else finish_capture();
        }
        break;
    }
    case CAP_HELD:
        if(mrw_sprite.posn[boss_slot].b0)
            put_held(mrw_sprite.posn[boss_slot].b0,y_at(boss_slot));
        else mrw_sprite.posn[carried_sprite].b0=0;
        if(frame==120) for(int i=0;i<16;++i) m_tile_ram[0x02f1-i*32]=0x24;
        break;
    case CAP_RESCUE:
        if(frame<94) {
            put_ship(carried_sprite,start_x,start_y,(uint8)((frame/3)%7),9);
            spin=0;
        } else {
            if(!spin) { controls(0);spin=1; }
            const int t=clamp(frame-94,0,64);
            const int player=mrw_sprite.posn[SPR_IDX_SHIP].b0;
            put_ship(carried_sprite,blend(start_x,clamp(player+15,17,224),t,64),
                     blend(start_y,0x129,t,64),6,9);
            if(t==64) {
                mrw_sprite.posn[carried_sprite].b0=0;
                sprt_mctl_objs[carried_sprite].state=INACTIVE;
                if(player) {
                    if(player>209) mrw_sprite.posn[SPR_IDX_SHIP].b0=209;
                    plyr_actv.dblfghtr=1;
                    capture_update_pair();
                } else {
                    put_ship(SPR_IDX_SHIP,0x7a,0x129,6,9);
                    glbls9200.restart_stage=0;
                }
                controls(1);
                finish_capture();
            }
        }
        break;
    default: finish_capture(); break;
    }
}
