#include "platform.h"
#include "ui.h"

static volatile LONG interface_arabic=1;
static const wchar_t settings_key[]=L"Software\\LayoutFix";

bool lf_arabic(void) { return InterlockedCompareExchange(&interface_arabic,0,0)!=0; }
const wchar_t *lf_text(const wchar_t *arabic,const wchar_t *english) {
    return lf_arabic()?arabic:english;
}
void lf_load_language(void) {
    wchar_t value[8]={0};DWORD bytes=sizeof(value);
    if(RegGetValueW(HKEY_CURRENT_USER,settings_key,L"Language",RRF_RT_REG_SZ,NULL,value,&bytes)==ERROR_SUCCESS)
        InterlockedExchange(&interface_arabic,!lf_equal(value,L"en"));
}
bool lf_set_language(bool arabic) {
    const wchar_t *value=arabic?L"ar":L"en";
    if(RegSetKeyValueW(HKEY_CURRENT_USER,settings_key,L"Language",REG_SZ,value,3*sizeof(wchar_t))!=ERROR_SUCCESS)
        return false;
    InterlockedExchange(&interface_arabic,arabic);
    return true;
}

typedef struct { HFONT title,name; HICON icon; HBRUSH background; bool high_contrast; } AboutResources;
static void about_text(HWND dialog,int id,const wchar_t *ar,const wchar_t *en) {
    HWND control=GetDlgItem(dialog,id);
    SetWindowTextW(control,lf_text(ar,en));
    if(lf_arabic()) SetWindowLongPtrW(control,GWL_EXSTYLE,
        GetWindowLongPtrW(control,GWL_EXSTYLE)|WS_EX_RTLREADING|WS_EX_RIGHT);
}
static INT_PTR CALLBACK AboutProc(HWND dialog,UINT msg,WPARAM w,LPARAM l) {
    AboutResources *resources=(AboutResources*)GetWindowLongPtrW(dialog,DWLP_USER);
    switch(msg) {
    case WM_INITDIALOG: {
        resources=(AboutResources*)l;SetWindowLongPtrW(dialog,DWLP_USER,l);
        HIGHCONTRASTW contrast={.cbSize=sizeof(contrast)};
        resources->high_contrast=SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof(contrast),&contrast,0) &&
            (contrast.dwFlags&HCF_HIGHCONTRASTON)!=0;
        resources->background=CreateSolidBrush(resources->high_contrast?GetSysColor(COLOR_WINDOW):RGB(250,252,255));
        SetWindowTextW(dialog,lf_text(L"عن LayoutFix",L"About LayoutFix"));
        about_text(dialog,202,L"غلطة كيبورد؟ ضغطة وتكمل كلامك.",L"Wrong keyboard? One click. Keep typing.");
        about_text(dialog,203,L"تصحيح الكتابة بين العربي والإنجليزي وتبديل الكيبورد بنقرة واحدة.",
            L"Correct Arabic and English keyboard mix-ups and switch layouts with one click.");
        about_text(dialog,204,L"تطوير",L"CREATED BY");
        about_text(dialog,206,L"فنان ثلاثي الأبعاد بيصنع أدوات تخلي الشغل اليومي أسهل.",
            L"Senior 3D Artist building tools that make everyday work easier.");
        about_text(dialog,211,L"التشغيل مع ويندوز",L"Start with Windows");
        about_text(dialog,212,L"يبدأ في الخلفية عند تسجيل الدخول. ألغِ العلامة لإيقافه.",
            L"Runs in the background at sign-in. Uncheck to disable.");
        SetDlgItemTextW(dialog,IDOK,lf_text(L"تمام",L"Done"));
        SetDlgItemTextW(dialog,210,lf_text(L"كود البرنامج",L"Source code"));
        SetDlgItemTextW(dialog,213,L"VERSION " LF_VERSION L"  /  WINDOWS 11");
        CheckDlgButton(dialog,211,lf_startup_enabled()?BST_CHECKED:BST_UNCHECKED);
        UINT dpi=GetDpiForWindow(dialog);if(!dpi) dpi=96;
        resources->title=CreateFontW(-MulDiv(27,(int)dpi,96),0,0,0,700,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
        resources->name=CreateFontW(-MulDiv(18,(int)dpi,96),0,0,0,600,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
        SendDlgItemMessageW(dialog,201,WM_SETFONT,(WPARAM)resources->title,TRUE);
        SendDlgItemMessageW(dialog,205,WM_SETFONT,(WPARAM)resources->name,TRUE);
        resources->icon=(HICON)LoadImageW(GetModuleHandleW(NULL),MAKEINTRESOURCEW(101),IMAGE_ICON,
            MulDiv(64,(int)dpi,96),MulDiv(64,(int)dpi,96),LR_DEFAULTCOLOR);
        SendDlgItemMessageW(dialog,200,STM_SETICON,(WPARAM)resources->icon,0);
        SendMessageW(dialog,WM_SETICON,ICON_BIG,(LPARAM)resources->icon);
        return TRUE;
    }
    case WM_CTLCOLORDLG:
        if(resources) return (INT_PTR)resources->background;
        break;
    case WM_CTLCOLORSTATIC:
        if(resources) {
            HDC dc=(HDC)w;
            SetBkMode(dc,TRANSPARENT);
            SetTextColor(dc,resources->high_contrast?GetSysColor(COLOR_WINDOWTEXT):
                GetDlgCtrlID((HWND)l)==204?RGB(0,110,120):RGB(20,35,60));
            return (INT_PTR)resources->background;
        }
        break;
    case WM_COMMAND:
        switch(LOWORD(w)) {
        case IDOK:case IDCANCEL:EndDialog(dialog,0);return TRUE;
        case 211:
            SendMessageW(main_window,WM_COMMAND,104,0);
            CheckDlgButton(dialog,211,lf_startup_enabled()?BST_CHECKED:BST_UNCHECKED);
            return TRUE;
        case 208:case 209:case 210: {
            const wchar_t *url=LOWORD(w)==208?L"https://www.artstation.com/mohamedfathi":
                LOWORD(w)==209?L"https://github.com/Mo3DArtist":L"https://github.com/Mo3DArtist/LayoutFix-3-Complete";
            if((INT_PTR)ShellExecuteW(dialog,L"open",url,NULL,NULL,SW_SHOWNORMAL)<=32)
                MessageBoxW(dialog,lf_text(L"تعذّر فتح المتصفح. حاول مرة تانية.",L"Could not open your browser. Please try again."),
                    L"LayoutFix",MB_OK|MB_ICONINFORMATION|(lf_arabic()?MB_RTLREADING:0));
            return TRUE;
        }
        }
        break;
    case WM_DESTROY:
        if(resources) {
            if(resources->title) DeleteObject(resources->title);
            if(resources->name) DeleteObject(resources->name);
            if(resources->icon) DestroyIcon(resources->icon);
            if(resources->background) DeleteObject(resources->background);
        }
        return TRUE;
    }
    return FALSE;
}
void lf_about(HWND owner) {
    AboutResources resources={0};
    DialogBoxParamW(GetModuleHandleW(NULL),MAKEINTRESOURCEW(200),owner,AboutProc,(LPARAM)&resources);
}
