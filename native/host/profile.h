#ifndef GALAGA_PROFILE_H
#define GALAGA_PROFILE_H
#include <stdio.h>

enum { GALAGA_SCORE_DEFAULT=20000, GALAGA_SCORE_LIMIT=999999 };
typedef struct { unsigned best; int cockpit, muted, original, classic_audio; } GalagaProfile;

/* One versioned record, checked in full before any field is trusted. */
static inline GalagaProfile galaga_profile_parse(const char *s) {
    const GalagaProfile defaults={GALAGA_SCORE_DEFAULT,0,0,0,0};
    GalagaProfile p=defaults;
    if(!s) return defaults;
    const char prefix[]="GALAGA 1 ";
    for(unsigned i=0;i<sizeof(prefix)-1;++i) if(*s++!=prefix[i]) return defaults;
    unsigned score=0,digits=0;
    while(*s>='0' && *s<='9') {
        if(++digits>6) return defaults;
        score=score*10+(unsigned)(*s++-'0');
    }
    if(!digits || score<GALAGA_SCORE_DEFAULT || *s++!=' ') return defaults;
    if(*s!='0' && *s!='1') return defaults;
    p.cockpit=*s++-'0';
    if(*s++!=' ' || (*s!='0' && *s!='1')) return defaults;
    p.muted=*s++-'0';
    if(*s==' ') {
        ++s;
        if(*s!='0' && *s!='1') return defaults;
        p.original=*s++-'0';
    }
    if(*s==' ') {
        ++s;
        if(*s!='0' && *s!='1') return defaults;
        p.classic_audio=*s++-'0';
    }
    if(*s=='\n') ++s;
    if(*s) return defaults;
    p.best=score;
    return p;
}
static inline int galaga_profile_format(char *s,size_t size,GalagaProfile p) {
    const int n=snprintf(s,size,"GALAGA 1 %u %d %d %d %d\n",p.best,p.cockpit,p.muted,p.original,p.classic_audio);
    return n>=0 && (size_t)n<size;
}
#endif
