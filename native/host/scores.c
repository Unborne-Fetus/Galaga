#include "galaga_scores.h"
#include <stdio.h>
#include <string.h>

static const char header[]="GALAGA BOARD 1\n";
static int valid_name(const char name[4]) {
    return name[0]>='A' && name[0]<='Z' &&
           name[1]>='A' && name[1]<='Z' &&
           name[2]>='A' && name[2]<='Z' && !name[3];
}
int galaga_scores_format(char *text,size_t cap,const GalagaScore scores[GALAGA_TOP_COUNT]) {
    const int hdr=snprintf(text,cap,"%s",header);
    if(hdr<0 || (size_t)hdr>=cap) return 0;
    size_t n=(size_t)hdr;
    for(unsigned i=0;i<GALAGA_TOP_COUNT;++i) {
        const GalagaScore *s=&scores[i];
        if(s->points>999999 || (s->points && !valid_name(s->initials))) return 0;
        const int len=snprintf(text+n,cap-n,"%06u %.3s\n",s->points,s->points?s->initials:"---");
        if(len<0 || (size_t)len>=cap-n) return 0;
        n+=(size_t)len;
    }
    return 1;
}
int galaga_scores_parse(const char *text,GalagaScore scores[GALAGA_TOP_COUNT]) {
    if(!text || strncmp(text,header,sizeof header-1)) return 0;
    const char *s=text+sizeof header-1;
    GalagaScore parsed[GALAGA_TOP_COUNT]={{0}};
    unsigned prior=999999;
    for(unsigned row=0;row<GALAGA_TOP_COUNT;++row) {
        for(unsigned i=0;i<6;++i) {
            if(*s<'0' || *s>'9') return 0;
            parsed[row].points=parsed[row].points*10+(unsigned)(*s++-'0');
        }
        const unsigned points=parsed[row].points;
        if(points>prior || *s++!=' ') return 0;
        for(unsigned i=0;i<3;++i) {
            if(points?(*s<'A'||*s>'Z'):*s!='-') return 0;
            parsed[row].initials[i]=*s++;
        }
        if(*s++!='\n') return 0;
        prior=points;
    }
    if(*s) return 0;
    memcpy(scores,parsed,sizeof parsed);
    return 1;
}
unsigned galaga_scores_rank(const GalagaScore scores[GALAGA_TOP_COUNT],unsigned points) {
    if(!points || points>999999) return GALAGA_TOP_COUNT;
    for(unsigned i=0;i<GALAGA_TOP_COUNT;++i) if(points>scores[i].points) return i;
    return GALAGA_TOP_COUNT;
}
int galaga_scores_insert(GalagaScore scores[GALAGA_TOP_COUNT],unsigned points,const char initials[4]) {
    const unsigned rank=galaga_scores_rank(scores,points);
    if(rank>=GALAGA_TOP_COUNT || !valid_name(initials)) return 0;
    for(unsigned i=GALAGA_TOP_COUNT-1;i>rank;--i) scores[i]=scores[i-1];
    scores[rank].points=points;
    memcpy(scores[rank].initials,initials,4);
    return 1;
}
