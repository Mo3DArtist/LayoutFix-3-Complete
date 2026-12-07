/* The tests call the real dispatcher and worker. These fakes supply only
   platform services. No monitored keyboard messages are manufactured. */
DWORD WaitForSingleObject(HANDLE e,DWORD ms) {
    (void)e;(void)ms;assert(automatic_test);
    int phase=poll_phase++;
    if(!phase) {
        worker_command=0;paused=0;first_focused=GetForegroundWindow();
    } else if(phase==1) {
        assert(shown.id>0 && hint_visible && !selection_changes && !inserts && !switches);
        assert(shown.direction==(expected_layout==ar?TO_ARABIC:TO_ENGLISH));
        assert(badge_w==36 && badge_h==30 && badge_y>=200 && badge_y<=207);
        int edge=120+8*sb;
        if(expected_layout==ar) assert(badge_x>edge && badge_x<=edge+6);
        else assert(badge_x<edge && badge_x>=edge-55);
        /* Type the rest between display and click; the user never selects it. */
        int old=sb;lf_copy(doc+old,1200-old,remaining_keys);sa=sb=(int)lf_len(doc);
        assert(BadgeProc(popup,WM_MOUSEACTIVATE,0,0)==MA_NOACTIVATE);
        BadgeProc(popup,WM_LBUTTONDOWN,1,0);
        BadgeProc(popup,WM_LBUTTONUP,0,0);++used_clicks;
        assert(worker_command>0 && !shown.id && GetForegroundWindow()==first_focused && !inserts);
        LONG once=worker_command;
        BadgeProc(popup,WM_LBUTTONUP,0,0);
        assert(worker_command==once);
    } else {
        assert(phase==2 && active==expected_layout && lf_equal(doc,expected_end) && inserts==1 && switches==1);
        wchar_t next[8]={0};BYTE keys[256]={0};
        assert(ToUnicodeEx(0x1e,0x1e,keys,next,8,4,active)==1);
        assert(next[0]==(active==ar?L'ش':L'a')); /* next physical A key */
        worker_command=CMD_STOP;
    }
    return WAIT_TIMEOUT;
}
DWORD GetTickCount(void){return 1000+200*poll_phase;}
BOOL GetLastInputInfo(LASTINPUTINFO *p){p->dwTime=GetTickCount()-15;return TRUE;}
HRESULT CoInitializeEx(void *p,DWORD f){(void)p;(void)f;return 0;}
void CoUninitialize(void){}
HRESULT CoCreateInstance(const GUID*a,void*b,DWORD c,const GUID*d,void**e){(void)a;(void)b;(void)c;(void)d;*e=&fake_auto;return 0;}
HRESULT AccessibleObjectFromWindow(HWND h,DWORD o,const GUID *id,void **p){(void)h;(void)o;(void)id;*p=NULL;return -1;}
HRESULT SafeArrayGetLBound(SAFEARRAY *a,UINT d,LONG *v){(void)a;(void)d;*v=0;return 0;}
HRESULT SafeArrayGetUBound(SAFEARRAY *a,UINT d,LONG *v){(void)a;(void)d;*v=3;return 0;}
HRESULT SafeArrayGetElement(SAFEARRAY *a,LONG *n,void *dest){*(double*)dest=a->v[*n];return 0;}
HRESULT SafeArrayDestroy(SAFEARRAY *a){free(a);return 0;}
BOOL ClientToScreen(HWND h,POINT *p){(void)h;p->x+=100;p->y+=100;return TRUE;}
void AcquireSRWLockExclusive(SRWLOCK *l){(void)l;}void ReleaseSRWLockExclusive(SRWLOCK *l){(void)l;}
void AcquireSRWLockShared(SRWLOCK *l){(void)l;}void ReleaseSRWLockShared(SRWLOCK *l){(void)l;}
BOOL SetEvent(HANDLE h){(void)h;return TRUE;}
BOOL ShowWindow(HWND h,int what){(void)h;(void)what;return TRUE;}
LRESULT SendMessageW(HWND h,UINT m,WPARAM w,LPARAM l){(void)h;(void)m;(void)w;(void)l;return 1;}
HMONITOR MonitorFromPoint(POINT p,DWORD flags){(void)p;(void)flags;return (HMONITOR)300;}
HMONITOR MonitorFromWindow(HWND h,DWORD flags){(void)h;(void)flags;return (HMONITOR)300;}
BOOL GetMonitorInfoW(HMONITOR m,MONITORINFO *i){(void)m;i->rcWork=(RECT){0,0,1920,1040};return TRUE;}
UINT GetDpiForWindow(HWND h){(void)h;return 96;}
BOOL SetWindowPos(HWND h,HWND z,int x,int y,int w,int ht,UINT flags){
    (void)h;(void)z;assert(flags&SWP_NOACTIVATE);badge_x=x;badge_y=y;badge_w=w;badge_h=ht;return TRUE;
}
BOOL SetWindowTextW(HWND h,const wchar_t *s){(void)h;(void)s;return TRUE;}
BOOL InvalidateRect(HWND h,const RECT *r,BOOL e){(void)h;(void)r;(void)e;return TRUE;}
HFONT CreateFontW(int a,int b,int c,int d,int e,DWORD f,DWORD g,DWORD h,DWORD i,DWORD j,DWORD k,DWORD l,DWORD m,const wchar_t *s){
 (void)a;(void)b;(void)c;(void)d;(void)e;(void)f;(void)g;(void)h;(void)i;(void)j;(void)k;(void)l;(void)m;(void)s;return (HFONT)3;}
HRGN CreateRoundRectRgn(int a,int b,int c,int d,int e,int f){(void)a;(void)b;(void)c;(void)d;(void)e;(void)f;return (HRGN)5;}
int SetWindowRgn(HWND h,HRGN r,BOOL redraw){(void)h;(void)r;(void)redraw;return 1;}
BOOL DeleteObject(HGDIOBJ o){(void)o;return TRUE;}
static int tray_failures, tray_attempts;
static bool tray_timer_active;
UINT_PTR SetTimer(HWND h,UINT_PTR id,UINT delay,void *callback) {
    (void)h;(void)callback;assert(delay==2000);tray_timer_active=true;return id;
}
BOOL KillTimer(HWND h,UINT_PTR id) {
    (void)h;assert(id==TRAY_RETRY_ID);tray_timer_active=false;return TRUE;
}
BOOL Shell_NotifyIconW(DWORD a,NOTIFYICONDATAW *d) {
    if(d->uFlags&NIF_INFO)++statuses;
    if(a==NIM_ADD) {++tray_attempts;if(tray_failures>0){--tray_failures;return FALSE;}}
    return TRUE;
}
HMENU CreatePopupMenu(void){return NULL;}BOOL AppendMenuW(HMENU m,UINT f,UINT_PTR id,const wchar_t*s){(void)m;(void)f;(void)id;(void)s;return 0;}
BOOL DestroyMenu(HMENU m){(void)m;return TRUE;}BOOL GetCursorPos(POINT *p){p->x=p->y=0;return TRUE;}
BOOL SetForegroundWindow(HWND h){assert(!automatic_test);top=h;return TRUE;}
BOOL TrackPopupMenu(HMENU m,UINT f,int x,int y,int r,HWND h,const RECT *p){(void)m;(void)f;(void)x;(void)y;(void)r;(void)h;(void)p;return 0;}
int MessageBoxW(HWND h,const wchar_t*s,const wchar_t*t,UINT f){(void)h;(void)s;(void)t;(void)f;return 0;}
BOOL DestroyWindow(HWND h){(void)h;return TRUE;}void PostQuitMessage(int c){(void)c;}
LRESULT DefWindowProcW(HWND h,UINT m,WPARAM w,LPARAM l){(void)h;(void)m;(void)w;(void)l;return 0;}
HDC BeginPaint(HWND h,PAINTSTRUCT*p){(void)h;(void)p;return (HDC)1;}
BOOL EndPaint(HWND h,const PAINTSTRUCT*p){(void)h;(void)p;return TRUE;}
BOOL GetClientRect(HWND h,RECT *r){(void)h;*r=(RECT){0,0,36,30};return TRUE;}
int FillRect(HDC dc,const RECT*r,HBRUSH b){(void)dc;(void)r;(void)b;return 1;}
HBRUSH GetSysColorBrush(int i){(void)i;return (HBRUSH)1;}COLORREF GetSysColor(int i){return i;}
HGDIOBJ SelectObject(HDC dc,HGDIOBJ o){(void)dc;(void)o;return (HGDIOBJ)1;}
int SetBkMode(HDC dc,int mode){(void)dc;return mode;}COLORREF SetTextColor(HDC dc,COLORREF c){(void)dc;return c;}
int DrawTextW(HDC dc,const wchar_t*s,int n,RECT*r,UINT f){(void)dc;(void)s;(void)n;(void)r;(void)f;return 1;}

static bool startup_enabled;
bool lf_startup_enabled(void) { return startup_enabled; }
bool lf_set_startup(bool enabled) { startup_enabled = enabled; return true; }

static bool interface_arabic=true;
bool lf_arabic(void) { return interface_arabic; }
const wchar_t *lf_text(const wchar_t *ar,const wchar_t *en) { return interface_arabic?ar:en; }
bool lf_set_language(bool ar) { interface_arabic=ar;return true; }
void lf_load_language(void) {}
void lf_about(HWND h) { (void)h; }
