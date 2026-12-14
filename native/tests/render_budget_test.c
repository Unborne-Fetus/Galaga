#include "render_budget.h"
#include <stdio.h>
#define CHECK(x) do {if(!(x)){fprintf(stderr,"Render budget line %d failed\n",__LINE__);return 1;}} while(0)
int main(void) {
    GalagaRenderBudget b={0};
    CHECK(galaga_render_height(&b)==576);
    for(int i=0;i<17;++i)galaga_render_work(&b,16000,1);
    CHECK(galaga_render_height(&b)==576);
    galaga_render_work(&b,16000,1);
    CHECK(galaga_render_height(&b)==480);
    for(int i=0;i<139;++i)galaga_render_work(&b,7000,1);
    CHECK(galaga_render_height(&b)==480);
    galaga_render_work(&b,7000,1);
    CHECK(galaga_render_height(&b)==576);
    for(int i=0;i<400;++i)galaga_render_work(&b,7000,0);
    CHECK(galaga_render_height(&b)==576);
    for(int i=0;i<145;++i)galaga_render_work(&b,7000,1);
    CHECK(galaga_render_height(&b)==720);
    for(int i=0;i<18;++i)galaga_render_work(&b,35000,1);
    CHECK(galaga_render_height(&b)==576); // drop promptly to preserve frame pacing
    for(int i=0;i<30;++i)galaga_render_work(&b,7000,1);
    CHECK(galaga_render_height(&b)==576); // do not bounce back up
    puts("ADAPTIVE RENDER PASS: stable quality steps under low and heavy load");
    return 0;
}
