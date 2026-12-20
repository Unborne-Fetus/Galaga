#ifndef GALAGA_VOXEL_H
#define GALAGA_VOXEL_H
#include "galaga_media.h"

typedef struct GalagaVoxel GalagaVoxel;
enum GalagaView { GALAGA_VIEW_VOXEL, GALAGA_VIEW_COCKPIT, GALAGA_VIEW_ORIGINAL };
typedef struct GalagaVoxelStats {
    unsigned actors, player_shot_pixels, enemy_shot_pixels, hud_pixels, particles, banked_player, banked_enemies, front_hulls, lingering_particles, enemy_profiles;
    unsigned radar_contacts, beam_pixels, trail_segments, special_hulls, cockpit_death_sprite_frames;
    unsigned cockpit_enemy_bolts,cockpit_player_bolts,cockpit_stars,cockpit_outward_stars,cockpit_mounts,formation_flaps;
    float particle_min_z, particle_max_z;
} GalagaVoxelStats;

GalagaVoxel *galaga_voxel_create(void);
void galaga_voxel_destroy(GalagaVoxel *v);
void galaga_voxel_set_reduced_effects(GalagaVoxel *v,int reduce);
/* Transparent pixels remain zero in the decoded sprite and HUD layers. */
int galaga_mobile_rocket_pixels(const GalagaMobileRocket *rocket,uint32_t out[1024],int *x,int *y,int *w,int *h);
int galaga_sprite_pixels(const GalagaFrame *f, unsigned slot, uint32_t out[1024],
                         int *x, int *y, int *width, int *height);
typedef void (*GalagaStarPixel)(int x, int y, uint32_t color, void *user);
void galaga_star_pixels(const GalagaFrame *f, GalagaStarPixel draw, void *user);
/* Stable cabinet star identities and palette for the separate cockpit projection. */
void galaga_star_seeds(const GalagaFrame *f, GalagaStarPixel draw, void *user);
void galaga_beam_pixels(const GalagaFrame *f, GalagaStarPixel draw, void *user);
void galaga_tile_pixels(const GalagaFrame *f, uint32_t out[GALAGA_WIDTH*GALAGA_HEIGHT]);
/* Keep effects ticks separate from display frames so the arcade clock is unchanged. */
float galaga_voxel_cockpit_listener(const GalagaVoxel *v);
void galaga_voxel_step(GalagaVoxel *v, const GalagaFrame *f);
int galaga_voxel_render(GalagaVoxel *v, const GalagaFrame *f, int cockpit,
                        int width, int height, const uint32_t **pixels);
int galaga_voxel_pointer_field(const GalagaVoxel *,float,float,unsigned *,unsigned *);
GalagaVoxelStats galaga_voxel_stats(const GalagaVoxel *v);
#endif
