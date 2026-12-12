#include "update.h"
#include "lang.h"
#include <commctrl.h>

static HWND g_window, g_label, g_bar;
static bool g_marquee;

static LRESULT CALLBACK window_proc(HWND h, UINT m, WPARAM wp, LPARAM lp)
{
    if (m == WM_CLOSE)
        return 0; /* the blocking download has no cancellation callback */
    return DefWindowProcW(h, m, wp, lp);
}

static void progress_window(HINSTANCE inst)
{
    INITCOMMONCONTROLSEX icc = {sizeof icc, ICC_PROGRESS_CLASS};
    InitCommonControlsEx(&icc);
    WNDCLASSW wc = {0};
    wc.lpfnWndProc = window_proc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursorW(NULL, IDC_WAIT);
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpszClassName = L"SnapRailUpdateBootstrap";
    if (!RegisterClassW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
        return;
    g_window = CreateWindowExW(WS_EX_DLGMODALFRAME | WS_EX_TOPMOST, wc.lpszClassName, T(S_CAPTION),
                               WS_CAPTION, CW_USEDEFAULT, CW_USEDEFAULT, 420, 132,
                               NULL, NULL, inst, NULL);
    if (!g_window)
        return;
    g_label = CreateWindowExW(0, L"STATIC", T(S_BOOTSTRAP_DOWNLOAD), WS_CHILD | WS_VISIBLE,
                              18, 16, 370, 24, g_window, NULL, inst, NULL);
    g_bar = CreateWindowExW(0, PROGRESS_CLASSW, L"", WS_CHILD | WS_VISIBLE | PBS_MARQUEE,
                            18, 54, 370, 20, g_window, NULL, inst, NULL);
    if (g_label)
        SendMessageW(g_label, WM_SETFONT, (WPARAM)GetStockObject(DEFAULT_GUI_FONT), TRUE);
    if (g_bar) {
        SendMessageW(g_bar, PBM_SETRANGE32, 0, 100);
        SendMessageW(g_bar, PBM_SETMARQUEE, TRUE, 30);
        g_marquee = true;
    }
    int x = (GetSystemMetrics(SM_CXSCREEN) - 420) / 2;
    int y = (GetSystemMetrics(SM_CYSCREEN) - 132) / 2;
    SetWindowPos(g_window, HWND_TOPMOST, x, y, 420, 132, SWP_SHOWWINDOW);
    UpdateWindow(g_window);
}

static void progress(int pct, void *ctx)
{
    (void)ctx;
    if (g_bar && pct >= 0) {
        if (g_marquee) {
            SendMessageW(g_bar, PBM_SETMARQUEE, FALSE, 0);
            SetWindowLongPtrW(g_bar, GWL_STYLE, GetWindowLongPtrW(g_bar, GWL_STYLE) & ~PBS_MARQUEE);
            g_marquee = false;
        }
        SendMessageW(g_bar, PBM_SETPOS, pct, 0);
    }
    if (g_label)
        UpdateWindow(g_label);
    MSG msg;
    while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
}

static void close_progress(void)
{
    if (g_window)
        DestroyWindow(g_window);
    g_window = g_label = g_bar = NULL;
}

static bool update_mode(void)
{
    int argc = 0;
    WCHAR **argv = cmdline_split(GetCommandLineW(), &argc);
    bool update = false;
    for (int i = 1; argv && i < argc; i++) {
        if (CompareStringOrdinal(argv[i], -1, L"/update", -1, TRUE) == CSTR_EQUAL ||
            CompareStringOrdinal(argv[i], -1, L"--update", -1, TRUE) == CSTR_EQUAL ||
            CompareStringOrdinal(argv[i], -1, L"/portable-update", -1, TRUE) == CSTR_EQUAL ||
            CompareStringOrdinal(argv[i], -1, L"--portable-update", -1, TRUE) == CSTR_EQUAL ||
            CompareStringOrdinal(argv[i], -1, L"/S", -1, TRUE) == CSTR_EQUAL ||
            CompareStringOrdinal(argv[i], -1, L"-S", -1, TRUE) == CSTR_EQUAL) {
            update = true;
            break;
        }
    }
    if (argv)
        mem_free(argv);
    return update;
}

static bool run_full_setup(const WCHAR *exe, DWORD *exit_code)
{
    /* The custom entry point passes NULL for wWinMain's argument tail. */
    const WCHAR *args = GetCommandLineW();
    while (*args == L' ' || *args == L'\t')
        args++;
    if (*args == L'"') {
        args++;
        while (*args && *args != L'"')
            args++;
        if (*args)
            args++;
    } else {
        while (*args && *args != L' ' && *args != L'\t')
            args++;
    }
    size_t exe_chars = wcslen(exe), args_chars = wcslen(args);
    WCHAR *cmd = mem_alloc((exe_chars + args_chars + 4) * sizeof *cmd);
    if (!cmd)
        return false;
    cmd[0] = L'"';
    memcpy(cmd + 1, exe, exe_chars * sizeof *cmd);
    cmd[exe_chars + 1] = L'"';
    cmd[exe_chars + 2] = L' ';
    memcpy(cmd + exe_chars + 3, args, (args_chars + 1) * sizeof *cmd);
    STARTUPINFOW si = {sizeof si};
    PROCESS_INFORMATION pi = {0};
    bool ok = CreateProcessW(exe, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi);
    mem_free(cmd);
    if (!ok)
        return false;
    CloseHandle(pi.hThread);
    ok = WaitForSingleObject(pi.hProcess, INFINITE) == WAIT_OBJECT_0 &&
         GetExitCodeProcess(pi.hProcess, exit_code) && *exit_code != STILL_ACTIVE;
    CloseHandle(pi.hProcess);
    return ok;
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE prev, PWSTR args, int show)
{
    (void)prev;
    (void)args;
    (void)show;
    lang_init(NULL);
    bool automated = update_mode();
    if (!automated && MessageBoxW(NULL, T(S_BOOTSTRAP_CONFIRM), T(S_CAPTION),
                                  MB_OKCANCEL | MB_ICONINFORMATION) != IDOK)
        return 0;

    if (!automated)
        progress_window(inst);
    WCHAR setup[MAX_PATH] = {0};
    bool ok = update_download_full_setup(L"v" SNAPRAIL_VERSION, setup, COUNTOF(setup), progress, NULL);
    close_progress();
    if (!ok) {
        if (!automated)
            MessageBoxW(NULL, T(S_BOOTSTRAP_FAILED), T(S_CAPTION), MB_OK | MB_ICONERROR);
        return 1;
    }

    DWORD code = 1;
    ok = run_full_setup(setup, &code);
    DeleteFileW(setup);
    if (!ok && !automated)
        MessageBoxW(NULL, T(S_BOOTSTRAP_FAILED), T(S_CAPTION), MB_OK | MB_ICONERROR);
    return ok ? (int)code : 1;
}
