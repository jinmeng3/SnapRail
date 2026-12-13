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

static bool delete_backups(const WCHAR *dir, const WCHAR *relative)
{
    static const WCHAR *const suffixes[] = {L".new", L".old", L".rollback"};
    WCHAR suffixed[MAX_PATH];
    int n = lstrlenW(relative);
    bool ok = true;
    for (int i = 0; i < COUNTOF(suffixes); i++) {
        if (n + lstrlenW(suffixes[i]) >= MAX_PATH) return false;
        wsprintfW(suffixed, L"%s%s", relative, suffixes[i]);
        if (!delete_file(dir, suffixed)) ok = false;
    }
    if (!delete_tick_backups(dir, relative)) ok = false;
    return ok;
}

static HANDLE close_wait(HWND w, const WCHAR *exe, bool daemon, bool *ok)
{
    if (!w) return NULL;
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    HANDLE process = pid ? OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid) : NULL;
    DWORD open_error = process ? ERROR_SUCCESS : pid ? GetLastError() : ERROR_INVALID_PARAMETER;
    if (process) {
        WCHAR image[MAX_PATH];
        DWORD n = COUNTOF(image);
        if (!QueryFullProcessImageNameW(process, 0, image, &n)) {
            if (WaitForSingleObject(process, 0) != WAIT_OBJECT_0) *ok = false;
            CloseHandle(process);
            return NULL;
        }
        if (lstrcmpiW(image, exe)) {
            CloseHandle(process);
            return NULL;
        }
    } else {
        if (open_error != ERROR_INVALID_PARAMETER) *ok = false;
        return NULL;
    }
    if (!ipc_close(w)) {
        if (!daemon) return process;
        static const WCHAR quit[] = L"\x1F" L"quit";
        COPYDATASTRUCT cd = {IPC_REQ, sizeof quit, (void *)quit};
        SendMessageTimeoutW(w, WM_COPYDATA, 0, (LPARAM)&cd, SMTO_ABORTIFHUNG, 5000, NULL);
    }
    return process;
}

static bool close_apps(const WCHAR *exe)
{
    bool ok = true;
    HANDLE helpers[] = {close_wait(ipc_find_dialog(SHORTCUTS_MARK), exe, false, &ok),
                        close_wait(ipc_find_dialog(SETTINGS_MARK), exe, false, &ok),
                        close_wait(FindWindowW(DAEMON_CLASS, NULL), exe, true, &ok)};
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

static bool remove_shortcuts(const WCHAR *exe)
{
    WCHAR registered[MAX_PATH];
    HRESULT com = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    if (FAILED(com)) return false;
    bool owns_shortcuts = install_find_exe(registered) && !lstrcmpiW(exe, registered);
    CoUninitialize();
    if (!owns_shortcuts) return true;
    HMODULE sh = LoadLibraryExW(L"shell32.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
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
        L"SnapRail.com", L"SnapRail-cli.com", L"SnapRail_qr.exe", L"LICENSE-ZXing.txt", L"LICENSE-MicroTeX.txt",
        L"LICENSE-TinyXML2.txt", L"translation\\SnapRail_translate.dll",
        L"translation\\cpu-avx2\\SnapRail_translate.dll", L"translation\\vulkan\\SnapRail_translate.dll",
        L"translation\\LICENSE-Translation.txt", L"translation\\opus-mt-en-zh-q8_0.gguf",
        L"translation\\LICENSE-OpusMT.txt", L"translation\\NOTICE-OpusMT.txt",
        L"ocr\\SnapRail_ocr.dll", L"ocr\\SnapRail_ocr_vulkan.dll", L"ocr\\cpu-avx2\\SnapRail_ocr.dll",
        L"ocr\\PP-OCRv6_tiny_det-f16.gguf", L"ocr\\PP-OCRv6_tiny_rec-f16.gguf",
        L"ocr\\LICENSE-OCREngine.txt", L"ocr\\NOTICE.txt",
        L"formula\\SnapRail_formula.dll", L"formula\\SnapRail_formula_vulkan.dll",
        L"formula\\cpu-avx2\\SnapRail_formula.dll", L"formula\\LICENSE-FormulaEngine.txt",
        L"formula\\texo-distill-q8_0.gguf",
        L"shared-runtime\\cpu-avx2\\ggml.dll", L"shared-runtime\\cpu-avx2\\ggml-base.dll",
        L"shared-runtime\\cpu-avx2\\ggml-cpu.dll",
        L"shared-runtime\\vulkan\\ggml.dll", L"shared-runtime\\vulkan\\ggml-base.dll",
        L"shared-runtime\\vulkan\\ggml-cpu.dll", L"shared-runtime\\vulkan\\ggml-vulkan.dll",
        L"shared-runtime\\cpu-generic\\crispembed.dll", L"shared-runtime\\cpu-generic\\ggml.dll",
        L"shared-runtime\\cpu-generic\\ggml-base.dll", L"shared-runtime\\cpu-generic\\ggml-cpu.dll",
        L"shared-runtime\\cpu-generic\\vcruntime140.dll", L"shared-runtime\\cpu-generic\\vcruntime140_1.dll",
        L"shared-runtime\\cpu-generic\\msvcp140_1.dll", L"shared-runtime\\cpu-generic\\msvcp140.dll",
        L"shared-runtime\\cpu-generic\\Apache-2.0.txt", L"shared-runtime\\cpu-generic\\LICENSE",
        L"shared-runtime\\cpu-generic\\NOTICE.marker", L"shared-runtime\\cpu-generic\\NOTICE.sheenbidi",
        L"shared-runtime\\cpu-generic\\NOTICE.teleocr"};
    static const WCHAR *dirs[] = {L"translation\\cpu-avx2", L"translation\\vulkan", L"translation",
                                  L"ocr\\cpu-avx2", L"ocr", L"formula\\cpu-avx2", L"formula",
                                  L"shared-runtime\\cpu-generic", L"shared-runtime\\cpu-avx2",
                                  L"shared-runtime\\vulkan", L"shared-runtime"};
    bool ok = delete_file(dir, SETUP_TXN L".new");
    if (!delete_backups(dir, L"SnapRail.exe")) ok = false;
    for (int i = 0; i < COUNTOF(installed_files); i++) {
        if (!delete_file(dir, installed_files[i])) ok = false;
        if (!delete_backups(dir, installed_files[i])) ok = false;
    }
    if (!delete_file(dir, L"SnapRail.ini")) ok = false;
    WCHAR path[MAX_PATH];
    for (int i = 0; i < COUNTOF(dirs); i++)
        if (!join(path, dir, dirs[i]) || !remove_empty_dir(path)) ok = false;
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
    if (!pid || pid == GetCurrentProcessId()) return EXIT_FAIL;

    WCHAR exe[MAX_PATH], dir[MAX_PATH], journal[MAX_PATH];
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

    HANDLE process = OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (process) {
        WCHAR image[MAX_PATH];
        DWORD len = COUNTOF(image);
        bool exited = WaitForSingleObject(process, 0) == WAIT_OBJECT_0 ||
                      (QueryFullProcessImageNameW(process, 0, image, &len) &&
                       CompareStringOrdinal(exe, -1, image, -1, TRUE) == CSTR_EQUAL &&
                       WaitForSingleObject(process, 30000) == WAIT_OBJECT_0);
        CloseHandle(process);
        if (!exited) return EXIT_FAIL;
    } else if (GetLastError() != ERROR_INVALID_PARAMETER) {
        return EXIT_FAIL;
    }

    /* Leave the recovery journal and its images intact until setup can roll back. */
    if (!join(journal, dir, SETUP_TXN) || GetFileAttributesW(journal) != INVALID_FILE_ATTRIBUTES ||
        GetLastError() != ERROR_FILE_NOT_FOUND || !close_apps(exe))
        return EXIT_FAIL;
    bool ok = remove_modules();
    if (!remove_installed_files(dir)) ok = false;
    if (ok && !remove_shortcuts(exe)) ok = false;
    return ok ? EXIT_OK : EXIT_FAIL;
}

int uninstall_main(bool silent)
{
    if (!silent && MessageBoxW(NULL, T(UNINST_CONFIRM), T(UNINST_TITLE),
                               MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES)
        return EXIT_FAIL;

    WCHAR exe[MAX_PATH], system[MAX_PATH], powershell[MAX_PATH], args[48];
    DWORD n = GetModuleFileNameW(NULL, exe, MAX_PATH);
    if (!n || n >= MAX_PATH) {
        report_result(silent, false);
        return EXIT_FAIL;
    }
    n = GetSystemDirectoryW(system, COUNTOF(system));
    if (!n || n >= COUNTOF(system) ||
        !join(powershell, system, L"WindowsPowerShell\\v1.0\\powershell.exe")) {
        report_result(silent, false);
        return EXIT_FAIL;
    }
    /* The cleanup process uses the installed image for module paths. PowerShell can
     * delete that image after the process exits, including on filesystems without POSIX deletion. */
    wsprintfW(args, L"--uninstall-cleanup %lu 1", GetCurrentProcessId());
    if (!SetEnvironmentVariableW(L"SNAPRAIL_UNINSTALL_EXE", exe) ||
        !SetEnvironmentVariableW(L"SNAPRAIL_UNINSTALL_ARGS", args) ||
        !SetEnvironmentVariableW(L"SNAPRAIL_UNINSTALL_TITLE", silent ? NULL : T(UNINST_TITLE)) ||
        !SetEnvironmentVariableW(L"SNAPRAIL_UNINSTALL_DONE", T(UNINST_DONE)) ||
        !SetEnvironmentVariableW(L"SNAPRAIL_UNINSTALL_FAILED", T(UNINST_FAILED))) {
        report_result(silent, false);
        return EXIT_FAIL;
    }
    WCHAR cmd[] = L"powershell.exe -NoProfile -NonInteractive -Command \""
                  L"$exe = $env:SNAPRAIL_UNINSTALL_EXE; $ok = $false; "
                  L"$mutex = [Threading.Mutex]::new($false, '" INSTALL_MUTEX L"'); $locked = $false; try { "
                  L"try { $locked = $mutex.WaitOne(0) } catch [Threading.AbandonedMutexException] { $locked = $true }; "
                  L"if ($locked) { $p = Start-Process -FilePath $exe -ArgumentList $env:SNAPRAIL_UNINSTALL_ARGS "
                  L"-PassThru -Wait -ErrorAction Stop; if ($p.ExitCode -eq 0) { "
                  L"[IO.File]::Delete($exe); $dir = [IO.Path]::GetDirectoryName($exe); "
                  L"if (-not [IO.Directory]::EnumerateFileSystemEntries($dir).GetEnumerator().MoveNext()) "
                  L"{ [IO.Directory]::Delete($dir) }; $ok = $true } } } catch { } "
                  L"finally { if ($locked) { $mutex.ReleaseMutex() }; $mutex.Dispose() }; "
                  L"if ($env:SNAPRAIL_UNINSTALL_TITLE) { Add-Type -AssemblyName System.Windows.Forms; "
                  L"if ($ok) { $message = $env:SNAPRAIL_UNINSTALL_DONE; $icon = 'Information' } "
                  L"else { $message = $env:SNAPRAIL_UNINSTALL_FAILED; $icon = 'Warning' }; "
                  L"[void][Windows.Forms.MessageBox]::Show($message, $env:SNAPRAIL_UNINSTALL_TITLE, 'OK', $icon) }; "
                  L"if (-not $ok) { exit 1 }\"";
    STARTUPINFOW si = {sizeof si};
    PROCESS_INFORMATION pi;
    si.dwFlags = STARTF_FORCEOFFFEEDBACK;
    if (!CreateProcessW(powershell, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, system, &si, &pi)) {
        report_result(silent, false);
        return EXIT_FAIL;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return EXIT_OK;
}
