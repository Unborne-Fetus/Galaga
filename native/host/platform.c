#include "galaga_native.h"
#include "galag.h"
#include "capture.h"
#include "profile.h"
#include <setjmp.h>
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
static uint64_t frame_number;
static unsigned star_phase;
static int pending_start;
static unsigned saved_best=GALAGA_SCORE_DEFAULT;

/* The original score row stores six decimal glyphs, least significant first. */
static unsigned best_from_tiles(void) {
    unsigned score=0;
    for(int i=5;i>=0;--i) {
        const unsigned glyph=tiles[0x3ed+i];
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


void galaga_set_input(unsigned keys) { input_keys=keys; }
unsigned galaga_get_frame(void) { return (unsigned)frame_number; }
unsigned galaga_get_stage(void) { return plyr_actv.stg_ct; }
unsigned galaga_get_two_player(void) { return (unsigned)gctl_is_two_player(); }
unsigned galaga_get_player_x(void) { return sprite_pos[SPR_IDX_SHIP]; }
unsigned galaga_get_shots(void) { return plyr_actv.shot_ct; }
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
    if((pressed&GALAGA_FIRE) || ((input_keys&GALAGA_AUTO_FIRE) && frame_number%8==0)) io_input[1]&=(uint8_t)~16;
    previous_keys=input_keys;
}

int _updatescreen(int blocking) {
    (void)blocking;
    GalagaFrame frame={frame_number,glbls9200.game_state,plyr_actv.stg_ct,
        plyr_actv.fghtrs_resv,b_bugs_actv_nbr,plyr_actv.shot_ct,plyr_actv.hit_ct,
        tiles,colors,sprite_code,sprite_pos,sprite_ctrl,star_regs,0,0,best_from_tiles(),0,0,0,plyr_actv.dblfghtr,plyr_actv.plyr_nbr,(unsigned)gctl_is_two_player(),star_phase};
    capture_frame(&frame.capture_stage,&frame.capture_boss,&frame.capture_beam);
    for(unsigned i=0;i<128;i+=2) {
        unsigned state=sprt_mctl_objs[i].state;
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
    input_keys=previous_keys=0; frame_number=0; pending_start=0; star_phase=22u*256u;
    io_input[0]=0; io_input[1]=io_input[2]=255;
    memset(tiles,0,sizeof(tiles)); memset(colors,0,sizeof(colors));
    if(setjmp(game_exit)) return 0;
    cpu0_init(); cpu1_init(); cpu2_init();
    cpu0_post(); g_init(); restore_best();
    for(;;) g_main();
}
