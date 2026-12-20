#include "score_post.h"
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#include <bcrypt.h>
#include <winhttp.h>
#elif defined(GALAGA_HAVE_CURL)
#include <curl/curl.h>
#endif

#define SCORE_HOST "project-desk-game-api.r4f86c2gzg.chatgpt.site"
#define SCORE_PATH "/api/galaga/scores"
#define SCORE_URL "https://" SCORE_HOST SCORE_PATH
#define CLIENT_HEADER "X-Galaga-Client: native-v1"

int galaga_score_uuid(char out[37]) {
    unsigned char raw[16];
#ifdef _WIN32
    if(BCryptGenRandom(NULL,raw,sizeof raw,BCRYPT_USE_SYSTEM_PREFERRED_RNG)!=0) return 0;
#else
    FILE *file=fopen("/dev/urandom","rb");
    if(!file)return 0;
    const size_t n=fread(raw,1,sizeof raw,file);
    fclose(file);
    if(n!=sizeof raw)return 0;
#endif
    raw[6]=(raw[6]&15)|64;raw[8]=(raw[8]&63)|128;
    static const char hex[]="0123456789abcdef";
    unsigned k=0;
    for(unsigned i=0;i<16;++i) {
        if(i==4||i==6||i==8||i==10)out[k++]='-';
        out[k++]=hex[raw[i]>>4];out[k++]=hex[raw[i]&15];
    }
    out[k]=0;
    return 1;
}

static int result(long status,const char *body) {
    if(status==201 && strcmp(body,"{\"accepted\":true}")==0)return 1;
    return status==400 || status==409 || status==413 || status==415 ? -1 : 0;
}
#ifdef _WIN32
#define WIDEN_(x) L##x
#define WIDEN(x) WIDEN_(x)
int galaga_score_post(const char *json) {
    HINTERNET s=WinHttpOpen(L"Galaga Score/1.0",WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0);
    HINTERNET h=NULL,q=NULL;
    char body[128]={0};
    DWORD status=0,len=sizeof status,n,used=0;
    DWORD options=WINHTTP_DISABLE_REDIRECTS;
    int rc=0;
    if(!s) return 0;
    WinHttpSetTimeouts(s,2200,2200,2200,3000);
    h=WinHttpConnect(s,WIDEN(SCORE_HOST),INTERNET_DEFAULT_HTTPS_PORT,0);
    if(h)q=WinHttpOpenRequest(h,L"POST",WIDEN(SCORE_PATH),NULL,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE);
    if(!q||!WinHttpSetOption(q,WINHTTP_OPTION_DISABLE_FEATURE,&options,sizeof options))goto out;
    DWORD size=(DWORD)strlen(json);
    if(!WinHttpSendRequest(q,L"Content-Type: application/json\r\n" WIDEN(CLIENT_HEADER) L"\r\n",
                            (DWORD)-1,(void*)json,size,size,0)||!WinHttpReceiveResponse(q,NULL)||
       !WinHttpQueryHeaders(q,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,
           WINHTTP_HEADER_NAME_BY_INDEX,&status,&len,WINHTTP_NO_HEADER_INDEX))goto out;
    if(status==201)do{
        if(used>=sizeof body-1||!WinHttpReadData(q,body+used,(DWORD)(sizeof body-1-used),&n))goto out;
        used+=n;
    }while(n);
    rc=result(status,body);
out:
    if(q)WinHttpCloseHandle(q);
    if(h)WinHttpCloseHandle(h);
    WinHttpCloseHandle(s);
    return rc;
}
#elif defined(GALAGA_HAVE_CURL)
typedef struct {char body[128];size_t used;} Receipt;
static size_t receive(char *data,size_t unit,size_t count,void *ctx) {
    Receipt *r=ctx;
    if(unit!=1 || count>=sizeof r->body-r->used)return 0;
    memcpy(r->body+r->used,data,count);r->used+=count;
    return count;
}
int galaga_score_post(const char *json) {
    CURL *c=curl_easy_init();
    if(!c)return 0;
    struct curl_slist *headers=curl_slist_append(NULL,"Content-Type: application/json");
    if(!headers){curl_easy_cleanup(c);return 0;}
    struct curl_slist *both=curl_slist_append(headers,CLIENT_HEADER);
    if(!both){curl_slist_free_all(headers);curl_easy_cleanup(c);return 0;}
    long status=0;
    Receipt receipt={{0},0};
    curl_easy_setopt(c,CURLOPT_URL,SCORE_URL);
    curl_easy_setopt(c,CURLOPT_HTTPHEADER,both);
    curl_easy_setopt(c,CURLOPT_USERAGENT,"Galaga Score/1.0");
    curl_easy_setopt(c,CURLOPT_POSTFIELDS,json);
    curl_easy_setopt(c,CURLOPT_FOLLOWLOCATION,0L);
    curl_easy_setopt(c,CURLOPT_NOSIGNAL,1L);
    curl_easy_setopt(c,CURLOPT_CONNECTTIMEOUT_MS,2200L);
    curl_easy_setopt(c,CURLOPT_TIMEOUT_MS,5400L);
    curl_easy_setopt(c,CURLOPT_WRITEFUNCTION,receive);
    curl_easy_setopt(c,CURLOPT_WRITEDATA,&receipt);
    const int ok=curl_easy_perform(c)==CURLE_OK&&curl_easy_getinfo(c,CURLINFO_RESPONSE_CODE,&status)==CURLE_OK;
    curl_slist_free_all(both);curl_easy_cleanup(c);
    return ok?result(status,receipt.body):0;
}
#else
int galaga_score_post(const char *json) {(void)json;return result(0,"");}
#endif
