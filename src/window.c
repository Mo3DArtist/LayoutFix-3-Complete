#include "platform.h"

HWND main_window;
HANDLE worker_event;
volatile LONG paused,worker_command;

static HWND popup,tip;
static HFONT badge_font;
static HICON icon;
static Hint shown,latest_hint;
static SRWLOCK relay_lock=SRWLOCK_INIT;
static wchar_t latest_status[256];
static UINT tray_restart;
static RECT hint_bounds;
static int badge_dpi;
static bool tray_added,about_open;

enum { TRAY_MSG=WM_APP+12, MSG_RUNNING=WM_APP+13, PAUSE_ID=101, QUIT_ID, HELP_ID, STARTUP_ID, TRAY_RETRY_ID };
static const wchar_t *help_text(void) { return lf_text(
    L"اكتب في الشات عادي. لما تكتب بلغة كيبورد غلط، هتظهر ع أو EN جنب آخر حرف. "
    L"اضغط الأيقونة مرة واحدة لتصحيح الكلام وتبديل الكيبورد.",
    L"Type in your usual app. If the keyboard layout is wrong, an ع or EN badge appears next to your text. "
    L"Click it once to correct the text and switch your keyboard layout."); }

static bool is_paused(void) { return InterlockedCompareExchange(&paused,0,0)!=0; }
static int scale(int value,int dpi) { return (value*dpi+48)/96; }

static void tray_icon(DWORD operation,const wchar_t *info) {
    NOTIFYICONDATAW data={0};
    data.cbSize=sizeof(data);data.hWnd=main_window;data.uID=1;
    data.uFlags=NIF_ICON|NIF_MESSAGE|NIF_TIP;data.uCallbackMessage=TRAY_MSG;data.hIcon=icon;
    lf_copy(data.szTip,128,is_paused()?lf_text(L"LayoutFix • متوقف مؤقتًا",L"LayoutFix • Paused"):lf_text(L"LayoutFix • تصحيح لغة الكتابة",L"LayoutFix • Keyboard correction"));
    if(info) {
        data.uFlags|=NIF_INFO;data.dwInfoFlags=NIIF_INFO;
        lf_copy(data.szInfoTitle,64,L"LayoutFix");lf_copy(data.szInfo,256,info);
    }
    BOOL ok=Shell_NotifyIconW(operation,&data);
    if(operation==NIM_ADD) tray_added=ok!=FALSE;
}
static void restore_tray(void) {
    tray_icon(NIM_ADD, NULL);
    if (tray_added) KillTimer(main_window, TRAY_RETRY_ID);
    else SetTimer(main_window, TRAY_RETRY_ID, 2000, NULL);
}
void lf_request(LONG cmd) {
    InterlockedExchange(&worker_command,cmd);SetEvent(worker_event);
}
void lf_hint(const Hint *hint) {
    AcquireSRWLockExclusive(&relay_lock);
    if(hint) latest_hint=*hint; else memset(&latest_hint,0,sizeof(latest_hint));
    ReleaseSRWLockExclusive(&relay_lock);
    PostMessageW(main_window,MSG_HINT,0,0);
}
void lf_status(const wchar_t *message) {
    AcquireSRWLockExclusive(&relay_lock);
    lf_copy(latest_status,256,message);
    ReleaseSRWLockExclusive(&relay_lock);
    PostMessageW(main_window,MSG_STATUS,0,0);
}
static void hide_hint(void) {
    if(tip) SendMessageW(tip,TTM_POP,0,0);
    ShowWindow(popup,SW_HIDE);
    shown.id=0;shown.text[0]=0;
    AcquireSRWLockExclusive(&relay_lock);
    memset(&hint_bounds,0,sizeof(hint_bounds));
    ReleaseSRWLockExclusive(&relay_lock);
}
bool lf_pointer_on_hint(void) {
    POINT point;
    RECT bounds;
    AcquireSRWLockShared(&relay_lock);bounds=hint_bounds;ReleaseSRWLockShared(&relay_lock);
    return bounds.right>bounds.left && GetCursorPos(&point) &&
           point.x>=bounds.left && point.x<bounds.right &&
           point.y>=bounds.top && point.y<bounds.bottom;
}
static void size_badge(int dpi) {
    if(dpi==badge_dpi) return;
    badge_dpi=dpi;
    if(badge_font) DeleteObject(badge_font);
    badge_font=CreateFontW(-scale(17,dpi),0,0,0,600,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
    int width=scale(36,dpi),height=scale(30,dpi),radius=scale(13,dpi);
    HRGN clip=CreateRoundRectRgn(0,0,width+1,height+1,radius,radius);
    if(clip && !SetWindowRgn(popup,clip,TRUE)) DeleteObject(clip);
    if(tip) {
        TOOLINFOW tool={0};tool.cbSize=sizeof(tool);tool.hwnd=popup;tool.uId=1;
        tool.rect=(RECT){0,0,width,height};
        SendMessageW(tip,TTM_NEWTOOLRECTW,0,(LPARAM)&tool);
        SendMessageW(tip,TTM_SETMAXTIPWIDTH,0,scale(350,dpi));
    }
}
static void draw_badge(HWND hwnd) {
    PAINTSTRUCT paint;HDC dc=BeginPaint(hwnd,&paint);RECT r;
    GetClientRect(hwnd,&r);
    FillRect(dc,&r,GetSysColorBrush(COLOR_HIGHLIGHT));
    HGDIOBJ old=SelectObject(dc,badge_font);
    SetBkMode(dc,TRANSPARENT);SetTextColor(dc,GetSysColor(COLOR_HIGHLIGHTTEXT));
    DrawTextW(dc,shown.direction==TO_ARABIC?L"ع":L"EN",-1,&r,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX);
    SelectObject(dc,old);EndPaint(hwnd,&paint);
}
static LRESULT CALLBACK BadgeProc(HWND hwnd,UINT msg,WPARAM w,LPARAM l) {
    switch(msg) {
    case WM_MOUSEACTIVATE:return MA_NOACTIVATE;
    case WM_PAINT:draw_badge(hwnd);return 0;
    case WM_LBUTTONDOWN: {
        /* Latch the proposal before mouse-up or a provider refresh can replace
           it. The worker waits for release before touching the editor. */
        LONG id=shown.id;
        if(id>0 && shown.owner==GetForegroundWindow() && !is_paused()) {
            hide_hint();lf_request(id);
        }
        return 0;
    }
    case WM_LBUTTONUP:return 0;
    default:return DefWindowProcW(hwnd,msg,w,l);
    }
}
static void tip_text(void) {
    if(!tip) return;
    TOOLINFOW tool={0};
    tool.cbSize=sizeof(tool);tool.hwnd=popup;tool.uId=1;
    tool.uFlags=TTF_SUBCLASS;
    tool.lpszText=shown.text;
    SendMessageW(tip,TTM_UPDATETIPTEXTW,0,(LPARAM)&tool);
}
static void place_hint(const Hint *h) {
    if(!h || !h->id || h->owner!=GetForegroundWindow() || is_paused()) {hide_hint();return;}
    POINT pos={h->direction==TO_ARABIC?h->caret.right:h->caret.left,h->caret.bottom};
    HMONITOR monitor=MonitorFromPoint(pos,MONITOR_DEFAULTTONULL);
    MONITORINFO mi={.cbSize=sizeof(mi)};
    if(!monitor || !GetMonitorInfoW(monitor,&mi)) {hide_hint();return;}
    /* Locate the popup on the caret's monitor before querying its per-monitor DPI. */
    if(MonitorFromWindow(popup,MONITOR_DEFAULTTONULL)!=monitor)
        SetWindowPos(popup,NULL,pos.x,pos.y,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
    int dpi=(int)GetDpiForWindow(popup);
    if(dpi<72) dpi=96;
    size_badge(dpi);
    int width=scale(36,dpi),height=scale(30,dpi),gap=scale(4,dpi);
    int x=h->direction==TO_ARABIC?pos.x+gap:pos.x-gap-width;
    int y=pos.y+gap;
    RECT work=mi.rcWork;
    if(pos.x<work.left || pos.x>work.right || h->caret.bottom<work.top || h->caret.top>=work.bottom) {
        hide_hint();return;
    }
    if(x+width>work.right) x=work.right-width;
    if(x<work.left) x=work.left;
    if(y+height>work.bottom) y=h->caret.top-gap-height;
    if(y<work.top) y=work.top;
    bool changed=shown.id!=h->id || !lf_equal(shown.text,h->text);
    shown=*h;
    SetWindowTextW(popup,h->direction==TO_ARABIC?lf_text(L"تحويل الكلام للعربي",L"Convert to Arabic"):lf_text(L"تحويل الكلام للإنجليزي",L"Convert to English"));
    SetWindowPos(popup,HWND_TOPMOST,x,y,width,height,SWP_NOACTIVATE|SWP_SHOWWINDOW);
    AcquireSRWLockExclusive(&relay_lock);
    hint_bounds=(RECT){x,y,x+width,y+height};
    ReleaseSRWLockExclusive(&relay_lock);
    if(changed) tip_text();
    InvalidateRect(popup,NULL,FALSE);
}
static void show_menu(void) {
    HMENU menu=CreatePopupMenu();if(!menu) return;
    AppendMenuW(menu,MF_STRING,HELP_ID,lf_text(L"طريقة الاستخدام",L"How to use"));
    AppendMenuW(menu, MF_STRING | (lf_startup_enabled() ? MF_CHECKED : 0),
                STARTUP_ID, lf_text(L"التشغيل مع ويندوز",L"Start with Windows"));
    AppendMenuW(menu,MF_STRING|(is_paused()?MF_CHECKED:0),PAUSE_ID,lf_text(L"إيقاف مؤقت",L"Pause correction"));
    AppendMenuW(menu,MF_SEPARATOR,0,NULL);
    AppendMenuW(menu,MF_STRING|(lf_arabic()?MF_CHECKED:0),LANGUAGE_AR_ID,L"العربية");
    AppendMenuW(menu,MF_STRING|(!lf_arabic()?MF_CHECKED:0),LANGUAGE_EN_ID,L"English");
    AppendMenuW(menu,MF_SEPARATOR,0,NULL);
    AppendMenuW(menu,MF_STRING,ABOUT_ID,lf_text(L"عن LayoutFix",L"About LayoutFix"));
    AppendMenuW(menu,MF_STRING,QUIT_ID,lf_text(L"خروج",L"Exit"));
    POINT p={0};GetCursorPos(&p);SetForegroundWindow(main_window);
    UINT cmd=(UINT)TrackPopupMenu(menu,TPM_RIGHTBUTTON|TPM_RETURNCMD|TPM_NONOTIFY,p.x,p.y,0,main_window,NULL);
    DestroyMenu(menu);PostMessageW(main_window,WM_NULL,0,0);
    if(cmd) PostMessageW(main_window,WM_COMMAND,cmd,0);
}
static LRESULT CALLBACK ControllerProc(HWND hwnd,UINT msg,WPARAM w,LPARAM l) {
    if(tray_restart && msg==tray_restart){restore_tray();return 0;}
    switch(msg) {
    case WM_TIMER:
        if (w == TRAY_RETRY_ID) { restore_tray(); return 0; }
        break;
    case MSG_HINT: {
        Hint hint;
        AcquireSRWLockShared(&relay_lock);hint=latest_hint;ReleaseSRWLockShared(&relay_lock);
        place_hint(&hint);return 0;
    }
    case MSG_STATUS: {
        wchar_t message[256];
        AcquireSRWLockShared(&relay_lock);lf_copy(message,256,latest_status);ReleaseSRWLockShared(&relay_lock);
        if(*message) tray_icon(NIM_MODIFY,message);
        return 0;
    }
    case MSG_RUNNING:tray_icon(NIM_MODIFY,is_paused()?lf_text(L"الأداة متوقفة مؤقتًا.",L"Correction is paused."):help_text());return 0;
    case TRAY_MSG:
        if((UINT)l==WM_LBUTTONUP || (UINT)l==WM_RBUTTONUP || (UINT)l==WM_CONTEXTMENU) show_menu();
        return 0;
    case WM_COMMAND:
        switch(LOWORD(w)) {
        case HELP_ID:MessageBoxW(hwnd,help_text(),L"LayoutFix",MB_ICONINFORMATION|(lf_arabic()?MB_RTLREADING:0));return 0;
        case ABOUT_ID:
            if(about_open) return 0;
            hide_hint();tray_icon(NIM_MODIFY,L"");about_open=true;
            lf_about(hwnd);about_open=false;return 0;
        case LANGUAGE_AR_ID:case LANGUAGE_EN_ID:
            if(!lf_set_language(LOWORD(w)==LANGUAGE_AR_ID))
                MessageBoxW(hwnd,lf_text(L"تعذّر حفظ اللغة. حاول مرة تانية.",L"Could not save the language. Please try again."),
                            L"LayoutFix",MB_ICONINFORMATION|(lf_arabic()?MB_RTLREADING:0));
            else { hide_hint();lf_request(CMD_REFRESH);tray_icon(NIM_MODIFY,lf_text(L"لغة الواجهة: العربية",L"Interface language: English")); }
            return 0;
        case STARTUP_ID: {
            bool enable = !lf_startup_enabled();
            if (!lf_set_startup(enable) || lf_startup_enabled() != enable)
                MessageBoxW(hwnd, lf_text(L"تعذّر تغيير إعداد التشغيل مع ويندوز. تأكد من مسار البرنامج وصلاحيات حسابك.",L"Could not change startup. Check the application path and your account permissions."),
                            L"LayoutFix", MB_ICONINFORMATION | (lf_arabic()?MB_RTLREADING:0));
            else if(!about_open)
                tray_icon(NIM_MODIFY, enable ? lf_text(L"هيشتغل LayoutFix تلقائيًا عند تسجيل الدخول.",L"LayoutFix will start in the background when you sign in.")
                                             : lf_text(L"تم إيقاف التشغيل التلقائي مع ويندوز.",L"Start with Windows is now disabled."));
            return 0;
        }
        case PAUSE_ID:InterlockedExchange(&paused,!is_paused());hide_hint();lf_request(CMD_REFRESH);tray_icon(NIM_MODIFY,NULL);return 0;
        case QUIT_ID:DestroyWindow(hwnd);return 0;
        }
        break;
    case WM_DESTROY:
        KillTimer(hwnd, TRAY_RETRY_ID);
        if(tray_added) tray_icon(NIM_DELETE,NULL);
        if(worker_event) lf_request(CMD_STOP);
        PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(hwnd,msg,w,l);
}
static void make_tooltip(HINSTANCE app) {
    INITCOMMONCONTROLSEX cc={sizeof(cc),ICC_WIN95_CLASSES};
    if(!InitCommonControlsEx(&cc)) return;
    tip=CreateWindowExW(WS_EX_TOPMOST|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,TOOLTIPS_CLASSW,NULL,
                        WS_POPUP|TTS_ALWAYSTIP|TTS_NOPREFIX,0,0,0,0,popup,NULL,app,NULL);
    if(!tip) return;
    TOOLINFOW t={0};t.cbSize=sizeof(t);t.uFlags=TTF_SUBCLASS;t.hwnd=popup;t.uId=1;
    t.lpszText=shown.text;t.rect=(RECT){0,0,36,30};
    SendMessageW(tip,TTM_ADDTOOLW,0,(LPARAM)&t);
    SendMessageW(tip,TTM_SETDELAYTIME,TTDT_INITIAL,400);
}
int WINAPI wWinMain(HINSTANCE app,HINSTANCE previous,wchar_t *args,int show) {
    (void)previous;(void)show;
    bool startup = lf_equal(args, L"--startup");
    HANDLE mutex=CreateMutexW(NULL,FALSE,L"Local\\LayoutFix.OneClick.3");
    if(mutex && GetLastError()==ERROR_ALREADY_EXISTS) {
        HWND running=FindWindowW(L"LayoutFixTrayV3",NULL);
        if(running && !startup) PostMessageW(running,MSG_RUNNING,0,0);
        CloseHandle(mutex);return 0;
    }
    lf_load_language();
    HWND older=FindWindowW(L"LayoutFixTrayV2",NULL);
    if(older) {
        uintptr_t ignored=0;
        SendMessageTimeoutW(older,WM_CLOSE,0,0,SMTO_ABORTIFHUNG,500,&ignored);
    }
    icon=LoadIconW(app,MAKEINTRESOURCEW(101));if(!icon) icon=LoadIconW(NULL,IDI_APPLICATION);
    WNDCLASSEXW wc={.cbSize=sizeof(wc),.lpfnWndProc=ControllerProc,.hInstance=app,.hIcon=icon,
        .hIconSm=icon,.hCursor=LoadCursorW(NULL,IDC_ARROW),.lpszClassName=L"LayoutFixTrayV3"};
    if(!RegisterClassExW(&wc)) return 1;
    wc.lpfnWndProc=BadgeProc;wc.hCursor=LoadCursorW(NULL,IDC_HAND);wc.lpszClassName=L"LayoutFixBadgeV3";
    if(!RegisterClassExW(&wc)) return 1;
    main_window=CreateWindowExW(WS_EX_TOOLWINDOW,L"LayoutFixTrayV3",L"LayoutFix 3",WS_POPUP,0,0,0,0,NULL,NULL,app,NULL);
    if(!main_window) return 1;
    popup=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_TOPMOST,L"LayoutFixBadgeV3",NULL,
                          WS_POPUP,0,0,0,0,NULL,NULL,app,NULL);
    if(!popup) return 1;
    worker_event=CreateEventW(NULL,FALSE,FALSE,NULL);if(!worker_event) return 1;
    make_tooltip(app);
    tray_restart=RegisterWindowMessageW(L"TaskbarCreated");
    restore_tray();
    HANDLE thread=CreateThread(NULL,0,lf_worker,NULL,0,NULL);
    if(!thread) {tray_icon(NIM_DELETE,NULL);return 1;}
    CloseHandle(thread);
    if (!startup) tray_icon(NIM_MODIFY,lf_text(L"LayoutFix شغّالة. اضغط ع أو EN بجانب كلامك لتصحيحه.",L"LayoutFix is running. Click the ع or EN badge next to your text to correct it."));
    MSG msg;
    while(GetMessageW(&msg,NULL,0,0)>0) {TranslateMessage(&msg);DispatchMessageW(&msg);}
    if(mutex) CloseHandle(mutex);
    return 0;
}
#ifdef LF_CROSS_ABI
void LayoutFixEntry(void){ExitProcess((UINT)wWinMain(GetModuleHandleW(NULL),NULL,NULL,SW_SHOW));}
#endif
