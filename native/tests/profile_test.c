#include "profile.h"
#include <assert.h>
#include <string.h>
#define CHECK(x) do { if(!(x)) { fprintf(stderr,"Profile check failed at line %d\n",__LINE__);return 1; } } while(0)
int main(void) {
    const char *bad[]={0,"","GALAGA","GALAGA 2 90000 1 1","GALAGA 1 9999999 1 1",
        "GALAGA 1 -70000 1 1","GALAGA 1 100 1 1","GALAGA 1 50000 1 ","GALAGA 1 50000 1 9",
        "GALAGA 1 50000 1 0\ntrailing","GALAGA 1 50000 1 0 "};
    for(unsigned i=0;i<sizeof(bad)/sizeof(*bad);++i) {
        const GalagaProfile p=galaga_profile_parse(bad[i]);
        CHECK(p.best==20000 && !p.cockpit && !p.muted && !p.original);
    }
    char buffer[64];
    CHECK(galaga_profile_format(buffer,sizeof buffer,(GalagaProfile){73540,1,1,1,1}));
    CHECK(!strcmp(buffer,"GALAGA 1 73540 1 1 1 1\n"));
    GalagaProfile p=galaga_profile_parse(buffer);
    CHECK(p.best==73540 && p.cockpit && p.muted && p.original && p.classic_audio);
    CHECK(!galaga_profile_parse("GALAGA 1 52000 1 1\n").original);
    CHECK(!galaga_profile_format(buffer,2,p));
    puts("PROFILE PASS: saved score and settings round trip; invalid records isolated");
    return 0;
}
