/* Runs the shipping executable against real Win32 EDIT and RichEdit controls.
   Run on an interactive Windows desktop. Exit 77 reports an unavailable desktop. */
#ifndef UNICODE
#define UNICODE
#endif
#define _UNICODE
#include <windows.h>
#include <stdio.h>
#include <wchar.h>

static HWND host;
static void pump(DWORD duration) {
    DWORD start=GetTickCount();
    do {
        MSG message;
        while(PeekMessageW(&message,NULL,0,0,PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
        Sleep(10);
    } while(GetTickCount()-start<duration);
}
static HWND visible_badge(void) {
    HWND badge=FindWindowW(L"LayoutFixBadgeV3",NULL);
    return badge && IsWindowVisible(badge)?badge:NULL;
}
static int run_case(const wchar_t *class_name,const wchar_t *raw,const wchar_t *expected,
                    HKL source,HKL destination,int protect) {
    HWND edit=CreateWindowExW(WS_EX_CLIENTEDGE,class_name,L"",WS_CHILD|WS_VISIBLE|WS_TABSTOP|
                ES_AUTOHSCROLL|(protect?ES_PASSWORD:0),30,50,640,70,host,NULL,GetModuleHandleW(NULL),NULL);
    if(!edit) {printf("FAIL creating edit, error %lu\n",GetLastError());return 0;}
    SetForegroundWindow(host);
    SetFocus(edit);
    ActivateKeyboardLayout(source,0);
    SetWindowTextW(edit,raw);
    SendMessageW(edit,EM_SETSEL,wcslen(raw),wcslen(raw));
    HWND badge=NULL;
    DWORD start=GetTickCount();
    do {pump(50);badge=visible_badge();} while(!badge && GetTickCount()-start<5000);
    if(protect) {
        int ok=!badge;
        printf("%s password field\n",ok?"PASS":"FAIL");
        DestroyWindow(edit);pump(300);return ok;
    }
    if(!badge) {puts("FAIL suggestion did not appear");DestroyWindow(edit);return 0;}
    RECT rect;
    GetWindowRect(badge,&rect);
    SetCursorPos((rect.left+rect.right)/2,(rect.top+rect.bottom)/2);
    pump(200);
    INPUT click[2]={0};
    click[0].type=click[1].type=INPUT_MOUSE;
    click[0].mi.dwFlags=MOUSEEVENTF_LEFTDOWN;
    click[1].mi.dwFlags=MOUSEEVENTF_LEFTUP;
    if(SendInput(2,click,sizeof(INPUT))!=2) {puts("FAIL mouse input");DestroyWindow(edit);return 0;}
    wchar_t result[1024]={0};
    start=GetTickCount();
    do {
        pump(50);
        GetWindowTextW(edit,result,1024);
    } while((wcscmp(result,expected) || GetKeyboardLayout(0)!=destination) && GetTickCount()-start<5000);
    int ok=!wcscmp(result,expected) && GetKeyboardLayout(0)==destination && GetFocus()==edit;
    printf("%s one-click replacement and keyboard layout\n",ok?"PASS":"FAIL");
    if(!ok) printf("layout %p expected %p, focus %p expected %p\n",(void*)GetKeyboardLayout(0),(void*)destination,(void*)GetFocus(),(void*)edit);
    DestroyWindow(edit);
    pump(300);
    return ok;
}
int wmain(int argc,wchar_t **argv) {
    if(argc!=2) {puts("Usage: windows_smoke.exe path-to-LayoutFix.exe");return 2;}
    if(FindWindowW(L"LayoutFixTrayV2",NULL) || FindWindowW(L"LayoutFixTrayV3",NULL)) {
        puts("Close the running LayoutFix before starting the desktop test.");return 2;
    }
    HDESK desktop=OpenInputDesktop(0,FALSE,DESKTOP_READOBJECTS);
    if(!desktop) {puts("SKIP no interactive desktop");return 77;}
    CloseDesktop(desktop);
    SetProcessDPIAware();
    HKL original=GetKeyboardLayout(0);
    HKL english=LoadKeyboardLayoutW(L"00000409",KLF_NOTELLSHELL);
    HKL arabic=LoadKeyboardLayoutW(L"00000401",KLF_NOTELLSHELL);
    if(!english || !arabic) {puts("FAIL Arabic and English layouts unavailable");return 1;}
    WNDCLASSW cls={0};cls.lpfnWndProc=DefWindowProcW;cls.hInstance=GetModuleHandleW(NULL);cls.lpszClassName=L"LayoutFixSmokeHost";
    if(!RegisterClassW(&cls)) return 1;
    host=CreateWindowW(cls.lpszClassName,L"LayoutFix desktop integration test",WS_OVERLAPPEDWINDOW|WS_VISIBLE,
                      100,100,760,260,NULL,NULL,cls.hInstance,NULL);
    SetForegroundWindow(host);pump(200);
    if(GetForegroundWindow()!=host) {puts("SKIP desktop cannot grant foreground focus");DestroyWindow(host);ActivateKeyboardLayout(original,0);return 77;}
    STARTUPINFOW startup={.cb=sizeof(startup)};
    PROCESS_INFORMATION process={0};
    if(!CreateProcessW(argv[1],NULL,NULL,NULL,FALSE,0,NULL,NULL,&startup,&process)) {puts("FAIL launch LayoutFix");return 1;}
    pump(700);
    int ok=run_case(L"EDIT",L"h.d; dh whpfd uhlg hdi",L"ازيك يا صاحبي عامل ايه",english,arabic,0);
    ok=run_case(L"EDIT",L"اثممخ صخقمي",L"hello world",arabic,english,0) && ok;
    HMODULE rich=LoadLibraryW(L"Msftedit.dll");
    if(!rich) {puts("FAIL loading RichEdit");ok=0;}
    else ok=run_case(L"RICHEDIT50W",L"h.d; dh whpfd",L"ازيك يا صاحبي",english,arabic,0) && ok;
    ok=run_case(L"EDIT",L"h.d; dh whpfd",L"",english,arabic,1) && ok;
    HWND tray=FindWindowW(L"LayoutFixTrayV3",NULL);
    if(tray) PostMessageW(tray,WM_CLOSE,0,0);
    pump(300);
    if(WaitForSingleObject(process.hProcess,5000)!=WAIT_OBJECT_0) {
        puts("FAIL LayoutFix did not close");ok=0;
        TerminateProcess(process.hProcess,1); /* Only the process created by this test. */
    }
    CloseHandle(process.hThread);CloseHandle(process.hProcess);
    DestroyWindow(host);
    ActivateKeyboardLayout(original,0);
    if(rich) FreeLibrary(rich);
    puts(ok?"PASS desktop smoke tests":"FAIL desktop smoke tests");
    return ok?0:1;
}
