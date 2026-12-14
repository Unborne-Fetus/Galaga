// Windows integration check: the production helper stages a published,
// checksum-verified executable beside this test without replacing any files.
#include "galaga_updates.h"
#include <stdio.h>
#include <wchar.h>
int galaga_windows_test_replace(const wchar_t *fixture);
int wmain(int argc,wchar_t **argv) {
    if(argc==2)return galaga_windows_test_replace(argv[1])?0:1;
    if(galaga_windows_stage("native-vbad")) {
        galaga_windows_discard();
        fputs("Invalid update tag accepted\n",stderr);
        return 1;
    }
    if(!galaga_windows_stage("native-v0.5.12")) {
        fputs("Could not stage the verified Windows package\n",stderr);
        return 1;
    }
    galaga_windows_discard();
    puts("WINDOWS UPDATE PASS: rejected invalid tag and staged verified package");
    return 0;
}
