#include "report_data.h"
#include <stdio.h>
#include <string.h>

const char *const galaga_report_categories[8]={"controls","visuals","performance","audio","save","crash","score","other"};
static int lower_hex(const char *s,size_t n) {
    return strlen(s)==n && strspn(s,"0123456789abcdef")==n;
}
static int version_ok(const char *s) {
    size_t n=strlen(s);
    if(n<5 || n>60 || strspn(s,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-")!=n)return 0;
    return strchr(s,'.') || lower_hex(s,n);
}
int galaga_report_token(const char *token) {
    size_t n=strlen(token);
    if(!n || n>=GALAGA_REPORT_TOKEN_CAP)return 0;
    for(size_t i=0;i<n;i++)if((unsigned char)token[i]<33 || (unsigned char)token[i]>126)return 0;
    return 1;
}
static int write_byte(char **p,size_t *remain,int c) {
    if(*remain<=1)return 0;
    *(*p)++=(char)c;--*remain;return 1;
}
static int escaped(char **out,size_t *remain,const char *raw,size_t max_units,int multiline) {
    size_t units=0;
    int ink=0;
    if(!write_byte(out,remain,'"'))return 0;
    for(;*raw;raw++){
        unsigned char c=(unsigned char)*raw;
        if((c&0xc0)!=0x80)units+=c>=0xf0?2u:1u;
        if(units>max_units || c==127)return 0;
        if(c=='\r' && multiline) {
            if(raw[1]=='\n')++raw;
            c='\n';
        }
        if(c<32 && !(multiline&&(c=='\n'||c=='\t')))return 0;
        if(c!=' '&&c!='\t'&&c!='\n')ink=1;
        if(c=='"'||c=='\\'||c=='\n'||c=='\t'){
            if(!write_byte(out,remain,'\\'))return 0;
            if(c=='\n')c='n';else if(c=='\t')c='t';
        }
        if(!write_byte(out,remain,c))return 0;
    }
    return (ink||multiline)&&write_byte(out,remain,'"');
}
int galaga_report_body(char *out,size_t cap,const char *id,const char *version,
    unsigned category,unsigned stage,const char *title,const char *description) {
    if(!lower_hex(id,32)||!version_ok(version)||category>=8||!cap||!description||strspn(description," \t\r\n")==strlen(description))return 0;
    char stage_text[16]={0};
    if(stage)snprintf(stage_text,sizeof stage_text,"%u",stage);
    int n=snprintf(out,cap,"{\"id\":\"%s\",\"format\":\"marked-game-report-v1\",\"game_id\":\"galaga\",\"type\":\"marked_report\",\"version\":\"%s\",\"platform\":\"Windows\",\"category\":\"%s\",\"stage\":\"%s\",\"title\":",
        id,version,galaga_report_categories[category],stage_text);
    if(n<0 || (size_t)n>=cap)return 0;
    out+=n;cap-=(size_t)n;
    if(!escaped(&out,&cap,title,120,0))return 0;
    const char field[]=",\"description\":";
    for(size_t i=0;i<sizeof field-1;i++)if(!write_byte(&out,&cap,field[i]))return 0;
    if(!escaped(&out,&cap,description,800,1)||!write_byte(&out,&cap,'}'))return 0;
    *out='\0';return 1;
}

static const char *space(const char *p){while(*p==' '||*p=='\r'||*p=='\n'||*p=='\t')p++;return p;}
static int literal(const char **p,const char *s){
    size_t n=strlen(s);const char *a=space(*p);if(strncmp(a,s,n))return 0;*p=a+n;return 1;
}
static int quoted(const char **p,const char *s){
    if(!literal(p,"\""))return 0;
    size_t n=strlen(s);
    if(strncmp(*p,s,n))return 0;
    *p+=n;if(**p!='"')return 0;(*p)++;return 1;
}
int galaga_report_receipt(const char *json,const char *id,const char *sha256) {
    unsigned seen=0;
    const char *p=json;
    if(!lower_hex(id,32)||!lower_hex(sha256,64)||!literal(&p,"{"))return 0;
    for(unsigned i=0;i<2;i++){
        const char *candidate=p;
        if(quoted(&candidate,"id")&&literal(&candidate,":")&&quoted(&candidate,id)&&!(seen&1)){
            seen|=1;p=candidate;
        }else if(quoted(&p,"sha256")&&literal(&p,":")&&quoted(&p,sha256)&&!(seen&2)){
            seen|=2;
        }else return 0;
        if(i==0&&!literal(&p,","))return 0;
    }
    return seen==3&&literal(&p,"}")&&!*space(p);
}
