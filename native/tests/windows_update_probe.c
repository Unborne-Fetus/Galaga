#include <stdio.h>
#include <stdlib.h>
int main(void) {
    const char *marker=getenv("GALAGA_TEST_RESTART_MARKER");
    if(!marker)return 1;
    FILE *f=fopen(marker,"wb");
    if(!f)return 2;
    fputs("updated executable launched",f);
    return fclose(f)!=0;
}
