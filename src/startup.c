#include "platform.h"

static const wchar_t run_key[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static const wchar_t entry[] = L"LayoutFix";

/* The Run value is a command line, including quotes around paths with spaces. */
static bool startup_command(wchar_t *command) {
    DWORD length = GetModuleFileNameW(NULL, command + 1, MAX_PATH - 1);
    if (!length || length >= MAX_PATH - 1) return false;
    command[0] = L'"';
    command[length + 1] = L'"';
    command[length + 2] = 0;
    return true;
}

bool lf_startup_enabled(void) {
    wchar_t command[MAX_PATH + 1], stored[MAX_PATH + 1];
    DWORD size = sizeof(stored);
    return startup_command(command) &&
        RegGetValueW(HKEY_CURRENT_USER, run_key, entry, RRF_RT_REG_SZ,
                     NULL, stored, &size) == ERROR_SUCCESS &&
        CompareStringOrdinal(stored, -1, command, -1, TRUE) == CSTR_EQUAL;
}

bool lf_set_startup(bool enabled) {
    if (!enabled) {
        LSTATUS status = RegDeleteKeyValueW(HKEY_CURRENT_USER, run_key, entry);
        return status == ERROR_SUCCESS || status == ERROR_FILE_NOT_FOUND;
    }
    wchar_t command[MAX_PATH + 1];
    if (!startup_command(command)) return false;
    DWORD size = (DWORD)((lf_len(command) + 1) * sizeof(wchar_t));
    return RegSetKeyValueW(HKEY_CURRENT_USER, run_key, entry, REG_SZ, command, size) == ERROR_SUCCESS;
}
