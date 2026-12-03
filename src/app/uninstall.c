/* `SnapRail.exe --uninstall [/S]`: removes exactly what the installer and the app
 * created, by name. Never deletes anything recursively; directories with other files
 * are left in place. A helper performs cleanup after this process exits. */
#include "ocr.h"
#include "common.h"
#include "install.h"
#include "lang.h"
#include "settings.h"
#include "formula.h"
#include <shlobj.h>
#include "uninstall_cleanup.h"

typedef HRESULT(WINAPI *SHGetFolderPathProc)(HWND, int, HANDLE, DWORD, LPWSTR);

static bool join(WCHAR *out, const WCHAR *a, const WCHAR *b)
{
    if (lstrlenW(a) + lstrlenW(b) + 2 > MAX_PATH) return false;
    wsprintfW(out, L"%s\\%s", a, b);
    return true;
}

static bool special(SHGetFolderPathProc get, int csidl, const WCHAR *name, WCHAR *out)
{
    WCHAR base[MAX_PATH];
    return get && SUCCEEDED(get(NULL, csidl, NULL, 0, base)) && join(out, base, name);
}

static bool delete_path(const WCHAR *path)
{
    if (DeleteFileW(path)) return true;
    DWORD error = GetLastError();
    return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND;
}

static bool delete_file(const WCHAR *dir, const WCHAR *relative)
{
    WCHAR path[MAX_PATH];
    return join(path, dir, relative) && delete_path(path);
}

static bool remove_empty_dir(const WCHAR *path)
{
    if (RemoveDirectoryW(path)) return true;
    DWORD error = GetLastError();
    return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND || error == ERROR_DIR_NOT_EMPTY;
}

static bool delete_tick_backups(const WCHAR *dir, const WCHAR *relative)
{
    WCHAR search_relative[MAX_PATH], search[MAX_PATH], relative_dir[MAX_PATH], full_dir[MAX_PATH], path[MAX_PATH];
    size_t n = wcslen(relative);
    if (n + 6 >= MAX_PATH) return false;
    lstrcpyW(search_relative, relative);
    lstrcatW(search_relative, L".*.old");
    if (!join(search, dir, search_relative)) return false;

    const WCHAR *base = wcsrchr(relative, L'\\');
    base = base ? base + 1 : relative;
    lstrcpyW(relative_dir, relative);
    WCHAR *slash = wcsrchr(relative_dir, L'\\');
    if (slash) *slash = 0;
    else relative_dir[0] = 0;
    if (relative_dir[0]) {
        if (!join(full_dir, dir, relative_dir)) return false;
    } else {
        lstrcpyW(full_dir, dir);
    }

    WIN32_FIND_DATAW fd;
    HANDLE fh = FindFirstFileW(search, &fd);
    if (fh == INVALID_HANDLE_VALUE) {
        DWORD error = GetLastError();
        return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND;
    }
    bool ok = true;
    do {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && tick_backup_name(fd.cFileName, base) &&
            (!join(path, full_dir, fd.cFileName) || !delete_path(path))) ok = false;
    } while (FindNextFileW(fh, &fd));
    if (GetLastError() != ERROR_NO_MORE_FILES) ok = false;
    FindClose(fh);
    return ok;
}

static bool delete_installer_file(const WCHAR *dir, const WCHAR *relative)
{
    WCHAR suffixed[MAX_PATH];
    size_t n = wcslen(relative);
    bool ok = delete_file(dir, relative);
    if (n + 4 >= MAX_PATH) return false;
    lstrcpyW(suffixed, relative);
    lstrcatW(suffixed, L".new");
    if (!delete_file(dir, suffixed)) ok = false;
    lstrcpyW(suffixed, relative);
    lstrcatW(suffixed, L".old");
    if (!delete_file(dir, suffixed)) ok = false;
    if (!delete_tick_backups(dir, relative)) ok = false;
    return ok;
}

static HANDLE close_wait(HWND w, bool daemon, bool *ok)
{
    if (!w) return NULL;
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    HANDLE process = pid ? OpenProcess(SYNCHRONIZE, FALSE, pid) : NULL;
    DWORD open_error = process ? ERROR_SUCCESS : pid ? GetLastError() : ERROR_INVALID_PARAMETER;
    if (!ipc_close(w)) {
        if (!daemon) {
            if (!process && open_error != ERROR_INVALID_PARAMETER) *ok = false;
            return process;
        }
        static const WCHAR quit[] = L"\x1F" L"quit";
        COPYDATASTRUCT cd = {IPC_REQ, sizeof quit, (void *)quit};
        SendMessageTimeoutW(w, WM_COPYDATA, 0, (LPARAM)&cd, SMTO_ABORTIFHUNG, 5000, NULL);
    }
    if (!process) {
        if (open_error != ERROR_INVALID_PARAMETER) *ok = false;
        return NULL;
    }
    DWORD result = WaitForSingleObject(process, 30000);
    CloseHandle(process);
    if (result != WAIT_OBJECT_0) *ok = false;
    return NULL;
}

static bool close_apps(void)
{
    bool ok = true;
    HANDLE helpers[] = {close_wait(ipc_find_dialog(SHORTCUTS_MARK), false, &ok),
                        close_wait(ipc_find_dialog(SETTINGS_MARK), false, &ok)};
    close_wait(FindWindowW(DAEMON_CLASS, NULL), true, &ok);
    for (int i = 0; i < COUNTOF(helpers); i++) {
        if (!helpers[i]) continue;
        DWORD result = WaitForSingleObject(helpers[i], 30000);
        CloseHandle(helpers[i]);
        if (result != WAIT_OBJECT_0) ok = false;
    }
    return ok;
}

static bool remove_modules(void)
{
    bool ocr_ok = false, formula_ok = false;
    for (int i = 0; i < 20; i++) {
        if (ocr_remove()) { ocr_ok = true; break; }
        Sleep(100);
    }
    for (int i = 0; i < 20; i++) {
        if (formula_remove()) { formula_ok = true; break; }
        Sleep(100);
    }
    return ocr_ok && formula_ok;
}

static bool remove_shortcuts(void)
{
    HMODULE sh = LoadLibraryW(L"shell32.dll");
    if (!sh) return false;
    SHGetFolderPathProc get = (SHGetFolderPathProc)(void *)GetProcAddress(sh, "SHGetFolderPathW");
    if (!get) { FreeLibrary(sh); return false; }
    bool ok = true;
    WCHAR path[MAX_PATH];
    if (special(get, CSIDL_PROGRAMS, MENU_FOLDER, path)) {
        if (!delete_file(path, MENU_APP_LNK)) ok = false;
        for (int i = 0; i < LG_COUNT; i++) {
            WCHAR name[UNINSTALL_LNK_MAX];
            uninstall_lnk(i, name);
            if (!delete_file(path, name)) ok = false;
        }
        if (!remove_empty_dir(path)) ok = false;
    } else ok = false;
    if (special(get, CSIDL_STARTUP, STARTUP_LNK, path)) {
        if (!delete_path(path)) ok = false;
    } else ok = false;
    FreeLibrary(sh);
    return ok;
}

static bool remove_installed_files(const WCHAR *dir)
{
    static const WCHAR *installed_files[] = {
        L"SnapRail.com", L"SnapRail_qr.exe", L"LICENSE-ZXing.txt", L"LICENSE-MicroTeX.txt",
        L"LICENSE-TinyXML2.txt", L"translation\\SnapRail_translate.dll",
        L"translation\\cpu-avx2\\SnapRail_translate.dll", L"translation\\vulkan\\SnapRail_translate.dll",
        L"translation\\LICENSE-Translation.txt", L"translation\\opus-mt-en-zh-q8_0.gguf"};
    bool ok = true;
    for (int i = 0; i < COUNTOF(installed_files); i++)
        if (!delete_installer_file(dir, installed_files[i])) ok = false;
    if (!delete_file(dir, L"SnapRail.ini")) ok = false;
    WCHAR path[MAX_PATH];
    if (join(path, dir, L"translation\\cpu-avx2")) {
        if (!remove_empty_dir(path)) ok = false;
    } else ok = false;
    if (join(path, dir, L"translation\\vulkan")) {
        if (!remove_empty_dir(path)) ok = false;
    } else ok = false;
    if (join(path, dir, L"translation")) {
        if (!remove_empty_dir(path)) ok = false;
    } else ok = false;
    if (!delete_installer_file(dir, L"SnapRail.exe")) ok = false;
    if (!remove_empty_dir(dir)) ok = false;
    return ok;
}

static void report_result(bool silent, bool ok)
{
    if (silent) return;
    const WCHAR *message = ok ? T(UNINST_DONE) : T(UNINST_FAILED);
    MessageBoxW(NULL, message, T(UNINST_TITLE),
                MB_OK | (ok ? MB_ICONINFORMATION : MB_ICONWARNING));
}

int uninstall_cleanup(const WCHAR *pid_arg, bool silent)
{
    if (!pid_arg || !*pid_arg) return EXIT_FAIL;
    DWORD pid = 0;
    for (const WCHAR *c = pid_arg; *c; c++) {
        if (*c < L'0' || *c > L'9' || pid > (MAXDWORD - (*c - L'0')) / 10)
            return EXIT_FAIL;
        pid = pid * 10 + (*c - L'0');
    }
    if (!pid) return EXIT_FAIL;

    HANDLE process = OpenProcess(SYNCHRONIZE, FALSE, pid);
    if (process) {
        DWORD result = WaitForSingleObject(process, INFINITE);
        CloseHandle(process);
        if (result != WAIT_OBJECT_0) {
            report_result(silent, false);
            return EXIT_FAIL;
        }
    } else if (GetLastError() != ERROR_INVALID_PARAMETER) {
        report_result(silent, false);
        return EXIT_FAIL;
    }

    WCHAR exe[MAX_PATH], dir[MAX_PATH];
    DWORD n = GetModuleFileNameW(NULL, exe, MAX_PATH);
    if (!n || n >= MAX_PATH) {
        report_result(silent, false);
        return EXIT_FAIL;
    }
    lstrcpyW(dir, exe);
    WCHAR *sl = wcsrchr(dir, L'\\');
    if (!sl) {
        report_result(silent, false);
        return EXIT_FAIL;
    }
    *sl = 0;

    if (!close_apps()) {
        report_result(silent, false);
        return EXIT_FAIL;
    }
    bool ok = remove_modules();
    if (!remove_shortcuts()) ok = false;
    if (!remove_installed_files(dir)) ok = false;
    report_result(silent, ok);
    return ok ? EXIT_OK : EXIT_FAIL;
}

int uninstall_main(bool silent)
{
    if (!silent && MessageBoxW(NULL, T(UNINST_CONFIRM), T(UNINST_TITLE),
                               MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES)
        return EXIT_FAIL;

    WCHAR exe[MAX_PATH], dir[MAX_PATH], cmd[MAX_PATH + 64];
    DWORD n = GetModuleFileNameW(NULL, exe, MAX_PATH);
    if (!n || n >= MAX_PATH) {
        report_result(silent, false);
        return EXIT_FAIL;
    }
    lstrcpyW(dir, exe);
    WCHAR *sl = wcsrchr(dir, L'\\');
    if (!sl) {
        report_result(silent, false);
        return EXIT_FAIL;
    }
    *sl = 0;
    wsprintfW(cmd, L"\"%s\" --uninstall-cleanup %lu %u", exe, GetCurrentProcessId(), silent ? 1u : 0u);
    STARTUPINFOW si = {sizeof si};
    PROCESS_INFORMATION pi;
    si.dwFlags = STARTF_FORCEOFFFEEDBACK;
    if (!CreateProcessW(exe, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, dir, &si, &pi)) {
        report_result(silent, false);
        return EXIT_FAIL;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return EXIT_OK;
}
