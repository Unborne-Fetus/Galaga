#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winhttp.h>
#include <bcrypt.h>
#include <SDL_syswm.h>
#include <stdio.h>
#include <wchar.h>
#include "report_data.h"
#include "report_windows.h"

enum { EDIT_TOKEN=10,EDIT_TITLE,EDIT_DESCRIPTION,EDIT_CATEGORY,REPORT_STATUS,REPORT_DONE=WM_APP+12 };
enum Result { REPORT_UNKNOWN,REPORT_OK,REPORT_BAD_TOKEN };
typedef struct Dialog {
    const char *version;
    unsigned stage;
    int sending,accepted;
    HWND window;
    char body[GALAGA_REPORT_BODY_CAP],token[GALAGA_REPORT_TOKEN_CAP],id[33],hash[65];
    char last_body[GALAGA_REPORT_BODY_CAP];
} Dialog;

static void hex(char *dst,const unsigned char *data,size_t n) {
    static const char abc[]="0123456789abcdef";
    for(size_t i=0;i<n;i++){dst[i*2]=abc[data[i]>>4];dst[i*2+1]=abc[data[i]&15];}
    dst[n*2]=0;
}
static int digest(const char *body,char *out) {
    BCRYPT_ALG_HANDLE alg=NULL;BCRYPT_HASH_HANDLE hash=NULL;
    DWORD size=0,read=0;unsigned char sum[32],*storage=NULL;int ok=0;
    if(BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,NULL,0)<0)goto done;
    if(BCryptGetProperty(alg,BCRYPT_OBJECT_LENGTH,(PUCHAR)&size,sizeof size,&read,0)<0||!size||size>65536)goto done;
    storage=(unsigned char*)SDL_malloc(size);
    if(!storage || BCryptCreateHash(alg,&hash,storage,size,NULL,0,0)<0||
       BCryptHashData(hash,(PUCHAR)body,(ULONG)strlen(body),0)<0||
       BCryptFinishHash(hash,sum,sizeof sum,0)<0)goto done;
    hex(out,sum,sizeof sum);ok=1;
done:
    if(hash)BCryptDestroyHash(hash);
    SDL_free(storage);
    if(alg)BCryptCloseAlgorithmProvider(alg,0);
    return ok;
}
static enum Result transmit(const Dialog *d) {
    HINTERNET session=NULL,host=NULL,req=NULL;
    DWORD code=0,code_size=sizeof code;
    DWORD disable=WINHTTP_DISABLE_REDIRECTS|WINHTTP_DISABLE_COOKIES|WINHTTP_DISABLE_AUTHENTICATION;
    wchar_t token[GALAGA_REPORT_TOKEN_CAP],hash[65],headers[512];
    char reply[513];DWORD got=0,used=0;enum Result result=REPORT_UNKNOWN;
    if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,d->token,-1,token,GALAGA_REPORT_TOKEN_CAP)||
       !MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,d->hash,-1,hash,65))goto cleanup;
    if(swprintf(headers,sizeof headers/sizeof *headers,L"Authorization: Bearer %ls\r\nX-Playtest-SHA256: %ls\r\nContent-Type: application/json\r\n",token,hash)<0)goto cleanup;
    session=WinHttpOpen(L"Galaga report/1",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0);
    if(!session||!WinHttpSetTimeouts(session,3000,3000,5000,5000))goto cleanup;
    host=WinHttpConnect(session,L"crackshot-playtest-inbox.r4f86c2gzg.chatgpt.site",INTERNET_DEFAULT_HTTPS_PORT,0);
    if(!host)goto cleanup;
    req=WinHttpOpenRequest(host,L"POST",L"/v1/game-reports/galaga",NULL,
        WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE);
    if(!req||!WinHttpSetOption(req,WINHTTP_OPTION_DISABLE_FEATURE,&disable,sizeof disable))goto cleanup;
    DWORD length=(DWORD)strlen(d->body);
    if(!WinHttpSendRequest(req,headers,(DWORD)-1,(void*)d->body,length,length,0)||
       !WinHttpReceiveResponse(req,NULL)||
       !WinHttpQueryHeaders(req,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,
                           WINHTTP_HEADER_NAME_BY_INDEX,&code,&code_size,WINHTTP_NO_HEADER_INDEX))goto cleanup;
    if(code==401||code==403){result=REPORT_BAD_TOKEN;goto cleanup;}
    if(code==200||code==201) {
        Uint32 start=SDL_GetTicks();
        while(used<512&&SDL_GetTicks()-start<10000) {
            if(!WinHttpReadData(req,reply+used,512-used,&got))goto cleanup;
            if(!got){reply[used]=0;if(!memchr(reply,0,used)&&galaga_report_receipt(reply,d->id,d->hash))result=REPORT_OK;break;}
            used+=got;
        }
    }
cleanup:
    if(req)WinHttpCloseHandle(req);
    if(host)WinHttpCloseHandle(host);
    if(session)WinHttpCloseHandle(session);
    SecureZeroMemory(token,sizeof token);SecureZeroMemory(headers,sizeof headers);
    return result;
}
static int send_worker(void *context) {
    Dialog *d=(Dialog*)context;
    enum Result result=transmit(d);
    SecureZeroMemory(d->token,sizeof d->token);
    PostMessageW(d->window,REPORT_DONE,(WPARAM)result,0);
    return 0;
}
static void status(HWND window,const wchar_t *text){SetDlgItemTextW(window,REPORT_STATUS,text);}
static int field(HWND window,int id,char *out,int cap,int trim) {
    wchar_t raw[802];
    int n=GetDlgItemTextW(window,id,raw,sizeof raw/sizeof *raw),start=0;
    if(trim){
        while(start<n&&(raw[start]==L' '||raw[start]==L'\t'))++start;
        while(n>start&&(raw[n-1]==L' '||raw[n-1]==L'\t'))--n;
    }
    raw[n]=0;
    const int ok=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,raw+start,-1,out,cap,NULL,NULL)>0;
    SecureZeroMemory(raw,sizeof raw);return ok;
}
static HWND widget(HWND window,DWORD border,const wchar_t *type,const wchar_t *label,
    DWORD style,int x,int y,int w,int h,int id) {
    RECT pos={x,y,x+w,y+h};MapDialogRect(window,&pos);
    HWND item=CreateWindowExW(border,type,label,WS_CHILD|WS_VISIBLE|style,pos.left,pos.top,
        pos.right-pos.left,pos.bottom-pos.top,window,(HMENU)(INT_PTR)id,GetModuleHandleW(NULL),NULL);
    if(item)SendMessageW(item,WM_SETFONT,(WPARAM)GetStockObject(DEFAULT_GUI_FONT),TRUE);
    return item;
}
static void enable_fields(HWND window,BOOL enabled){
    for(int id=EDIT_TOKEN;id<=EDIT_CATEGORY;id++)EnableWindow(GetDlgItem(window,id),enabled);
    EnableWindow(GetDlgItem(window,IDOK),enabled);
}
static INT_PTR CALLBACK proc(HWND window,UINT msg,WPARAM wp,LPARAM lp) {
    Dialog *d=(Dialog*)GetWindowLongPtrW(window,DWLP_USER);
    if(msg==WM_INITDIALOG) {
        d=(Dialog*)lp;d->window=window;SetWindowLongPtrW(window,DWLP_USER,(LONG_PTR)d);
        widget(window,0,L"STATIC",L"Only this text, category, build, platform and stage go to the private inbox. Do not include personal information.",0,10,8,232,28,0);
        widget(window,0,L"STATIC",L"Upload-only Galaga token",0,10,38,230,10,0);
        HWND token=widget(window,WS_EX_CLIENTEDGE,L"EDIT",L"",WS_TABSTOP|ES_PASSWORD|ES_AUTOHSCROLL,10,50,232,15,EDIT_TOKEN);
        widget(window,0,L"STATIC",L"Category",0,10,68,230,10,0);
        HWND category=widget(window,0,L"COMBOBOX",L"",WS_TABSTOP|WS_VSCROLL|CBS_DROPDOWNLIST,10,79,232,100,EDIT_CATEGORY);
        const wchar_t *items[]={L"Controls",L"Visuals",L"Performance",L"Audio",L"Save",L"Crash",L"Score",L"Other"};
        for(unsigned i=0;i<8;i++)SendMessageW(category,CB_ADDSTRING,0,(LPARAM)items[i]);
        SendMessageW(category,CB_SETCURSEL,7,0);
        widget(window,0,L"STATIC",L"Title",0,10,98,230,10,0);
        HWND title=widget(window,WS_EX_CLIENTEDGE,L"EDIT",L"",WS_TABSTOP|ES_AUTOHSCROLL,10,109,232,15,EDIT_TITLE);
        widget(window,0,L"STATIC",L"Details (optional)",0,10,127,230,10,0);
        HWND details=widget(window,WS_EX_CLIENTEDGE,L"EDIT",L"",WS_TABSTOP|WS_VSCROLL|ES_MULTILINE|ES_AUTOVSCROLL|ES_WANTRETURN,10,138,232,61,EDIT_DESCRIPTION);
        widget(window,0,L"STATIC",L"",0,10,203,232,25,REPORT_STATUS);
        widget(window,0,L"BUTTON",L"Send report",WS_TABSTOP|BS_DEFPUSHBUTTON,105,231,64,16,IDOK);
        widget(window,0,L"BUTTON",L"Close",WS_TABSTOP|BS_PUSHBUTTON,177,231,65,16,IDCANCEL);
        SendMessageW(token,EM_SETLIMITTEXT,GALAGA_REPORT_TOKEN_CAP-1,0);
        SendMessageW(title,EM_SETLIMITTEXT,120,0);
        SendMessageW(details,EM_SETLIMITTEXT,800,0);
        SetFocus(title);return FALSE;
    }
    if(!d)return FALSE;
    if(msg==REPORT_DONE) {
        d->sending=0;d->accepted=wp==REPORT_OK;
        if(d->accepted) {
            SetDlgItemTextW(window,EDIT_TOKEN,L"");SetDlgItemTextW(window,EDIT_TITLE,L"");SetDlgItemTextW(window,EDIT_DESCRIPTION,L"");
            SecureZeroMemory(d->last_body,sizeof d->last_body);SecureZeroMemory(d->body,sizeof d->body);
            status(window,L"Report sent to the private inbox.");SetFocus(GetDlgItem(window,IDCANCEL));
        }else{
            enable_fields(window,TRUE);
            status(window,wp==REPORT_BAD_TOKEN?L"Galaga upload token was not accepted.":L"Could not confirm delivery. Try the same report again.");
        }
        EnableWindow(GetDlgItem(window,IDCANCEL),TRUE);return TRUE;
    }
    if(msg==WM_CLOSE||(msg==WM_COMMAND&&LOWORD(wp)==IDCANCEL)){if(!d->sending)EndDialog(window,0);return TRUE;}
    if(msg==WM_COMMAND&&LOWORD(wp)==IDOK&&!d->sending&&!d->accepted) {
        char title[481],details[3201];
        unsigned category=(unsigned)SendDlgItemMessageW(window,EDIT_CATEGORY,CB_GETCURSEL,0,0);
        unsigned char rng[16];char id[33],body[GALAGA_REPORT_BODY_CAP];int valid=0;
        if(!field(window,EDIT_TOKEN,d->token,sizeof d->token,1)||!galaga_report_token(d->token)) {
            status(window,L"Enter a Galaga upload token.");goto finish;
        }
        if(!field(window,EDIT_TITLE,title,sizeof title,1)||!field(window,EDIT_DESCRIPTION,details,sizeof details,0))goto invalid;
        if(BCryptGenRandom(NULL,rng,sizeof rng,BCRYPT_USE_SYSTEM_PREFERRED_RNG)<0)goto invalid;
        hex(id,rng,sizeof rng);
        if(!galaga_report_body(body,sizeof body,id,d->version,category,d->stage,title,details))goto invalid;
        // Same payload after timeout keeps its original ID. Changed text is a new report.
        const size_t after_id=sizeof("{\"id\":\"")-1+32;
        if(d->last_body[0]&&!strcmp(body+after_id,d->last_body+after_id))memcpy(id,d->id,sizeof id);
        else{memcpy(d->id,id,sizeof id);strcpy(d->last_body,body);}
        if(!galaga_report_body(d->body,sizeof d->body,id,d->version,category,d->stage,title,details)||
           !digest(d->body,d->hash))goto invalid;
        d->sending=1;enable_fields(window,FALSE);EnableWindow(GetDlgItem(window,IDCANCEL),FALSE);
        status(window,L"Sending...");
        SDL_Thread *worker=SDL_CreateThread(send_worker,"galaga-report",d);
        if(worker){SDL_DetachThread(worker);valid=1;goto finish;}
        d->sending=0;enable_fields(window,TRUE);EnableWindow(GetDlgItem(window,IDCANCEL),TRUE);
invalid:
        status(window,L"Enter a short title and details, then try again.");
finish:
        if(!valid)SecureZeroMemory(d->token,sizeof d->token);
        SecureZeroMemory(title,sizeof title);SecureZeroMemory(details,sizeof details);SecureZeroMemory(body,sizeof body);
        return TRUE;
    }
    return FALSE;
}
void galaga_report_window(SDL_Window *game,const char *version,unsigned stage) {
    SDL_SysWMinfo info;SDL_VERSION(&info.version);
    if(!SDL_GetWindowWMInfo(game,&info)||info.subsystem!=SDL_SYSWM_WINDOWS)return;
    // The WORD strings start immediately after the packed Win32 dialog template.
    struct {
        DLGTEMPLATE t;
        WORD menu,window_class;
        wchar_t title[16];
    } dlg={{WS_POPUP|WS_CAPTION|WS_SYSMENU|DS_MODALFRAME|DS_CENTER,0,0,0,0,252,256},0,0,L"Galaga report"};
    Dialog state={0};state.version=version;state.stage=stage;
    if(DialogBoxIndirectParamW(GetModuleHandleW(NULL),&dlg.t,info.info.win.window,proc,(LPARAM)&state)==-1)
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"Galaga report","The report form could not be opened.",game);
    SecureZeroMemory(&state,sizeof state);
}
