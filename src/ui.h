#ifndef LAYOUTFIX_UI_H
#define LAYOUTFIX_UI_H
#define LF_VERSION L"3.2.0"
enum { ABOUT_ID=106, LANGUAGE_AR_ID=107, LANGUAGE_EN_ID=108 };
void lf_load_language(void);
bool lf_set_language(bool arabic);
bool lf_arabic(void);
const wchar_t *lf_text(const wchar_t *arabic, const wchar_t *english);
void lf_about(HWND owner);
#endif
