#include "galaga_updates.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void verify(const char *json,const char *version,enum GalagaUpdate want,const char *best) {
    char tag[GALAGA_TAG_CAP];
    enum GalagaUpdate result=galaga_resolve_release(json,version,tag);
    if(result!=want || strcmp(tag,best)) {fprintf(stderr,"Bad selection: %d %s versus %d %s\n",result,tag,want,best);exit(1);}
}
int main(void) {
    const char *sample="[{\"tag_name\":\"v99.8.7\"},{\"tag_name\":\"native-v0.9.0-rc.2\"},"
                        "{\"tag_name\":\"native-v0.9.0-rc.10\",\"assets\":[{\"tag_name\":\"native-v99.1.0\"}]},"
                        "{\"draft\":true,\"tag_name\":\"native-v90.1.0\"}]";
    verify(sample,"0.8.99",UPDATE_AVAILABLE,"native-v0.9.0-rc.10");
    verify(sample,"0.9.0",UPDATE_CURRENT,"native-v0.9.0-rc.10");
    verify(sample,"0.9.0-rc.9",UPDATE_AVAILABLE,"native-v0.9.0-rc.10");
    verify(sample,"0.9.0-rc.10",UPDATE_CURRENT,"native-v0.9.0-rc.10");
    verify("[{\"tag_name\":\"native-v0.9.0\"}]","0.9.0-rc.10",UPDATE_AVAILABLE,"native-v0.9.0");
    verify("[{\"tag_name\":\"native-v2.0.0/elsewhere\"}]","0.9.0",UPDATE_NONE,"");
    verify("[]","0.9.0",UPDATE_NONE,"");
    verify("{\"message\":\"rate limit\"}","0.9.0",UPDATE_ERROR,"");
    verify("[{\"tag_name\":\"native-v2.0.0\"}","0.9.0",UPDATE_ERROR,"native-v2.0.0");
    puts("UPDATE PASS: valid native releases, drafts ignored, semver ordering and HTTPS path safety");
}
