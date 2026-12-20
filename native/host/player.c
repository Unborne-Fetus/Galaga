#include "galaga_display.h"
#include "galaga_voxel.h"
#include <SDL.h>
#include "pause_menu.h"
#include "galaga_updates.h"
#ifndef __EMSCRIPTEN__
#include "score_post.h"
#endif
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

#ifdef _WIN32
static int installing_update;
#endif
static SDL_Window *window;
static SDL_Renderer *renderer;
static SDL_Texture *texture;
static SDL_AudioDeviceID audio;
static GalagaVoxel *voxel;
static int tex_width,tex_height,cockpit,arcade_pixels,classic_audio,render_error;
static unsigned rendered_frames;
static GalagaRenderBudget voxel_budget;
enum { VIEW_KEY=64, PAUSE_KEY=128, MUTE_KEY=256, PIXEL_KEY=8192, SOUND_KEY=16384, SCORES_KEY=32768, HOST_KEYS=VIEW_KEY|PAUSE_KEY|MUTE_KEY|PIXEL_KEY|SOUND_KEY|SCORES_KEY };
#ifndef __EMSCRIPTEN__
static int pause_selection, pause_smoke_seen;
static SDL_GameController *pad;
static unsigned pad_previous;
static int pad_axis, smoke_pad_index=-1;
static unsigned smoke_pad_x;
static char *profile_path,*scores_path,*score_queue_path;
static unsigned resume_blocked;

#endif
#ifdef __EMSCRIPTEN__
EMSCRIPTEN_KEEPALIVE unsigned galaga_local_score_points(unsigned index) {
    return index<GALAGA_TOP_COUNT?galaga_get_score_table()[index].points:0;
}
EMSCRIPTEN_KEEPALIVE unsigned galaga_local_score_initials(unsigned index) {
    if(!galaga_local_score_points(index)) return 0;
    const char *s=galaga_get_score_table()[index].initials;
    return (unsigned char)s[0]|((unsigned)(unsigned char)s[1]<<8)|((unsigned)(unsigned char)s[2]<<16);
}
#endif
unsigned galaga_get_view(void) { return (unsigned)cockpit; }
unsigned galaga_get_rendered_frames(void) { return rendered_frames; }

static uint64_t next_frame;
static unsigned web_keys,web_presses;
static int smoke, paused, muted, scores_visible, scores_was_paused;
static unsigned observed_stage,observed_shots;
static GalagaProfile profile={GALAGA_SCORE_DEFAULT,0,0,0,0};
static int profile_dirty;
static uint64_t profile_write_frame;

static unsigned saved_board_revision,last_seen_board_revision;
#ifndef __EMSCRIPTEN__
static char *player_file(const char *base,const char *leaf) {
    size_t size=strlen(base)+strlen(leaf)+1;
    char *path=SDL_malloc(size);
    if(path) snprintf(path,size,"%s%s",base,leaf);
    return path;
}
static void load_record(const char *path,char *data,size_t size) {
    SDL_RWops *file=path?SDL_RWFromFile(path,"rb"):NULL;
    if(!file) return;
    const size_t n=SDL_RWread(file,data,1,size);
    SDL_RWclose(file);
    if(n==size || memchr(data,0,n)) data[0]=0;
    else data[n]=0;
}
static int store_record(const char *path,const char *data) {
    if(!path) return 0;
    char *temp=player_file(path,".tmp");
    if(!temp) return 0;
    SDL_RWops *file=SDL_RWFromFile(temp,"wb");
    int ok=0;
    if(file) {
        const size_t n=strlen(data);
        const int written=SDL_RWwrite(file,data,1,n)==n;
        const int closed=SDL_RWclose(file)==0;
#ifdef _WIN32
        wchar_t *src=(wchar_t *)SDL_iconv_string("UTF-16LE","UTF-8",temp,strlen(temp)+1);
        wchar_t *dst=(wchar_t *)SDL_iconv_string("UTF-16LE","UTF-8",path,strlen(path)+1);
        ok=written && closed && src && dst &&
           MoveFileExW(src,dst,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
        if(!ok && src) DeleteFileW(src);
        SDL_free(src);SDL_free(dst);
#else
        ok=written && closed && rename(temp,path)==0;
        if(!ok) remove(temp);
#endif
    }
    SDL_free(temp);
    return ok;
}
#else
static void load_record(const char *key,char *data,size_t size) {
    EM_ASM({
        try {
            let key='';
            for(let i=0;HEAPU8[$0+i];i++)key+=String.fromCharCode(HEAPU8[$0+i]);
            const value=localStorage.getItem(key);
            if(value&&value.length<$2){
                for(let i=0;i<value.length;i++) {
                    const ch=value.charCodeAt(i);
                    HEAPU8[$1+i]=ch>0&&ch<128?ch:63;
                }
                HEAPU8[$1+value.length]=0;
            }
        } catch {}
    },key,data,size);
}
static int store_record(const char *key,const char *data) {
    return EM_ASM_INT({
        try {
            let key='';let value='';
            for(let i=0;HEAPU8[$0+i];i++)key+=String.fromCharCode(HEAPU8[$0+i]);
            for(let i=0;HEAPU8[$1+i];i++)value+=String.fromCharCode(HEAPU8[$1+i]);
            localStorage.setItem(key,value);return 1;
        } catch {return 0;}
    },key,data);
}
#define profile_path "galaga.profile.v1"
#define scores_path "galaga.scoreboard.v1"
#endif
#ifndef __EMSCRIPTEN__
enum { SCORE_QUEUE_CAP=32, SCORE_PAYLOAD_CAP=128 };
static char pending_scores[SCORE_QUEUE_CAP][SCORE_PAYLOAD_CAP];
static unsigned pending_count;
static SDL_Thread *score_sender;
static SDL_atomic_t score_finished;
static unsigned score_retry_at;
static char score_inflight[SCORE_PAYLOAD_CAP];
static int score_worker(void *unused) {
    (void)unused;
    const int sent=galaga_score_post(score_inflight);
    SDL_AtomicSet(&score_finished,sent==0?2:sent==1?1:3);
    return 0;
}
static void read_score_queue(void) {
    char data[SCORE_QUEUE_CAP*SCORE_PAYLOAD_CAP]={0};
    load_record(score_queue_path,data,sizeof data);
    for(char *p=data;*p&&pending_count<SCORE_QUEUE_CAP;){
        char *end=strchr(p,'\n');
        if(!end)break;
        const size_t n=(size_t)(end-p);
        if(n>2 && n<SCORE_PAYLOAD_CAP && *p=='{' && end[-1]=='}'){
            memcpy(pending_scores[pending_count],p,n);
            pending_scores[pending_count++][n]=0;
        }
        p=end+1;
    }
}
static void persist_score_queue(void) {
    char data[SCORE_QUEUE_CAP*SCORE_PAYLOAD_CAP+1];
    size_t used=0;
    for(unsigned i=0;i<pending_count;++i){
        const size_t n=strlen(pending_scores[i]);
        memcpy(data+used,pending_scores[i],n);used+=n;data[used++]='\n';
    }
    data[used]=0;
    store_record(score_queue_path,data);
}
static void score_queue_poll(unsigned now,int finishing) {
    const int result=SDL_AtomicGet(&score_finished);
    if(score_sender&&(result||finishing)){
        SDL_WaitThread(score_sender,NULL);score_sender=NULL;
        if(SDL_AtomicGet(&score_finished)!=2 && pending_count) {
            memmove(pending_scores,pending_scores+1,(--pending_count)*sizeof pending_scores[0]);
            persist_score_queue();
        }
        score_retry_at=now+(SDL_AtomicGet(&score_finished)==2?30000:1100);
    }
    if(!finishing&&!score_sender&&pending_count&&(int)(now-score_retry_at)>=0){
        strcpy(score_inflight,pending_scores[0]);
        SDL_AtomicSet(&score_finished,0);
        score_sender=SDL_CreateThread(score_worker,"Galaga score",NULL);
        if(!score_sender)score_retry_at=now+30000;
    }
}
#endif
static void publish_confirmed_score(int cockpit_mode) {
    if(smoke)return;
    const GalagaScore row=galaga_get_confirmed_score();
    if(!row.points)return;
#ifdef __EMSCRIPTEN__
    const unsigned packed=(unsigned char)row.initials[0]|
        ((unsigned)(unsigned char)row.initials[1]<<8)|((unsigned)(unsigned char)row.initials[2]<<16);
    EM_ASM({if(Module.galagaScoreEarned)Module.galagaScoreEarned($0,$1,!!$2);},row.points,packed,cockpit_mode);
#else
    char id[37];
    if(pending_count>=SCORE_QUEUE_CAP || !galaga_score_uuid(id))return;
    snprintf(pending_scores[pending_count],SCORE_PAYLOAD_CAP,
            "{\"id\":\"%s\",\"initials\":\"%.3s\",\"score\":%u,\"mode\":\"%s\"}",
            id,row.initials,row.points,cockpit_mode?"cockpit":"classic");
    ++pending_count;
    persist_score_queue();
#endif
}
static void load_profile(void) {
    char data[64]={0},board_data[GALAGA_BOARD_RECORD_CAP]={0};
    GalagaScore board[GALAGA_TOP_COUNT]={{0}};
    if(smoke) return;
#ifndef __EMSCRIPTEN__
    char *base=SDL_GetPrefPath("GalagaRemaster","Galaga");
    if(base) {
        profile_path=player_file(base,"profile.txt");
        scores_path=player_file(base,"scoreboard.txt");
        score_queue_path=player_file(base,"pending-global-scores.txt");
        SDL_free(base);
    }
    read_score_queue();
    score_retry_at=SDL_GetTicks();
#endif
    load_record(profile_path,data,sizeof data);
    load_record(scores_path,board_data,sizeof board_data);
    if(galaga_scores_parse(board_data,board)) galaga_set_score_table(board);
    profile=galaga_profile_parse(data);
    if(board[0].points>profile.best) profile.best=board[0].points;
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
    if(galaga_profile_format(data,sizeof data,profile) && store_record(profile_path,data))
        profile_dirty=0;
}
static void save_scoreboard(unsigned revision) {
    if(smoke || revision==saved_board_revision) return;
    char data[GALAGA_BOARD_RECORD_CAP];
    if(galaga_scores_format(data,sizeof data,galaga_get_score_table()) && store_record(scores_path,data))
        saved_board_revision=revision;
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
#ifdef __EMSCRIPTEN__
static int web_point_pending;
static float web_point_u,web_point_v;
static int web_touch_target=-1;
void galaga_web_touch(float u,int held) {
    web_touch_target=held && u>=0.f && u<=1.f ? 8+(int)(u*224.f+.5f) : -1;
}
void galaga_web_point_fire(float u,float v) {
    if(!web_playing||!cockpit||paused||scores_visible||!(u>=0.f&&u<=1.f&&v>=0.f&&v<=1.f))return;
    web_point_u=u;web_point_v=v;web_point_pending=1;
}
#endif
void galaga_web_input(unsigned keys) { web_presses|=keys&~web_keys;web_keys=keys; }

static void show_pause(int show) {
    paused=show;
#ifdef __EMSCRIPTEN__
    if(show){web_point_pending=0;web_touch_target=-1;galaga_set_touch_target(-1);galaga_set_pointer_aim(0,0);}
#endif
    if(show){galaga_clear_fire_request();save_profile();}
    if(audio) SDL_ClearQueuedAudio(audio);
    next_frame=0;
#ifndef __EMSCRIPTEN__
    if(show) pause_selection=0;
    else resume_blocked=GALAGA_START|GALAGA_START_P2|GALAGA_FIRE|GALAGA_AUTO_FIRE|GALAGA_COIN;
#else
    EM_ASM({if (Module.galagaShowPause) Module.galagaShowPause(!!$0);},show);
#endif
}
static void toggle_scores(void) {
    if(scores_visible) {
        scores_visible=0;
        show_pause(scores_was_paused);
    } else {
        scores_was_paused=paused;
        scores_visible=1;
        if(!paused) show_pause(1);
    }
#ifdef __EMSCRIPTEN__
    EM_ASM({if(Module.galagaShowScores)Module.galagaShowScores(!!$0);},scores_visible);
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
    GalagaFrame view;
    static const uint8_t hidden[128]={0};
    static uint8_t score_tiles[1024],score_colors[1024];
    if(scores_visible) {
        view=*f;
        galaga_render_score_table(score_tiles,score_colors);
        view.tiles=score_tiles;view.colors=score_colors;
        view.sprites=view.positions=view.attributes=hidden;
        view.stage=view.game_state=view.capture_beam=0;
        f=&view;
    }
    const int original=scores_visible || f->initials_entry || (!cockpit && arcade_pixels);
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
    if(!galaga_voxel_render(voxel,f,original?GALAGA_VIEW_ORIGINAL:
                           cockpit?GALAGA_VIEW_COCKPIT:GALAGA_VIEW_VOXEL,w,h,&pixels) ||
       SDL_UpdateTexture(texture,0,pixels,w*(int)sizeof(uint32_t))<0 ||
       SDL_RenderCopy(renderer,texture,NULL,target)<0) { render_error=1; return; }
#ifndef __EMSCRIPTEN__
    if(paused && !scores_visible) draw_pause_menu(renderer,width,height,pause_selection,cockpit,muted,arcade_pixels,classic_audio,galaga_update_status());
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
static int global_board_address(const char *url) {
    if(!url || strlen(url)>210) return 0;
    const char *s=NULL;
    if(!strncmp(url,"https://",8)) s=url+8;
    else if(!strncmp(url,"http://localhost",16) &&
            (!url[16]||url[16]==':'||url[16]=='/')) s=url+7;
    else if(!strncmp(url,"http://127.0.0.1",16) &&
            (!url[16]||url[16]==':'||url[16]=='/')) s=url+7;
    if(!s||!*s||*s=='/') return 0;
    for(;*s;++s) {
        const unsigned c=(unsigned char)*s;
        if((c>='a'&&c<='z') || (c>='A'&&c<='Z') || (c>='0'&&c<='9') ||
           c=='.'||c=='-'||c=='_'||c=='/'||c==':') continue;
        return 0;
    }
    return 1;
}
static void open_global_board(void) {
    const char *site=SDL_getenv("GALAGA_LEADERBOARD_URL");
    if(!site || !site[0])site="https://unborne-fetus.github.io/Galaga/?scores=global";
    else if(!global_board_address(site)) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION,"Galaga global scores",
            "The custom leaderboard address is invalid. Clear GALAGA_LEADERBOARD_URL to use the default board. Local scores are available with F4.",window);
        return;
    }
    if(SDL_OpenURL(site)<0)
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION,"Galaga global scores","Could not open the scoreboard in your browser.",window);
}
static int activate_menu(void) {
    switch(pause_selection) {
    case 0: show_pause(0);break;
    case 1: toggle_view();break;
    case 2: toggle_mute();break;
    case 3:
#ifdef _WIN32
        if(galaga_update_status()==UPDATE_READY) {
            if(galaga_update_install()) { installing_update=1; return 0; }
        } else if(galaga_update_status()==UPDATE_AVAILABLE || galaga_update_status()==UPDATE_INSTALL_ERROR) {
            galaga_update_download();
        } else if(galaga_update_status()!=UPDATE_DOWNLOADING) galaga_update_start();
#else
        if(galaga_update_status()==UPDATE_AVAILABLE) {
            char url[sizeof GALAGA_RELEASES_URL+GALAGA_TAG_CAP+50];
            snprintf(url,sizeof url,"%s/download/%s/Galaga-Native-Linux.zip",GALAGA_RELEASES_URL,galaga_update_tag());
            if(SDL_OpenURL(url)<0) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION,"Galaga update download",url,window);
        } else galaga_update_start();
#endif
        break;
    case 4: toggle_pixels();break;
    case 5: toggle_audio();break;
    case 6: toggle_scores();break;
    case 7: return 0;
    }
    return 1;
}
#endif

static int tick(const GalagaFrame *f,void *unused) {
    (void)unused;
    unsigned presses=0,pad_keys=0;
#ifdef __EMSCRIPTEN__
    const int playing=f->game_state==GALAGA_PLAYING && !f->initials_entry;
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
                if(f->game_state==GALAGA_PLAYING && !f->initials_entry && !paused && !smoke) show_pause(1);
#endif
            }
#ifndef __EMSCRIPTEN__
            if(e.type==SDL_CONTROLLERDEVICEREMOVED && pad &&
               e.cdevice.which==SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad))) {
                SDL_GameControllerClose(pad);pad=NULL;pad_axis=0;
                if(f->game_state==GALAGA_PLAYING && !f->initials_entry && !paused) show_pause(1);
                find_controller();
            }
            if(e.type==SDL_CONTROLLERDEVICEADDED) find_controller();
#endif
            if(e.type==SDL_KEYDOWN && !e.key.repeat) {
                SDL_Keycode key=e.key.keysym.sym;
#ifndef __EMSCRIPTEN__
                if(key==SDLK_F5 && !f->initials_entry && !smoke) {
                    presses=web_keys=web_presses=0;
                    if(f->game_state==GALAGA_PLAYING && !scores_visible && !paused) show_pause(1);
                    open_global_board();
                    continue;
                }
#endif
                if(key==SDLK_F4 && !f->initials_entry) {
                    presses=web_keys=web_presses=0;toggle_scores();continue;
                }
                if(scores_visible) {
                    if(key==SDLK_ESCAPE || key==SDLK_p) toggle_scores();
                    continue;
                }
                if(key==SDLK_ESCAPE || key==SDLK_p) {
                    presses=web_keys=web_presses=0;
                    if(!f->initials_entry) show_pause(!paused);
                    continue;
                }
                if(paused) {
#ifndef __EMSCRIPTEN__
                    if(key==SDLK_UP) pause_selection=(pause_selection+7)%8;
                    if(key==SDLK_DOWN) pause_selection=(pause_selection+1)%8;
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
            if(scores_visible) {
                if(edge&(PAUSE_KEY|PAD_BACK|PAD_ACCEPT)) toggle_scores();
            } else if(paused) {
                if(edge&(PAUSE_KEY|PAD_BACK)) show_pause(0);
                else {
                    if(edge&PAD_UP) pause_selection=(pause_selection+7)%8;
                    if(edge&PAD_DOWN) pause_selection=(pause_selection+1)%8;
                    if((edge&PAD_ACCEPT) && !activate_menu()) return 0;
                }
            } else if((edge&PAUSE_KEY) && f->game_state==GALAGA_PLAYING && !f->initials_entry) show_pause(1);
            else {
                if(edge&VIEW_KEY) toggle_view();
                pad_keys=(held&(GALAGA_LEFT|GALAGA_RIGHT|GALAGA_AUTO_FIRE))|(edge&(GALAGA_START|GALAGA_START_P2|GALAGA_FIRE));
            }
        } else pad_previous=~0u;
#endif
        unsigned host_presses=web_presses&HOST_KEYS;
        web_presses&=~HOST_KEYS;
        if((host_presses&SCORES_KEY) && !f->initials_entry) toggle_scores();
        if(host_presses&PAUSE_KEY) {
            presses=web_keys=web_presses=0;
            if(scores_visible) toggle_scores();
            else if(!f->initials_entry) show_pause(!paused);
        }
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
#ifdef __EMSCRIPTEN__
    galaga_set_touch_target(playing && f->stage && !paused && !scores_visible && !f->initials_entry?web_touch_target:-1);
    unsigned target_x=0,target_y=0;
    if(!playing || !f->stage || paused || scores_visible || !cockpit || !f->positions[0x62])
        galaga_set_pointer_aim(0,0);
    else if(web_point_pending &&
       galaga_voxel_pointer_field(voxel,web_point_u,web_point_v,&target_x,&target_y))
        galaga_set_pointer_aim(target_x,target_y);
    web_point_pending=0;
#endif
    galaga_set_input(keys);
    if(f->board_revision!=saved_board_revision &&
       (f->board_revision!=last_seen_board_revision || f->number%60==0)) save_scoreboard(f->board_revision);
    if(f->board_revision!=last_seen_board_revision)publish_confirmed_score(cockpit);
    last_seen_board_revision=f->board_revision;
#ifndef __EMSCRIPTEN__
    if(!smoke && (pending_count||score_sender))score_queue_poll(SDL_GetTicks(),0);
#endif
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
    const int listener=cockpit && f->stage && f->game_state==GALAGA_PLAYING && !f->initials_entry?(int)galaga_voxel_cockpit_listener(voxel):-1;
    galaga_mix_stereo(f,samples,GALAGA_SAMPLES_PER_FRAME,classic_audio,listener);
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
            puts("GALAGA " GALAGA_VERSION "\nEnter: 1-player start  2: alternating 2-player start  Left/Right or A/D: move  Space/J: fire  X: autofire\n5: coin  P: pause  M: mute  Tab: cockpit / arcade  F2: pixels / voxels  F3: original / remastered audio  F4: local top scores  F5: global scoreboard  F11: fullscreen  Esc/P: pause menu (desktop Quit is in the menu)\nController: D-pad/stick, south button fire, west autofire, Start start/pause, Back view");return 0;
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
#ifdef __EMSCRIPTEN__
    galaga_voxel_set_reduced_effects(voxel,EM_ASM_INT({
        return Number(!!(window.matchMedia && window.matchMedia("(prefers-reduced-motion: reduce)").matches));
    }));
#endif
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
    if(!smoke) {
        find_controller();
#ifdef _WIN32
        galaga_update_start();
#endif
    }
#endif
    galaga_run(tick,0);
    save_profile();
    save_scoreboard(last_seen_board_revision);
#ifdef _WIN32
    if(!installing_update && galaga_update_status()==UPDATE_READY)galaga_windows_discard();
#endif
#ifndef __EMSCRIPTEN__
    if(pad) SDL_GameControllerClose(pad);
    if(smoke_pad_index>=0) SDL_JoystickDetachVirtual(smoke_pad_index);
    if(score_sender)score_queue_poll(SDL_GetTicks(),1);
    SDL_free(profile_path);SDL_free(scores_path);SDL_free(score_queue_path);
#endif
    if(audio) SDL_CloseAudioDevice(audio);
    galaga_voxel_destroy(voxel);
    SDL_DestroyTexture(texture);SDL_DestroyRenderer(renderer);SDL_DestroyWindow(window);SDL_Quit();
    if(render_error) { fputs("Galaga display or camera check failed.\n",stderr);return 1; }
    if(smoke && (observed_stage<1 || observed_shots<2 || rendered_frames!=1783)) { fputs("Native player check failed\n",stderr);return 1; }
    if(smoke) puts("NATIVE PLAYER PASS: SDL display, Escape pause/menu, Tab camera, hotplug controller, recovered gameplay and audio output");
    return 0;
}
