#ifndef GALAGA_CAPTURE_H
#define GALAGA_CAPTURE_H
#include "galag.h"

enum { CAP_FREE, CAP_DIVE, CAP_BEAM, CAP_PULL, CAP_MISS, CAP_CARRY, CAP_HELD, CAP_RESCUE };
enum { CAPTURED_SPRITE=0x00, WING_FIGHTER=0x60 };
int capture_can_launch(void);
void capture_on_launch(uint8 boss);
void capture_begin_dive(uint8 pool);
int capture_owns_motion(uint8 pool);
void capture_reset(void);
void capture_tick(void);
void capture_on_hit(uint8 target,int shot,int flying);
void capture_update_pair(void);
void capture_frame(unsigned *state,unsigned *boss,unsigned *length);
int gctl_is_two_player(void);
void capture_new_game(void);
void capture_suspend(void);
void capture_resume(void);
enum { GALAGA_RESTART_DESTROYED=1, GALAGA_RESTART_CAPTURED=2 };
#endif
