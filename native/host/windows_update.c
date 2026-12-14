#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <wchar.h>
#include "galaga_updates.h"
#include "windows_update_script.h"

static wchar_t target[MAX_PATH], staged[MAX_PATH];

static HANDLE launch(const wchar_t *mode,const char *tag) {
    wchar_t shell[MAX_PATH], pid[32], tagw[GALAGA_TAG_CAP];
    UINT len=GetSystemDirectoryW(shell,MAX_PATH);
    static const wchar_t suffix[]=L"\\WindowsPowerShell\\v1.0\\powershell.exe";
    if(!len || len+sizeof suffix/sizeof *suffix>=MAX_PATH)return NULL;
    wcscat(shell,suffix);
    wchar_t cmd[16384];
    int written=swprintf(cmd,sizeof cmd/sizeof *cmd,
        L"\"%ls\" -NoProfile -NonInteractive -WindowStyle Hidden -Command \"%hs\"",shell,galaga_windows_update_script);
    if(written<0||written>=16384)return NULL;
    if(swprintf(pid,sizeof pid/sizeof *pid,L"%lu",(unsigned long)GetCurrentProcessId())<0 ||
       !MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,tag,-1,tagw,GALAGA_TAG_CAP))return NULL;
    if(!SetEnvironmentVariableW(L"GALAGA_UPDATE_MODE",mode))return NULL;
    BOOL ok=SetEnvironmentVariableW(L"GALAGA_UPDATE_TARGET",target) &&
        SetEnvironmentVariableW(L"GALAGA_UPDATE_STAGED",staged) &&
        SetEnvironmentVariableW(L"GALAGA_UPDATE_PID",pid) &&
        SetEnvironmentVariableW(L"GALAGA_UPDATE_TAG",tagw);
    PROCESS_INFORMATION process={0}; STARTUPINFOW startup={0};startup.cb=sizeof startup;
    if(ok)ok=CreateProcessW(shell,cmd,NULL,NULL,FALSE,CREATE_NO_WINDOW,NULL,NULL,&startup,&process);
    SetEnvironmentVariableW(L"GALAGA_UPDATE_MODE",NULL);
    SetEnvironmentVariableW(L"GALAGA_UPDATE_TARGET",NULL);
    SetEnvironmentVariableW(L"GALAGA_UPDATE_STAGED",NULL);
    SetEnvironmentVariableW(L"GALAGA_UPDATE_PID",NULL);
    SetEnvironmentVariableW(L"GALAGA_UPDATE_TAG",NULL);
    if(!ok)return NULL;
    CloseHandle(process.hThread);
    return process.hProcess;
}

static int create_stage(void) {
    DWORD n=GetModuleFileNameW(NULL,target,MAX_PATH);
    if(!n||n>=MAX_PATH)return 0;
    wchar_t dir[MAX_PATH];wcscpy(dir,target);
    wchar_t *sep=wcsrchr(dir,L'\\');if(!sep)return 0;
    sep[1]=L'\0';
    return GetTempFileNameW(dir,L"gup",0,staged)!=0;
}

int galaga_windows_stage(const char *tag) {
    if(!create_stage())return 0;
    HANDLE process=launch(L"download",tag);
    DWORD result=1;
    if(process) {
        if(WaitForSingleObject(process,INFINITE)==WAIT_OBJECT_0)GetExitCodeProcess(process,&result);
        CloseHandle(process);
    }
    if(result!=0)DeleteFileW(staged);
    return result==0;
}
int galaga_windows_apply(void) {
    if(!staged[0]||GetFileAttributesW(staged)==INVALID_FILE_ATTRIBUTES)return 0;
    HANDLE process=launch(L"apply","");
    if(!process)return 0;
    CloseHandle(process);return 1;
}
void galaga_windows_discard(void) {
    if(staged[0])DeleteFileW(staged);
}

#ifdef GALAGA_UPDATE_TEST
// Only linked into the test runner; the shipped game cannot inject an update.
int galaga_windows_test_replace(const wchar_t *fixture) {
    if(!create_stage())return 0;
    if(CopyFileW(fixture,staged,FALSE) && galaga_windows_apply())return 1;
    galaga_windows_discard();
    return 0;
}
#endif
