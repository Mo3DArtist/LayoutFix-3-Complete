#include "platform.h"
#ifndef LF_CROSS_ABI
/* Keep SDK UI Automation constants in one C translation unit. */
#include <uiautomation.h>
#ifndef UIA_IsReadOnlyAttributeId
/* Some MinGW SDK releases omit this documented UI Automation identifier. */
#define UIA_IsReadOnlyAttributeId 40015
#endif
#endif

static const GUID automation_class={0xff48dba4,0x60ef,0x4201,{0xaa,0x87,0x54,0x10,0x3e,0xef,0x59,0x4e}};
static const GUID automation_iid={0x30cbe57d,0xd9d0,0x452a,{0xab,0x13,0x7a,0xc5,0xac,0x48,0x25,0xee}};
static const GUID text2_iid={0x506a921a,0xfcc9,0x409f,{0xb2,0x3b,0x37,0xeb,0x74,0x10,0x68,0x72}};
static const GUID text_iid={0x32eba289,0x3583,0x42c9,{0x9c,0x59,0x3b,0x6d,0x9a,0x1e,0x9b,0x6a}};
static const GUID value_iid={0xa94cd8b1,0x0844,0x4cd6,{0x9d,0x2d,0x64,0x05,0x37,0xab,0x39,0xe9}};
#define RELEASE(p) do { if(p){ (p)->lpVtbl->Release(p); (p)=NULL; } } while(0)
typedef struct { HWND top, field; DWORD thread; HKL layout; } Target;
typedef struct {
    Target target; HKL destination; Direction direction; IUIAutomationElement *element,*focus_leaf;
    IUIAutomationTextRange *caret,*span;
    IUIAutomationValuePattern *value;
    wchar_t full_before[LF_TEXT],full_after[LF_TEXT];
    wchar_t before[LF_TEXT], after[LF_TEXT]; bool native,appendable; DWORD sel_a,sel_b,native_start;
} Proposal;
static IUIAutomation *automation;
static HKL last_ar,last_en,map_ar,map_en;
static KeyMap map;
static Proposal current;
static LONG serial;
static RECT visible_caret;
static bool hint_visible;

static int key_text(HKL layout,UINT scan,bool shift,wchar_t *out);
static int layout_language(HKL h) {
    /* Windows lets a user put Arabic and US keyboards underneath the same
       language entry. Check the keys of the installed AR/EN profiles. */
    static struct { HKL h; int code; } cached[16];
    static unsigned int next;
    int declared=(int)((uintptr_t)h&0x3ffu);
    if(!h || (declared!=1 && declared!=9)) return 0;
    for(unsigned int i=0;i<16;i++) if(cached[i].h==h) return cached[i].code;
    const UINT scans[]={0x10,0x1e,0x22};
    int ar=0,en=0;
    for(unsigned int i=0;i<3;i++){
        wchar_t buf[8]={0};
        if(key_text(h,scans[i],false,buf)<=0) continue;
        if(buf[0]>=0x621 && buf[0]<=0x64a) ++ar;
        else if((buf[0]>=L'a' && buf[0]<=L'z') || (buf[0]>=L'A' && buf[0]<=L'Z')) ++en;
    }
    int code=ar>=2?1:(en>=2?9:declared);
    unsigned int slot=next++%16;cached[slot].h=h;cached[slot].code=code;
    return code;
}
static bool language(HKL h,int code) { return layout_language(h)==code; }
static bool target_now(Target *t) {
    t->top=GetForegroundWindow(); if(!t->top) return false;
    DWORD tid=GetWindowThreadProcessId(t->top,NULL);
    GUITHREADINFO info={.cbSize=sizeof(info)};
    if(!tid || !GetGUIThreadInfo(tid,&info) || !info.hwndFocus) return false;
    t->field=info.hwndFocus; t->thread=GetWindowThreadProcessId(t->field,NULL);
    if(!t->thread) return false;
    t->layout=GetKeyboardLayout(t->thread); return t->layout!=NULL;
}
static bool same_target(const Target *a,const Target *b) {
    return a->top==b->top && a->field==b->field && a->thread==b->thread;
}
static bool still_focused(const Target *t,bool match_layout) {
    Target now={0};
    return target_now(&now) && same_target(t,&now) && (!match_layout || t->layout==now.layout);
}
static bool same_element(IUIAutomationElement *a,IUIAutomationElement *b) {
    BOOL equal=FALSE; return a && b && SUCCEEDED(automation->lpVtbl->CompareElements(automation,a,b,&equal)) && equal;
}
static bool same_range(IUIAutomationTextRange *a,IUIAutomationTextRange *b) {
    int start=1,end=1;
    return a && b &&
        SUCCEEDED(a->lpVtbl->CompareEndpoints(a,TextPatternRangeEndpoint_Start,b,TextPatternRangeEndpoint_Start,&start)) && !start &&
        SUCCEEDED(a->lpVtbl->CompareEndpoints(a,TextPatternRangeEndpoint_End,b,TextPatternRangeEndpoint_End,&end)) && !end;
}
static int prop(IUIAutomationElement *e,int id,bool explicit_value) {
    VARIANT v={0};
    HRESULT hr=explicit_value ? e->lpVtbl->GetCurrentPropertyValueEx(e,id,TRUE,&v) :
                                e->lpVtbl->GetCurrentPropertyValue(e,id,&v);
    int result=-1;
    if(SUCCEEDED(hr)){
        if(V_VT(&v)==VT_I4) result=V_I4(&v);
        else if(V_VT(&v)==VT_BOOL) result=V_BOOL(&v)!=0;
    }
    VariantClear(&v); return result;
}
static bool starts_with(const wchar_t *text,const wchar_t *prefix) {
    for(;*prefix;prefix++,text++) {
        wchar_t c=*text;
        if(c>=L'A' && c<=L'Z') c+=L'a'-L'A';
        if(c!=*prefix) return false;
    }
    return true;
}
static bool standard_edit(HWND hwnd) {
    wchar_t name[128]={0};
    if(GetClassNameW(hwnd,name,128)<=0) return false;
    return (lf_len(name)==4 && starts_with(name,L"edit")) ||
           starts_with(name,L"richedit") || starts_with(name,L"windowsforms10.edit.") ||
           starts_with(name,L"windowsforms10.richedit");
}
static bool plain_protected(HWND h) {
    if(!standard_edit(h)) return false;
    if(GetWindowLongPtrW(h,GWL_STYLE)&(ES_PASSWORD|ES_READONLY)) return true;
    uintptr_t mask=0;
    return !SendMessageTimeoutW(h,EM_GETPASSWORDCHAR,0,0,SMTO_ABORTIFHUNG,250,&mask) || mask!=0;
}
static void free_proposal(Proposal *p) {
    RELEASE(p->value); RELEASE(p->span); RELEASE(p->caret); RELEASE(p->element); RELEASE(p->focus_leaf); memset(p,0,sizeof(*p));
}
static void clear_current(void) {
    if(current.after[0]) { free_proposal(&current); lf_hint(NULL); }
    hint_visible=false;
}
static IUIAutomationTextRange *selection(IUIAutomationElement *e) {
    IUIAutomationTextPattern *pat=NULL; IUIAutomationTextRangeArray *a=NULL;
    IUIAutomationTextRange *r=NULL; int n=-1;
    if(SUCCEEDED(e->lpVtbl->GetCurrentPatternAs(e,UIA_TextPatternId,&text_iid,(void**)&pat)) && pat &&
       SUCCEEDED(pat->lpVtbl->GetSelection(pat,&a)) && a && SUCCEEDED(a->lpVtbl->get_Length(a,&n)) && n==1)
        a->lpVtbl->GetElement(a,0,&r);
    if(!r && n<=1) {
        IUIAutomationTextPattern2 *advanced=NULL; BOOL active=FALSE;
        if(SUCCEEDED(e->lpVtbl->GetCurrentPatternAs(e,UIA_TextPattern2Id,&text2_iid,(void**)&advanced)) && advanced) {
            HRESULT hr=advanced->lpVtbl->GetCaretRange(advanced,&active,&r);
            if(FAILED(hr) || !active) RELEASE(r);
            RELEASE(advanced);
        }
    }
    RELEASE(a); RELEASE(pat); return r;
}
static bool editable(IUIAutomationElement *el,IUIAutomationTextRange *caret,int type) {
    int value=prop(el,UIA_ValueIsReadOnlyPropertyId,true);
    if(value==1) return false;
    VARIANT attr={0}; int read_only=-1;
    if(SUCCEEDED(caret->lpVtbl->GetAttributeValue(caret,UIA_IsReadOnlyAttributeId,&attr)) && V_VT(&attr)==VT_BOOL)
        read_only=V_BOOL(&attr)!=0;
    VariantClear(&attr);
    if(read_only==1) return false;
    return type==UIA_EditControlTypeId || value==0 || read_only==0;
}
static bool text_of(IUIAutomationTextRange *r,wchar_t *dst,int cap) {
    BSTR s=NULL;
    /* Ask for one extra character so an oversized range can never look exact. */
    if(FAILED(r->lpVtbl->GetText(r,cap,&s))) return false;
    UINT n=s ? SysStringLen(s):0; bool ok=n<(UINT)cap;
    if(ok && n) memcpy(dst,s,n*sizeof(*dst));
    if(ok) dst[n]=0;
    SysFreeString(s); return ok;
}
static bool empty_range(IUIAutomationTextRange *r,bool *empty) {
    int diff=0;
    if(FAILED(r->lpVtbl->CompareEndpoints(r,TextPatternRangeEndpoint_Start,r,TextPatternRangeEndpoint_End,&diff))) return false;
    *empty=(diff==0); return true;
}
static bool boundary_at_caret(IUIAutomationTextRange *r,bool *appendable) {
    IUIAutomationTextRange *right=NULL; int moved=0; wchar_t ch[8]={0};
    if(FAILED(r->lpVtbl->Clone(r,&right)) || !right) return false;
    bool ok=SUCCEEDED(right->lpVtbl->MoveEndpointByUnit(right,TextPatternRangeEndpoint_End,TextUnit_Character,1,&moved)) &&
            (!moved || (text_of(right,ch,8) && lf_boundary(ch[0])));
    *appendable=ok && (!moved || !ch[0] || ch[0]==L'\r' || ch[0]==L'\n');
    RELEASE(right); return ok;
}
static HKL installed(int code,HKL preferred) {
    HKL list[128], first=NULL, us=NULL; int n=GetKeyboardLayoutList(128,list);
    for(int i=0;i<n;i++) if(language(list[i],code)){
        if(list[i]==preferred) return preferred;
        if(!first) first=list[i];
        if(((uintptr_t)list[i]&0xffff)==0x0409) us=list[i];
    }
    return us?us:first;
}
static int key_text(HKL h,UINT scan,bool shift,wchar_t *out) {
    BYTE state[256]={0}; if(shift) state[VK_SHIFT]=0x80;
    UINT vk=MapVirtualKeyExW(scan,MAPVK_VSC_TO_VK_EX,h);
    if(!vk) return 0;
    return ToUnicodeEx(vk,scan,state,out,8,4,h);
}
static void map_for(HKL ar,HKL en) {
    if(ar==map_ar && en==map_en) return;
    map_ar=ar; map_en=en; map.count=0;
    for(int shifted=0;shifted<2;shifted++){
        for(UINT scan=2;scan<=0x56;scan++){
            bool printable=(scan<=0x0d || (scan>=0x10 && scan<=0x1b) || (scan>=0x1e && scan<=0x29) ||
                            (scan>=0x2b && scan<=0x35) || scan==0x56);
            if(!printable) continue;
            wchar_t from[8]={0},to[8]={0};
            int n=key_text(ar,scan,shifted,from), m=key_text(en,scan,shifted,to);
            if(n>0 && m==1) lf_add_key(&map,from,n,to[0]);
        }
    }
}
/* Standard Win32 EDITs may not expose TextPattern. Their documented edit
   messages let us range-check and replace text in the specific target hwnd. */
enum { LINE_CAP=LF_LIMIT+LF_CONTEXT+4 };
typedef struct { DWORD a,b,base; bool soft_wrap; wchar_t line[LINE_CAP+1]; } EditLine;
static bool edit_msg(HWND h,UINT msg,WPARAM w,LPARAM l,uintptr_t *ret) {
    return SendMessageTimeoutW(h,msg,w,l,SMTO_ABORTIFHUNG,350,ret)!=0;
}
static bool edit_line(HWND field,EditLine *s,DWORD history) {
    uintptr_t first=0,last=0,base=0,ignored=0;
    s->a=s->b=UINT32_MAX;
    if(plain_protected(field) || !edit_msg(field,EM_GETSEL,(WPARAM)&s->a,(LPARAM)&s->b,&ignored) ||
       s->a>s->b || s->b>INT32_MAX || !edit_msg(field,EM_LINEFROMCHAR,s->a,0,&first) ||
       !edit_msg(field,EM_LINEFROMCHAR,s->b,0,&last) || last<first ||
       !edit_msg(field,EM_LINEINDEX,first,0,&base) || base>s->a || s->b-base+1>LINE_CAP) return false;

    /* EM_GETLINE counts visual rows. Reassemble soft-wrapped rows so one
       click covers the entire phrase, while a real newline starts a new one. */
    s->soft_wrap=false;
    while(first>0) {
        uintptr_t previous=0,length=0;
        if(!edit_msg(field,EM_LINEINDEX,first-1,0,&previous) || previous>=base ||
           !edit_msg(field,EM_LINELENGTH,previous,0,&length)) return false;
        if(previous+length<base) break;
        if(previous+length!=base) return false;
        if(s->b-base>=history || s->b-previous+1>LINE_CAP) {s->soft_wrap=true;break;}
        --first;base=previous;
    }
    s->base=(DWORD)base;
    DWORD used=0,limit=(DWORD)(s->b-base+1);
    if(last-first>LINE_CAP) return false;
    for(uintptr_t row=first;row<=last;row++) {
        uintptr_t start=0,count=0;
        if(!edit_msg(field,EM_LINEINDEX,row,0,&start) || start!=base+used || used>=limit) return false;
        s->line[used]=(wchar_t)(limit-used);
        if(!edit_msg(field,EM_GETLINE,row,(LPARAM)(s->line+used),&count) || count>limit-used) return false;
        used+=(DWORD)count;
    }
    if(used<s->b-base) return false;
    s->line[used]=0;
    return true;
}
static bool propose_native(Proposal *p) {
    EditLine line;
    if(!edit_line(p->target.field,&line,LF_CONTEXT) || line.a!=line.b) return false;
    int end=(int)(line.b-line.base);
    if(!lf_boundary(line.line[end])) return false;
    p->appendable=!line.line[end];
    int left=end>LF_CONTEXT?end-LF_CONTEXT:0;
    line.line[end]=0;
    Suggestion result={0};
    if(!lf_suggest(&map,line.line+left,p->direction,left>0 || line.soft_wrap,&result) ||
       !still_focused(&p->target,true)) return false;
    lf_copy(p->before,LF_TEXT,line.line+left+result.start);
    lf_copy(p->after,LF_TEXT,result.result);
    p->native=true;
    p->sel_a=line.a;
    p->sel_b=line.b;
    p->native_start=line.base+(DWORD)(left+result.start);
    return true;
}
static bool native_selected(Proposal *p) {
    EditLine s;
    if(!still_focused(&p->target,true) || !edit_line(p->target.field,&s,LF_CONTEXT) || s.a!=p->native_start || s.b!=p->sel_b) return false;
    s.line[s.b-s.base]=0;
    return lf_equal(s.line+s.a-s.base,p->before) && still_focused(&p->target,true);
}
static bool native_set(Proposal *p,DWORD a,DWORD b) {
    uintptr_t ignore=0;return edit_msg(p->target.field,EM_SETSEL,(WPARAM)a,(LPARAM)b,&ignore);
}
static bool native_done(Proposal *p) {
    EditLine s; size_t n=lf_len(p->after);
    if(!still_focused(&p->target,false) || !edit_line(p->target.field,&s,(DWORD)n) ||
       s.a!=s.b || s.a!=p->native_start+n || p->native_start<s.base) return false;
    s.line[s.b-s.base]=0;return lf_equal(s.line+p->native_start-s.base,p->after);
}

static bool focus_belongs(Proposal *p,IUIAutomationElement *focused) {
    if(same_element(focused,p->element)) return true;
    return p->focus_leaf && same_element(focused,p->focus_leaf);
}
static bool value_text(IUIAutomationValuePattern *value,wchar_t *out) {
    BOOL read_only=TRUE;
    BSTR text=NULL;
    if(FAILED(value->lpVtbl->get_CurrentIsReadOnly(value,&read_only)) || read_only ||
       FAILED(value->lpVtbl->get_CurrentValue(value,&text))) return false;
    UINT count=text?SysStringLen(text):0;
    bool ok=count<LF_TEXT;
    if(ok) lf_copy(out,LF_TEXT,text?text:L"");
    SysFreeString(text);
    return ok;
}
static bool value_editor(Proposal *p,int type) {
    /* ValuePattern is a whole-value API. Use it only for ordinary text inputs,
       whose complete bounded value can be checked again before replacement. */
    if(type!=UIA_EditControlTypeId && type!=UIA_ComboBoxControlTypeId) return false;
    return SUCCEEDED(p->element->lpVtbl->GetCurrentPatternAs(p->element,UIA_ValuePatternId,
                       &value_iid,(void**)&p->value)) && p->value &&
           value_text(p->value,p->full_before);
}
static bool focused_editor(Proposal *p) {
    if(plain_protected(p->target.field) || FAILED(automation->lpVtbl->GetFocusedElement(automation,&p->element)) || !p->element) return false;
    /* Some chat editors focus a child span but expose TextPattern on the
       enclosing textbox. Hold the leaf identity for revalidation after a click. */
    IUIAutomationTreeWalker *walker=NULL;
    bool ok=false;
    for(int depth=0;depth<4;depth++) {
        if(prop(p->element,UIA_IsPasswordPropertyId,false)!=0 || prop(p->element,UIA_IsEnabledPropertyId,false)!=1) break;
        int type=prop(p->element,UIA_ControlTypePropertyId,false);
        if(type!=UIA_EditControlTypeId && type!=UIA_DocumentControlTypeId &&
           type!=UIA_GroupControlTypeId && type!=UIA_CustomControlTypeId &&
           type!=UIA_ComboBoxControlTypeId && type!=UIA_PaneControlTypeId &&
           type!=UIA_TextControlTypeId) break;
        p->caret=selection(p->element);
        if(p->caret) { ok=editable(p->element,p->caret,type);break; }
        if(value_editor(p,type)) {ok=true;break;}
        RELEASE(p->value);
        if(type==UIA_EditControlTypeId || type==UIA_DocumentControlTypeId || depth==3) break;
        if(!walker && (FAILED(automation->lpVtbl->get_ControlViewWalker(automation,&walker)) || !walker)) break;
        IUIAutomationElement *parent=NULL;
        if(FAILED(walker->lpVtbl->GetParentElement(walker,p->element,&parent)) || !parent) break;
        if(!p->focus_leaf) p->focus_leaf=p->element; else RELEASE(p->element);
        p->element=parent;
    }
    RELEASE(walker);
    return ok;
}
static bool propose_value(Proposal *p) {
    Suggestion result={0};
    size_t length=lf_len(p->full_before);
    if(!length || length>LF_CONTEXT ||
       !lf_suggest(&map,p->full_before,p->direction,false,&result)) return false;
    size_t replacement=lf_len(result.result);
    if((size_t)result.start+replacement>=LF_TEXT) return false;
    lf_copy(p->before,LF_TEXT,p->full_before+result.start);
    lf_copy(p->after,LF_TEXT,result.result);
    memcpy(p->full_after,p->full_before,(size_t)result.start*sizeof(wchar_t));
    lf_copy(p->full_after+result.start,LF_TEXT-result.start,result.result);
    p->native_start=(DWORD)result.start;
    return still_focused(&p->target,true);
}
static IUIAutomationTextRange *tail_range(IUIAutomationTextRange *prefix,IUIAutomationTextRange *caret,const wchar_t *raw) {
    /* Moving directly is supported by some editors that omit FindText. A
       provider can count ligatures as one unit; only accept an exact match. */
    IUIAutomationTextRange *direct=NULL;
    if(SUCCEEDED(caret->lpVtbl->Clone(caret,&direct)) && direct) {
        int moved=0; wchar_t actual[LF_TEXT];
        if(SUCCEEDED(direct->lpVtbl->MoveEndpointByUnit(direct,TextPatternRangeEndpoint_Start,
                 TextUnit_Character,-(int)lf_len(raw),&moved)) &&
           text_of(direct,actual,LF_TEXT) && lf_equal(actual,raw)) return direct;
        RELEASE(direct);
    }
    BSTR needle=SysAllocString(raw); if(!needle) return NULL;
    IUIAutomationTextRange *r=NULL;
    HRESULT hr=prefix->lpVtbl->FindText(prefix,needle,TRUE,FALSE,&r); SysFreeString(needle);
    if(FAILED(hr) || !r) return NULL;
    int diff=1; wchar_t actual[LF_TEXT];
    if(FAILED(r->lpVtbl->CompareEndpoints(r,TextPatternRangeEndpoint_End,caret,TextPatternRangeEndpoint_End,&diff)) ||
       diff!=0 || !text_of(r,actual,LF_TEXT) || !lf_equal(actual,raw)) RELEASE(r);
    return r;
}
static bool propose(Proposal *p) {
    if(!target_now(&p->target)) return false;
    HKL active=p->target.layout, ar, en;
    if(language(active,9)) {
        p->direction=TO_ARABIC;
        last_en=en=active;
        ar=installed(1,last_ar);
        p->destination=ar;
    } else if(language(active,1)) {
        p->direction=TO_ENGLISH;
        last_ar=ar=active;
        en=installed(9,last_en);
        p->destination=en;
    } else return false;
    if(!ar || !en) return false;
    map_for(ar,en);
    if(standard_edit(p->target.field) && IsWindowUnicode(p->target.field) && propose_native(p)) return true;
    if(!automation || !focused_editor(p)) return false;
    if(p->value) return propose_value(p);
    bool empty=false;
    if(!empty_range(p->caret,&empty) || !empty || !boundary_at_caret(p->caret,&p->appendable)) return false;
    IUIAutomationTextRange *prefix=NULL;
    if(FAILED(p->caret->lpVtbl->Clone(p->caret,&prefix)) || !prefix) return false;
    wchar_t text[LF_TEXT];int moved=0;
    Suggestion result={0};
    bool ok=SUCCEEDED(prefix->lpVtbl->MoveEndpointByUnit(prefix,TextPatternRangeEndpoint_Start,
                      TextUnit_Character,-LF_CONTEXT,&moved)) &&
            text_of(prefix,text,LF_TEXT) && lf_suggest(&map,text,p->direction,moved==-LF_CONTEXT,&result);
    if(ok) {
        lf_copy(p->before,LF_TEXT,text+result.start);
        lf_copy(p->after,LF_TEXT,result.result);
        p->span=tail_range(prefix,p->caret,p->before);
    }
    RELEASE(prefix);
    return p->span && still_focused(&p->target,true);
}
/* Ask for the final glyph rather than the whole line. Degenerate UIA ranges
   commonly have no rectangle, and a wrapped message can occupy several lines. */
static bool glyph_rect(Proposal *p,RECT *out) {
    IUIAutomationTextRange *glyph=NULL;
    if(!p->caret || FAILED(p->caret->lpVtbl->Clone(p->caret,&glyph)) || !glyph) return false;
    int moved=0;SAFEARRAY *rects=NULL;
    bool ok=SUCCEEDED(glyph->lpVtbl->MoveEndpointByUnit(glyph,TextPatternRangeEndpoint_Start,
                      TextUnit_Character,-1,&moved)) && moved!=0 &&
            SUCCEEDED(glyph->lpVtbl->GetBoundingRectangles(glyph,&rects)) && rects;
    RELEASE(glyph);
    LONG lo=0,hi=-1;
    if(ok) ok=SUCCEEDED(SafeArrayGetLBound(rects,1,&lo)) && SUCCEEDED(SafeArrayGetUBound(rects,1,&hi)) && hi-lo>=3;
    double r[4]={0};
    for(int k=0;ok && k<4;k++){LONG index=hi-3+k;ok=SUCCEEDED(SafeArrayGetElement(rects,&index,r+k));}
    if(rects) SafeArrayDestroy(rects);
    if(!ok || !(r[3]>0 && r[3]<1000 && r[2]>=0 && r[2]<1000)) return false;
    LONG x=(LONG)(r[0]+(p->direction==TO_ARABIC?r[2]:0));
    *out=(RECT){x,(LONG)r[1],x+1,(LONG)(r[1]+r[3])};
    return true;
}
static bool accessible_caret(HWND hwnd,RECT *out) {
    static const GUID accessible_iid={0x618736e0,0x3c3d,0x11cf,{0x81,0x0c,0x00,0xaa,0x00,0x38,0x9b,0x71}};
    IAccessible *caret=NULL;
    if(FAILED(AccessibleObjectFromWindow(hwnd,(DWORD)OBJID_CARET,&accessible_iid,(void**)&caret)) || !caret) return false;
    VARIANT self={0};V_VT(&self)=VT_I4;V_I4(&self)=CHILDID_SELF;
    LONG x=0,y=0,w=0,h=0;
    HRESULT hr=caret->lpVtbl->accLocation(caret,&x,&y,&w,&h,self);
    RELEASE(caret);
    if(FAILED(hr) || h<1 || h>600 || w<0 || w>100) return false;
    *out=(RECT){x,y,x+(w?w:1),y+h};
    return true;
}
static bool hint_anchor(Proposal *p,RECT *out) {
    if(glyph_rect(p,out)) return true;
    GUITHREADINFO g={.cbSize=sizeof(g)};
    if(GetGUIThreadInfo(p->target.thread,&g) && g.hwndCaret && g.rcCaret.bottom>g.rcCaret.top) {
        POINT top={g.rcCaret.left,g.rcCaret.top},bottom={g.rcCaret.right,g.rcCaret.bottom};
        if(ClientToScreen(g.hwndCaret,&top) && ClientToScreen(g.hwndCaret,&bottom)) {
            *out=(RECT){top.x,top.y,bottom.x,bottom.y};return true;
        }
    }
    if(accessible_caret(p->target.field,out)) return true;
    if(p->target.top!=p->target.field && accessible_caret(p->target.top,out)) return true;
    /* WinUI/WebView editors can expose valid text with no caret rectangle.
       Keep the action attached to the focused input's visible lower edge. */
    VARIANT bounds={0};
    bool ok=false;
    if(p->element && SUCCEEDED(p->element->lpVtbl->GetCurrentPropertyValue(p->element,
                         UIA_BoundingRectanglePropertyId,&bounds)) &&
       V_VT(&bounds)==(VT_ARRAY|VT_R8) && V_ARRAY(&bounds)) {
        double values[4]={0};LONG first=0,last=-1;
        SAFEARRAY *array=V_ARRAY(&bounds);
        ok=SUCCEEDED(SafeArrayGetLBound(array,1,&first)) &&
           SUCCEEDED(SafeArrayGetUBound(array,1,&last)) && last-first==3;
        for(LONG i=0;i<4 && ok;i++) {
            LONG index=first+i;
            ok=SUCCEEDED(SafeArrayGetElement(array,&index,&values[i]));
        }
        if(ok) {
            double x=values[0],y=values[1],width=values[2],height=values[3];
            ok=x>-100000 && x<100000 && y>-100000 && y<100000 &&
               width>=20 && width<=5000 && height>=10 && height<=800;
            if(ok) {
                LONG edge=(LONG)(p->direction==TO_ARABIC?x+width-45:x+45);
                *out=(RECT){edge,(LONG)y,edge+1,(LONG)(y+height)};
            }
        }
    }
    VariantClear(&bounds);
    return ok;
}
static bool same_run(Proposal *a,Proposal *b) {
    if(!a->after[0] || !b->after[0] || a->native!=b->native || !same_target(&a->target,&b->target) ||
       a->target.layout!=b->target.layout || a->destination!=b->destination) return false;
    if((a->value!=NULL)!=(b->value!=NULL)) return false;
    if(a->native) return a->native_start==b->native_start;
    if(a->value) return same_element(a->element,b->element) && a->native_start==b->native_start &&
        ((!a->focus_leaf && !b->focus_leaf) || same_element(a->focus_leaf,b->focus_leaf)) &&
        lf_equal(a->full_before,b->full_before);
    int cmp=1;
    return same_element(a->element,b->element) &&
           ((!a->focus_leaf && !b->focus_leaf) || same_element(a->focus_leaf,b->focus_leaf)) &&
           SUCCEEDED(a->span->lpVtbl->CompareEndpoints(a->span,TextPatternRangeEndpoint_Start,b->span,
                     TextPatternRangeEndpoint_Start,&cmp)) && !cmp;
}
static bool current_or_extended(Proposal *a,Proposal *b) {
    if(!same_run(a,b)) return false;
    if(a->value) return lf_equal(a->full_after,b->full_after);
    size_t old=lf_len(a->before),fresh=lf_len(b->before);
    if(fresh<old || memcmp(a->before,b->before,old*sizeof(wchar_t))) return false;
    /* If text already followed the old caret, moving through it is not new
       typing. Accept a last-moment extension only at the same line end. */
    if(fresh>old) return a->appendable && b->appendable;
    return a->native?a->sel_b==b->sel_b:(same_range(a->caret,b->caret) && same_range(a->span,b->span));
}
static void publish(Proposal *p) {
    bool continuation=current_or_extended(&current,p);
    bool same_text=continuation && lf_equal(current.after,p->after);
    if(!continuation) serial=serial==0x7fffffff?1:serial+1;
    free_proposal(&current);
    current=*p;memset(p,0,sizeof(*p));
    RECT rect={0};
    if(!hint_anchor(&current,&rect)) {
        if(hint_visible) lf_hint(NULL);
        hint_visible=false;return;
    }
    if(hint_visible && same_text && !memcmp(&rect,&visible_caret,sizeof(rect))) return;
    Hint hint={.id=serial,.owner=current.target.top,.caret=rect,.direction=current.direction};
    lf_copy(hint.text,LF_TEXT,current.after);lf_hint(&hint);
    visible_caret=rect;hint_visible=true;
}
static bool released(void) {
    const int keys[]={VK_CONTROL,VK_MENU,VK_SHIFT,VK_LWIN,VK_RWIN,VK_SPACE,0x01};
    for(int i=0;i<80;i++){
        bool down=false;
        for(unsigned k=0;k<sizeof(keys)/sizeof(*keys);k++) if(GetAsyncKeyState(keys[k])&0x8000) down=true;
        if(!down) return true;
        Sleep(12);
    } return false;
}
static bool selected_exact(Proposal *p,bool match_layout) {
    IUIAutomationElement *el=NULL;
    if(!still_focused(&p->target,match_layout) || plain_protected(p->target.field) ||
       FAILED(automation->lpVtbl->GetFocusedElement(automation,&el)) || !el) return false;
    bool ok=focus_belongs(p,el) && prop(el,UIA_IsPasswordPropertyId,false)==0 &&
            (!p->focus_leaf || prop(p->element,UIA_IsPasswordPropertyId,false)==0);
    IUIAutomationTextRange *r=ok?selection(p->element):NULL;
    wchar_t selected[LF_TEXT];
    ok=r && same_range(r,p->span) && text_of(r,selected,LF_TEXT) && lf_equal(selected,p->before);
    RELEASE(r); RELEASE(el); return ok && still_focused(&p->target,match_layout);
}
static bool insert(Proposal *p) {
    if(standard_edit(p->target.field) && IsWindowUnicode(p->target.field)){
        uintptr_t unused=0;
        return SendMessageTimeoutW(p->target.field,EM_REPLACESEL,TRUE,(LPARAM)p->after,SMTO_ABORTIFHUNG,500,&unused)!=0;
    }
    const int len=(int)lf_len(p->after);
    for(int i=0;i<len;++i) if(p->after[i]<32 || p->after[i]==127) return false;
    INPUT *keys=calloc((size_t)len*2,sizeof(*keys)); if(!keys) return false;
    for(int i=0;i<len;i++){
        keys[2*i].type=INPUT_KEYBOARD; keys[2*i].ki.wScan=(WORD)p->after[i];
        keys[2*i].ki.dwFlags=KEYEVENTF_UNICODE;
        keys[2*i+1]=keys[2*i]; keys[2*i+1].ki.dwFlags|=KEYEVENTF_KEYUP;
    }
    bool ok=still_focused(&p->target,true) && SendInput((UINT)len*2,keys,sizeof(*keys))==(UINT)len*2;
    free(keys); return ok;
}
static bool verified_result(Proposal *p) {
    /* An application may queue input, normalize a newline, or capitalize a sentence. */
    for(int i=0;i<7;i++){
        if(i) Sleep(40);
        if(!still_focused(&p->target,false)) return false;
        IUIAutomationElement *el=NULL;
        if(FAILED(automation->lpVtbl->GetFocusedElement(automation,&el)) || !el) return false;
        bool same=focus_belongs(p,el) && prop(el,UIA_IsPasswordPropertyId,false)==0 &&
                  (!p->focus_leaf || prop(p->element,UIA_IsPasswordPropertyId,false)==0);
        IUIAutomationTextRange *r=same?selection(p->element):NULL;
        RELEASE(el); if(!r) return false;
        bool empty=false, ok=false; int moved=0;
        if(empty_range(r,&empty) && empty &&
           SUCCEEDED(r->lpVtbl->MoveEndpointByUnit(r,TextPatternRangeEndpoint_Start,TextUnit_Character,-(int)lf_len(p->after)-2,&moved))){
            wchar_t actual[LF_TEXT+8];
            if(text_of(r,actual,LF_TEXT+8)) {
                int a=(int)lf_len(actual)-1,b=(int)lf_len(p->after)-1;
                while(a>=0 && b>=0) {
                    wchar_t x=actual[a--],y=p->after[b--];
                    if(x==L'\n' && a>=0 && actual[a]==L'\r') --a;
                    if(y==L'\n' && b>=0 && p->after[b]==L'\r') --b;
                    if(x==L'\r') x=L'\n';
                    if(y==L'\r') y=L'\n';
                    if(x==0xa0 || x==0x202f) x=L' ';
                    if(y==0xa0 || y==0x202f) y=L' ';
                    if(x>=L'A' && x<=L'Z') x+=32;
                    if(y>=L'A' && y<=L'Z') y+=32;
                    if(x!=y) { b=0; break; }
                }
                ok=b<0;
            }
        }
        RELEASE(r); if(ok) return true;
    }
    return false;
}
static void switch_layout(Proposal *p) {
    Target t;
    if(!target_now(&t) || !same_target(&t,&p->target) || t.layout==p->destination) return;
    if(t.layout!=p->target.layout) return;
    if(!p->native) {
        IUIAutomationElement *focused=NULL;
        if(FAILED(automation->lpVtbl->GetFocusedElement(automation,&focused)) || !focused) return;
        bool same=focus_belongs(p,focused);
        RELEASE(focused);
        if(!same) return;
    }
    HWND destinations[]={t.field,t.top};
    for(int attempt=0;attempt<2;attempt++){
        if(attempt && destinations[0]==destinations[1]) break;
        if(!still_focused(&p->target,true)) return;
        PostMessageW(destinations[attempt],WM_INPUTLANGCHANGEREQUEST,0,(LPARAM)p->destination);
        for(int i=0;i<5;i++){
            Sleep(40); if(!target_now(&t) || !same_target(&t,&p->target)) return;
            if(t.layout==p->destination) return;
        }
    }
    lf_status(lf_text(L"اتصلّح النص. التطبيق لم يقبل تغيير لغة الكتابة.",L"Text corrected. The app did not accept the keyboard layout change."));
}
static bool value_still_matches(Proposal *p,const wchar_t *expected) {
    IUIAutomationElement *focused=NULL;
    if(!still_focused(&p->target,true) ||
       FAILED(automation->lpVtbl->GetFocusedElement(automation,&focused)) || !focused) return false;
    bool ok=focus_belongs(p,focused) && prop(focused,UIA_IsPasswordPropertyId,false)==0 &&
            prop(p->element,UIA_IsPasswordPropertyId,false)==0;
    RELEASE(focused);
    wchar_t actual[LF_TEXT];
    return ok && value_text(p->value,actual) && lf_equal(actual,expected) && still_focused(&p->target,true);
}
static bool wait_selected(Proposal *p) {
    for(int attempt=0;attempt<8;attempt++) {
        if(!still_focused(&p->target,true)) return false;
        if(p->native?native_selected(p):selected_exact(p,true)) return true;
        Sleep(25);
    }
    return false;
}
static void apply_proposal(Proposal *fresh) {
    bool selected=false;
    if(!released()) {lf_status(lf_text(L"ارفع إيدك عن زر الماوس واضغط الأيقونة مرة تانية.",L"Release the mouse button and click the badge again."));return;}
    if(!propose(fresh) || !current_or_extended(&current,fresh)) {
        lf_status(lf_text(L"اتغيّر النص أو مكان الكتابة. انتظر ظهور الاقتراح الجديد واضغطه.",L"The text or typing position changed. Wait for a fresh suggestion and click it."));return;
    }
    if(fresh->value) {
        if(!value_still_matches(fresh,fresh->full_before)) return;
        if(FAILED(fresh->value->lpVtbl->SetValue(fresh->value,fresh->full_after))) {
            lf_status(lf_text(L"خانة الكتابة رفضت التصحيح.",L"The text field rejected the correction."));return;
        }
        for(int attempt=0;attempt<8;attempt++) {
            if(attempt) Sleep(25);
            if(!still_focused(&fresh->target,true)) return;
            if(value_still_matches(fresh,fresh->full_after)) {switch_layout(fresh);return;}
        }
        lf_status(lf_text(L"تعذّر تأكيد النص بعد التصحيح.",L"Could not verify the corrected text."));return;
    }
    if(fresh->native) {
        if(!native_set(fresh,fresh->native_start,fresh->sel_b)) {
            lf_status(lf_text(L"خانة الكتابة رفضت تحديد النص للتصحيح.",L"The text field rejected selection for correction."));return;
        }
    } else if(FAILED(fresh->span->lpVtbl->Select(fresh->span))) {
        lf_status(lf_text(L"التطبيق رفض تحديد النص للتصحيح.",L"The app rejected selection for correction."));return;
    }
    selected=true;
    /* Modern text providers dispatch Select asynchronously. Poll the exact
       range and focused element before inserting, with a bounded wait. */
    if(!wait_selected(fresh)) {
        lf_status(lf_text(L"التطبيق لم يؤكد تحديد النص. حاول مرة تانية.",L"The app did not confirm the selection. Please try again."));goto done;
    }
    if(!insert(fresh)) {lf_status(lf_text(L"التطبيق لم يقبل استبدال النص.",L"The app did not accept the text replacement."));goto done;}
    selected=false;
    if(fresh->native?native_done(fresh):verified_result(fresh)) switch_layout(fresh);
    else lf_status(lf_text(L"تعذّر تأكيد الاستبدال في التطبيق.",L"Could not verify the replacement in this app."));
done:
    if(selected) {
        if(fresh->native && native_selected(fresh)) native_set(fresh,fresh->sel_a,fresh->sel_b);
        else if(!fresh->native && selected_exact(fresh,true)) fresh->caret->lpVtbl->Select(fresh->caret);
    }
}
static void apply(void) {
    Proposal *fresh=calloc(1,sizeof(*fresh));
    if(!fresh) return;
    apply_proposal(fresh);
    free_proposal(fresh);
    free(fresh);
}

DWORD WINAPI lf_worker(void *unused) {
    (void)unused;
    if(FAILED(CoInitializeEx(NULL,COINIT_MULTITHREADED))) {lf_status(lf_text(L"تعذّر تشغيل خدمة الوصول للنص في ويندوز.",L"Could not start Windows text accessibility."));return 1;}
    if(FAILED(CoCreateInstance(&automation_class,NULL,CLSCTX_INPROC_SERVER,&automation_iid,(void**)&automation)) || !automation){
        lf_status(lf_text(L"خدمة الوصول للنص غير متاحة. الاقتراحات تعمل في خانات ويندوز التقليدية.",L"Text accessibility is unavailable. Suggestions still work in traditional Windows text fields."));
    }
    Proposal *trial=calloc(1,sizeof(*trial));
    if(!trial) { RELEASE(automation);CoUninitialize();return 1; }
    DWORD last_input=0,last_scan=0;
    bool scanned=false;
    for(;;) {
        WaitForSingleObject(worker_event,75);
        LONG cmd=InterlockedExchange(&worker_command,0);
        if(cmd==CMD_STOP) break;
        if(InterlockedCompareExchange(&paused,0,0)) { clear_current();scanned=false;continue; }
        if(cmd>0) {
            if(cmd==serial && current.after[0]) apply();
            else lf_status(lf_text(L"الاقتراح اتحدّث. اضغط الأيقونة الجديدة.",L"The suggestion has changed. Click the new badge."));
            clear_current();scanned=false;continue;
        }
        Target t={0};bool active=target_now(&t);
        if(current.after[0] && (!active || !same_target(&t,&current.target) || t.layout!=current.target.layout))
            clear_current();
        if(hint_visible && lf_pointer_on_hint()) continue;
        if(!active || (!language(t.layout,1) && !language(t.layout,9))) continue;
        if(language(t.layout,1)) last_ar=t.layout; else last_en=t.layout;
        LASTINPUTINFO last={.cbSize=sizeof(last)};
        if(!GetLastInputInfo(&last)) continue;
        DWORD now=GetTickCount();
        if(cmd!=CMD_REFRESH && scanned && now-last_scan<(last.dwTime==last_input?750u:140u)) continue;
        scanned=true;last_scan=now;last_input=last.dwTime;
        if(propose(trial)) publish(trial); else clear_current();
        free_proposal(trial);
    }
    free(trial);clear_current(); RELEASE(automation);CoUninitialize();return 0;
}
