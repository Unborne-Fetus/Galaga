#include "galaga_updates.h"
#include <ctype.h>
#include <string.h>

typedef struct { unsigned core[3];const char *pre; } Version;
static int parse(const char *p,Version *out) {
    for(int i=0;i<3;++i) {
        if(*p<'0'||*p>'9'||(*p=='0'&&p[1]>='0'&&p[1]<='9'))return 0;
        unsigned n=0;
        do {if(n>99999)return 0;n=10*n+(unsigned)(*p++-'0');}while(*p>='0'&&*p<='9');
        out->core[i]=n;
        if(i!=2&&*p++!='.')return 0;
    }
    out->pre=NULL;
    if(!*p)return 1;
    if(*p++!='-'||!*p)return 0;
    out->pre=p;
    for(;;) {
        const char *start=p;int numeric=1;
        while((*p>='a'&&*p<='z')||(*p>='A'&&*p<='Z')||(*p>='0'&&*p<='9')||*p=='-') {
            if(*p<'0'||*p>'9')numeric=0;
            ++p;
        }
        if(p==start||(numeric&&p-start>1&&*start=='0'))return 0;
        if(!*p)return 1;
        if(*p++!='.'||!*p)return 0;
    }
}
static int compare(Version a,Version b) {
    for(int i=0;i<3;++i)if(a.core[i]!=b.core[i])return a.core[i]>b.core[i]?1:-1;
    const char *x=a.pre,*y=b.pre;
    if(!x||!y)return (x==NULL)-(y==NULL);
    while(*x&&*y) {
        size_t nx=strcspn(x,"."),ny=strcspn(y,".");
        int dx=strspn(x,"0123456789")==nx,dy=strspn(y,"0123456789")==ny;
        if(dx!=dy)return dy-dx;
        if(dx&&nx!=ny)return nx>ny?1:-1;
        int rc=memcmp(x,y,nx<ny?nx:ny);
        if(rc)return rc>0?1:-1;
        if(nx!=ny)return nx>ny?1:-1;
        x+=nx;y+=ny;if(*x)++x;if(*y)++y;
    }
    return (*x!=0)-(*y!=0);
}
static const char *ws(const char *p) {while(isspace((unsigned char)*p))++p;return p;}
static const char *string_end(const char *p) {
    for(++p;*p;++p) {
        if(*p=='"')return p;
        if(*p=='\\'&&!*++p)return NULL;
    }
    return NULL;
}
enum GalagaUpdate galaga_resolve_release(const char *json,const char *installed,char tag[GALAGA_TAG_CAP]) {
    Version now,best={0};char seen[GALAGA_TAG_CAP]={0};
    char stack[128];unsigned depth=0;int has_best=0,draft=0,done=0;
    tag[0]='\0';
    const char *p=ws(json);
    if(*p++!='['||!parse(installed,&now))return UPDATE_ERROR;
    for(;*p&&!done;++p) {
        if(*p=='"') {
            const char *end=string_end(p);if(!end||!depth)return UPDATE_ERROR;
            if(depth==1) {
                const char *v=ws(end+1);
                if(*v==':') {
                    v=ws(v+1);
                    size_t n=(size_t)(end-p-1);
                    if(n==8&&!memcmp(p+1,"tag_name",8)&&*v=='"') {
                        const char *last=string_end(v);if(!last)return UPDATE_ERROR;
                        n=(size_t)(last-v-1);seen[0]='\0';
                        if(n<sizeof seen){memcpy(seen,v+1,n);seen[n]='\0';}
                    }
                    if(n==5&&!memcmp(p+1,"draft",5))draft=!strncmp(v,"true",4);
                }
            }
            p=end;
        } else if(*p=='{'||*p=='[') {
            if(!depth) {if(*p!='{')return UPDATE_ERROR;seen[0]='\0';draft=0;}
            if(depth>=sizeof stack)return UPDATE_ERROR;
            stack[depth++]=*p;
        } else if(*p=='}'||*p==']') {
            if(!depth){if(*p!=']')return UPDATE_ERROR;done=1;}
            else {
                if(stack[depth-1]!=(*p=='}'?'{':'['))return UPDATE_ERROR;
                if(--depth==0) {
                    Version v;
                    if(!draft&&!strncmp(seen,"native-v",8)&&parse(seen+8,&v)&&(!has_best||compare(v,best)>0)) {
                        strcpy(tag,seen);parse(tag+8,&best);has_best=1;
                    }
                }
            }
        } else if(!depth&&!isspace((unsigned char)*p)&&*p!=',')return UPDATE_ERROR;
    }
    if(!done||*ws(p))return UPDATE_ERROR;
    if(!has_best)return UPDATE_NONE;
    return compare(best,now)>0?UPDATE_AVAILABLE:UPDATE_CURRENT;
}
