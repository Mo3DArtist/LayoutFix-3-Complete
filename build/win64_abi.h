#ifndef LF_WIN64_ABI_H
#define LF_WIN64_ABI_H
#include <stddef.h>
#include <stdint.h>
typedef int32_t LONG,BOOL,HRESULT; typedef uint32_t DWORD,UINT,ULONG,COLORREF;
typedef uint16_t WORD,ATOM; typedef uint8_t BYTE; typedef int16_t SHORT;
typedef uintptr_t WPARAM,UINT_PTR; typedef intptr_t LPARAM,LRESULT,LONG_PTR;
typedef void *HANDLE,*HWND,*HINSTANCE,*HICON,*HCURSOR,*HBRUSH,*HDC,*HFONT,*HGDIOBJ,*HMENU,*HMONITOR,*HKL;
typedef wchar_t *BSTR; typedef struct {DWORD Data1;WORD Data2,Data3;BYTE Data4[8];} GUID;
typedef struct {LONG x,y;} POINT; typedef struct {LONG left,top,right,bottom;} RECT;
typedef struct {DWORD cbSize,flags; HWND hwndActive,hwndFocus,hwndCapture,hwndMenuOwner,hwndMoveSize,hwndCaret; RECT rcCaret;} GUITHREADINFO;
typedef struct {UINT cbSize;DWORD dwTime;} LASTINPUTINFO;
typedef struct {WORD wVk,wScan;DWORD dwFlags,time;uintptr_t dwExtraInfo;} KEYBDINPUT;
typedef struct {DWORD type;union {KEYBDINPUT ki;uint64_t input_union[4];};} INPUT;
typedef struct {DWORD cbSize;RECT rcMonitor,rcWork;DWORD dwFlags;} MONITORINFO;
typedef struct {HDC hdc;BOOL fErase;RECT rcPaint;BOOL fRestore,fIncUpdate;BYTE reserved[32];} PAINTSTRUCT;
typedef struct {HWND hwnd;UINT message;WPARAM wParam;LPARAM lParam;DWORD time;POINT pt;DWORD lPrivate;} MSG;
typedef LRESULT (*WNDPROC)(HWND,UINT,WPARAM,LPARAM);
typedef struct {UINT cbSize,style;WNDPROC lpfnWndProc;int cbClsExtra,cbWndExtra;HINSTANCE hInstance;HICON hIcon;HCURSOR hCursor;HBRUSH hbrBackground;const wchar_t *lpszMenuName,*lpszClassName;HICON hIconSm;} WNDCLASSEXW;
typedef struct {DWORD cbSize;HWND hWnd;UINT uID,uFlags,uCallbackMessage;HICON hIcon;wchar_t szTip[128];DWORD dwState,dwStateMask;wchar_t szInfo[256];UINT uTimeout;wchar_t szInfoTitle[64];DWORD dwInfoFlags;GUID guidItem;HICON hBalloonIcon;} NOTIFYICONDATAW;
typedef struct {WORD vt,wReserved1,wReserved2,wReserved3;union {LONG lVal;SHORT boolVal;void *punkVal;uint64_t fill[2];};} VARIANT;
typedef struct SAFEARRAY SAFEARRAY;
typedef struct IUIAutomation IUIAutomation;
typedef struct IUIAutomationElement IUIAutomationElement;
typedef struct IUIAutomationTextPattern IUIAutomationTextPattern;
typedef struct IUIAutomationTextRange IUIAutomationTextRange;
typedef struct IUIAutomationTextRangeArray IUIAutomationTextRangeArray;
typedef struct IUIAutomationValuePattern IUIAutomationValuePattern;
#define IBASE void *qi,*addref; ULONG (*Release)(void *)
struct IUIAutomationValuePattern {struct {IBASE;HRESULT (*SetValue)(IUIAutomationValuePattern*,const wchar_t*);HRESULT (*get_CurrentValue)(IUIAutomationValuePattern*,BSTR*);HRESULT (*get_CurrentIsReadOnly)(IUIAutomationValuePattern*,BOOL*);} *lpVtbl;};
typedef struct IUIAutomationTreeWalker IUIAutomationTreeWalker;
struct IUIAutomationTreeWalker {struct {IBASE;HRESULT (*GetParentElement)(IUIAutomationTreeWalker*,IUIAutomationElement*,IUIAutomationElement**);} *lpVtbl;};
struct IUIAutomation {struct {IBASE; HRESULT (*CompareElements)(IUIAutomation*,IUIAutomationElement*,IUIAutomationElement*,BOOL*);void *compIds,*root,*fromHwnd,*fromPoint;HRESULT (*GetFocusedElement)(IUIAutomation*,IUIAutomationElement**);void *buildCache[4],*createWalker;HRESULT (*get_ControlViewWalker)(IUIAutomation*,IUIAutomationTreeWalker**);} *lpVtbl;};
struct IUIAutomationElement {struct {IBASE;void *setFocus,*runtimeId,*findFirst,*findAll,*findFirstCache,*findAllCache,*updateCache;HRESULT (*GetCurrentPropertyValue)(IUIAutomationElement*,int,VARIANT*);HRESULT (*GetCurrentPropertyValueEx)(IUIAutomationElement*,int,BOOL,VARIANT*);void *cachedProp,*cachedPropEx;HRESULT (*GetCurrentPatternAs)(IUIAutomationElement*,int,const GUID*,void**);} *lpVtbl;};
struct IUIAutomationTextPattern {struct {IBASE;
/* The native interface starts with RangeFromPoint, RangeFromChild. */
void *rangePoint,*rangeChild; HRESULT (*GetSelection)(IUIAutomationTextPattern*,IUIAutomationTextRangeArray**);} *lpVtbl;};
typedef struct IUIAutomationTextPattern2 IUIAutomationTextPattern2;
struct IUIAutomationTextPattern2 {struct {IBASE;void *base[6],*fromAnnotation;HRESULT (*GetCaretRange)(IUIAutomationTextPattern2*,BOOL*,IUIAutomationTextRange**);} *lpVtbl;};
struct IUIAutomationTextRangeArray {struct {IBASE;HRESULT (*get_Length)(IUIAutomationTextRangeArray*,int*);HRESULT (*GetElement)(IUIAutomationTextRangeArray*,int,IUIAutomationTextRange**);} *lpVtbl;};
struct IUIAutomationTextRange {struct {IBASE;HRESULT (*Clone)(IUIAutomationTextRange*,IUIAutomationTextRange**);
HRESULT (*Compare)(IUIAutomationTextRange*,IUIAutomationTextRange*,BOOL*);
HRESULT (*CompareEndpoints)(IUIAutomationTextRange*,int,IUIAutomationTextRange*,int,int*);void *expand,*findAttr;
HRESULT (*FindText)(IUIAutomationTextRange*,BSTR,BOOL,BOOL,IUIAutomationTextRange**);
HRESULT (*GetAttributeValue)(IUIAutomationTextRange*,int,VARIANT*);
HRESULT (*GetBoundingRectangles)(IUIAutomationTextRange*,SAFEARRAY**);void *enclosing;
HRESULT (*GetText)(IUIAutomationTextRange*,int,BSTR*);void *move;
HRESULT (*MoveEndpointByUnit)(IUIAutomationTextRange*,int,int,int,int*);void *moveByRange;
HRESULT (*Select)(IUIAutomationTextRange*);} *lpVtbl;};
#define WINAPI
#define CALLBACK
#define TRUE 1
#define FALSE 0
#define SUCCEEDED(x) ((x)>=0)
#define FAILED(x) ((x)<0)
#define VT_I4 3
#define VT_R8 5
#define VT_ARRAY 0x2000
#define V_ARRAY(v) ((SAFEARRAY*)((v)->punkVal))
#define VT_BOOL 11
#define V_VT(v) ((v)->vt)
#define V_I4(v) ((v)->lVal)
#define V_BOOL(v) ((v)->boolVal)
#define TextPatternRangeEndpoint_Start 0
#define TextPatternRangeEndpoint_End 1
#define TextUnit_Character 0
#define UIA_ControlTypePropertyId 30003
#define UIA_BoundingRectanglePropertyId 30001
#define UIA_ValuePatternId 10002
#define UIA_IsPasswordPropertyId 30019
#define UIA_IsEnabledPropertyId 30010
#define UIA_EditControlTypeId 50004
#define UIA_DocumentControlTypeId 50030
#define UIA_ValueIsReadOnlyPropertyId 30046
#define UIA_IsReadOnlyAttributeId 40015
#define UIA_TextPatternId 10014
#define UIA_TextPattern2Id 10024
#define COINIT_MULTITHREADED 0
#define CLSCTX_INPROC_SERVER 1
#define VK_SHIFT 0x10
#define VK_CONTROL 0x11
#define VK_MENU 0x12
#define VK_LWIN 0x5b
#define VK_RWIN 0x5c
#define VK_SPACE 0x20
#define KEYEVENTF_UNICODE 4
#define KEYEVENTF_KEYUP 2
#define INPUT_KEYBOARD 1
#define MAPVK_VSC_TO_VK_EX 3
#define WM_INPUTLANGCHANGEREQUEST 0x50
#define WM_APP 0x8000
#define WM_PAINT 15
#define WM_NCCREATE 0x81
#define WM_MOUSEACTIVATE 0x21
#define MA_NOACTIVATE 3
#define WM_LBUTTONUP 0x202
#define WM_LBUTTONDOWN 0x201
#define WM_LBUTTONDBLCLK 0x203
#define WM_RBUTTONUP 0x205
#define WM_CONTEXTMENU 0x7b
#define WM_TIMER 0x113
#define WM_COMMAND 0x111
UINT_PTR SetTimer(HWND,UINT_PTR,UINT,void*);
BOOL KillTimer(HWND,UINT_PTR);
#define WM_CLOSE 0x10
#define WM_DESTROY 2
#define WM_HOTKEY 0x312
#define WM_SETFONT 0x30
#define WM_SETFOCUS 7
#define WM_SIZE 5
#define SIZE_MINIMIZED 1
#define WM_GETFONT 0x31
#define WM_USER 0x400
#define WM_NULL 0
#define SW_HIDE 0
#define SW_SHOW 5
#define SW_RESTORE 9
#define SW_SHOWNOACTIVATE 4
#define WS_POPUP 0x80000000u
#define WS_CAPTION 0xc00000u
#define WS_SYSMENU 0x80000u
#define WS_MINIMIZEBOX 0x20000u
#define WS_CHILD 0x40000000u
#define WS_VISIBLE 0x10000000u
#define WS_TABSTOP 0x10000u
#define WS_BORDER 0x800000u
#define WS_VSCROLL 0x200000u
#define WS_EX_CLIENTEDGE 0x200u
#define WS_EX_TOOLWINDOW 0x80u
#define WS_EX_TOPMOST 8u
#define WS_EX_NOACTIVATE 0x08000000u
#define WS_EX_RTLREADING 0x2000u
#define SS_RIGHT 2
#define ES_MULTILINE 4
#define ES_AUTOVSCROLL 0x40
#define ES_WANTRETURN 0x1000
#define ES_PASSWORD 0x20
#define ES_READONLY 0x800
#define GWL_STYLE (-16)
#define EM_GETPASSWORDCHAR 0xd2
#define EM_LINELENGTH 0xc1
#define EM_GETSEL 0xb0
#define EM_SETSEL 0xb1
#define EM_LINEFROMCHAR 0xc9
#define EM_LINEINDEX 0xbb
#define EM_GETLINE 0xc4
#define EM_REPLACESEL 0xc2
#define SMTO_ABORTIFHUNG 2
#define EM_SETLIMITTEXT 0xc5
#define IDI_APPLICATION ((const wchar_t*)32512)
#define IDC_ARROW ((const wchar_t*)32512)
#define IDC_HAND ((const wchar_t*)32649)
#define COLOR_WINDOW 5
#define COLOR_WINDOWTEXT 8
#define COLOR_HIGHLIGHT 13
#define COLOR_HIGHLIGHTTEXT 14
#define COLOR_BTNFACE 15
#define COLOR_BTNTEXT 18
#define COLOR_GRAYTEXT 17
#define COLOR_3DSHADOW 16
#define TRANSPARENT 1
#define DT_LEFT 0
#define DT_RIGHT 2
#define DT_CENTER 1
#define DT_VCENTER 4
#define DT_SINGLELINE 0x20
#define DT_NOPREFIX 0x800
#define DT_RTLREADING 0x20000
#define DT_END_ELLIPSIS 0x8000
#define DEFAULT_CHARSET 1
#define CLEARTYPE_QUALITY 5
#define MONITOR_DEFAULTTONEAREST 2
#define HWND_TOPMOST ((HWND)(intptr_t)-1)
#define SWP_NOACTIVATE 0x10
#define SWP_SHOWWINDOW 0x40
#define NIM_ADD 0
#define NIM_MODIFY 1
#define NIM_DELETE 2
#define NIF_MESSAGE 1
#define NIF_ICON 2
#define NIF_TIP 4
#define NIF_INFO 0x10
#define NIIF_INFO 1
#define MF_STRING 0
#define MF_SEPARATOR 0x800
#define MF_CHECKED 8
#define TPM_RIGHTBUTTON 2
#define TPM_RETURNCMD 0x100
#define TPM_NONOTIFY 0x80
#define MB_ICONINFORMATION 0x40
#define MOD_ALT 1
#define MOD_CONTROL 2
#define MOD_NOREPEAT 0x4000
#define ERROR_ALREADY_EXISTS 183
#define WAIT_TIMEOUT 258
#define MAKEINTRESOURCEW(i) ((const wchar_t*)(uintptr_t)(WORD)(i))
#define LOWORD(x) ((WORD)((uintptr_t)(x)&0xffff))
#define HIWORD(x) ((WORD)(((uintptr_t)(x)>>16)&0xffff))
#define HWND_DESKTOP ((HWND)0)
#define CW_USEDEFAULT ((int)0x80000000u)
#define RGB(r,g,b) ((COLORREF)((r)|((g)<<8)|((b)<<16)))
typedef struct {void *ptr;} SRWLOCK;
#define SRWLOCK_INIT {0}
void AcquireSRWLockExclusive(SRWLOCK*);void ReleaseSRWLockExclusive(SRWLOCK*);void AcquireSRWLockShared(SRWLOCK*);void ReleaseSRWLockShared(SRWLOCK*);
HINSTANCE GetModuleHandleW(const wchar_t*); HANDLE CreateMutexW(void*,BOOL,const wchar_t*);DWORD GetLastError(void);
void ExitProcess(UINT); HANDLE CreateEventW(void*,BOOL,BOOL,const wchar_t*);BOOL SetEvent(HANDLE);
HANDLE CreateThread(void*,size_t,DWORD(*)(void*),void*,DWORD,DWORD*);
DWORD WaitForSingleObject(HANDLE,DWORD); BOOL CloseHandle(HANDLE); void Sleep(DWORD);DWORD GetTickCount(void);
static inline LONG InterlockedExchange(volatile LONG *p,LONG v) {return __atomic_exchange_n(p,v,__ATOMIC_SEQ_CST);}
static inline LONG InterlockedCompareExchange(volatile LONG *p,LONG v,LONG old) {__atomic_compare_exchange_n(p,&old,v,0,__ATOMIC_SEQ_CST,__ATOMIC_SEQ_CST);return old;}
HRESULT CoInitializeEx(void*,DWORD);void CoUninitialize(void); HRESULT CoCreateInstance(const GUID*,void*,DWORD,const GUID*,void**);
BSTR SysAllocString(const wchar_t*);void SysFreeString(BSTR);UINT SysStringLen(BSTR);HRESULT VariantClear(VARIANT*);
HRESULT SafeArrayGetLBound(SAFEARRAY*,UINT,LONG*);HRESULT SafeArrayGetUBound(SAFEARRAY*,UINT,LONG*);HRESULT SafeArrayGetElement(SAFEARRAY*,LONG*,void*);HRESULT SafeArrayDestroy(SAFEARRAY*);
BOOL IsWindowUnicode(HWND);HWND GetForegroundWindow(void);DWORD GetWindowThreadProcessId(HWND,DWORD*);BOOL GetGUIThreadInfo(DWORD,GUITHREADINFO*);HKL GetKeyboardLayout(DWORD);
int GetKeyboardLayoutList(int,HKL*);UINT MapVirtualKeyExW(UINT,UINT,HKL);
int ToUnicodeEx(UINT,UINT,const BYTE*,wchar_t*,int,UINT,HKL);SHORT GetAsyncKeyState(int);
BOOL GetLastInputInfo(LASTINPUTINFO*);BOOL ClientToScreen(HWND,POINT*);int GetClassNameW(HWND,wchar_t*,int);LONG_PTR GetWindowLongPtrW(HWND,int);
BOOL PostMessageW(HWND,UINT,WPARAM,LPARAM);UINT SendInput(UINT,INPUT*,int);LRESULT SendMessageTimeoutW(HWND,UINT,WPARAM,LPARAM,UINT,UINT,uintptr_t*);
LRESULT SendMessageW(HWND,UINT,WPARAM,LPARAM);LRESULT DefWindowProcW(HWND,UINT,WPARAM,LPARAM);ATOM RegisterClassExW(const WNDCLASSEXW*);
HWND CreateWindowExW(DWORD,const wchar_t*,const wchar_t*,DWORD,int,int,int,int,HWND,HMENU,HINSTANCE,void*);
BOOL ShowWindow(HWND,int);BOOL UpdateWindow(HWND);BOOL SetForegroundWindow(HWND);HWND SetFocus(HWND);BOOL DestroyWindow(HWND);
BOOL GetMessageW(MSG*,HWND,UINT,UINT);BOOL IsDialogMessageW(HWND,MSG*);BOOL TranslateMessage(const MSG*);LRESULT DispatchMessageW(const MSG*);void PostQuitMessage(int);
HWND FindWindowW(const wchar_t*,const wchar_t*);BOOL SetProcessDPIAware(void);UINT GetDpiForSystem(void);BOOL AdjustWindowRectEx(RECT*,DWORD,BOOL,DWORD);
HICON LoadIconW(HINSTANCE,const wchar_t*);HCURSOR LoadCursorW(HINSTANCE,const wchar_t*);
BOOL SetWindowPos(HWND,HWND,int,int,int,int,UINT);BOOL InvalidateRect(HWND,const RECT*,BOOL);BOOL GetClientRect(HWND,RECT*);HMONITOR MonitorFromWindow(HWND,DWORD);BOOL GetMonitorInfoW(HMONITOR,MONITORINFO*);
HDC BeginPaint(HWND,PAINTSTRUCT*);BOOL EndPaint(HWND,const PAINTSTRUCT*);int FillRect(HDC,const RECT*,HBRUSH);int FrameRect(HDC,const RECT*,HBRUSH);
HBRUSH GetSysColorBrush(int);COLORREF GetSysColor(int);int DrawTextW(HDC,const wchar_t*,int,RECT*,UINT);
BOOL SetWindowTextW(HWND,const wchar_t*);BOOL GetCursorPos(POINT*);BOOL SetWindowTextW(HWND,const wchar_t*);BOOL IsWindowVisible(HWND);
HMENU CreatePopupMenu(void);BOOL AppendMenuW(HMENU,UINT,UINT_PTR,const wchar_t*);BOOL DestroyMenu(HMENU);BOOL TrackPopupMenu(HMENU,UINT,int,int,int,HWND,const RECT*);
int MessageBoxW(HWND,const wchar_t*,const wchar_t*,UINT);BOOL RegisterHotKey(HWND,int,UINT,UINT);BOOL UnregisterHotKey(HWND,int);UINT RegisterWindowMessageW(const wchar_t*);
HFONT CreateFontW(int,int,int,int,int,DWORD,DWORD,DWORD,DWORD,DWORD,DWORD,DWORD,DWORD,const wchar_t*);
HGDIOBJ SelectObject(HDC,HGDIOBJ);int SetBkMode(HDC,int);COLORREF SetTextColor(HDC,COLORREF);BOOL DeleteObject(HGDIOBJ);HBRUSH CreateSolidBrush(COLORREF);
BOOL Shell_NotifyIconW(DWORD,NOTIFYICONDATAW*);
typedef void *HRGN;
typedef struct IAccessible IAccessible;
struct IAccessible {struct {IBASE;void *other[19];HRESULT (*accLocation)(IAccessible*,LONG*,LONG*,LONG*,LONG*,VARIANT);} *lpVtbl;};
HRESULT AccessibleObjectFromWindow(HWND,DWORD,const GUID*,void**);
#define OBJID_CARET (-8)
#define CHILDID_SELF 0
#define UIA_TextControlTypeId 50020
#define UIA_GroupControlTypeId 50026
#define UIA_CustomControlTypeId 50025
#define UIA_ComboBoxControlTypeId 50003
#define UIA_PaneControlTypeId 50033
#define MONITOR_DEFAULTTONULL 0
#define SWP_NOSIZE 1
#define SWP_NOZORDER 4
#define MB_RTLREADING 0x100000
#define TTF_SUBCLASS 0x10
#define TTS_ALWAYSTIP 1
#define TTS_NOPREFIX 2
#define TTM_POP (WM_USER+28)
#define TTM_SETDELAYTIME (WM_USER+3)
#define TTM_ADDTOOLW (WM_USER+50)
#define TTM_NEWTOOLRECTW (WM_USER+52)
#define TTM_UPDATETIPTEXTW (WM_USER+57)
#define TTM_SETMAXTIPWIDTH (WM_USER+24)
#define TTDT_INITIAL 3
#define TOOLTIPS_CLASSW L"tooltips_class32"
#define ICC_WIN95_CLASSES 0xff
typedef struct {DWORD dwSize,dwICC;} INITCOMMONCONTROLSEX;
typedef struct {UINT cbSize,uFlags;HWND hwnd;UINT_PTR uId;RECT rect;HINSTANCE hinst;wchar_t *lpszText;LPARAM lParam;void *lpReserved;} TOOLINFOW;
_Static_assert(sizeof(TOOLINFOW)==72,"TOOLINFOW");
BOOL InitCommonControlsEx(const INITCOMMONCONTROLSEX*);
UINT GetDpiForWindow(HWND);
HMONITOR MonitorFromPoint(POINT,DWORD);
HRGN CreateRoundRectRgn(int,int,int,int,int,int);
int SetWindowRgn(HWND,HRGN,BOOL);
_Static_assert(sizeof(INPUT)==40 && sizeof(VARIANT)==24 && sizeof(NOTIFYICONDATAW)==976 && sizeof(GUITHREADINFO)==72 && sizeof(WNDCLASSEXW)==80,"Windows x64 ABI");
#endif
