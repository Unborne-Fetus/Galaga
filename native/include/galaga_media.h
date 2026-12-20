#ifndef GALAGA_MEDIA_H
#define GALAGA_MEDIA_H
#include "galaga_native.h"
#include <stddef.h>
enum { GALAGA_WIDTH=224, GALAGA_HEIGHT=288, GALAGA_AUDIO_RATE=48000, GALAGA_SAMPLES_PER_FRAME=792 };
extern const uint8_t galaga_waveforms[256], galaga_palette[32];
extern const uint8_t galaga_character_colors[256], galaga_sprite_colors[256];
extern const uint8_t galaga_characters[4096], galaga_sprites[8192];
/* One 8-pixel bitmap row from the arcade character generator. */
uint8_t galaga_glyph_row(char letter,unsigned y);
void galaga_draw(const GalagaFrame *frame, uint32_t pixels[GALAGA_WIDTH*GALAGA_HEIGHT]);
void galaga_mix_audio(int16_t *samples, size_t count);
/* Count is interleaved stereo sample frames. A negative listener selects the
 * arcade mix; otherwise listener_x is the cockpit camera in board pixels. */
void galaga_mix_stereo(const GalagaFrame *,int16_t *samples,size_t count,int original,int listener_x);
#endif
