#include "galaga_voxel.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static GalagaVoxel *scene;
static unsigned trail,seen, profiles,cockpit_bolts,mount,cannon_faces;
static int errors;
#ifdef __EMSCRIPTEN__
static const unsigned expected_mount=0,expected_faces=0;
#else
static const unsigned expected_mount=1,expected_faces=3;
#endif
static const char *capture;
static void check(int value,const char *message) {
    if(!value) { fprintf(stderr,"Voxel check: %s\n",message); ++errors; }
}
static uint64_t frame_hash(const uint32_t *pixels,int n) {
    uint64_t h=UINT64_C(14695981039346656037);
    for(int i=0;i<n;++i) h=(h^pixels[i])*UINT64_C(1099511628211);
    return h;
}
static void ppm(const char *suffix,const uint32_t *p,int w,int h) {
    if(!capture) return;
    char path[512]; snprintf(path,sizeof(path),"%s-%s.ppm",capture,suffix);
    FILE *f=fopen(path,"wb");
    if(!f) return;
    fprintf(f,"P6\n%d %d\n255\n",w,h);
    for(int i=0;i<w*h;++i) {
        fputc((p[i]>>16)&255,f);fputc((p[i]>>8)&255,f);fputc(p[i]&255,f);
    }
    fclose(f);
}
typedef struct { uint32_t colors[512]; unsigned count; } StarColors;
static void star_color(int x,int y,uint32_t color,void *user) {
    (void)x;(void)y;
    StarColors *set=user;
    if(set->count<512) set->colors[set->count++]=color;
}
static int arcade_star_material(const StarColors *set,uint32_t p) {
    static const unsigned shades[]={255,122,134,188,153,207};
    for(unsigned i=0;i<set->count;++i) for(unsigned j=0;j<sizeof(shades)/sizeof(shades[0]);++j) {
        uint32_t c=set->colors[i];unsigned k=shades[j];
        uint32_t shaded=0xff000000u|((((c>>16)&255)*k/255)<<16)|((((c>>8)&255)*k/255)<<8)|((c&255)*k/255);
        if(shaded==p) return 1;
    }
    return 0;
}
static void star_grid(int x,int y,uint32_t color,void *dst) {
    ((uint32_t *)dst)[y*GALAGA_WIDTH+x]=color;
}
static void verify_classic_direction(void) {
    const uint8_t registers[6]={0,0,0,0,0,1};
    GalagaFrame f={0};f.stars=registers;f.number=100;f.star_phase=22*256;
    static uint32_t first[GALAGA_WIDTH*GALAGA_HEIGHT],second[GALAGA_WIDTH*GALAGA_HEIGHT];
    galaga_star_pixels(&f,star_grid,first);
    ++f.number;--f.star_phase;galaga_star_pixels(&f,star_grid,second);
    unsigned visible=0,down=0;
    for(int y=17;y<GALAGA_HEIGHT-16;++y) for(int x=0;x<GALAGA_WIDTH;++x) {
        const int at=y*GALAGA_WIDTH+x;
        if(!first[at]) continue;
        ++visible;
        down+=first[at]==second[at+GALAGA_WIDTH];
    }
    check(visible>=20 && down*10>visible*9,"overhead arcade stars scroll down the upright cabinet");
}
static int during_game(const GalagaFrame *f,void *unused) {
    (void)unused;
    galaga_set_input((f->number==180?GALAGA_START:0)|(f->number>250?GALAGA_AUTO_FIRE:0)|
                    (f->number>1150?((f->number/80)%2?GALAGA_LEFT:GALAGA_RIGHT):0));
    galaga_voxel_step(scene,f);
    if(f->game_state!=3 || !f->stage) return f->number<3000;
    if(f->number%7==0 || (f->blast_mask && !(seen&8))) {
        const uint32_t *pixels;
        const int w=1344,h=576;
        if(!galaga_voxel_render(scene,f,0,w,h,&pixels)) {check(0,"render ultrawide");return 0;}
        GalagaVoxelStats s=galaga_voxel_stats(scene);
        if(s.actors && s.hud_pixels) seen|=1;
        if(s.player_shot_pixels) seen|=2;
        if(s.trail_segments) trail=1;
        if(s.enemy_shot_pixels) seen|=4;
        if(s.particle_min_z<-.1f && s.particle_max_z>.1f) seen|=8;
        if(s.banked_player) seen|=32;
        if(s.banked_enemies) seen|=64;
        if(s.lingering_particles) seen|=128;
        if(f->number>=970 && s.actors>=22 && s.hud_pixels && !(seen&16)) {
            int sides_match=1,star_pixels=0,palette_match=1;
            StarColors star_set={0};galaga_star_pixels(f,star_color,&star_set);
            for(int sy=0;sy<h;++sy) for(int sx=0;sx<w/8;++sx) {
                uint32_t left=pixels[sy*w+sx];
                if(left!=pixels[sy*w+w-1-sx]) sides_match=0;
                if(left!=0xff030611) {
                    ++star_pixels;
                    if(!arcade_star_material(&star_set,left)) palette_match=0;
                }
            }
            check(sides_match&&star_pixels&&palette_match,"ultrawide galaxy uses mirrored stars from the arcade palette");
            ppm("arcade",pixels,w,h);
            uint64_t before=frame_hash(pixels,w*h);
            unsigned game_frame=galaga_get_frame(),stage=galaga_get_stage(),shots=galaga_get_shots();
            if(!galaga_voxel_render(scene,f,1,w,h,&pixels)) {check(0,"render cockpit");return 0;}
            check(before!=frame_hash(pixels,w*h),"camera changes rendered scene");
            check(s.hud_pixels==galaga_voxel_stats(scene).hud_pixels,"camera preserves HUD");
            check(galaga_get_frame()==game_frame && galaga_get_stage()==stage && galaga_get_shots()==shots,"camera leaves game logic alone");
            check(galaga_voxel_stats(scene).radar_contacts>0 && galaga_voxel_stats(scene).radar_contacts<=40,"radar reports the live formation only");
            const GalagaVoxelStats tunnel=galaga_voxel_stats(scene);
            check(tunnel.cockpit_stars>=20 && tunnel.cockpit_outward_stars*10>tunnel.cockpit_stars*9,
                  "cockpit stars move outward in paired, perspective depth lanes");
            check(galaga_voxel_stats(scene).front_hulls>0,"level cockpit sees three-dimensional forward hulls");
            profiles|=galaga_voxel_stats(scene).enemy_profiles;
            ppm("cockpit",pixels,w,h);
            check(galaga_voxel_render(scene,f,0,w,h,&pixels) && before==frame_hash(pixels,w*h),"Tab restores identical arcade scene at same frame");
            uint8_t tiles[1024];
            memcpy(tiles,f->tiles,sizeof tiles);
            tiles[0x3f9]=(uint8_t)((tiles[0x3f9]+1)%10);
            GalagaFrame changed=*f;
            changed.tiles=tiles;
            check(galaga_voxel_render(scene,&changed,0,w,h,&pixels) && before!=frame_hash(pixels,w*h),
                  "live HUD updates even when the viewport stays the same");
            check(galaga_voxel_render(scene,f,0,w,h,&pixels) && before==frame_hash(pixels,w*h),
                  "cached HUD restores the previous score pixel for pixel");
            static uint32_t cabinet[GALAGA_WIDTH*GALAGA_HEIGHT];
            galaga_draw(f,cabinet);
            check(galaga_voxel_render(scene,f,GALAGA_VIEW_ORIGINAL,GALAGA_WIDTH,GALAGA_HEIGHT,&pixels) &&
                  frame_hash(cabinet,GALAGA_WIDTH*GALAGA_HEIGHT)==frame_hash(pixels,GALAGA_WIDTH*GALAGA_HEIGHT),
                  "original mode equals the decoded cabinet raster pixel for pixel");
            check(galaga_voxel_render(scene,f,GALAGA_VIEW_ORIGINAL,1344,576,&pixels) &&
                  pixels[0]==0xff000000u && pixels[448]==cabinet[0] &&
                  pixels[2*1344+450]==cabinet[GALAGA_WIDTH+1],
                  "original mode centers an integer-scaled cabinet on ultrawide");
            check(galaga_voxel_render(scene,f,1,2048,576,&pixels),"render super-ultrawide");
            check(galaga_voxel_render(scene,f,0,224,288,&pixels),"render portrait");
            seen|=16;
        }
    }
    if((seen&16) && (profiles!=7 || cockpit_bolts!=3 || mount!=expected_mount) && f->number%14==0) {
        const uint32_t *pixels;
        if(galaga_voxel_render(scene,f,1,672,288,&pixels)) {
            const GalagaVoxelStats stats=galaga_voxel_stats(scene);
            profiles|=stats.enemy_profiles;
            if(stats.cockpit_enemy_bolts) cockpit_bolts|=1;
            if(stats.cockpit_player_bolts) cockpit_bolts|=2;
            check(stats.cockpit_mounts<=expected_mount,"cockpit stays within the platform mount count");
            mount|=stats.cockpit_mounts;
        }
    }
    if(f->number>1155 && f->number%6==0 && cannon_faces!=expected_faces) {
        const uint32_t *p;
        const int w=672,h=576;
        if(!galaga_voxel_render(scene,f,GALAGA_VIEW_COCKPIT,w,h,&p))return 0;
        if(galaga_voxel_stats(scene).cockpit_mounts) {
            unsigned left=0,right=0;
            for(int y=370;y<442;++y) for(int x=w/2-85;x<w/2+85;++x) {
                left+=p[y*w+x]==0xff821424;
                right+=p[y*w+x]==0xff951729;
            }
            if(left>40 && left>2*right && !(cannon_faces&1)) {cannon_faces|=1;ppm("side-left",p,w,h);}
            if(right>40 && right>2*left && !(cannon_faces&2)) {cannon_faces|=2;ppm("side-right",p,w,h);}
        }
    }
    return (seen!=255 || profiles!=7 || cockpit_bolts!=3 || !mount || cannon_faces!=expected_faces || f->number<1200) && f->number<5000;
}
int main(int argc,char **argv) {
    if(argc==2) capture=argv[1];
    verify_classic_direction();
    scene=galaga_voxel_create();
    if(!scene) return 1;
    galaga_run(during_game,0);
    galaga_voxel_destroy(scene);
    check((seen&1)!=0,"recovered actors and HUD decoded");
    check((seen&2)!=0,"player projectiles use voxel geometry");
    check((seen&4)!=0,"enemy projectiles use voxel geometry");
    check(trail,"actual moving projectiles leave a voxel trail");
    check((seen&8)!=0,"recovered explosions emit into both directions of depth");
    check((seen&16)!=0,"both camera render paths exercised");
    check((seen&32)!=0,"moving player fighter banks");
    check((seen&64)!=0,"turning enemy fighters bank");
    check((seen&128)!=0,"blast debris remains visible past the old expiry");
    check(mount==expected_mount,"cockpit mount appears only on native desktop");
    check(cannon_faces==expected_faces,"only desktop reveals the cannon cap side faces");
    check(cockpit_bolts==3,"both firing directions visibly use three-dimensional cockpit bolts");
    check(profiles==7,"three distinct cockpit profiles observed during live combat");
    if(!errors) puts("VOXEL PASS: live combat, 3D debris, same-frame camera switching and ultrawide");
    return errors?1:0;
}
