/* Deterministic integration test for standard-edit and UI Automation providers.
   The adapters, mapping, validation, replacement and layout-request code are
   the application code. Only external Windows/provider calls are simulated. */
#define LF_CROSS_ABI
#include "../src/observer.c"
#include "../src/window.c"
#include <stdio.h>
#include <assert.h>
typedef struct {IUIAutomationTextRange com; int refs,a,b;} FakeRange;
static HWND top=(HWND)10,field=(HWND)11;
static HKL ar=(HKL)(uintptr_t)0x04010c01,en=(HKL)(uintptr_t)0x04090409,active;
static wchar_t doc[1200];static int sa,sb,private_field,readonly,classic,ascii_fail,switch_fail;
static int wrap_width, text_reads,selection_changes,inserts,switches,statuses,focus_key;
static IUIAutomationElement fake_el[3];
static IUIAutomationTreeWalker fake_walker;
static bool nested_leaf, value_only, no_glyph, fail_compare, value_refused;
static int select_delay, pending_a, pending_b;
static const wchar_t *class_name;
static IUIAutomationValuePattern fake_value;
static IUIAutomationTextPattern fake_pat;
static IUIAutomationTextRangeArray fake_arr;
static IUIAutomation fake_auto;
static __typeof__(*(((IUIAutomationTextRange*)0)->lpVtbl)) r_vt;
static int simulated_type=UIA_EditControlTypeId, poll_phase, used_clicks, language_requests;
static bool fake_selection_empty, automatic_test;
static int badge_x,badge_y,badge_w,badge_h;
static const wchar_t *remaining_keys;
static const wchar_t *expected_end;
static HKL expected_layout;
static HWND first_focused;
struct SAFEARRAY { double v[4]; };

BOOL GetGUIThreadInfo(DWORD t,GUITHREADINFO *g){(void)t;g->hwndFocus=field;if(classic){g->hwndCaret=field;g->rcCaret=(RECT){20+sb*8,80,21+sb*8,100};}return 1;}
BOOL IsWindowUnicode(HWND h){(void)h;return 1;}
HWND GetForegroundWindow(void){return top;}
DWORD GetWindowThreadProcessId(HWND h,DWORD *p){(void)h;(void)p;return 42;}
HKL GetKeyboardLayout(DWORD t){(void)t;return active;}
int GetKeyboardLayoutList(int max,HKL *v){if(max>1){v[0]=ar;v[1]=en;}return 2;}
UINT MapVirtualKeyExW(UINT s,UINT kind,HKL lang){(void)kind;(void)lang;return s;}
int ToUnicodeEx(UINT vk,UINT scan,const BYTE *st,wchar_t *out,int cap,UINT flags,HKL lang){
    (void)vk;(void)cap;assert(flags==4);
    const wchar_t *e=NULL,*a=NULL;
    int k=0;
    if(scan>=0x10 && scan<=0x1b) { e=L"qwertyuiop[]";a=L"ضصثقفغعهخحجد";k=(int)scan-0x10; }
    else if(scan>=0x1e && scan<=0x28) {e=L"asdfghjkl;'";a=L"شسيبلاتنمكط";k=(int)scan-0x1e;}
    else if(scan>=0x2c && scan<=0x35) {e=L"zxcvbnm,./";a=L"ئءؤر?ىةوزظ";k=(int)scan-0x2c;}
    if(!e) return 0;
    if(st[VK_SHIFT]) {
        if(scan==0x35) {out[0]=lang==ar?L'؟':L'?';return 1;}
        return 0;
    }
    if(lang==ar && e[k]==L'b'){out[0]=L'ل';out[1]=L'ا';return 2;}
    out[0]=lang==ar?a[k]:e[k];return 1;
}
SHORT GetAsyncKeyState(int k){(void)k;return 0;}
void Sleep(DWORD t){(void)t;if(select_delay>0 && !--select_delay){sa=pending_a;sb=pending_b;}}
int GetClassNameW(HWND h,wchar_t *name,int len){(void)h;lf_copy(name,len,classic?(class_name?class_name:L"Edit"):L"Provider");return lf_len(name);}
LONG_PTR GetWindowLongPtrW(HWND h,int what){(void)h;(void)what;return (private_field?ES_PASSWORD:0)|(readonly?ES_READONLY:0);}
static void replace(const wchar_t *s){
    int n=(int)lf_len(s),tail=(int)lf_len(doc)-sb;
    memmove(doc+sa+n,doc+sb,(size_t)(tail+1)*sizeof(*doc));memcpy(doc+sa,s,(size_t)n*sizeof(*doc));sa=sb=sa+n;++inserts;
}
static void row_for(int at,int *num,int *base) {
    int col=0,row=0,start=0;
    for(int i=0;i<at;i++) {
        if(doc[i]==L'\n') {row++;col=0;start=i+1;}
        else if(doc[i]!=L'\r') {
            col++;
            if(wrap_width && col==wrap_width && doc[i+1] && doc[i+1]!=L'\r' && doc[i+1]!=L'\n') {
                ++row;col=0;start=i+1;
            }
        }
    }
    *num=row;*base=start;
}
static int row_start(int row) {
    int size=(int)lf_len(doc);
    for(int i=0;i<=size;i++){int n,b;row_for(i,&n,&b);if(n==row)return b;}
    return -1;
}
static int row_length(int start) {
    int n=0;while(doc[start+n] && doc[start+n]!=L'\r' && doc[start+n]!=L'\n' &&
                   (!wrap_width || n<wrap_width))++n;
    return n;
}
LRESULT SendMessageTimeoutW(HWND h,UINT msg,WPARAM w,LPARAM l,UINT flags,UINT ms,uintptr_t *ret){
    (void)flags;(void)ms;if(h!=field || !classic)return 0;
    int start=0,end=0;*ret=0;
    switch(msg){
    case EM_GETPASSWORDCHAR:*ret=private_field?0x25cf:0;break;
    case EM_LINELENGTH:{int num,base;row_for((int)w,&num,&base);*ret=row_length(base);break;}
    case EM_GETSEL:*(DWORD*)w=sa;*(DWORD*)l=sb;break;
    case EM_LINEFROMCHAR:{int num,base;row_for((int)w,&num,&base);*ret=num;break;}
    case EM_LINEINDEX:*ret=(uintptr_t)row_start((int)w);break;
    case EM_GETLINE:{
        ++text_reads;wchar_t *dest=(wchar_t*)l;int max=*dest;start=row_start((int)w);if(start<0)return 0;
        int avail=row_length(start);while(end<max && end<avail){dest[end]=doc[start+end];++end;}
        *ret=end;break;
    }
    case EM_SETSEL:sa=(int)w;sb=(int)l;++selection_changes;break;
    case EM_REPLACESEL:if(ascii_fail)return 0;replace((const wchar_t*)l);break;
    default:return 0;
    }return 1;
}
BOOL PostMessageW(HWND hwnd,UINT msg,WPARAM w,LPARAM l){(void)hwnd;(void)w;if(msg==WM_INPUTLANGCHANGEREQUEST){++language_requests;++switches;if(!switch_fail)active=(HKL)l;}
    else if(hwnd==main_window && (msg==MSG_HINT||msg==MSG_STATUS)) ControllerProc(hwnd,msg,w,l);
    return 1;}
UINT SendInput(UINT count,INPUT* v,int size){
    assert(size==40 && !(count%2));if(ascii_fail)return 0;
    wchar_t s[LF_TEXT];for(UINT i=0;i<count/2;i++){assert(v[2*i].type==1 && v[2*i].ki.dwFlags==4 && v[2*i+1].ki.dwFlags==6);s[i]=v[2*i].ki.wScan;}
    s[count/2]=0;replace(s);return count;
}
BSTR SysAllocString(const wchar_t *s){size_t n=lf_len(s)+1;wchar_t *p=malloc(n*sizeof(*p));memcpy(p,s,n*sizeof(*p));return p;}
void SysFreeString(BSTR s){free(s);}
UINT SysStringLen(BSTR s){return lf_len(s);}
HRESULT VariantClear(VARIANT *v){if(v->vt==(VT_ARRAY|VT_R8)) free(v->punkVal);return 0;}
static ULONG retained(void *p){(void)p;return 1;}
static ULONG free_range(void *p){FakeRange *r=p;if(!--r->refs){free(r);return 0;}return r->refs;}
static IUIAutomationTextRange *range(int a,int b){FakeRange *r=calloc(1,sizeof(*r));r->com.lpVtbl=&r_vt;r->refs=1;r->a=a;r->b=b;return &r->com;}
static HRESULT get_focus(IUIAutomation *a,IUIAutomationElement **e){(void)a;*e=&fake_el[focus_key];return 0;}
static HRESULT eq_el(IUIAutomation *a,IUIAutomationElement *x,IUIAutomationElement *y,BOOL *eq){(void)a;*eq=x==y;return 0;}
static HRESULT property(IUIAutomationElement *e,int what,VARIANT *v){(void)e;v->vt=VT_BOOL;v->boolVal=0;
    switch(what){case UIA_IsPasswordPropertyId:v->boolVal=private_field;break;case UIA_IsEnabledPropertyId:v->boolVal=1;break;
    case UIA_ValueIsReadOnlyPropertyId:v->boolVal=readonly;break;
    case UIA_BoundingRectanglePropertyId:v->vt=VT_ARRAY|VT_R8;v->punkVal=malloc(sizeof(struct SAFEARRAY));*(struct SAFEARRAY*)v->punkVal=(struct SAFEARRAY){{100,150,400,50}};break;
    case UIA_ControlTypePropertyId:v->vt=VT_I4;v->lVal=(nested_leaf && e!=&fake_el[2])?UIA_TextControlTypeId:simulated_type;break;}return 0;}
static HRESULT property_ex(IUIAutomationElement *e,int what,BOOL b,VARIANT *v){(void)b;return property(e,what,v);}
static HRESULT pattern(IUIAutomationElement *e,int id,const GUID *iid,void **p){
    (void)iid;
    if(nested_leaf && e!=&fake_el[2]) return -1;
    if(value_only && id==UIA_ValuePatternId) {*p=&fake_value;return 0;}
    if(value_only || id!=UIA_TextPatternId) return -1;
    *p=&fake_pat;return 0;
}
static HRESULT get_value(IUIAutomationValuePattern *v,BSTR *out) {
    (void)v;assert(!private_field && !readonly);++text_reads;*out=SysAllocString(doc);return 0;
}
static HRESULT value_readonly(IUIAutomationValuePattern *v,BOOL *out) {(void)v;*out=readonly;return 0;}
static HRESULT set_value(IUIAutomationValuePattern *v,const wchar_t *text) {
    (void)v;if(value_refused)return -1;sa=0;sb=lf_len(doc);replace(text);return 0;
}

static HRESULT get_sel(IUIAutomationTextPattern *p,IUIAutomationTextRangeArray **a){(void)p;*a=&fake_arr;return 0;}
static HRESULT arr_len(IUIAutomationTextRangeArray *a,int *n){(void)a;*n=fake_selection_empty?0:1;return 0;}
static HRESULT arr_item(IUIAutomationTextRangeArray *a,int i,IUIAutomationTextRange **r){(void)a;(void)i;*r=range(sa,sb);return 0;}
static HRESULT clone(IUIAutomationTextRange *x,IUIAutomationTextRange **out){FakeRange *r=(FakeRange*)x;*out=range(r->a,r->b);return 0;}
static HRESULT compare(IUIAutomationTextRange *x,IUIAutomationTextRange *y,BOOL *eq){if(fail_compare)return -1;FakeRange *r=(FakeRange*)x,*t=(FakeRange*)y;*eq=r->a==t->a&&r->b==t->b;return 0;}
static HRESULT endpoints(IUIAutomationTextRange *x,int xp,IUIAutomationTextRange *y,int yp,int *res){FakeRange *a=(FakeRange*)x,*b=(FakeRange*)y;*res=(xp?a->b:a->a)-(yp?b->b:b->a);return 0;}
static HRESULT attribute(IUIAutomationTextRange *x,int id,VARIANT *v){(void)x;(void)id;v->vt=VT_BOOL;v->boolVal=readonly;return 0;}
static HRESULT get_text(IUIAutomationTextRange *x,int cap,BSTR *s){FakeRange *r=(FakeRange*)x;int n=r->b-r->a;if(n>cap)n=cap;
    ++text_reads; assert(!private_field && !readonly);*s=calloc(n+1,sizeof(**s));memcpy(*s,doc+r->a,n*sizeof(**s));return 0;}
static HRESULT move_by(IUIAutomationTextRange *x,int endpoint,int unit,int count,int *actual){(void)unit;FakeRange *r=(FakeRange*)x;
    int *p=endpoint?&r->b:&r->a;int target=*p+count,n=(int)lf_len(doc);if(target<0)target=0;if(target>n)target=n;
    *actual=target-*p;*p=target;if(r->b<r->a){if(endpoint)r->a=r->b;else r->b=r->a;}return 0;}
static HRESULT find_text(IUIAutomationTextRange *x,BSTR s,BOOL backwards,BOOL ignore,IUIAutomationTextRange **out){(void)backwards;(void)ignore;
    FakeRange *r=(FakeRange*)x;int n=(int)lf_len(s);*out=NULL;for(int j=r->b-n;j>=r->a;--j)if(!memcmp(doc+j,s,n*sizeof(*doc))){*out=range(j,j+n);break;}return 0;}
static HRESULT select_range(IUIAutomationTextRange *x){FakeRange *r=(FakeRange*)x;if(select_delay){pending_a=r->a;pending_b=r->b;}else{sa=r->a;sb=r->b;}++selection_changes;return 0;}
static HRESULT bounds(IUIAutomationTextRange *x,SAFEARRAY **out){
    FakeRange *r=(FakeRange*)x;
    if(no_glyph || r->a==r->b){*out=NULL;return 0;}
    *out=malloc(sizeof(**out));**out=(struct SAFEARRAY){{120.0+8*r->a,180.0,8.0*(r->b-r->a),20.0}};return 0;
}
static HRESULT walker(IUIAutomation *a,IUIAutomationTreeWalker **w){(void)a;*w=&fake_walker;return 0;}
static HRESULT parent(IUIAutomationTreeWalker *w,IUIAutomationElement*e,IUIAutomationElement **p){(void)w;*p=(nested_leaf && e!=&fake_el[2])?&fake_el[2]:NULL;return 0;}
static void prepare_provider(void){
    static __typeof__(*fake_value.lpVtbl) vv;vv.Release=retained;vv.SetValue=set_value;vv.get_CurrentValue=get_value;vv.get_CurrentIsReadOnly=value_readonly;fake_value.lpVtbl=&vv;
    static __typeof__(*fake_auto.lpVtbl) av;av.get_ControlViewWalker=walker;av.Release=retained;av.GetFocusedElement=get_focus;av.CompareElements=eq_el;fake_auto.lpVtbl=&av;automation=&fake_auto;
    static __typeof__(*fake_el[0].lpVtbl) ev;ev.Release=retained;ev.GetCurrentPropertyValue=property;ev.GetCurrentPropertyValueEx=property_ex;ev.GetCurrentPatternAs=pattern;fake_el[0].lpVtbl=fake_el[1].lpVtbl=fake_el[2].lpVtbl=&ev;
    static __typeof__(*fake_walker.lpVtbl) wv;wv.Release=retained;wv.GetParentElement=parent;fake_walker.lpVtbl=&wv;
    static __typeof__(*fake_pat.lpVtbl) pv;pv.Release=retained;pv.GetSelection=get_sel;fake_pat.lpVtbl=&pv;
    static __typeof__(*fake_arr.lpVtbl) arv;arv.Release=retained;arv.get_Length=arr_len;arv.GetElement=arr_item;fake_arr.lpVtbl=&arv;
    r_vt.GetBoundingRectangles=bounds;r_vt.Release=free_range;r_vt.Clone=clone;r_vt.Compare=compare;r_vt.CompareEndpoints=endpoints;r_vt.FindText=find_text;r_vt.GetAttributeValue=attribute;r_vt.GetText=get_text;r_vt.MoveEndpointByUnit=move_by;r_vt.Select=select_range;
}
static void state(const wchar_t *s){
    free_proposal(&current);lf_copy(doc,1200,s);sa=sb=(int)lf_len(doc);active=ar;field=(HWND)11;top=(HWND)10;
    value_only=no_glyph=fail_compare=value_refused=false;select_delay=0;class_name=NULL;
    simulated_type=UIA_EditControlTypeId;wrap_width=0;nested_leaf=false;hint_visible=false;fake_selection_empty=false;private_field=readonly=ascii_fail=switch_fail=focus_key=0;text_reads=selection_changes=inserts=switches=statuses=0;
}
#include "mock_window_calls.h"
int main(void){
    main_window=(HWND)900;popup=(HWND)901;worker_event=(HANDLE)905;
    prepare_provider();
    tray_failures=2;
    restore_tray();
    assert(!tray_added && tray_timer_active);
    ControllerProc(main_window, WM_TIMER, TRAY_RETRY_ID, 0);
    assert(!tray_added && tray_timer_active);
    ControllerProc(main_window, WM_TIMER, TRAY_RETRY_ID, 0);
    assert(tray_added && !tray_timer_active && tray_attempts==3);
    tray_restart=WM_APP+55;tray_failures=1;
    ControllerProc(main_window, tray_restart, 0, 0);
    assert(!tray_added && tray_timer_active);
    ControllerProc(main_window, WM_TIMER, TRAY_RETRY_ID, 0);
    assert(tray_added && !tray_timer_active);
    ControllerProc(main_window, WM_COMMAND, STARTUP_ID, 0);
    assert(lf_startup_enabled());
    ControllerProc(main_window, WM_COMMAND, STARTUP_ID, 0);
    assert(!lf_startup_enabled());
    for(classic=0;classic<=1;classic++){
        state(L"عربي اثممخ صخقمي ");assert(propose(&current));assert(lf_equal(current.after,L"hello world "));
        apply();assert(lf_equal(doc,L"عربي hello world ") && active==en && inserts==1 && sa==sb);
        state(L"اثممخ");assert(propose(&current));field=(HWND)12;apply();assert(!inserts && !switches);
        state(L"اثممخ");assert(propose(&current));sa=sb=2;apply();assert(!inserts && !switches);
        state(L"اثممخ");assert(propose(&current));lf_copy(doc,1200,L"صخقمي");apply();assert(!inserts && !switches);
        state(L"اثممخ اثممخ");sa=sb=5;assert(propose(&current));sa=sb=11;apply();assert(!inserts);
        state(L"اثممخ");assert(propose(&current));private_field=1;text_reads=0;apply();assert(!inserts && !text_reads && !switches);
        state(L"اثممخ");private_field=1;assert(!propose(&current) && !text_reads);
        state(L"اثممخ");readonly=1;assert(!propose(&current) && !text_reads);
        state(L"اثممخ");assert(propose(&current));active=en;apply();assert(!inserts);
        state(L"اه");assert(!propose(&current));free_proposal(&current);sa=0;sb=2;assert(!propose(&current));
        state(L"اثممخ باقي");sa=0;sb=5;assert(!propose(&current) && !inserts);
        state(L"اثممخ");assert(propose(&current));ascii_fail=1;apply();assert(lf_equal(doc,L"اثممخ") && !switches && sa==sb);
        state(L"اثممخ");assert(propose(&current));switch_fail=1;apply();assert(lf_equal(doc,L"hello") && active==ar && statuses);
        state(L"سطر تاني\r\nاثممخ");assert(propose(&current));apply();assert(lf_equal(doc,L"سطر تاني\r\nhello") && active==en);
        state(L"hello h.d; dh whfd uhlg hdi");active=en;assert(propose(&current));
        assert(lf_equal(current.after,L"ازيك يا صابي عامل ايه") && current.destination==ar);
        assert(!selection_changes && !inserts && !switches);
        apply();assert(lf_equal(doc,L"hello ازيك يا صابي عامل ايه") && active==ar && inserts==1);
        state(L"h.d; dh whpfd");active=en;assert(propose(&current));apply();
        assert(lf_equal(doc,L"ازيك يا صاحبي") && active==ar);
        state(L"h.d;");active=en;assert(propose(&current));lf_copy(doc,1200,L"h.d; dh whfd uhlg hdi");sa=sb=lf_len(doc);
        apply();assert(lf_equal(doc,L"ازيك يا صابي عامل ايه") && active==ar);
        state(L"h.d;");active=en;assert(propose(&current));sa=0;apply();assert(!inserts && !switches);
        state(L"h.d;");active=en;assert(propose(&current));top=(HWND)35;apply();assert(!inserts && !switches);
        state(L"h.d;");active=en;assert(propose(&current));private_field=1;text_reads=0;apply();assert(!text_reads && !inserts && !switches);
        state(L"h.d;");active=en;assert(propose(&current));active=ar;apply();assert(!inserts && !switches);
        state(L"b.l");active=en;assert(propose(&current));apply();assert(lf_equal(doc,L"لازم") && active==ar);
        state(L"hello world");active=en;assert(!propose(&current));
        state(L"في الفيديو هتشوف hg’vdrm، وبعدين نكمّل");active=en;
        sa=sb=(int)lf_len(L"في الفيديو هتشوف hg’vdrm");
        assert(propose(&current) && lf_equal(current.after,L"الطريقة"));apply();
        assert(lf_equal(doc,L"في الفيديو هتشوف الطريقة، وبعدين نكمّل") && active==ar);
        if(!classic){
            state(L"اثممخ");assert(propose(&current));focus_key=1;apply();assert(!inserts);
            state(L"h.d;");active=en;simulated_type=UIA_GroupControlTypeId;assert(propose(&current));apply();assert(lf_equal(doc,L"ازيك"));
            state(L"h.d;");active=en;simulated_type=UIA_CustomControlTypeId;readonly=1;assert(!propose(&current) && !text_reads);
            state(L"h.d; dh whpfd");active=en;nested_leaf=true;assert(propose(&current) && current.focus_leaf && current.element==&fake_el[2]);
            apply();assert(lf_equal(doc,L"ازيك يا صاحبي") && active==ar);
            state(L"h.d;");active=en;nested_leaf=true;assert(propose(&current));focus_key=1;apply();assert(!inserts && !switches);
            state(L"h.d;");active=en;nested_leaf=true;private_field=1;assert(!propose(&current) && !text_reads);
        }
        if(classic) {
            state(L"hello h.d; dh whfd uhlg hdi");active=en;wrap_width=9;
            assert(propose(&current) && current.native && lf_equal(current.after,L"ازيك يا صابي عامل ايه"));
            apply();assert(lf_equal(doc,L"hello ازيك يا صابي عامل ايه") && active==ar);
            state(L"بالأمس\r\nh.d; dh whpfd uhlg hdi");active=en;wrap_width=6;
            assert(propose(&current) && current.native);apply();
            assert(lf_equal(doc,L"بالأمس\r\nازيك يا صاحبي عامل ايه") && active==ar);
        }
        /* Exercise the actual polling worker, visible badge and its mouse WndProc. */
        state(L"h.d;");active=en;poll_phase=0;automatic_test=true;
        remaining_keys=L" dh whfd uhlg hdi";expected_end=L"ازيك يا صابي عامل ايه";expected_layout=ar;
        assert(!lf_worker(NULL));assert(poll_phase==3);prepare_provider();
        state(L"اثممخ");poll_phase=0;remaining_keys=L" صخقمي";expected_end=L"hello world";expected_layout=en;
        assert(!lf_worker(NULL));assert(poll_phase==3);prepare_provider();automatic_test=false;
    }
    classic=0;
    state(L"h.d; dh whpfd");active=en;value_only=true;
    assert(propose(&current) && current.value && !current.caret);
    RECT anchor={0};assert(hint_anchor(&current,&anchor) && anchor.bottom==200);
    apply();assert(lf_equal(doc,L"ازيك يا صاحبي") && active==ar && inserts==1);
    state(L"hello h.d;");active=en;value_only=true;
    assert(propose(&current));apply();assert(lf_equal(doc,L"hello ازيك") && active==ar);
    state(L"h.d;");active=en;value_only=true;readonly=1;
    assert(!propose(&current) && !text_reads);
    state(L"h.d;");active=en;value_only=true;private_field=1;
    assert(!propose(&current) && !text_reads);
    state(L"h.d;");active=en;value_only=true;simulated_type=UIA_DocumentControlTypeId;
    assert(!propose(&current) && !text_reads);
    state(L"h.d;");active=en;value_only=true;assert(propose(&current));
    lf_copy(doc,1200,L"h.d; dh whpfd");apply();assert(!inserts && !switches);
    state(L"h.d;");active=en;value_only=true;assert(propose(&current));
    value_refused=true;apply();assert(!inserts && !switches && statuses);
    state(L"h.d;");active=en;value_only=true;assert(propose(&current));
    focus_key=1;apply();assert(!inserts && !switches);
    state(L"h.d;");active=en;no_glyph=true;assert(propose(&current));
    assert(hint_anchor(&current,&anchor) && anchor.bottom==200);
    state(L"h.d;");active=en;fail_compare=true;assert(propose(&current));
    select_delay=3;apply();assert(lf_equal(doc,L"ازيك") && active==ar && inserts==1);
    state(L"h.d;");active=en;assert(propose(&current));
    select_delay=100;apply();assert(!inserts && !switches && statuses);
    classic=1;
    const wchar_t *classes[]={L"RICHEDIT50W",L"RichEdit20W",L"WindowsForms10.EDIT.app.0",L"WindowsForms10.RichEdit20W.app.0"};
    for(unsigned i=0;i<sizeof(classes)/sizeof(*classes);i++) {
        state(L"h.d;");active=en;class_name=classes[i];assert(propose(&current) && current.native);
        apply();assert(lf_equal(doc,L"ازيك") && active==ar);
    }
    /* A down event must latch the click even if a new UI update arrives before up. */
    state(L"h.d;");active=en;assert(propose(&current));shown.id=serial=100;shown.owner=top;
    BadgeProc(popup,WM_LBUTTONDOWN,1,0);assert(worker_command==100);
    shown.id=101;BadgeProc(popup,WM_LBUTTONUP,0,0);assert(worker_command==100);
    free_proposal(&current);assert(used_clicks==4);puts("Editor, focus, layout change, and four automatic one-click flows passed.");
    return 0;
}
