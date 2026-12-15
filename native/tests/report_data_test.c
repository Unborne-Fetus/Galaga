#include "report_data.h"
#include <stdio.h>
#include <string.h>
#define CHECK(c) do{if(!(c)){fprintf(stderr,"report check failed at %d\n",__LINE__);return 1;}}while(0)
int main(void){
    const char *id="0123456789abcdef0123456789abcdef";
    const char *sha="0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
    const char expected[]="{\"id\":\"0123456789abcdef0123456789abcdef\",\"format\":\"marked-game-report-v1\",\"game_id\":\"galaga\",\"type\":\"marked_report\",\"version\":\"0.5.16\",\"platform\":\"Windows\",\"category\":\"controls\",\"stage\":\"3\",\"title\":\"A \\\"quote\\\"\",\"description\":\"Line one\\nLine two\\\\ok\\tlast\"}";
    char out[GALAGA_REPORT_BODY_CAP],receipt[350],big[802];
    CHECK(galaga_report_body(out,sizeof out,id,"0.5.16",0,3,"A \"quote\"","Line one\r\nLine two\\ok\tlast"));
    CHECK(!strcmp(out,expected));
    CHECK(galaga_report_body(out,sizeof out,id,"0.5.16-beta.2",7,0,"Test","Steps"));
    CHECK(strstr(out,"\"stage\":\"\""));
    CHECK(!galaga_report_body(out,sizeof out,id,"0.5.16",7,0," \t","Steps"));
    CHECK(!galaga_report_body(out,sizeof out,id,"0.5.16",7,0,"Text"," \t"));
    CHECK(!galaga_report_body(out,sizeof out,id,"0.5.16",8,0,"Test",""));
    CHECK(!galaga_report_body(out,sizeof out,id,"0.5.16",7,0,"Test\nAgain",""));
    CHECK(!galaga_report_body(out,sizeof out,id,"0.5.16\n",7,0,"Test",""));
    CHECK(!galaga_report_body(out,16,id,"0.5.16",7,0,"Test",""));
    memset(big,'x',sizeof big-1);big[sizeof big-1]=0;
    CHECK(!galaga_report_body(out,sizeof out,id,"0.5.16",7,0,"Test",big));
    CHECK(!galaga_report_body(out,sizeof out,id,"0.5.16",7,0,big,""));
    CHECK(galaga_report_token("private_test-token"));
    CHECK(!galaga_report_token("token\r\nInjected:"));
    CHECK(!galaga_report_token(""));
    snprintf(receipt,sizeof receipt," { \"sha256\" : \"%s\",\"id\":\"%s\" } \r\n",sha,id);
    CHECK(galaga_report_receipt(receipt,id,sha));
    snprintf(receipt,sizeof receipt,"{\"id\":\"%s\",\"sha256\":\"%s\"}",id,sha);
    CHECK(galaga_report_receipt(receipt,id,sha));
    CHECK(!galaga_report_receipt(receipt,id,"1111111111111111111111111111111111111111111111111111111111111111"));
    CHECK(!galaga_report_receipt("{\"id\":\"wrong\"}",id,sha));
    puts("PASS: exact Windows JSON, privacy fields, escaping, bounds, bearer validation and digest receipt");
    return 0;
}
