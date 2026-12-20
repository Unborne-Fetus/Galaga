#include "galaga_media.h"

static uint32_t phase[3];
static unsigned stereo_level;
static int filters[3];
enum { BLAST_VOICES=12, SPREAD_FULL=512 };
typedef struct { unsigned age,life,pan,gain,bolt,directional; uint32_t rng; int low; } Blast;
static Blast bursts[BLAST_VOICES];
static uint64_t last_mask;
static unsigned burst_slot, last_bombs;
static unsigned listener_player;
static int cockpit_scene;

static void voice_params(unsigned frequency[3],unsigned volume[3],unsigned wave[3]) {
    for(unsigned v=0;v<3;++v) {
        unsigned f=0;
        for(int n=4;n>=1;--n) f=(f<<4)|galaga_sound_registers[0x10+v*5+n];
        frequency[v]=(f<<4)|(v?0:galaga_sound_registers[0x10]);
        volume[v]=galaga_sound_registers[0x15+v*5];
        wave[v]=galaga_sound_registers[5+v*5]&7;
    }
}

void galaga_mix_audio(int16_t *samples,size_t count) {
    unsigned frequency[3],volume[3],wave[3];
    voice_params(frequency,volume,wave);
    for(size_t i=0;i<count;++i) {
        int sum=0;
        for(unsigned v=0;v<3;++v) {
            phase[v]=(phase[v]+frequency[v]*2)&0xfffff;
            if(frequency[v]) sum+=((int)(galaga_waveforms[wave[v]*32+(phase[v]>>15)]&15)-8)*(int)volume[v]*80;
        }
        samples[i]=(int16_t)sum;
    }
}

static unsigned pan_clamp(int pan) { return (unsigned)(pan<0?0:pan>223?223:pan); }
/* Match the cockpit's perspective bearing, not absolute board position.
 * A closer cue with the same sideways offset sounds farther off center. */
static unsigned bearing(int x,int y,int listener) {
    const int depth=430-y;
    const int dx=x-listener;
    return pan_clamp(112+dx*320/(depth<142?142:depth));
}
static int board_y(const GalagaFrame *f,unsigned slot) {
    return (int)f->positions[slot+1]-32+256*(f->attributes[slot+1]&1);
}
static void trigger_blasts(const GalagaFrame *f,int listener) {
    if(!f) return;
    const uint64_t new_mask=f->blast_mask&~last_mask;
    last_mask=f->blast_mask;
    if(f->game_state!=GALAGA_PLAYING) return;
    for(unsigned b=0;b<64;++b) if(new_mask&(UINT64_C(1)<<b)) {
        const unsigned slot=b*2;
        const int player=slot==0x60 || slot==0x62;
        const int x=(int)f->positions[slot]-8;
        const int y=f->attributes?board_y(f,slot):144;
        /* Keep the full-screen local death blast centered. The arcade mix
         * retains its original absolute placement and level. */
        const unsigned pan=listener<0?pan_clamp(x):player?112:bearing(x,y,listener);
        const unsigned gain=listener<0||player?100:y<112?64:y<192?82:100;
        bursts[burst_slot]=(Blast){0,player?10560u:6016u,pan,gain,0,listener>=0,
            ((uint32_t)f->number+157u)*2654435761u+(slot|1u),0};
        burst_slot=(burst_slot+1)%BLAST_VOICES;
    }
}
/* Each incoming bomb emits a short, quiet directional pass cue when it
 * reaches the foreground. Its lifetime is latched per real sprite slot. */
static void trigger_bolts(const GalagaFrame *f,int listener,int original) {
    if(!f||listener<0||original||!f->positions||!f->attributes) {
        last_bombs=0;
        if(cockpit_scene)
            for(unsigned j=0;j<BLAST_VOICES;++j) if(bursts[j].directional) bursts[j].age=bursts[j].life;
        cockpit_scene=0;
        return;
    }
    unsigned active=0;
    if(cockpit_scene && listener_player!=f->player) last_bombs=0;
    listener_player=f->player;
    for(unsigned slot=0x68;slot<=0x76;slot+=2) {
        if(!f->positions[slot]||(f->attributes[slot+1]&2)) continue;
        const int y=board_y(f,slot);
        if(y<174||y>284) continue;
        const unsigned bit=1u<<((slot-0x68)/2);
        active|=bit;
        if(!cockpit_scene||(last_bombs&bit)) continue;
        bursts[burst_slot]=(Blast){0,2880u,bearing((int)f->positions[slot]-8,y,listener),100,1,1,
            ((uint32_t)f->number+173u)*2654435761u+(slot|1u),0};
        burst_slot=(burst_slot+1)%BLAST_VOICES;
    }
    last_bombs=active;
    cockpit_scene=1;
}

static int16_t pcm(int s) {
    return (int16_t)(s>32767?32767:s< -32768?-32768:s);
}

/* Same oscillator positions and note schedule as the cabinet. The remaster
 * interpolates the wave tables and pans the chip voices gently; only the new
 * synthesized impacts and foreground bolt cues follow positions, without
 * altering the original audio or the game state. */
void galaga_mix_stereo(const GalagaFrame *frame,int16_t *out,size_t count,int original,int listener) {
    static const int balance[3]={-24,26,0};
    unsigned frequency[3],volume[3],wave[3];
    voice_params(frequency,volume,wave);
    trigger_blasts(frame,original?-1:listener);
    trigger_bolts(frame,listener,original);
    for(size_t i=0;i<count;++i) {
        if(!original && stereo_level<SPREAD_FULL) ++stereo_level;
        if(original && stereo_level>0) --stereo_level;
        int dry=0,left=0,right=0;
        for(unsigned v=0;v<3;++v) {
            phase[v]=(phase[v]+frequency[v]*2)&0xfffff;
            const unsigned idx=phase[v]>>15,frac=(phase[v]>>7)&255;
            const int a=(int)(galaga_waveforms[wave[v]*32+idx]&15)-8;
            const int b=(int)(galaga_waveforms[wave[v]*32+((idx+1)&31)]&15)-8;
            const int amplitude=(int)volume[v]*80;
            if(frequency[v]) dry+=a*amplitude;
            const int clean=frequency[v]?(a*256+(b-a)*(int)frac)*amplitude/256:0;
            filters[v]+=(clean-filters[v])*3/8;
            left+=filters[v]*(100-balance[v])/112;
            right+=filters[v]*(100+balance[v])/112;
        }
        for(unsigned j=0;j<BLAST_VOICES;++j) {
            Blast *n=&bursts[j];
            if(n->age>=n->life) continue;
            n->rng=n->rng*1664525u+1013904223u;
            const int noise=(int)(n->rng>>24)-128;
            n->low+=(noise-n->low)/6;
            const int left_ms=(int)(n->life-n->age);
            const int attack=n->age<112?(int)n->age:112;
            const int strength=left_ms*attack/112;
            const int hit=n->bolt?
                (noise-n->low)*strength/(int)n->life:
                (n->low*10+(noise-n->low)*3)*strength/(int)n->life;
            const int scaled=hit*(int)n->gain/100;
            left+=scaled*(300-(int)n->pan)/262;
            right+=scaled*(77+(int)n->pan-(int)n->directional)/262;
            ++n->age;
        }
        out[2*i]=pcm(dry+(left-dry)*(int)stereo_level/SPREAD_FULL);
        out[2*i+1]=pcm(dry+(right-dry)*(int)stereo_level/SPREAD_FULL);
    }
}
