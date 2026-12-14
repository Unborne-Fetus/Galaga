/* Automated QA reads public game frame state and drives only legal input. */
#include "galaga_native.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned reached, active, bonus_mask, score_base[3], hit_count[3], score_armed, violations;
static unsigned limit=8, bonus_goal=3;
static int old_x[64],old_y[64], last_sign, flight_style, bonus_probe;
static unsigned saw_trio,peak_clones;
static int slot_x(const GalagaFrame *f,unsigned i) { return (int)f->positions[i]-8; }
static int slot_y(const GalagaFrame *f,unsigned i) { return (int)f->positions[i+1]-32+256*(f->attributes[i+1]&1); }
static int clip(int n,int a,int b) {return n<a?a:n>b?b:n;}
static int text_at(const GalagaFrame *f,int pos,const char *message) {
    while(*message) {
        const char c=*message++;
        if(pos<0 || f->tiles[pos]!=(c==' '?0x24:c-'A'+0x0a)) return 0;
        pos-=0x20;
    }
    return 1;
}
static unsigned read_points(const GalagaFrame *f) {
    unsigned score=0;
    for(int i=5;i>=0;--i) { const unsigned tile=f->tiles[0x3f8+i]; score=score*10+(tile<10?tile:0); }
    return score;
}
static void challenge_result(const GalagaFrame *f) {
    if(f->stage!=3 && f->stage!=7 && !(limit==12 && f->stage==11)) return;
    const unsigned round=(f->stage-3)/4,bit=1u<<round;
    if(!text_at(f,0x0310,"NUMBER OF HITS") || f->tiles[0x0110]>9) return;
    const unsigned points=read_points(f);
    if(!(score_armed&bit)) {
        const unsigned a=f->tiles[0x0110], b=f->tiles[0x00f0];
        hit_count[round]=b<=9?a*10+b:a;
        score_armed|=bit;
        score_base[round]=points;
    }
    const int perfect=hit_count[round]==40;
    const int awarded=perfect?text_at(f,0x0373,"SPECIAL BONUS"):text_at(f,0x02b3,"BONUS");
    if(!(bonus_mask&bit) && awarded && points>score_base[round]) {
        const unsigned gain=points-score_base[round];
        printf("Stage %u results: %u hits, %u bonus points\n",f->stage,hit_count[round],gain);
        if(hit_count[round]==0 || hit_count[round]>40 || gain!=(perfect?10000:hit_count[round]*100)) ++violations;
        bonus_mask|=bit;
    }
}
static int tick(const GalagaFrame *f,void *unused) {
    (void)unused;
    unsigned keys=f->number==(unsigned)(180+flight_style*3)?GALAGA_START:0;
    if(f->game_state==GALAGA_PLAYING) {
        if(f->stage>reached) { reached=f->stage; printf("stage=%u frame=%llu hits=%u shots=%u lives=%u\n",reached,(unsigned long long)f->number,f->hits,f->shots,f->reserves);fflush(stdout); }
        if(!bonus_probe) challenge_result(f);
        if(reached>=limit) return 0;
        if(bonus_probe && f->stage==4) {
            unsigned moving=0,clones=0;
            for(unsigned i=0;i<0x60;i+=2) {
                if(!(f->ship_mask&(UINT64_C(1)<<(i/2)))) continue;
                const unsigned palette=f->sprites[i+1]&63;
                if(palette<4||palette>6) continue;
                ++moving;
                if(i>=0x38&&i<0x40) ++clones;
            }
            if(clones>peak_clones) peak_clones=clones;
            if(moving>=3 && clones>=2) { saw_trio=1;return 0; }
        }
        if(f->number>300 && (!bonus_probe || f->stage!=4 || f->enemies>10)) keys|=GALAGA_AUTO_FIRE;
        const int ship=slot_x(f,0x62);
        const int ship_y=slot_y(f,0x62);
        const unsigned two=f->dual_fighter;
        const int branch=flight_style/24;
        int direction=0,best=-999999;
        for(int dir=-1;dir<=1;++dir) {
            const int nx=clip(ship+dir*(22+2*((flight_style%24)/3)),8,two?198:210);
            int score=-16000;
            for(unsigned i=0;i<0x60;i+=2) {
                if(!(f->ship_mask&(UINT64_C(1)<<(i/2)))) continue;
                const int x=slot_x(f,i),y=slot_y(f,i);
                if(y<0||y>234||x<0||x>222) continue;
                const int vx=clip(x-old_x[i/2],-4,4);
                const int tx=clip(x+vx*(245-y)/9,7,215);
                int value=500-abs(nx-tx)*9+y*(flight_style%3+1);
                if(value>score) score=value;
            }
            for(unsigned i=0x68;i<=0x76;i+=2) {
                if(!f->positions[i]||(f->attributes[i+1]&2))continue;
                const int y=slot_y(f,i),x=slot_x(f,i),vx=clip(x-old_x[i/2],-3,3);
                if(y<100||y>ship_y+8)continue;
                const int impact=clip(x+vx*(ship_y-y)/4,-10,240);
                const int close=abs(nx-impact);
                if(close<18) score-=(18-close)*(y>212?105:50);
                if(!branch) continue;
                const int vy=clip(y-old_y[i/2],1,9);
                const int dt=clip((ship_y-y)/vy,0,20);
                const int shot_x=x+vx*dt;
                const int our_x=clip(ship+dir*2*dt,8,two?198:210);
                int clearance=abs(our_x-shot_x);
                if(two && abs(our_x+15-shot_x)<clearance) clearance=abs(our_x+15-shot_x);
                if(dt<16 && clearance<15) score-=(15-clearance)*(branch==1?360:560);
            }
            for(unsigned i=0;i<0x60;i+=2) {
                if(!(f->ship_mask&(UINT64_C(1)<<(i/2))))continue;
                const int y=slot_y(f,i),x=slot_x(f,i),vx=clip(x-old_x[i/2],-5,5);
                if(y<175||y>ship_y+12)continue;
                const int near=abs(nx-clip(x+vx*(ship_y-y)/5,-10,240));
                if(near<22)score-=(22-near)*(y>217?105:42);
            }
            if(nx<13||nx>205) score-=24;
            if(f->capture_stage==2 && f->capture_boss<128 && branch==3) {
                const int beam=slot_x(f,f->capture_boss);
                if(abs(nx-beam)<32) score-=(32-abs(nx-beam))*85;
            }
            if(dir==last_sign)score+=5;
            if(dir==0)score+=3;
            if(score>best) {best=score;direction=dir;}
        }
        if(bonus_probe && f->stage==4 && f->enemies<=10) {
            const int safe=ship<96?104:151;
            if(abs(ship-safe)>7 && best> -300) direction=(safe>ship)?1:-1;
        }
        last_sign=direction;
        if(direction<0)keys|=GALAGA_LEFT;
        else if(direction>0)keys|=GALAGA_RIGHT;
        active=1;
    } else if(active) {
        printf("game over; highest stage=%u at frame %llu\n",reached,(unsigned long long)f->number);
        return 0;
    }
    for(unsigned i=0;i<128;i+=2) {old_x[i/2]=slot_x(f,i);old_y[i/2]=slot_y(f,i);}
    galaga_set_input(keys);
    return f->number<(limit==12?65000:40000);
}
int main(int argc,char **argv) {
    if(argc>1) flight_style=clip(atoi(argv[1]),0,95);
    bonus_probe=argc>2 && !strcmp(argv[2],"SPECIAL");
    if(argc>2 && !strcmp(argv[2],"DEEP")) { limit=12;bonus_goal=7; }
    galaga_run(tick,NULL);
    if(bonus_probe) {
        printf("Special dive: reached Stage %u, simultaneous actual clones %u, full trio %u\n",reached,peak_clones,saw_trio);
        return !saw_trio;
    }
    if(reached<limit || bonus_mask!=bonus_goal || violations) {
        fprintf(stderr,"Playthrough failed: stage=%u bonus mask=%u invalid bonus results=%u\n",reached,bonus_mask,violations);
        return violations?2:1;
    }
    printf("ARCADE PLAYTHROUGH PASS: ordinary movement and fire reached Stage %u and collected %u challenge awards\n",reached,limit==12?3:2);
    return 0;
}
