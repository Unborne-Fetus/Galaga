#include "galaga_display.h"
#include "galaga_voxel.h"
#include <SDL.h>
#include "pause_menu.h"
#include "galaga_updates.h"
#include "profile.h"
#include "render_budget.h"
#ifdef _WIN32
#include <windows.h>
#endif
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
static int tex_width,tex_height,cockpit,arcade_pixels,classic_audio,render_error;
static unsigned rendered_frames;
static GalagaRenderBudget voxel_budget;
enum { VIEW_KEY=64, PAUSE_KEY=128, MUTE_KEY=256, PIXEL_KEY=8192, SOUND_KEY=16384, HOST_KEYS=VIEW_KEY|PAUSE_KEY|MUTE_KEY|PIXEL_KEY|SOUND_KEY };
#ifndef __EMSCRIPTEN__
static int pause_selection, pause_smoke_seen;
static SDL_GameController *pad;
static unsigned pad_previous;
static int pad_axis, smoke_pad_index=-1;
static unsigned smoke_pad_x;
static char *profile_path;
static unsigned resume_blocked;

#endif
unsigned galaga_get_view(void) { return (unsigned)cockpit; }
unsigned galaga_get_rendered_frames(void) { return rendered_frames; }

static uint64_t next_frame;
static unsigned web_keys,web_presses;
static int smoke, paused, muted;
static unsigned observed_stage,observed_shots;
static GalagaProfile profile={GALAGA_SCORE_DEFAULT,0,0,0,0};
static int profile_dirty;
static uint64_t profile_write_frame;

static void load_profile(void) {
    char data[64]={0};
    if(smoke) return;
#ifdef __EMSCRIPTEN__
    EM_ASM({
        try {
            const value=localStorage.getItem('galaga.profile.v1');
            if(value&&value.length<$1){
                for(let i=0;i<value.length;i++) {
                    const ch=value.charCodeAt(i);
                    HEAPU8[$0+i]=ch>0&&ch<128?ch:63;
                }
                HEAPU8[$0+value.length]=0;
            }
        } catch {}
    },data,sizeof data);
#else
    char *base=SDL_GetPrefPath("GalagaRemaster","Galaga");
    if(base) {
        size_t len=strlen(base)+sizeof "profile.txt";
        profile_path=SDL_malloc(len);
        if(profile_path) snprintf(profile_path,len,"%sprofile.txt",base);
        SDL_free(base);
    }
    SDL_RWops *file=profile_path?SDL_RWFromFile(profile_path,"rb"):NULL;
    if(file) {
        const size_t n=SDL_RWread(file,data,1,sizeof data);
        SDL_RWclose(file);
        if(n==sizeof data || memchr(data,0,n)) data[0]=0;
    }
#endif
    profile=galaga_profile_parse(data);
    cockpit=profile.cockpit;
    muted=profile.muted;
    arcade_pixels=profile.original;
    classic_audio=profile.classic_audio;
    galaga_set_saved_best(profile.best);
}
static void save_profile(void) {
    char data[64];
    if(!profile_dirty || smoke) return;
    profile.cockpit=cockpit;
    profile.muted=muted;
    profile.original=arcade_pixels;
    profile.classic_audio=classic_audio;
    if(!galaga_profile_format(data,sizeof data,profile)) return;
#ifdef __EMSCRIPTEN__
    if(EM_ASM_INT({
        try {
            let value='';
            for(let i=0;i<$1&&HEAPU8[$0+i];i++)value+=String.fromCharCode(HEAPU8[$0+i]);
            localStorage.setItem('galaga.profile.v1',value);return 1;
        } catch {return 0;}
    },data,sizeof data)) profile_dirty=0;
#else
    if(!profile_path) return;
    size_t len=strlen(profile_path)+sizeof ".tmp";
    char *temporary=SDL_malloc(len);
    if(!temporary) return;
    snprintf(temporary,len,"%s.tmp",profile_path);
    SDL_RWops *file=SDL_RWFromFile(temporary,"wb");
    if(file) {
        const size_t n=strlen(data);
        const int written=SDL_RWwrite(file,data,1,n)==n;
        const int closed=SDL_RWclose(file)==0;
        if(written && closed) {
#ifdef _WIN32
            wchar_t *src=(wchar_t *)SDL_iconv_string("UTF-16LE","UTF-8",temporary,strlen(temporary)+1);
            wchar_t *dst=(wchar_t *)SDL_iconv_string("UTF-16LE","UTF-8",profile_path,strlen(profile_path)+1);
            if(src && dst && MoveFileExW(src,dst,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)) profile_dirty=0;
            if(profile_dirty && src) DeleteFileW(src);
            SDL_free(src);SDL_free(dst);
#else
            if(rename(temporary,profile_path)==0) profile_dirty=0;
#endif
        }
    }
#ifndef _WIN32
    if(profile_dirty && file) remove(temporary);
#endif
    SDL_free(temporary);
#endif
}
static void announce_view(void) {
#ifdef __EMSCRIPTEN__
    EM_ASM({if(Module.galagaShowView)Module.galagaShowView(!!$0,!!$1);},cockpit,arcade_pixels);
#endif
}
static void toggle_view(void) {
    cockpit=!cockpit;
    profile_dirty=1;
    save_profile();
    announce_view();
}
static void toggle_pixels(void) {
    arcade_pixels=!arcade_pixels;
    /* In a pause menu keep the active camera; F2 outside pause previews overhead. */
    if(!paused) cockpit=0;
    profile_dirty=1;
    save_profile();
    announce_view();
}
#ifdef __EMSCRIPTEN__
static int web_width,web_height,web_playing;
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

static void show_pause(int show) {
    paused=show;
    if(show) save_profile();
    if(audio) SDL_ClearQueuedAudio(audio);
    next_frame=0;
#ifndef __EMSCRIPTEN__
    if(show) pause_selection=0;
    else resume_blocked=GALAGA_START|GALAGA_START_P2|GALAGA_FIRE|GALAGA_AUTO_FIRE|GALAGA_COIN;
#else
    EM_ASM({if (Module.galagaShowPause) Module.galagaShowPause(!!$0);},show);
#endif
}
static void toggle_mute(void) {
    muted=!muted;
    profile_dirty=1;
    save_profile();
    if(audio) SDL_ClearQueuedAudio(audio);
#ifdef __EMSCRIPTEN__
    EM_ASM({if (Module.galagaShowMute) Module.galagaShowMute(!!$0);},muted);
#endif
}
static void announce_audio(void) {
#ifdef __EMSCRIPTEN__
    EM_ASM({if(Module.galagaShowAudio)Module.galagaShowAudio(!!$0);},classic_audio);
#endif
}
static void toggle_audio(void) {
    classic_audio=!classic_audio;
    profile_dirty=1;
    save_profile();
    announce_audio();
}
static void present(const GalagaFrame *f) {
#ifdef __EMSCRIPTEN__
    apply_web_size();
#endif
    int width=0,height=0;
    if(SDL_GetRendererOutputSize(renderer,&width,&height)<0) return;
    if(width<1 || height<1) return;
    const int original=!cockpit && arcade_pixels;
    const int adaptive=cockpit && !paused && !smoke && f->game_state==GALAGA_PLAYING;
    const uint64_t started=adaptive?SDL_GetPerformanceCounter():0;
    SDL_Rect destination, *target=NULL;
    int w,h;
    if(original) {
        w=GALAGA_WIDTH;h=GALAGA_HEIGHT;
        const double fit=width/(double)w<height/(double)h?width/(double)w:height/(double)h;
        const double scale=fit>=1.0?(int)fit:fit;
        destination.w=(int)(w*scale);destination.h=(int)(h*scale);
        if(destination.w<1 || destination.h<1) return;
        destination.x=(width-destination.w)/2;destination.y=(height-destination.h)/2;
        target=&destination;
        SDL_SetRenderDrawColor(renderer,0,0,0,255);
        SDL_RenderClear(renderer);
    } else {
        // One aspect-correct scene, with a bounded software backbuffer on large displays.
        double scale=1.0;
        const int budget=cockpit && !smoke?galaga_render_height(&voxel_budget):576;
        if(height>budget) scale=(double)budget/height;
        if(width*scale>2048) scale=2048.0/width;
        w=(int)(width*scale+.5);h=(int)(height*scale+.5);
        if(w<1 || h<1) return;
    }
    if(tex_width!=w || tex_height!=h) {
        SDL_Texture *next=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,w,h);
        if(!next) { render_error=1; return; }
        SDL_DestroyTexture(texture);texture=next;tex_width=w;tex_height=h;
    }
    const uint32_t *pixels;
    if(!galaga_voxel_render(voxel,f,cockpit?GALAGA_VIEW_COCKPIT:
                           arcade_pixels?GALAGA_VIEW_ORIGINAL:GALAGA_VIEW_VOXEL,w,h,&pixels) ||
       SDL_UpdateTexture(texture,0,pixels,w*(int)sizeof(uint32_t))<0 ||
       SDL_RenderCopy(renderer,texture,NULL,target)<0) { render_error=1; return; }
#ifndef __EMSCRIPTEN__
    if(paused) draw_pause_menu(renderer,width,height,pause_selection,cockpit,muted,arcade_pixels,classic_audio,galaga_update_status());
#endif
    SDL_RenderPresent(renderer);
    if(adaptive) {
        const uint64_t now=SDL_GetPerformanceCounter(),hz=SDL_GetPerformanceFrequency();
        if(hz) galaga_render_work(&voxel_budget,(unsigned)((now-started)*1000000u/hz),
                                  height>h && w<2048);
    }
    if(!paused) ++rendered_frames;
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
    case SDLK_2: return GALAGA_START_P2;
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
    if(k[SDL_SCANCODE_2]) result|=GALAGA_START_P2;
    if(k[SDL_SCANCODE_5]) result|=GALAGA_COIN;
    if(k[SDL_SCANCODE_X]) result|=GALAGA_AUTO_FIRE;
    return result;
}
#ifndef __EMSCRIPTEN__
enum { PAD_UP=512, PAD_DOWN=1024, PAD_ACCEPT=2048, PAD_BACK=4096 };
static void find_controller(void) {
    if(pad) return;
    for(int i=0;i<SDL_NumJoysticks();++i) if(SDL_IsGameController(i)) {
        pad=SDL_GameControllerOpen(i);
        if(pad) { pad_previous=~0u;pad_axis=0;break; }
    }
}
static unsigned controller_input(void) {
    if(!pad || !SDL_GameControllerGetAttached(pad)) return 0;
    const int axis=SDL_GameControllerGetAxis(pad,SDL_CONTROLLER_AXIS_LEFTX);
    if(axis<-14000) pad_axis=-1;
    else if(axis>14000) pad_axis=1;
    else if(axis>-8500 && axis<8500) pad_axis=0;
#define B(name) SDL_GameControllerGetButton(pad,SDL_CONTROLLER_BUTTON_##name)
    return ((B(DPAD_LEFT)||pad_axis<0)?GALAGA_LEFT:0)|((B(DPAD_RIGHT)||pad_axis>0)?GALAGA_RIGHT:0)|
           (B(A)?(GALAGA_FIRE|PAD_ACCEPT):0)|(B(X)?GALAGA_AUTO_FIRE:0)|
           (B(START)?(GALAGA_START|PAUSE_KEY):0)|(B(Y)?GALAGA_START_P2:0)|(B(B)?PAD_BACK:0)|
           (B(BACK)?VIEW_KEY:0)|(B(DPAD_UP)?PAD_UP:0)|(B(DPAD_DOWN)?PAD_DOWN:0);
#undef B
}
static int activate_menu(void) {
    switch(pause_selection) {
    case 0: show_pause(0);break;
    case 1: toggle_view();break;
    case 2: toggle_mute();break;
    case 3:
        if(galaga_update_status()==UPDATE_AVAILABLE) {
            char url[sizeof GALAGA_RELEASES_URL+GALAGA_TAG_CAP+8];
            snprintf(url,sizeof url,"%s/tag/%s",GALAGA_RELEASES_URL,galaga_update_tag());
            if(SDL_OpenURL(url)<0) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION,"Galaga updates",url,window);
        } else galaga_update_start();
        break;
    case 4: toggle_pixels();break;
    case 5: toggle_audio();break;
    case 6: return 0;
    }
    return 1;
}
#endif

static int tick(const GalagaFrame *f,void *unused) {
    (void)unused;
    unsigned presses=0,pad_keys=0;
#ifdef __EMSCRIPTEN__
    const int playing=f->game_state==GALAGA_PLAYING;
    if(playing!=web_playing) {
        web_playing=playing;
        EM_ASM({if(Module.galagaPlaying)Module.galagaPlaying(!!$0);},playing);
    }
#endif
    do {
        SDL_Event e;
        while(SDL_PollEvent(&e)) {
            if(e.type==SDL_QUIT) return 0;
            if(e.type==SDL_WINDOWEVENT && e.window.event==SDL_WINDOWEVENT_FOCUS_LOST) {
                presses=web_keys=web_presses=0;
#ifndef __EMSCRIPTEN__
                if(f->game_state==GALAGA_PLAYING && !paused && !smoke) show_pause(1);
#endif
            }
#ifndef __EMSCRIPTEN__
            if(e.type==SDL_CONTROLLERDEVICEREMOVED && pad &&
               e.cdevice.which==SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad))) {
                SDL_GameControllerClose(pad);pad=NULL;pad_axis=0;
                if(f->game_state==GALAGA_PLAYING && !paused) show_pause(1);
                find_controller();
            }
            if(e.type==SDL_CONTROLLERDEVICEADDED) find_controller();
#endif
            if(e.type==SDL_KEYDOWN && !e.key.repeat) {
                SDL_Keycode key=e.key.keysym.sym;
                if(key==SDLK_ESCAPE || key==SDLK_p) {
                    presses=web_keys=web_presses=0;
                    show_pause(!paused);continue;
                }
                if(paused) {
#ifndef __EMSCRIPTEN__
                    if(key==SDLK_UP) pause_selection=(pause_selection+6)%7;
                    if(key==SDLK_DOWN) pause_selection=(pause_selection+1)%7;
                    if((key==SDLK_RETURN || key==SDLK_KP_ENTER) && !activate_menu()) return 0;
#endif
                    continue;
                }
                presses|=map_key(key);
                if(key==SDLK_TAB) toggle_view();
                if(key==SDLK_F2) toggle_pixels();
                if(key==SDLK_F3) toggle_audio();
                if(key==SDLK_m) toggle_mute();
                if(key==SDLK_F11) SDL_SetWindowFullscreen(window,(SDL_GetWindowFlags(window)&SDL_WINDOW_FULLSCREEN_DESKTOP)?0:SDL_WINDOW_FULLSCREEN_DESKTOP);
            }
        }
#ifndef __EMSCRIPTEN__
        if((SDL_GetWindowFlags(window)&SDL_WINDOW_INPUT_FOCUS) || smoke) {
            const unsigned held=controller_input(), edge=held&~pad_previous;
            pad_previous=held;
            if(paused) {
                if(edge&(PAUSE_KEY|PAD_BACK)) show_pause(0);
                else {
                    if(edge&PAD_UP) pause_selection=(pause_selection+6)%7;
                    if(edge&PAD_DOWN) pause_selection=(pause_selection+1)%7;
                    if((edge&PAD_ACCEPT) && !activate_menu()) return 0;
                }
            } else if((edge&PAUSE_KEY) && f->game_state==GALAGA_PLAYING) show_pause(1);
            else {
                if(edge&VIEW_KEY) toggle_view();
                pad_keys=(held&(GALAGA_LEFT|GALAGA_RIGHT|GALAGA_AUTO_FIRE))|(edge&(GALAGA_START|GALAGA_START_P2|GALAGA_FIRE));
            }
        } else pad_previous=~0u;
#endif
        unsigned host_presses=web_presses&HOST_KEYS;
        web_presses&=~HOST_KEYS;
        if(host_presses&PAUSE_KEY) { presses=web_keys=web_presses=0;show_pause(!paused); }
        if(host_presses&VIEW_KEY) toggle_view();
        if(host_presses&MUTE_KEY) toggle_mute();
        if(host_presses&PIXEL_KEY) toggle_pixels();
        if(host_presses&SOUND_KEY) toggle_audio();
        if(paused) present(f);
#ifndef __EMSCRIPTEN__
        if(paused && smoke && !pause_smoke_seen) {
            pause_smoke_seen=1;
            // Paused loop consumes menu commands, without advancing f.
            const SDL_Keycode sequence[]={SDLK_DOWN,SDLK_DOWN,SDLK_RETURN,SDLK_ESCAPE};
            for(unsigned i=0;i<sizeof(sequence)/sizeof(*sequence);++i) {
                SDL_Event event;SDL_zero(event);event.type=SDL_KEYDOWN;event.key.keysym.sym=sequence[i];
                if(SDL_PushEvent(&event)<=0) return 0;
            }
        }
#endif
        if(paused) {
#ifdef __EMSCRIPTEN__
            emscripten_sleep(20);
#else
            SDL_Delay(20);
#endif
        }
    } while(paused);
    unsigned hardware_keys=keyboard_input();
#ifndef __EMSCRIPTEN__
    resume_blocked&=hardware_keys;
    hardware_keys&=~resume_blocked;
#endif
    unsigned keys=(hardware_keys|presses|pad_keys|web_keys|web_presses)&~HOST_KEYS;
    web_presses=0;
    if(smoke) {
#ifndef __EMSCRIPTEN__
        if(f->number==400) {
            SDL_Event event;SDL_zero(event);event.type=SDL_KEYDOWN;event.key.keysym.sym=SDLK_ESCAPE;
            if(SDL_PushEvent(&event)<=0) render_error=1;
        }
        if(f->number==401) {
            if(!pause_smoke_seen || !muted || paused) render_error=1;
            if(muted) toggle_mute();
        }
        if(f->number==1080 || f->number==1100) {
            SDL_Event event;SDL_zero(event);event.type=SDL_KEYDOWN;event.key.keysym.sym=SDLK_F2;
            if(SDL_PushEvent(&event)<=0) render_error=1;
        }
        if(f->number==1085 && (!arcade_pixels || cockpit || tex_width!=GALAGA_WIDTH || tex_height!=GALAGA_HEIGHT))
            render_error=1;
        if(f->number==1105 && (arcade_pixels || cockpit || tex_width==GALAGA_WIDTH))
            render_error=1;
        if(f->number==1120 || f->number==1140) {
            SDL_Event event;SDL_zero(event);event.type=SDL_KEYDOWN;event.key.keysym.sym=SDLK_F3;
            if(SDL_PushEvent(&event)<=0) render_error=1;
        }
        if((f->number==1125 && !classic_audio) || (f->number==1145 && classic_audio)) render_error=1;
        if(f->number==1030) {
            const SDL_VirtualJoystickDesc desc={
                .version=SDL_VIRTUAL_JOYSTICK_DESC_VERSION,.type=SDL_JOYSTICK_TYPE_GAMECONTROLLER,
                .naxes=SDL_CONTROLLER_AXIS_MAX,.nbuttons=SDL_CONTROLLER_BUTTON_MAX,.name="Galaga smoke controller"
            };
            smoke_pad_index=SDL_JoystickAttachVirtualEx(&desc);
            if(smoke_pad_index<0) render_error=1;
        }
        if(f->number==1040) {
            smoke_pad_x=galaga_get_player_x();
            if(!pad || SDL_JoystickSetVirtualAxis(SDL_GameControllerGetJoystick(pad),
                                                 SDL_CONTROLLER_AXIS_LEFTX,-27000)<0) render_error=1;
        }
        if(f->number==1057) {
            if(galaga_get_player_x()+4>=smoke_pad_x ||
               !pad || SDL_JoystickSetVirtualAxis(SDL_GameControllerGetJoystick(pad),
                                                 SDL_CONTROLLER_AXIS_LEFTX,0)<0) render_error=1;
        }

#endif
        if(f->number==690 || f->number==1000) {
            SDL_Event event; SDL_zero(event); event.type=SDL_KEYDOWN; event.key.keysym.sym=SDLK_TAB;
            if(SDL_PushEvent(&event)<=0) render_error=1;
        }
        if((f->number==700 && !cockpit) || (f->number==1010 && cockpit)) render_error=1;
        keys=f->number==180?GALAGA_START:0;
        if(f->number>240) keys|=GALAGA_AUTO_FIRE;
        if(f->number>=1038 && f->number<=1058) keys|=pad_keys;
        else if(f->number>600) keys|=(f->number/120)%2?GALAGA_LEFT:GALAGA_RIGHT;
    }
    galaga_set_input(keys);
    if(f->game_state==GALAGA_PLAYING && f->arcade_best>profile.best) {
        profile.best=f->arcade_best;
        profile_dirty=1;
    }
    if(profile_dirty && f->number>=profile_write_frame+30) {
        profile_write_frame=f->number;
        save_profile();
    }
    if(f->stage>observed_stage) observed_stage=f->stage;
    if(f->shots>observed_shots) observed_shots=f->shots;
    galaga_voxel_step(voxel,f);
    if(galaga_render_tick(f->number)) present(f);
    int16_t samples[GALAGA_SAMPLES_PER_FRAME*2];
    galaga_mix_stereo(f,samples,GALAGA_SAMPLES_PER_FRAME,classic_audio);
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
            puts("GALAGA " GALAGA_VERSION "\nEnter: 1-player start  2: alternating 2-player start  Left/Right or A/D: move  Space/J: fire  X: autofire\n5: coin  P: pause  M: mute  Tab: cockpit / arcade  F2: pixels / voxels  F3: original / remastered audio  F11: fullscreen  Esc/P: pause menu (desktop Quit is in the menu)\nController: D-pad/stick, south button fire, west autofire, Start start/pause, Back view");return 0;
        } else { fprintf(stderr,"Unknown argument: %s\n",argv[i]);return 2; }
    }
    SDL_SetMainReady();
    if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO|SDL_INIT_TIMER
#ifndef __EMSCRIPTEN__
                |SDL_INIT_GAMECONTROLLER
#endif
                )) { fprintf(stderr,"SDL: %s\n",SDL_GetError());return 1; }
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
    wanted.freq=GALAGA_AUDIO_RATE;wanted.format=AUDIO_S16SYS;wanted.channels=2;wanted.samples=1024;
    audio=SDL_OpenAudioDevice(0,0,&wanted,&got,0);
    if(audio) SDL_PauseAudioDevice(audio,0);
    else fprintf(stderr,"Audio device unavailable: %s\n",SDL_GetError());
    load_profile();
#ifdef __EMSCRIPTEN__
    announce_view();
    announce_audio();
    EM_ASM({if(Module.galagaShowMute)Module.galagaShowMute(!!$0);},muted);
#else
    if(!smoke) find_controller();
#endif
    galaga_run(tick,0);
    save_profile();
#ifndef __EMSCRIPTEN__
    if(pad) SDL_GameControllerClose(pad);
    if(smoke_pad_index>=0) SDL_JoystickDetachVirtual(smoke_pad_index);
    SDL_free(profile_path);
#endif
    if(audio) SDL_CloseAudioDevice(audio);
    galaga_voxel_destroy(voxel);
    SDL_DestroyTexture(texture);SDL_DestroyRenderer(renderer);SDL_DestroyWindow(window);SDL_Quit();
    if(render_error) { fputs("Galaga display or camera check failed.\n",stderr);return 1; }
    if(smoke && (observed_stage<1 || observed_shots<2 || rendered_frames!=1783)) { fputs("Native player check failed\n",stderr);return 1; }
    if(smoke) puts("NATIVE PLAYER PASS: SDL display, Escape pause/menu, Tab camera, hotplug controller, recovered gameplay and audio output");
    return 0;
}
