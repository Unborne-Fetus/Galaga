#ifndef GALAGA_NATIVE_H
#define GALAGA_NATIVE_H
#include <stdint.h>
#include "galaga_scores.h"

enum { GALAGA_PLAYING = 3, GALAGA_FIRE_COOLDOWN_TICKS = 13 };
enum GalagaKey {
    GALAGA_LEFT=1, GALAGA_RIGHT=2, GALAGA_FIRE=4,
    GALAGA_START=8, GALAGA_COIN=16, GALAGA_AUTO_FIRE=32, GALAGA_START_P2=65536
};
typedef struct { int x0,y0,dx,dy; } GalagaPointerRocket;
typedef struct {
    uint8_t code[2],pos[2],attr[2],velocity;
    GalagaPointerRocket aim;
} GalagaMobileRocket;
typedef struct GalagaFrame {
    uint64_t number;
    unsigned game_state, stage, reserves, enemies, shots, hits;
    const uint8_t *tiles, *colors, *sprites, *positions, *attributes, *stars;
    uint64_t blast_mask, ship_mask;
    unsigned arcade_best;
    unsigned capture_stage,capture_boss,capture_beam,dual_fighter;
    unsigned player,two_player;
    unsigned star_phase;
    unsigned initials_entry,board_revision;
    uint64_t formation_idle_mask;
    const GalagaMobileRocket *mobile_rockets;
    unsigned mobile_rocket_count;
} GalagaFrame;
typedef int (*GalagaFrameCallback)(const GalagaFrame*, void*);

/* Run recovered game functions; callback returns zero to close the game. */
int galaga_run(GalagaFrameCallback callback, void *user);
void galaga_set_input(unsigned keys);
int galaga_fire_ready(void);
void galaga_fire_launched(void);
void galaga_clear_fire_request(void);
void galaga_set_touch_target(int x);
int galaga_touch_target(void);
void galaga_mobile_rocket_spawn(int pointer);
void galaga_mobile_rocket_reset(void);
void galaga_mobile_rocket_dispose(void);
const GalagaMobileRocket *galaga_mobile_rockets(unsigned *count);
unsigned galaga_get_active_mobile_shots(void);
/* One visual-host aim request, never used by default desktop/arcade input. */
void galaga_set_pointer_aim(unsigned x,unsigned y);
void galaga_pointer_rocket_launch(unsigned slot,unsigned x,unsigned y);
GalagaPointerRocket galaga_pointer_rocket_get(unsigned slot);
void galaga_pointer_rocket_set(unsigned slot,GalagaPointerRocket state);
int galaga_pointer_rocket_step(unsigned slot,int y,int *x);
void galaga_set_saved_best(unsigned score);
void galaga_set_score_table(const GalagaScore *scores);
const GalagaScore *galaga_get_score_table(void);
GalagaScore galaga_get_confirmed_score(void);
void galaga_render_score_table(uint8_t tiles[1024],uint8_t colors[1024]);
unsigned galaga_get_frame(void);
unsigned galaga_get_stage(void);
unsigned galaga_get_two_player(void);
unsigned galaga_get_player_x(void);
unsigned galaga_get_shots(void);
unsigned galaga_get_initials_entry(void);
void galaga_sound_write(unsigned reg, uint8_t value);
extern uint8_t galaga_sound_registers[32];
#endif
