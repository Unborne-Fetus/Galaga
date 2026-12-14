#include "galaga_updates.h"
#include <SDL.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winhttp.h>
#elif defined(GALAGA_HAVE_CURL)
#include <curl/curl.h>
#endif

enum { BODY_CAP=1024*1024 };
static SDL_atomic_t status;
static char pending_tag[GALAGA_TAG_CAP];

#if defined(GALAGA_UPDATE_MOCK)
static int fetch(char *data) {
    SDL_Delay(300);
    strcpy(data,"[{\"tag_name\":\"native-v99.0.0\"}]");
    return 1;
}
#elif defined(_WIN32)
static int fetch(char *data) {
    HINTERNET session=WinHttpOpen(L"Galaga update check/1.0",WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                  WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0);
    HINTERNET host=NULL,request=NULL;
    DWORD code=0,code_length=sizeof code,size=0,total=0,options=WINHTTP_DISABLE_REDIRECTS;
    int ok=0;
    if(!session)return 0;
    WinHttpSetTimeouts(session,2500,2500,2500,3500);
    host=WinHttpConnect(session,L"api.github.com",INTERNET_DEFAULT_HTTPS_PORT,0);
    if(!host)goto out;
    request=WinHttpOpenRequest(host,L"GET",L"/repos/Unborne-Fetus/Galaga/releases?per_page=30",NULL,
                               WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE);
    if(!request||!WinHttpSetOption(request,WINHTTP_OPTION_DISABLE_FEATURE,&options,sizeof options))goto out;
    if(!WinHttpSendRequest(request,L"Accept: application/vnd.github+json\r\n",(DWORD)-1,WINHTTP_NO_REQUEST_DATA,0,0,0)||
       !WinHttpReceiveResponse(request,NULL)||
       !WinHttpQueryHeaders(request,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,
                             WINHTTP_HEADER_NAME_BY_INDEX,&code,&code_length,WINHTTP_NO_HEADER_INDEX)||code!=200)goto out;
    Uint32 started=SDL_GetTicks();
    while(total<BODY_CAP&&SDL_GetTicks()-started<8000) {
        if(!WinHttpReadData(request,data+total,BODY_CAP-total,&size))goto out;
        if(!size){data[total]='\0';ok=1;break;}
        total+=size;
    }
out:
    if(request)WinHttpCloseHandle(request);
    if(host)WinHttpCloseHandle(host);
    WinHttpCloseHandle(session);
    return ok;
}
#elif defined(GALAGA_HAVE_CURL)
struct Response {char *data;size_t size;};
static size_t receive(char *src,size_t size,size_t count,void *context) {
    struct Response *out=context;
    if(size&&count>(BODY_CAP-out->size)/size)return 0;
    size_t n=size*count;memcpy(out->data+out->size,src,n);out->size+=n;out->data[out->size]='\0';return n;
}
static int fetch(char *data) {
    if(curl_global_init(CURL_GLOBAL_DEFAULT)!=CURLE_OK)return 0;
    struct Response response={data,0};
    CURL *curl=curl_easy_init();
    long code=0;int ok=0;
    if(curl) {
        curl_easy_setopt(curl,CURLOPT_URL,"https://api.github.com" GALAGA_RELEASES_PATH);
        curl_easy_setopt(curl,CURLOPT_USERAGENT,"Galaga update check/1.0");
        curl_easy_setopt(curl,CURLOPT_FOLLOWLOCATION,0L);
        curl_easy_setopt(curl,CURLOPT_NOSIGNAL,1L);
        curl_easy_setopt(curl,CURLOPT_CONNECTTIMEOUT_MS,3000L);
        curl_easy_setopt(curl,CURLOPT_TIMEOUT_MS,8000L);
        curl_easy_setopt(curl,CURLOPT_WRITEFUNCTION,receive);
        curl_easy_setopt(curl,CURLOPT_WRITEDATA,&response);
        ok=curl_easy_perform(curl)==CURLE_OK&&curl_easy_getinfo(curl,CURLINFO_RESPONSE_CODE,&code)==CURLE_OK&&code==200;
        curl_easy_cleanup(curl);
    }
    curl_global_cleanup();
    return ok;
}
#else
static int fetch(char *data) { (void)data;return 0; }
#endif
static int worker(void *unused) {
    (void)unused;
    char *data=calloc(BODY_CAP+1,1);
    enum GalagaUpdate result=data&&fetch(data)?galaga_resolve_release(data,GALAGA_VERSION,pending_tag):UPDATE_ERROR;
    free(data);SDL_AtomicSet(&status,result);return 0;
}
void galaga_update_start(void) {
    if(SDL_AtomicGet(&status)==UPDATE_CHECKING||SDL_AtomicGet(&status)==UPDATE_DOWNLOADING)return;
    SDL_AtomicSet(&status,UPDATE_CHECKING);
    SDL_Thread *thread=SDL_CreateThread(worker,"galaga-update",NULL);
    if(thread)SDL_DetachThread(thread);else SDL_AtomicSet(&status,UPDATE_ERROR);
}
enum GalagaUpdate galaga_update_status(void) {return (enum GalagaUpdate)SDL_AtomicGet(&status);}
const char *galaga_update_tag(void) {return pending_tag;}

#if defined(_WIN32) && !defined(GALAGA_UPDATE_MOCK)
static int download_worker(void *unused) {
    (void)unused;
    const int ready=galaga_windows_stage(pending_tag);
    SDL_AtomicSet(&status,ready?UPDATE_READY:UPDATE_INSTALL_ERROR);
    return 0;
}
void galaga_update_download(void) {
    if(!SDL_AtomicCAS(&status,UPDATE_AVAILABLE,UPDATE_DOWNLOADING) &&
       !SDL_AtomicCAS(&status,UPDATE_INSTALL_ERROR,UPDATE_DOWNLOADING))return;
    SDL_Thread *thread=SDL_CreateThread(download_worker,"galaga-download",NULL);
    if(thread)SDL_DetachThread(thread);else SDL_AtomicSet(&status,UPDATE_INSTALL_ERROR);
}
int galaga_update_install(void) {
    if(galaga_update_status()!=UPDATE_READY)return 0;
    if(galaga_windows_apply())return 1;
    galaga_windows_discard();
    SDL_AtomicSet(&status,UPDATE_INSTALL_ERROR);
    return 0;
}
#endif
