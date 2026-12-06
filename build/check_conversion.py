import ctypes as C,random,string,subprocess,time
from pathlib import Path
subprocess.run(['gcc','-shared','-fPIC','-O2','-fshort-wchar','src/conversion.c','-o','build/conversion.so'],check=True)
u16=C.c_uint16
class Pair(C.Structure):
    _fields_=[('source',u16*4),('n',C.c_uint8),('dest',u16)]
class Map(C.Structure):
    _fields_=[('pairs',Pair*192),('count',C.c_int)]
class Suggestion(C.Structure):
    _fields_=[('start',C.c_int),('result',u16*513)]
def wide(s):
    b=s.encode('utf-16-le')+b'\0\0';return (u16*(len(b)//2)).from_buffer_copy(b)
def text(arr):
    return bytes(arr).decode('utf-16-le', 'surrogatepass').split('\0')[0]
lib=C.CDLL(str(Path('build/conversion.so').resolve()))
lib.lf_add_key.argtypes=[C.POINTER(Map),C.POINTER(u16),C.c_int,u16]
lib.lf_suggest.argtypes=[C.POINTER(Map),C.POINTER(u16),C.c_int,C.c_bool,C.POINTER(Suggestion)];lib.lf_suggest.restype=C.c_bool
kb=Map();captions={}
def row(keys,src):
    assert len(keys)==len(src)
    for k, arabic in zip(keys,src):
        if k in captions:raise ValueError(k)
        captions[k]=arabic
        lib.lf_add_key(C.byref(kb),wide(arabic),len(arabic),ord(k))
row('qwertyuiop[]',list('ضصثقفغعهخحجد'))
row("asdfghjkl;'`",list('شسيبلاتنمكطذ'))
row('zxcvbnm,./',['ئ','ء','ؤ','ر','لا','ى','ة','و','ز','ظ'])
row('QWERTYUIOP',['َ','ً','ُ','ٌ','لإ','إ','‘','÷','×','؛'])
row('ASDFGHJKL',['ِ','ٍ',']','[','لأ','أ','ـ','،','/'])
row('ZXCVBNM',['~','ْ','}','{','لآ','آ','’'])
for k in '1234567890!@#$%^&*()-_=+ :?':
    if k not in captions: row(k,[k])
def wrong(s):return ''.join(captions.get(c,c) for c in s)
def get(s,to_arabic=False,clip=False):
    out=Suggestion()
    if lib.lf_suggest(C.byref(kb),wide(s),int(to_arabic),clip,C.byref(out)):return out.start,text(out.result)
    return None
checks=0
def test(raw,expect,to_arabic=False,clip=False):
    global checks
    val=get(raw,to_arabic,clip);assert val==expect,(raw,val,expect);checks+=1
for word in ('hello','world','blender','Blender','unity','texture','light','keyboard','render','github','script','thanks','morning','sorry','project','hills','HELLO','Hello','BLENDER','layout','testing'):
    test(wrong(word),(0,word))
test('اثممخ',(0,'hello'))
test(wrong('hello')+'\t'+wrong('world'),(6,'world'))
test('ﻻمثىيثق',(0,'blender'))
for phrase in ('hello world','this is a test','i am here','how are you','see you soon','hello, world!','please send the file','hello  world  ','hello world.','good morning','hello\u00a0world','can you help me','my lightmap','blender unity'):
    test(wrong(phrase),(0,phrase))
for normal in ('السلام عليكم','انا عايز اكتب عربي','بكرة عندي شغل','محمد فتحي','hello','لا','شمس','أهلا','نعم','في','بيت','جدا','هو','دي','كلام','اختبار','انت فين','123','hi','abc'):
    test(normal,None)
test('دي '+wrong('hello world'),(3,'hello world'))
test('word '+wrong('hello'),(5,'hello'))
test('سلام\n'+wrong('work'),(5,'work'))
test(wrong('hello')+' مرحبا',None)
test(wrong('hello'),None,clip=True)
test('س '+wrong('hello'),(2,'hello'),clip=True)
test(wrong('hi'),None)
test(wrong('hey'),(0,'hey'));test(wrong('hey you'),(0,'hey you'))
test(wrong('a')*257,None)
test('🙂 '+wrong('hello'),(3,'hello'))
# Bounded search for ambiguous lam-alef sequences cannot stall monitoring.
start=time.monotonic()
for _ in range(100):get('لا'*80+'☀')
assert time.monotonic()-start<4
random.seed(23)
for _ in range(800):
    raw=''.join(random.choice('ابتثجحخدذرزسشصضطظعغفقكلمنهويةءئؤ  لا'+string.digits) for i in range(random.randrange(0,100)))
    for to_arabic in [False,True]:
        v=get(raw,to_arabic)
        if v:
            pos,out=v; assert 0<=pos<len(raw) and len(out)<=512 and out and raw[pos:]!=out
def ar(raw,expected,start=0):
    test(raw,None if expected is None else (start,expected),True)
keys_for_ar={}
for key,val in captions.items():
    keys_for_ar.setdefault(val,key)
def mistype(arabic):
    out=[]
    i=0
    while i<len(arabic):
        if arabic[i:i+2] in keys_for_ar and len(arabic[i:i+2])==2:
            out.append(keys_for_ar[arabic[i:i+2]]);i+=2
        else:
            out.append(keys_for_ar.get(arabic[i],arabic[i]));i+=1
    return ''.join(out)
ar("jlhl","تمام")
for apostrophe in ("'", "’", "‘"):
    raw = "hg" + apostrophe + "vdrm"
    ar("في الفيديو هتشوف " + raw, "الطريقة", 17)
    for mark in ("\u200f", "\u200e", "\u061c", "\u202f"):
        ar(raw + mark, "الطريقة" + mark)
ar("don’t", None)
ar("hg'vdrm.", "الطريقة.")
ar("hg'vdrm .", "الطريقة .")
ar("hg'vdrm . ", "الطريقة . ")
ar("hello.", None)
ar("uh,.", "عاوز")
ar("h.d; dh whfd uhlg hdi","ازيك يا صابي عامل ايه")
ar("h.d; dh whpfd uhlg hdi","ازيك يا صاحبي عامل ايه")
ar("h.d; dh","ازيك يا")
ar("h.d;","ازيك")
ar("hello h.d; dh","ازيك يا",6)
ar("اجتماع h.d; dh","ازيك يا",7)
ar("d,st h.d;", "يوسف ازيك")
ar("h.d;  dh  ", "ازيك  يا  ")
ar("https://example.com h.d;","ازيك",20)
ar("h.d; hello",None)
ar("aziz@example.com",None)
ar("scene.fbx",None)
ar("check my file.pdf",None)
ar("print('hello')",None)
ar("hellp",None)
ar("hellp h.d;", "ازيك", 6)
ar("Michael h.d;", "ازيك", 8)
ar("hello",None)
ar("hello world can you send the file",None)
ar("working on the blender scene",None)
ar("Unity FBX VR",None)
ar("h.d; dh whfd", "ازيك يا صابي")
ar("h.d; dh whfd uhl", "ازيك يا صابي عام")
ar("h.d; dh whfd uhlg hdi 🙂","ازيك يا صابي عامل ايه 🙂")
for phrase in ["سلام", "السلام عليكم","صباح الخير","مساء النور","النهارده عندي شغل","طمني عليك",
               "انا في الطريق","ازيك يا صاحبي عامل ايه","الحمد لله تمام","شكرا يا غالي","ممكن تبعتلي الملف",
               "ربنا يخليك","تمام يا باشا","كلمت محمد امبارح","ينفع نأجل الاجتماع","انا جاي كمان شوية","عايز اشوفك",
               "كنت عاوز اسألك سؤال","لسه مخلصتش شغلي","مين هيروح معانا","ايه اخبارك","لازم نخلص"]:
    ar(mistype(phrase),phrase)
for phrase in ["hello there","we can meet soon","ping me on slack","have a good day","check github.com",
               "do you have the link","send it when you can","turn on the lights","Unity Blender HDRP",
               "please fix this typo","open the file","I can message you later","can we talk tonight"]:
    ar(phrase,None)
test("cut h.d;",(4,"ازيك"),True,True)
test("h.d;",None,True,True)
long_ar = ('ازيك يا صاحبي عامل ايه ' * 14).strip()
ar(mistype(long_ar),long_ar)
long_en = ("hello world " * 24).strip()
test(wrong(long_en),(0,long_en))
print(f"{checks} exact cases and 1,600 randomized cases passed.")
