#ifndef GALAGA_NATIVE_H
#define GALAGA_NATIVE_H
#include <stdint.h>

enum { GALAGA_PLAYING = 3 };
enum GalagaKey {
    GALAGA_LEFT=1, GALAGA_RIGHT=2, GALAGA_FIRE=4,
    GALAGA_START=8, GALAGA_COIN=16, GALAGA_AUTO_FIRE=32, GALAGA_START_P2=65536
};
typedef struct GalagaFrame {
    uint64_t number;
    unsigned game_state, stage, reserves, enemies, shots, hits;
    const uint8_t *tiles, *colors, *sprites, *positions, *attributes, *stars;
    uint64_t blast_mask, ship_mask;
    unsigned arcade_best;
    unsigned capture_stage,capture_boss,capture_beam,dual_fighter;
    unsigned player,two_player;
    unsigned star_phase;
} GalagaFrame;
typedef int (*GalagaFrameCallback)(const GalagaFrame*, void*);

/* Run recovered game functions; callback returns zero to close the game. */
int galaga_run(GalagaFrameCallback callback, void *user);
void galaga_set_input(unsigned keys);
void galaga_set_saved_best(unsigned score);
unsigned galaga_get_frame(void);
unsigned galaga_get_stage(void);
unsigned galaga_get_two_player(void);
unsigned galaga_get_player_x(void);
unsigned galaga_get_shots(void);
void galaga_sound_write(unsigned reg, uint8_t value);
extern uint8_t galaga_sound_registers[32];
#endif
