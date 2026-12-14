#ifndef GALAGA_RENDER_BUDGET_H
#define GALAGA_RENDER_BUDGET_H

/* Spend no more than ~three quarters of a 16.7 ms frame drawing the scene.
 * Reduce detail after sustained pressure; require a longer quiet period
 * before increasing it, so a single explosion cannot make the image pulse. */
typedef struct { int tier; unsigned slow,fast,cooldown; } GalagaRenderBudget;
static inline int galaga_render_height(const GalagaRenderBudget *r) {
    return r->tier<0?480:r->tier>0?720:576;
}
static inline void galaga_render_work(GalagaRenderBudget *r,unsigned us,int could_grow) {
    if(r->cooldown) --r->cooldown;
    if(us>13800) {++r->slow;r->fast=0;}
    else if(us<8200 && could_grow) {++r->fast;r->slow=0;}
    else {r->slow=0;r->fast=0;}
    if(r->slow>=18 && r->tier> -1) {
        --r->tier;r->cooldown=100;r->slow=r->fast=0;
    }
    if(!r->cooldown && r->fast>=140 && r->tier<1) {
        ++r->tier;r->cooldown=160;r->slow=r->fast=0;
    }
}
#endif
