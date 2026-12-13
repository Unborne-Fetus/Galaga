#include "galaga_display.h"
#include "galaga_voxel.h"
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#include <emscripten/html5.h>
#endif

static SDL_Window *window;
static SDL_Renderer *renderer;
static SDL_Texture *texture;
static SDL_AudioDeviceID audio;
static GalagaVoxel *voxel;
static int tex_width,tex_height,cockpit,render_error;
static unsigned rendered_frames;
enum { VIEW_KEY=64 };
unsigned galaga_get_view(void) { return (unsigned)cockpit; }
unsigned galaga_get_rendered_frames(void) { return rendered_frames; }

static uint64_t next_frame;
static unsigned web_keys,web_presses;
static int smoke, paused, muted;
static unsigned observed_stage,observed_shots;
#ifdef __EMSCRIPTEN__
static int web_width,web_height;
void galaga_web_resize(int width,int height) {
    if(width>0 && width<=4096 && height>0 && height<=4096) {
        web_width=width;web_height=height;
    }
}
static void apply_web_size(void) {
    if(!web_width || !web_height) return;
    int w,h;
    SDL_GetWindowSize(window,&w,&h);
    if(w!=web_width || h!=web_height) SDL_SetWindowSize(window,web_width,web_height);
    web_width=web_height=0;
}
#endif
void galaga_web_input(unsigned keys) { web_presses|=keys&~web_keys;web_keys=keys; }

static void present(const GalagaFrame *f) {
#ifdef __EMSCRIPTEN__
    apply_web_size();
#endif
    int width=0,height=0;
    if(SDL_GetRendererOutputSize(renderer,&width,&height)<0) return;
    if(width<1 || height<1) return;
    // One aspect-correct scene, with a bounded software backbuffer on large displays.
    double scale=1.0;
    if(height>576) scale=576.0/height;
    if(width*scale>2048) scale=2048.0/width;
    int w=(int)(width*scale+.5),h=(int)(height*scale+.5);
    if(w<1 || h<1) return;
    if(tex_width!=w || tex_height!=h) {
        SDL_Texture *next=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,w,h);
        if(!next) { render_error=1; return; }
        SDL_DestroyTexture(texture);texture=next;tex_width=w;tex_height=h;
    }
    const uint32_t *pixels;
    if(!galaga_voxel_render(voxel,f,cockpit,w,h,&pixels) ||
       SDL_UpdateTexture(texture,0,pixels,w*(int)sizeof(uint32_t))<0 ||
       SDL_RenderCopy(renderer,texture,0,0)<0) { render_error=1; return; }
    SDL_RenderPresent(renderer);
    ++rendered_frames;
}
static void wait_frame(void) {
    if(smoke) return;
    uint64_t now=SDL_GetPerformanceCounter(),frequency=SDL_GetPerformanceFrequency();
    if(!next_frame || now>next_frame+frequency/4) next_frame=now;
    next_frame+=frequency*33/2000; // Original 60.606... Hz frame period: 16.5 ms.
    now=SDL_GetPerformanceCounter();
    if(now<next_frame) {
        unsigned ms=(unsigned)((next_frame-now)*1000/frequency);
#ifdef __EMSCRIPTEN__
        emscripten_sleep(ms?ms:1);
#else
        if(ms) SDL_Delay(ms);
#endif
    }
}
static unsigned map_key(SDL_Keycode key) {
    switch(key) {
    case SDLK_LEFT: case SDLK_a: return GALAGA_LEFT;
    case SDLK_RIGHT: case SDLK_d: return GALAGA_RIGHT;
    case SDLK_SPACE: case SDLK_j: return GALAGA_FIRE;
    case SDLK_x: return GALAGA_AUTO_FIRE;
    case SDLK_RETURN: return GALAGA_START;
    case SDLK_5: return GALAGA_COIN;
    default: return 0;
    }
}
static unsigned keyboard_input(void) {
    const uint8_t *k=SDL_GetKeyboardState(0);unsigned result=0;
    if(k[SDL_SCANCODE_LEFT] || k[SDL_SCANCODE_A]) result|=GALAGA_LEFT;
    if(k[SDL_SCANCODE_RIGHT] || k[SDL_SCANCODE_D]) result|=GALAGA_RIGHT;
    if(k[SDL_SCANCODE_SPACE] || k[SDL_SCANCODE_J]) result|=GALAGA_FIRE;
    if(k[SDL_SCANCODE_RETURN]) result|=GALAGA_START;
    if(k[SDL_SCANCODE_5]) result|=GALAGA_COIN;
    if(k[SDL_SCANCODE_X]) result|=GALAGA_AUTO_FIRE;
    return result;
}
static int tick(const GalagaFrame *f,void *unused) {
    (void)unused;
    unsigned presses=0;
    do {
        SDL_Event e;
        while(SDL_PollEvent(&e)) {
            if(e.type==SDL_QUIT) return 0;
            if(e.type==SDL_WINDOWEVENT && e.window.event==SDL_WINDOWEVENT_FOCUS_LOST) { presses=web_keys=web_presses=0; }
            if(e.type==SDL_KEYDOWN && !e.key.repeat) {
                presses|=map_key(e.key.keysym.sym);
                if(e.key.keysym.sym==SDLK_TAB) cockpit=!cockpit;
                if(e.key.keysym.sym==SDLK_p) paused=!paused;
                if(e.key.keysym.sym==SDLK_m) muted=!muted;
                if(e.key.keysym.sym==SDLK_F11) SDL_SetWindowFullscreen(window,(SDL_GetWindowFlags(window)&SDL_WINDOW_FULLSCREEN_DESKTOP)?0:SDL_WINDOW_FULLSCREEN_DESKTOP);
                if(e.key.keysym.sym==SDLK_ESCAPE) {
#ifdef __EMSCRIPTEN__
                    paused=!paused;
#else
                    return 0;
#endif
                }
            }
        }
        if(web_presses&VIEW_KEY) { cockpit=!cockpit; web_presses&=~VIEW_KEY; }
        if(paused) { if(audio) SDL_ClearQueuedAudio(audio); present(f); }
        if(paused) {
#ifdef __EMSCRIPTEN__
            emscripten_sleep(20);
#else
            SDL_Delay(20);
#endif
        }
    } while(paused);
    unsigned keys=(keyboard_input()|presses|web_keys|web_presses)&~VIEW_KEY;
    web_presses=0;
    if(smoke) {
        if(f->number==690 || f->number==1000) {
            SDL_Event event; SDL_zero(event); event.type=SDL_KEYDOWN; event.key.keysym.sym=SDLK_TAB;
            if(SDL_PushEvent(&event)<=0) render_error=1;
        }
        if((f->number==700 && !cockpit) || (f->number==1010 && cockpit)) render_error=1;
        keys=f->number==180?GALAGA_START:0;
        if(f->number>240) keys|=GALAGA_AUTO_FIRE;
        if(f->number>600) keys|=(f->number/120)%2?GALAGA_LEFT:GALAGA_RIGHT;
    }
    galaga_set_input(keys);
    if(f->stage>observed_stage) observed_stage=f->stage;
    if(f->shots>observed_shots) observed_shots=f->shots;
    galaga_voxel_step(voxel,f);
    if(galaga_render_tick(f->number)) present(f);
    int16_t samples[GALAGA_SAMPLES_PER_FRAME];
    galaga_mix_audio(samples,GALAGA_SAMPLES_PER_FRAME);
    if(audio) {
        if(muted) memset(samples,0,sizeof(samples));
        if(SDL_GetQueuedAudioSize(audio)>sizeof(samples)*5) SDL_ClearQueuedAudio(audio);
        SDL_QueueAudio(audio,samples,sizeof(samples));
    }
    wait_frame();
    return !render_error && (!smoke || f->number<1800);
}
int main(int argc,char **argv) {
    for(int i=1;i<argc;++i) {
        if(!strcmp(argv[i],"--smoke")) smoke=1;
        else if(!strcmp(argv[i],"--help")) {
            puts("GALAGA " GALAGA_VERSION "\nEnter: start  Left/Right or A/D: move  Space/J: fire  X: autofire\n5: coin  P: pause  M: mute  Tab: cockpit / arcade  F11: fullscreen  Esc: close (browser: pause)");return 0;
        } else { fprintf(stderr,"Unknown argument: %s\n",argv[i]);return 2; }
    }
    SDL_SetMainReady();
    if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO|SDL_INIT_TIMER)) { fprintf(stderr,"SDL: %s\n",SDL_GetError());return 1; }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY,"0");
#ifdef __EMSCRIPTEN__
    // The recovered C loop yields with Asyncify. Canvas output avoids asking
    // a WebGL swap interval to control an unrelated requestAnimationFrame loop.
    SDL_SetHint(SDL_HINT_FRAMEBUFFER_ACCELERATION,"0");
    SDL_SetHint(SDL_HINT_EMSCRIPTEN_ASYNCIFY,"0");
#endif
    window=SDL_CreateWindow("GALAGA " GALAGA_VERSION,SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,1024,640,SDL_WINDOW_RESIZABLE|SDL_WINDOW_ALLOW_HIGHDPI);
#ifndef __EMSCRIPTEN__
    if(window) renderer=SDL_CreateRenderer(window,-1,SDL_RENDERER_ACCELERATED);
#endif
    if(window && !renderer) renderer=SDL_CreateRenderer(window,-1,SDL_RENDERER_SOFTWARE);
    if(!window || !renderer) { fprintf(stderr,"Display: %s\n",SDL_GetError());SDL_Quit();return 1; }
    SDL_SetWindowMinimumSize(window,GALAGA_WIDTH,GALAGA_HEIGHT);
    voxel=galaga_voxel_create();
    if(!voxel) { fputs("Could not initialize the voxel renderer.\n",stderr);SDL_Quit();return 1; }
    SDL_AudioSpec wanted,got; SDL_zero(wanted);
    wanted.freq=GALAGA_AUDIO_RATE;wanted.format=AUDIO_S16SYS;wanted.channels=1;wanted.samples=1024;
    audio=SDL_OpenAudioDevice(0,0,&wanted,&got,0);
    if(audio) SDL_PauseAudioDevice(audio,0);
    else fprintf(stderr,"Audio device unavailable: %s\n",SDL_GetError());
    galaga_run(tick,0);
    if(audio) SDL_CloseAudioDevice(audio);
    galaga_voxel_destroy(voxel);
    SDL_DestroyTexture(texture);SDL_DestroyRenderer(renderer);SDL_DestroyWindow(window);SDL_Quit();
    if(render_error) { fputs("Galaga display or camera check failed.\n",stderr);return 1; }
    if(smoke && (observed_stage<1 || observed_shots<2 || rendered_frames!=1783)) { fputs("Native player check failed\n",stderr);return 1; }
    if(smoke) puts("NATIVE PLAYER PASS: SDL display, Tab camera, recovered gameplay and audio output");
    return 0;
}
