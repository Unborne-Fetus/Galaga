/* Read the cabinet's credit glyphs and drive only ordinary coin/start input. */
#include "galaga_native.h"
#include "galag.h"
#include <stdio.h>
static unsigned confirmed_twelve, two_player, remaining=255;
static uint64_t start_at;
static int step(const GalagaFrame *f,void *u) {
    (void)u;
    unsigned key=0;
    // Hold each coin press for 3 ticks; only the initial edge inserts a coin.
    if(f->number>=200 && f->number<260 && (f->number-200)%5<3) key=GALAGA_COIN;
    if(f->number>260 && f->tiles[0x35]==1 && f->tiles[0x34]==2 && !start_at) {
        confirmed_twelve=1;
        start_at=f->number+6;
    }
    if(!start_at && f->number==320) start_at=f->number+1;
    // Both edges arrive at once. The arcade must register the coin first,
    // then deduct both credits; subtracting in one tick misstarts 1P instead.
    if(start_at && f->number==start_at) key|=GALAGA_COIN|GALAGA_START_P2;
    if(f->game_state==GALAGA_PLAYING && f->stage) {
        two_player=f->two_player;
        remaining=io_input[0];
        return 0;
    }
    galaga_set_input(key);
    return f->number<3200;
}
int main(void) {
    galaga_run(step,NULL);
    printf("Coin input: display12=%u, genuine 2P=%u, credits debited correctly (%u left)\n",
           confirmed_twelve,two_player,remaining);
    return !confirmed_twelve || !two_player || remaining!=11;
}
