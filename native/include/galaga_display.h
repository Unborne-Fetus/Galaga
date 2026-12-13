#ifndef GALAGA_DISPLAY_H
#define GALAGA_DISPLAY_H

#include "galaga_media.h"

typedef struct GalagaViewport { int x, y, w, h; } GalagaViewport;

/* Native pixels are 224 by 288, i.e. a 7:9 field, centered at any aspect. */
static inline GalagaViewport galaga_fit_viewport(int output_w, int output_h, int integer_scale) {
    if (output_w < 1 || output_h < 1) return (GalagaViewport){0,0,0,0};
    int width_scale=output_w/GALAGA_WIDTH, height_scale=output_h/GALAGA_HEIGHT;
    int scale=width_scale<height_scale?width_scale:height_scale;
    int width, height;
    if (integer_scale && scale>0) {
        width=GALAGA_WIDTH*scale;
        height=GALAGA_HEIGHT*scale;
    } else {
        int width_units=output_w/7, height_units=output_h/9;
        scale=width_units<height_units?width_units:height_units;
        width=scale*7; height=scale*9;
    }
    return (GalagaViewport){(output_w-width)/2,(output_h-height)/2,width,height};
}

/* The original logic/video producer ticks every 16.5 ms (2000/33 Hz).
   Draw 99 of every 100 ticks: 99/100 x 2000/33 = 60 presentations/sec. */
static inline int galaga_render_tick(uint64_t frame) { return frame%100!=99; }

#endif
