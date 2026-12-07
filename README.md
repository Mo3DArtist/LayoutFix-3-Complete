# LayoutFix

كتبت `h.d; dh whpfd uhlg hdi` وأنت فاكر الكيبورد عربي؟ **LayoutFix** بيظهر أيقونة **ع** جنب الكتابة. ضغطة واحدة تحوّل الجملة إلى **ازيك يا صاحبي عامل ايه** وتبدّل لغة الكيبورد، فتكمل كلامك في نفس الخانة. ويشتغل في الاتجاه العكسي كمان.

**[تحميل البرنامج لويندوز 11 ‏x64](https://github.com/Mo3DArtist/LayoutFix-3-Complete/releases/latest/download/LayoutFix.exe)** · [النسخة المضغوطة وتفاصيل الإصدار](https://github.com/Mo3DArtist/LayoutFix-3-Complete/releases/latest)

[فيديو توضيحي للاستخدام، ١٥ ثانية](https://github.com/Mo3DArtist/LayoutFix-3-Complete/releases/download/v3.0.0/LayoutFix-demo.mp4)

## طريقة الاستخدام

1. أضف لوحتي مفاتيح عربي وإنجليزي في إعدادات ويندوز، وشغّل `LayoutFix.exe`. هتلاقي الأداة بجوار الساعة.
2. اكتب في خانة الكتابة المعتادة. لما الأداة تتعرّف على كلام مكتوب بالتخطيط الغلط، بتظهر **ع** للتحويل للعربي أو **EN** للتحويل للإنجليزي.
3. حرّك الماوس فوق الأيقونة لمعاينة الاقتراح، أو اضغط عليها مباشرة لتطبيقه. تقدر توقف الأداة مؤقتًا أو تقفلها من أيقونتها بجوار الساعة.

| اللي ظهر أثناء الكتابة | الأيقونة | بعد الضغطة |
| --- | --- | --- |
| `jlhl` | ع | تمام |
| اثممخ | EN | `hello` |

## اللغة ونافذة About

اضغط أيقونة البرنامج بجوار الساعة واختار **العربية** أو **English**. القوائم، الرسائل ونافذة About بتتغير فورًا، واختيارك بيتحفظ للمرة الجاية. ده بيغيّر لغة الواجهة فقط؛ تصحيح الكتابة يفضل شغال في الاتجاهين.

اختار **عن LayoutFix / About LayoutFix** لعرض الإصدار ومعلومات المطور **Mohamed Fathi** وروابط [ArtStation](https://www.artstation.com/mohamedfathi) و[GitHub](https://github.com/Mo3DArtist) وكود البرنامج. نافذة About فيها كمان اختيار **التشغيل مع ويندوز / Start with Windows**؛ شيل العلامة لإلغاء التشغيل التلقائي.

## التشغيل مع ويندوز

اقفل النسخة القديمة من أيقونتها بجوار الساعة. فكّ الضغط في مجلد ثابت وشغّل `LayoutFix.exe`، وبعدها اضغط على أيقونته جنب الساعة وفعّل **التشغيل مع ويندوز** مرة واحدة. هتظهر علامة ✓ جنب الخيار وهتبدأ الأداة تلقائيًا مع تسجيل الدخول لحسابك.

عند تسجيل الدخول، الأداة بتشتغل في الخلفية وتظهر بجوار الساعة. لو شريط المهام اتأخر أو اتعاد تشغيله، الأداة بتحاول إظهار الأيقونة تاني.

اضغط نفس الخيار لإلغاء التشغيل التلقائي. لو نقلت البرنامج لمجلد تاني، شغّله من المكان الجديد وفعّل الخيار هناك. يفضّل إلغاء التشغيل التلقائي قبل حذف الملف.

## التوافق والخصوصية

التحويل بيعتمد على أماكن المفاتيح في التخطيطات المثبّتة عندك. ظهور الاقتراح بيعتمد كمان على إن التطبيق يتيح للأداة قراءة خانة الكتابة وتعديلها. لو إحداثيات المؤشر مش متاحة، الأيقونة ممكن تظهر عند حافة الخانة.

اختبارات ويندوز أكدت التحويل بالماوس وتبديل اللغة داخل خانات **Edit** و**RichEdit** وفي محرر منشورات تجريبي داخل **Chrome**. التوافق مع محرر منشورات **LinkedIn** نفسه و**WhatsApp Desktop** و**File Explorer** لسه محتاج تجربة مباشرة. لو قابلتك مشكلة، اذكر اسم التطبيق وإصداره، وخانة الكتابة، ومثال قصير تقدر تشاركه. [الإبلاغ عن مشكلة](https://github.com/Mo3DArtist/LayoutFix-3-Complete/issues)

التصحيح بيتم محليًا. الأداة بتتخطى الحقول المعرّفة ككلمات سر، وما بتستخدمش الحافظة ولا بتحفظ سجل للكتابة.

## التحديثات والتحميل

كل Push على `main` يشغّل اختبارات GitHub Actions ويبني البرنامج ويجهّز ملف ZIP وينشر Release تلقائيًا بعد نجاح الاختبارات. كل إصدار له رقم Build ورابط للكود اللي اتبنى منه. [تحميل أحدث ZIP](https://github.com/Mo3DArtist/LayoutFix-3-Complete/releases/latest/download/LayoutFix-Win11-x64.zip)

## البناء من المصدر

على Windows x64، ثبّت Visual Studio 2022 أو Build Tools مع **Desktop development with C++** وWindows SDK، وشغّل `BUILD.cmd` من جذر المشروع. الملف الناتج هو `LayoutFix.exe`.

لتشغيل اختبار سطح المكتب، اقفل أي نسخة مفتوحة من الأداة وشغّل `BUILD.cmd test` على سطح مكتب تفاعلي. الاختبار بيفتح خانات كتابة تجريبية وبيستخدم الماوس وبيختبر تبديل لغة الكيبورد. اختبارات التحويل ومحاكاة المحررات موجودة في `build/`. [نتائج البناء والاختبارات](https://github.com/Mo3DArtist/LayoutFix-3-Complete/actions)

قائمة الكلمات الإنجليزية مشتقة من SCOWL. [إشعارات الحقوق](THIRD-PARTY-NOTICES.txt)

## English quick start

Run `LayoutFix.exe`, then click its system tray icon and choose **English**. Type in your usual app; click the **ع** or **EN** suggestion to correct a keyboard-layout mistake and switch the input language. UI language is saved between sessions.

Choose **About LayoutFix** for version information and developer links. Toggle **Start with Windows** in the tray menu or About window. Enabling it starts the app quietly in the background at sign-in; unchecking it removes automatic startup and stays disabled after reopening the app. Keep the executable in a permanent folder.
