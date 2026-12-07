#ifndef LAYOUTFIX_PLATFORM_H
#define LAYOUTFIX_PLATFORM_H
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#ifdef LF_CROSS_ABI
#include "../build/win64_abi.h"
#else
#include <windows.h>
#include <shellapi.h>
#include <oleacc.h>
#include <commctrl.h>
#include <objbase.h>
#include <oleauto.h>

#endif
#include "conversion.h"
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "ui.h"
extern HWND main_window;
extern HANDLE worker_event;
extern volatile LONG paused;
extern volatile LONG worker_command;
enum { CMD_REFRESH=-1, CMD_STOP=-2 };
enum { MSG_HINT=0x8001, MSG_STATUS };
typedef struct {
    LONG id;
    HWND owner;
    RECT caret;
    Direction direction;
    wchar_t text[LF_TEXT];
} Hint;
DWORD WINAPI lf_worker(void *arg);
void lf_request(LONG cmd);
void lf_hint(const Hint *hint);
void lf_status(const wchar_t *message);
bool lf_pointer_on_hint(void);
bool lf_startup_enabled(void);
bool lf_set_startup(bool enabled);
#endif
