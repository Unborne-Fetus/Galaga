#include "galaga_native.h"
#include "galag.h"
#include "capture.h"
#include "profile.h"
#include <setjmp.h>
#include <stdio.h>
#include <string.h>

static uint8_t tiles[1024], colors[1024], sprite_code[128], sprite_pos[128], sprite_ctrl[128], star_regs[6];
unsigned char *videoram=tiles, *colorram=colors;
unsigned char *spriteram=sprite_code, *spriteram_2=sprite_pos, *spriteram_3=sprite_ctrl;
unsigned char *galaga_starcontrol=star_regs;
uint8 irq_acknowledge_enable_cpu0, irq_acknowledge_enable_cpu1, nmi_acknowledge_enable_cpu2;
uint8_t galaga_sound_registers[32];
static GalagaFrameCallback frame_callback;
static void *callback_user;
static jmp_buf game_exit;
static unsigned input_keys, previous_keys;
static int touch_target=-1;
void galaga_set_touch_target(int x) { touch_target=x>=0&&x<=240?x:-1; }
int galaga_touch_target(void) { return touch_target; }
static uint64_t frame_number,next_shot_frame;
static unsigned fire_buffer;
static unsigned shot_player,shot_stage;
static unsigned star_phase;
static int pending_start;
static unsigned saved_best=GALAGA_SCORE_DEFAULT;
static GalagaScore table[GALAGA_TOP_COUNT];
static unsigned board_revision,initials_entry;
static GalagaScore confirmed_score;
static unsigned aim_x, aim_y, aim_ticks;
static GalagaPointerRocket pointer_rockets[2];
void galaga_set_pointer_aim(unsigned x,unsigned y) {
    aim_x=x>0&&x<240&&y>=32&&y<=285?x:0; aim_y=y;
    aim_ticks=aim_x?GALAGA_FIRE_COOLDOWN_TICKS+2:0;
}
void galaga_pointer_rocket_launch(unsigned slot,unsigned x,unsigned y) {
    if(slot>=2)return;
    GalagaPointerRocket *r=&pointer_rockets[slot];
    *r=(GalagaPointerRocket){0};
    if(!aim_x)return;
    const int dy=(int)y-(int)aim_y;
    *r=(GalagaPointerRocket){(int)x,(int)y,(int)aim_x-(int)x,dy>12?dy:12};
    aim_x=aim_ticks=0;
}
GalagaPointerRocket galaga_pointer_rocket_get(unsigned slot) {
    return slot<2?pointer_rockets[slot]:(GalagaPointerRocket){0};
}
void galaga_pointer_rocket_set(unsigned slot,GalagaPointerRocket state) {
    if(slot<2) pointer_rockets[slot]=state;
}
int galaga_pointer_rocket_step(unsigned slot,int y,int *x) {
    if(slot>=2||!x||!pointer_rockets[slot].dy)return 0;
    const GalagaPointerRocket r=pointer_rockets[slot];
    const int travel=r.y0-y, shift=r.dx*travel;
    *x=r.x0+(shift+(shift>=0?r.dy/2:-r.dy/2))/r.dy;
    return 1;
}
int galaga_fire_ready(void) { return frame_number>=next_shot_frame; }
void galaga_clear_fire_request(void) { fire_buffer=aim_x=aim_ticks=0; }
void galaga_fire_launched(void) {
    next_shot_frame=frame_number+GALAGA_FIRE_COOLDOWN_TICKS;
    galaga_clear_fire_request();
}
void galaga_set_score_table(const GalagaScore *scores) {
    if(scores) memcpy(table,scores,sizeof table);
}
const GalagaScore *galaga_get_score_table(void) { return table; }
GalagaScore galaga_get_confirmed_score(void) { return confirmed_score; }

/* The original score row stores six decimal glyphs, least significant first. */
static unsigned score_from_tiles(unsigned address) {
    unsigned score=0;
    for(int i=5;i>=0;--i) {
        const unsigned glyph=tiles[address+i];
        if(glyph>9 && glyph!=0x24) return 0;
        score=10*score+(glyph==0x24?0:glyph);
    }
    return score;
}
static void restore_best(void) {
    unsigned score=saved_best;
    for(unsigned i=0;i<6;++i) { tiles[0x3ed+i]=score||!i?score%10:0x24;score/=10; }
}
void galaga_set_saved_best(unsigned score) {
    saved_best=score>=GALAGA_SCORE_DEFAULT && score<=GALAGA_SCORE_LIMIT?score:GALAGA_SCORE_DEFAULT;
}


static void score_line_at(uint8_t *t,uint8_t *cmap,unsigned x,unsigned y,const char *text,unsigned color) {
    if(y<2||y>33) return;
    for(;*text && x<28;++text,++x) {
        const unsigned address=(29-x)*32+y-2;
        const char c=*text;
        t[address]=(uint8_t)(c==' '?0x24:c=='-'?0x26:c>='0'&&c<='9'?c-'0':
                                  c>='A'&&c<='Z'?c-'A'+10:0x24);
        cmap[address]=(uint8_t)color;
    }
}
static void score_line(unsigned x,unsigned y,const char *text,unsigned color) {
    score_line_at(tiles,colors,x,y,text,color);
}
static void draw_score_rows(uint8_t *t,uint8_t *c,unsigned y,const GalagaScore *board,unsigned highlight) {
    static const char *const places[]={"1ST","2ND","3RD","4TH","5TH"};
    score_line_at(t,c,3,y,"PLACE   SCORE     NAME",4);
    for(unsigned i=0;i<GALAGA_TOP_COUNT;++i) {
        char number[8];
        const GalagaScore *p=&board[i];
        if(p->points) snprintf(number,sizeof number,"%6u",p->points);
        else memcpy(number,"   ---",7);
        const unsigned style=i==highlight?2:0;
        score_line_at(t,c,3,y+2+2*i,places[i],style);
        score_line_at(t,c,10,y+2+2*i,number,style);
        score_line_at(t,c,20,y+2+2*i,p->points?p->initials:"---",style);
    }
}
void galaga_show_score_rows(void) { draw_score_rows(tiles,colors,17,table,GALAGA_TOP_COUNT); }
void galaga_render_score_table(uint8_t t[1024],uint8_t c[1024]) {
    memset(t,0x24,1024);
    memset(c,0,1024);
    score_line_at(t,c,9,8,"LOCAL TOP 5",2);
    draw_score_rows(t,c,14,table,GALAGA_TOP_COUNT);
    if(!table[0].points) score_line_at(t,c,5,28,"NO RECORDED SCORES",4);
    score_line_at(t,c,7,31,"F4 OR ESC CLOSE",4);
}

void galaga_offer_initials(unsigned player) {
    const unsigned points=score_from_tiles(player?0x3e3:0x3f8);
    const unsigned rank=galaga_scores_rank(table,points);
    if(rank>=GALAGA_TOP_COUNT) return;
    GalagaScore pending[GALAGA_TOP_COUNT];
    memcpy(pending,table,sizeof pending);
    char name[4]="AAA";
    if(!galaga_scores_insert(pending,points,name)) return;
    if(rank==0) b_9AA0[0x0c]=1;
    else b_9AA0[0x10]=(uint8_t)(rank+1);
    unsigned cursor=0,held=0,repeat=0,last=input_keys,confirmed=0;
    initials_entry=1;
    score_line(9,6,"LOCAL TOP 5",2);
    score_line(4,8,"ENTER YOUR INITIALS",4);
    score_line(3,26,"POSTS TO GLOBAL SCORES",4);
    score_line(2,28,"LEFT RIGHT CHANGE LETTER",4);
    score_line(2,30,"FIRE NEXT   START SAVE",4);
    for(unsigned frame=0;frame<1212 && cursor<3;++frame) {
        memcpy(pending[rank].initials,name,4);
        draw_score_rows(tiles,colors,12,pending,rank);
        score_line(20,15+2*rank,"   ",0);
        if((frame&16)==0) score_line(20+cursor,15+2*rank,"-",2);
        _updatescreen(1);
        const unsigned edge=input_keys&~last;
        const unsigned dir=input_keys&(GALAGA_LEFT|GALAGA_RIGHT);
        last=input_keys;
        if(dir!=held) {held=dir;repeat=0;} else if(dir) ++repeat;
        if((dir==GALAGA_LEFT||dir==GALAGA_RIGHT) && (!repeat || (repeat>=18 && repeat%6==0))) {
            if(dir==GALAGA_RIGHT) name[cursor]=name[cursor]=='Z'?'A':(char)(name[cursor]+1);
            else name[cursor]=name[cursor]=='A'?'Z':(char)(name[cursor]-1);
        }
        if(edge&GALAGA_START) {confirmed=1;break;}
        if(edge&GALAGA_FIRE) ++cursor;
    }
    initials_entry=0;
    if(galaga_scores_insert(table,points,name)) {
        confirmed_score=(GalagaScore){0};
        if(confirmed || cursor==3) {
            confirmed_score.points=points;
            memcpy(confirmed_score.initials,name,sizeof name);
        }
        ++board_revision;
    }
    b_9AA0[0x0c]=b_9AA0[0x10]=0;
}

void galaga_set_input(unsigned keys) { input_keys=keys; }
unsigned galaga_get_frame(void) { return (unsigned)frame_number; }
unsigned galaga_get_stage(void) { return plyr_actv.stg_ct; }
unsigned galaga_get_two_player(void) { return (unsigned)gctl_is_two_player(); }
unsigned galaga_get_player_x(void) { return sprite_pos[SPR_IDX_SHIP]; }
unsigned galaga_get_shots(void) { return plyr_actv.shot_ct; }
unsigned galaga_get_initials_entry(void) { return initials_entry; }
void galaga_sound_write(unsigned reg, uint8_t value) { if(reg<32) galaga_sound_registers[reg]=value&15; }
void pengo_sound_w(int reg, int value) { galaga_sound_write((unsigned)reg,(uint8_t)value); }
void c_io_cmd_wait(void) { /* Recovered routine only invokes the startup test sound. */ }

static void update_input(void) {
    unsigned pressed=input_keys&~previous_keys;
    if((pressed&GALAGA_COIN) && io_input[0]<99) ++io_input[0];
    const int needed=(pressed&GALAGA_START_P2)?2:(pressed&GALAGA_START)?1:0;
    if(needed && !pending_start &&
       (glbls9200.game_state==ATTRACT_MODE || glbls9200.game_state==READY_TO_PLAY_MODE)) {
        if(io_input[0]<needed) io_input[0]=(uint8_t)needed;
        pending_start=needed;
    }
    // Credit insertion and start can arrive during the same input tick.
    // Let the board register the coin before asking it to deduct the cost.
    if(pending_start && glbls9200.game_state==READY_TO_PLAY_MODE &&
       io_input[0]>=pending_start && gctl_coin_count_ready()) {
        io_input[0]-=(uint8_t)pending_start;
        pending_start=0;
    }
    io_input[1]=255;
    if(input_keys&GALAGA_LEFT) io_input[1]&=(uint8_t)~8;
    if(input_keys&GALAGA_RIGHT) io_input[1]&=(uint8_t)~2;
    if(glbls9200.game_state==IN_GAME_MODE && !initials_entry) {
        if(pressed&GALAGA_FIRE) fire_buffer=GALAGA_FIRE_COOLDOWN_TICKS+2;
        if(galaga_fire_ready() &&
            (fire_buffer || (input_keys&GALAGA_AUTO_FIRE) || touch_target>=0 || (aim_ticks && aim_x)))
            io_input[1]&=(uint8_t)~16;
        if(fire_buffer) --fire_buffer;
        if(aim_ticks) --aim_ticks;
        else aim_x=0;
    } else {
        // Preserve the recovered title/attract cadence, not the new in-game timer.
        if((pressed&GALAGA_FIRE) || ((input_keys&GALAGA_AUTO_FIRE) && frame_number%8==0))
            io_input[1]&=(uint8_t)~16;
        galaga_clear_fire_request();
    }
    previous_keys=input_keys;
}

int _updatescreen(int blocking) {
    (void)blocking;
    GalagaFrame frame={frame_number,glbls9200.game_state,plyr_actv.stg_ct,
        plyr_actv.fghtrs_resv,b_bugs_actv_nbr,plyr_actv.shot_ct,plyr_actv.hit_ct,
        tiles,colors,sprite_code,sprite_pos,sprite_ctrl,star_regs,0,0,score_from_tiles(0x3ed),0,0,0,plyr_actv.dblfghtr,plyr_actv.plyr_nbr,(unsigned)gctl_is_two_player(),star_phase,initials_entry,board_revision,0};
    if(frame.game_state!=GALAGA_PLAYING) galaga_mobile_rocket_reset();
    if(frame.game_state!=GALAGA_PLAYING || frame.player!=shot_player || frame.stage!=shot_stage) {
        galaga_clear_fire_request();
        next_shot_frame=0;
        shot_player=frame.player; shot_stage=frame.stage;
    }
    frame.mobile_rockets=galaga_mobile_rockets(&frame.mobile_rocket_count);
    capture_frame(&frame.capture_stage,&frame.capture_boss,&frame.capture_beam);
    for(unsigned i=0;i<128;i+=2) {
        unsigned state=sprt_mctl_objs[i].state;
        if(i<0x60 && state==STAND_BY && sprite_pos[i]) frame.formation_idle_mask|=UINT64_C(1)<<(i/2);
        if(state==EXPLODING || (state==ROGUE_FGHTR && sprite_code[i]>=0x20 && sprite_code[i]<=0x2c && (sprite_ctrl[i]&12)==12))
            frame.blast_mask|=UINT64_C(1)<<(i/2);
        else if(i<=SPR_IDX_SHIP && sprite_pos[i] && (i>=0x60 || state==STAND_BY ||
                state==HOME_RTN || state==PTRN_CTL || state==SPAWNING ||
                state==HOMING || state==ROGUE_FGHTR))
            frame.ship_mask|=UINT64_C(1)<<(i/2);
    }
    if(!frame_callback(&frame,callback_user)) longjmp(game_exit,1);
    update_input();
    if(irq_acknowledge_enable_cpu0) cpu0_rst38();
    if(irq_acknowledge_enable_cpu1) cpu1_rst38();
    if(nmi_acknowledge_enable_cpu2) { cpu2_NMI(); cpu2_NMI(); }
    capture_tick();
    // The 05XX executes 65,536 + the signed X-scroll correction cycles
    // per upright frame, versus the 65,535-step LFSR period.
    static const int step[8]={1,2,3,4,-3,-2,-1,0};
    star_phase=star_regs[5]&1?(unsigned)((int)star_phase+65535+step[ds_99B9_star_ctrl[5]&7])%65535u:22u*256u;
    ++frame_number;
    return 0;
}

int galaga_run(GalagaFrameCallback callback, void *user) {
    frame_callback=callback; callback_user=user;
    touch_target=-1; galaga_mobile_rocket_reset();
    input_keys=previous_keys=0; frame_number=next_shot_frame=0; pending_start=0; star_phase=22u*256u;
    shot_player=shot_stage=0; galaga_clear_fire_request();
    confirmed_score=(GalagaScore){0}; board_revision=initials_entry=0; aim_x=aim_y=aim_ticks=0;
    memset(pointer_rockets,0,sizeof pointer_rockets);
    io_input[0]=0; io_input[1]=io_input[2]=255;
    memset(tiles,0,sizeof(tiles)); memset(colors,0,sizeof(colors));
    if(setjmp(game_exit)) { galaga_mobile_rocket_dispose(); return 0; }
    cpu0_init(); cpu1_init(); cpu2_init();
    cpu0_post(); g_init(); restore_best();
    for(;;) g_main();
}
