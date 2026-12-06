#include "conversion.h"
#include <string.h>

size_t lf_len(const wchar_t *s) { size_t i=0; while (s[i]) ++i; return i; }
bool lf_equal(const wchar_t *a, const wchar_t *b) {
    while (*a && *a == *b) { ++a; ++b; } return *a == *b;
}
void lf_copy(wchar_t *dest, size_t cap, const wchar_t *src) {
    size_t i=0; if (!cap) return;
    while (i+1<cap && src[i]) { dest[i]=src[i]; ++i; } dest[i]=0;
}
static bool latin(wchar_t c) { return (c>=L'a' && c<=L'z') || (c>=L'A' && c<=L'Z'); }
static bool digit(wchar_t c) { return c>=L'0' && c<=L'9'; }
static bool arabic(wchar_t c) {
    return (c>=0x0600 && c<=0x06ff) || (c>=0xfb50 && c<=0xfdff) || (c>=0xfe70 && c<=0xfeff);
}
bool lf_boundary(wchar_t c) {
    return c==0x60c || c==0x61b || c==0x61f || c==0x61c ||
           (!arabic(c) && !latin(c) && !digit(c) && c!=L'_');
}
static bool gap(wchar_t c) { return c==L' ' || c==0xa0 || c==0x202f || c==0x200e || c==0x200f || c==0x061c; }
static wchar_t fold(wchar_t c) { return c>=L'A' && c<=L'Z' ? c-L'A'+L'a' : c; }
static int ligature(wchar_t c, wchar_t *second) {
    if (c<0xfef5 || c>0xfefc) return 0;
    const wchar_t suffix[4] = { 0x0622, 0x0623, 0x0625, 0x0627 };
    *second=suffix[(c-0xfef5)/2]; return 1;
}
void lf_add_key(KeyMap *map, const wchar_t *from, int len, wchar_t to) {
    if (len<1 || len>3 || to<32 || to>126 || map->count>=LF_MAP_CAP) return;
    KeyPair item={0}; wchar_t last;
    if (len==1 && ligature(from[0],&last)) { item.from[0]=0x0644; item.from[1]=last; item.size=2; }
    else { for (int i=0;i<len;i++) item.from[i]=from[i]; item.size=(unsigned char)len; }
    item.to=to;
    for (int i=0;i<map->count;i++) {
        const KeyPair *v=&map->pairs[i];
        if (v->to==to && v->size==item.size && lf_equal(v->from,item.from)) return;
    }
    int i=map->count++;
    while (i && map->pairs[i-1].size<item.size) { map->pairs[i]=map->pairs[i-1]; --i; }
    map->pairs[i]=item;
}

/* Lowercase English words, plus common Arabic chat words in normalized sort order. */
static const char words[][24]={
#include "words.inc"
};
static const wchar_t *const arabic_words[]={
#include "arabic_words.inc"
};
/* Normalize only for detection. The text inserted into the chat always keeps
   the characters returned by the installed keyboard layouts. */
static wchar_t canonical(wchar_t c) {
    if (c==L'أ' || c==L'إ' || c==L'آ' || c==0x671) return L'ا';
    if (c==L'ى') return L'ي';
    if (c==L'ة') return L'ه';
    return c;
}
static bool ar_letter(wchar_t c) {
    return (c>=0x621 && c<=0x63a) || (c>=0x641 && c<=0x64a) || c==0x671;
}
static int normalize_word(const wchar_t *s, int n, wchar_t *out) {
    int k=0;
    for (int i=0;i<n;i++) {
        wchar_t c=s[i];
        if (c==0x640 || (c>=0x64b && c<=0x65f) || c==0x670) continue;
        if (!ar_letter(c) || k>=64) return 0;
        out[k++]=canonical(c);
    }
    out[k]=0;
    return k;
}
static bool arabic_entry(const wchar_t *s, int n) {
    int lo=0, hi=(int)(sizeof(arabic_words)/sizeof(arabic_words[0]))-1;
    while (lo<=hi) {
        int mid=lo+(hi-lo)/2, i=0;
        const wchar_t *entry=arabic_words[mid];
        while (i<n && entry[i] && s[i]==entry[i]) ++i;
        int diff=(i==n?0:(int)s[i])-(int)entry[i];
        if (!diff) return true;
        if (diff<0) hi=mid-1; else lo=mid+1;
    }
    return false;
}
static bool stem(const wchar_t *s, int n) {
    if (arabic_entry(s,n)) return true;
    static const wchar_t *const ends[]={L"كم",L"هم",L"ها",L"نا",L"ني",L"ين",L"ات",L"ك",L"ه",L"ي"};
    for (unsigned i=0;i<sizeof(ends)/sizeof(ends[0]);i++) {
        int z=(int)lf_len(ends[i]);
        if (n>=z+3 && !memcmp(s+n-z,ends[i],z*sizeof(*s)) && arabic_entry(s,n-z)) return true;
    }
    return false;
}
static bool arabic_known(const wchar_t *s, int n) {
    if (n<1) return false;
    if (stem(s,n)) return true;
    static const wchar_t *const starts[]={L"وال",L"بال",L"فال",L"لل",L"ال",L"و",L"ف",L"ب",L"ه"};
    for (unsigned i=0;i<sizeof(starts)/sizeof(starts[0]);i++) {
        int z=(int)lf_len(starts[i]);
        if (n>=z+3 && !memcmp(s,starts[i],z*sizeof(*s)) && stem(s+z,n-z)) return true;
    }
    return false;
}
static bool protected_arabic(const wchar_t *s, int len) {
    wchar_t normal[65];
    return arabic_known(normal,normalize_word(s,len,normal));
}
static bool known(const char *s) {
    int lo=0, hi=(int)(sizeof(words)/sizeof(*words))-1;
    while (lo<=hi) {
        int mid=lo+(hi-lo)/2, cmp=strcmp(s,words[mid]);
        if(!cmp) return true;
        if(cmp<0) hi=mid-1; else lo=mid+1;
    } return false;
}
static bool word_form(char *s, int n) {
    if (known(s)) return true;
    /* Common English inflections from the included base forms. */
    if(n>=4 && s[n-1]=='s') { s[n-1]=0; if(known(s)) return true; s[n-1]='s'; }
    if(n>=5 && !strcmp(s+n-2,"ed")) {
        s[n-1]=0; if(known(s)) return true;
        s[n-2]=0; if(known(s)) return true;
        if(n>4 && s[n-3]==s[n-4]) { s[n-3]=0; if(known(s)) return true; }
    } else if(n>=6 && !strcmp(s+n-3,"ing")) {
        s[n-3]=0; if(known(s)) return true;
        if(n>5 && s[n-4]==s[n-5]) { s[n-4]=0; if(known(s)) return true; s[n-4]=s[n-5]; }
        s[n-3]='e'; s[n-2]=0; if(known(s)) return true;
    } return false;
}
static int english_score(const wchar_t *s, int n) {
    while(n && (*s==L'"' || *s==L'(' || *s==L'[')) { ++s; --n; }
    while(n && (s[n-1]==L'.' || s[n-1]==L',' || s[n-1]==L'!' || s[n-1]==L'?' ||
                s[n-1]==L':' || s[n-1]==L';' || s[n-1]==L')' || s[n-1]==L']' || s[n-1]==L'"')) --n;
    char word[65];
    if(n<=0 || n>64) return 0;
    for(int i=0;i<n;i++) {
        wchar_t c=s[i];
        if(c==0x2019 || c==0x2018) c=L'\'';
        if(!latin(c) && c!=L'\'' && !digit(c) && c!=L'-') return 0;
        word[i]=(char)fold(c);
    }
    word[n]=0;
    if(n==3 && (!strcmp(word,"yes") || !strcmp(word,"hey") || !strcmp(word,"you") ||
                !strcmp(word,"bye") || !strcmp(word,"fbx") || !strcmp(word,"png") ||
                !strcmp(word,"jpg") || !strcmp(word,"git"))) return 3;
    if(!word_form(word,n)) return 0;
    return n>=4 ? 3 : (n==3 ? 2 : 1);
}
typedef struct {
    const KeyMap *map; const wchar_t *raw; int length, budget, nodes, best;
    wchar_t *out; wchar_t path[129];
} Search;
static void decode(Search *s, int pos, int used) {
    if(s->budget<=0 || --s->nodes<0 || used>=129) return;
    if(pos==s->length) {
        --s->budget; int rank=english_score(s->path,used);
        if(rank>s->best) { s->best=rank; s->path[used]=0; lf_copy(s->out,129,s->path); }
        return;
    }
    wchar_t c=s->raw[pos]; bool found=false;
    /* A shifted Arabic letter key can itself print ASCII punctuation. Prefer its
       physical key mapping; keep the literal ASCII as an additional candidate. */
    bool identity=false;
    for(int i=0;i<s->map->count;i++) {
        const KeyPair *p=&s->map->pairs[i]; int k=0;
        if(c!=p->from[0] || pos+p->size>s->length) continue;
        while(k<p->size && s->raw[pos+k]==p->from[k]) ++k;
        if(k!=p->size) continue;
        if(k==1 && p->to==c) identity=true;
        s->path[used]=p->to; decode(s,pos+k,used+1); found=true;
        if(s->budget<=0) break;
    }
    if(c<128 && !identity && s->budget>0) {
        s->path[used]=c; decode(s,pos+1,used+1); found=true;
    }
    if(!found && c>=0x0660 && c<=0x0669) {
        s->path[used]=L'0'+c-0x0660; decode(s,pos+1,used+1);
    }
}
static int decode_word(const KeyMap *map,const wchar_t *raw,int n,wchar_t *out) {
    if(n<=0 || n>64) return -1;
    bool has_arabic=false; wchar_t clean[129];
    int used=0;
    for(int i=0;i<n;i++){
        wchar_t c=raw[i], second;
        if(arabic(c)) has_arabic=true;
        if(ligature(c,&second)) { clean[used++]=0x0644; clean[used++]=second; }
        else clean[used++]=c;
    }
    if(!has_arabic) return -1;
    int a=0,b=n;
    while(a<b && !arabic(raw[a])) ++a;
    while(b>a && !arabic(raw[b-1])) --b;
    if(protected_arabic(raw+a,b-a)) return -1;
    Search s={.map=map,.raw=clean,.length=used,.budget=32,.nodes=8192,.best=-1,.out=out};
    decode(&s,0,0);
    return s.best;
}
static bool suggest_english(const KeyMap *map,const wchar_t *text,bool clipped,Suggestion *out) {
    int n=(int)lf_len(text);
    if(!n || n>LF_LIMIT) return false;
    wchar_t token[129], result[LF_TEXT]={0};
    bool has_arabic=false;
    for(int i=0;i<n;i++) if(arabic(text[i])) { has_arabic=true; break; }
    if(!has_arabic) return false;
    {
        int at=n, start=n, total=0, strength=0, count=0, joined=0;
        /* Walk backwards only across consecutive confident tokens. Never include
           a legitimate Arabic word or a partial token cut by the context limit. */
        while(at>0 && count<LF_CONTEXT) {
            int sep=at;
            while(at>0 && gap(text[at-1])) --at;
            int end=at;
            while(at>0 && !gap(text[at-1]) && text[at-1]!=L'\t' && text[at-1]!=L'\r' && text[at-1]!=L'\n') --at;
            if(end==at || (clipped && at==0) || end-at>54) break;
            int score=decode_word(map,text+at,end-at,token);
            if(score<=0) break;
            int k=(int)lf_len(token), spaces=sep-end;
            if(total+k+spaces>LF_LIMIT) break;
            memmove(result+k+spaces,result,(total+1)*sizeof(*result));
            memcpy(result,token,k*sizeof(*token)); memcpy(result+k,text+end,spaces*sizeof(*text));
            total+=k+spaces; start=at; ++count;
            if(score>strength) strength=score;
            joined+=score;
        }
        if(!count || (strength<3 && !(count>=2 && joined>=3))) return false;
        out->start=start;
    }
    lf_copy(out->result,LF_TEXT,result);
    return !lf_equal(text+out->start,out->result);
}

static const unsigned char letter_pairs[42][42]={
#include "arabic_pairs.inc"
};

/* A token that already looks like ordinary English, a file or an address is
   a hard boundary. Unknown names may sit between two recognizable Arabic words. */
static bool looks_like_address(const wchar_t *s,int n) {
    int dot=-1;
    for (int i=0;i<n;i++) {
        wchar_t c=s[i];
        if(c==L'@' || c==L'_' || c==L'\\' || (c==L'/' && i+1<n && s[i+1]==L'/')) return true;
        if(c==L'.') dot=i;
    }
    if(dot>0 && n-dot>=3 && n-dot<=6) {
        static const char *const suffix[]={"com","org","net","io","co","dev","ai","me","edu","gov","eg","app","html","exe","pdf","doc","docx","xls","xlsx","zip","txt","png","jpg","jpeg","gif","mp3","mp4","fbx","blend","cs","cpp","js","py"};
        for(unsigned int j=0;j<sizeof(suffix)/sizeof(*suffix);j++){
            int k=dot+1;const char *v=suffix[j];
            while(k<n && *v && fold(s[k])==(wchar_t)*v){ ++k;++v; }
            if(k==n && !*v) return true;
        }
    }
    return false;
}
static bool natural_pairs(const wchar_t *s,int n) {
    int seen=0, common=0;
    if(n<3) return false;
    for(int i=1;i<n;i++) {
        unsigned a=(unsigned)s[i-1]-0x621,b=(unsigned)s[i]-0x621;
        if(a>=42 || b>=42) return false;
        if (i>=2 && s[i]==s[i-1] && s[i]==s[i-2]) return false;
        unsigned rank=letter_pairs[a][b];
        if(rank) ++seen;
        if(rank>=3) ++common;
    }
    return seen*4>=(n-1)*3 && common*2>=n-1;
}
static bool edge_mark(wchar_t c) {
    return c==L'!' || c==L'?' || c==L'.' || c==L',' || c==L':' || c==L';' ||
           c==L'"' || c==L'(' || c==L')' || c==0x60c || c==0x61b || c==0x61f;
}
static bool likely_english_typo(const wchar_t *s,int n) {
    if(n<4 || n>22) return false;
    char word[24];
    bool has_vowel=false;
    for(int i=0;i<n;i++){
        if(!latin(s[i])) return false;
        char c=(char)fold(s[i]); word[i]=c;
        if(c=='a'||c=='e'||c=='i'||c=='o'||c=='u'||c=='y') has_vowel=true;
    }
    if(!has_vowel) return false;
    if(s[0]>='A' && s[0]<='Z') return true;
    word[n]=0;
    /* Catch common doubled-key and transposition typos without changing them. */
    for(int i=0;i<n;i++){
        char saved=word[i];
        memmove(word+i,word+i+1,(size_t)(n-i));
        if(known(word)) return true;
        memmove(word+i+1,word+i,(size_t)(n-i));word[i]=saved;
        if(i+1<n) {
            char other=word[i+1];word[i]=other;word[i+1]=saved;
            if(known(word)) return true;
            word[i]=saved;word[i+1]=other;
        }
    }
    return false;
}
typedef enum { BREAK_RUN=-1, UNKNOWN_WORD, NEUTRAL, POSSIBLE, SHORT_WORD, ARABIC_WORD } Evidence;
static Evidence arabic_token(const KeyMap *map,const wchar_t *s,int n,wchar_t *out,int *length) {
    *length=0;
    if(n>60 || looks_like_address(s,n) || english_score(s,n)>0) return BREAK_RUN;
    if(n==1 && s[0]==L'.') {
        out[0]=L'.';out[1]=0;*length=1;
        return NEUTRAL;
    }
    int letters=0,vowels=0,longest=0,consonants=0,key_marks=0,pos=0;
    bool neutral=true;
    for(int i=0;i<n;i++) {
        wchar_t c=s[i];
        /* Rich editors can substitute a typographic apostrophe after typing. */
        if(c==0x2019 || c==0x2018) c=L'\'';
        if(latin(c)) {
            ++letters; neutral=false;
            wchar_t x=fold(c);
            if(x==L'a'||x==L'e'||x==L'i'||x==L'o'||x==L'u'||x==L'y') { ++vowels; consonants=0; }
            else if(++consonants>longest) longest=consonants;
        } else if(c<128 && !digit(c) && c!=L'!' && c!=L'?') { ++key_marks; neutral=false; }
        if(c<32 || c==127 || arabic(c)) return BREAK_RUN;
        const KeyPair *key=NULL;
        if(c<128) for(int j=0;j<map->count;j++) if(map->pairs[j].to==c){key=&map->pairs[j];break;}
        if(key) { for(int j=0;j<key->size;j++) out[pos++]=key->from[j]; }
        else if(c>=0xD800 || digit(c) || edge_mark(c)) out[pos++]=c;
        else return BREAK_RUN;
    }
    out[pos]=0;*length=pos;
    if(neutral) return NEUTRAL;
    int a=0,b=pos;
    while(a<b && edge_mark(out[a])) ++a;
    while(b>a && edge_mark(out[b-1])) --b;
    wchar_t normal[65];
    int size=normalize_word(out+a,b-a,normal);
    if(!size || !letters) return BREAK_RUN;
    if(arabic_known(normal,size)) return size>=3?ARABIC_WORD:SHORT_WORD;
    /* A final period is also the Arabic zay key. Keep a sentence stop when
       the whole word fails but the word before it is recognized. */
    if(size>=4 && s[n-1]==L'.' && out[pos-1]==L'ز' && arabic_known(normal,size-1)) {
        out[pos-1]=L'.';
        return ARABIC_WORD;
    }
    bool unlikely_english=key_marks>0 || longest>=4 || (letters>=3 && !vowels);
    if(unlikely_english && natural_pairs(normal,size)) {
        if(size>=5 && (key_marks || !vowels)) return ARABIC_WORD;
        return POSSIBLE;
    }
    if(likely_english_typo(s,n)) return BREAK_RUN;
    return UNKNOWN_WORD;
}
static bool suggest_arabic(const KeyMap *map,const wchar_t *text,int n,bool clipped,Suggestion *out) {
    int at=n,written=0,start=n,strong=0,short_words=0,possible=0,unknown_run=0,word_count=0;
    wchar_t token[192],result[LF_TEXT]={0};
    while(at>0) {
        int right=at;
        while(at>0 && gap(text[at-1])) --at;
        int end=at;
        while(at>0 && text[at-1]>=32 && !gap(text[at-1])) --at;
        if(end==at || (!at && clipped)) break;
        int amount=0;
        Evidence rank=arabic_token(map,text+at,end-at,token,&amount);
        if(rank==BREAK_RUN) break;
        int spaces=right-end;
        if(written+spaces+amount>LF_LIMIT) break;
        if(rank==UNKNOWN_WORD) { if(++unknown_run>2) break; }
        else if(rank!=NEUTRAL) unknown_run=0;
        if(rank==ARABIC_WORD) ++strong;
        if(rank==SHORT_WORD) ++short_words;
        if(rank==POSSIBLE) ++possible;
        if(rank!=NEUTRAL) ++word_count;
        memmove(result+amount+spaces,result,(written+1)*sizeof(*result));
        memcpy(result,token,amount*sizeof(*result));
        memcpy(result+amount,text+end,spaces*sizeof(*result));
        written+=amount+spaces;start=at;
    }
    bool confident=strong>0 || (word_count>=2 && short_words+possible>=2);
    if(!confident || start==n) return false;
    out->start=start;lf_copy(out->result,LF_TEXT,result);
    return true;
}
bool lf_suggest(const KeyMap *map,const wchar_t *text,Direction direction,bool clipped,Suggestion *out) {
    int length=(int)lf_len(text);
    if(!length || length>LF_LIMIT) return false;
    if(direction==TO_ARABIC) return suggest_arabic(map,text,length,clipped,out);
    return suggest_english(map,text,clipped,out);
}
