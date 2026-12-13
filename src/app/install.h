/* Where the installer puts things, shared by the installer and the uninstaller.
 * Per-user, no admin rights, no registry: the Start menu shortcut is the only record of
 * where SnapRail was installed, and the installer reads it to find an installation. */
#pragma once
#include "lang.h"
#include "uninstall_cleanup.h"

#define INSTALL_DIR L"%LOCALAPPDATA%\\Programs\\SnapRail" /* unless another folder is chosen */
#define MENU_FOLDER L"SnapRail"                  /* under the user's Start menu Programs */
#define MENU_APP_LNK L"SnapRail.lnk"
#define STARTUP_LNK L"SnapRail.lnk"              /* under the user's Startup folder (same as the preferences) */
#define SETUP_TXN L"SnapRail.setup-txn"
#define INSTALL_MUTEX L"Local\\SnapRailSetup"

#ifdef SETUP
static inline HANDLE install_lock(void)
{
    HANDLE mutex = CreateMutexW(NULL, FALSE, INSTALL_MUTEX);
    if (mutex) {
        DWORD wait = WaitForSingleObject(mutex, 0);
        if (wait == WAIT_OBJECT_0 || wait == WAIT_ABANDONED)
            return mutex;
        CloseHandle(mutex);
    }
    return NULL;
}

static inline void install_unlock(HANDLE mutex)
{
    ReleaseMutex(mutex);
    CloseHandle(mutex);
}
#endif

/* Match only the original and numbered backups of the program and CLI images. */
static inline bool old_install_image(const WCHAR *name)
{
    static const WCHAR *const files[] = {L"SnapRail.exe", L"SnapRail.com", L"SnapRail-cli.com"};
    for (int i = 0; i < COUNTOF(files); i++) {
        int len = lstrlenW(files[i]);
        if ((lstrlenW(name) == len + 4 &&
             CompareStringOrdinal(name, len, files[i], len, TRUE) == CSTR_EQUAL &&
             !lstrcmpiW(name + len, L".old")) || tick_backup_name(name, files[i]))
            return true;
    }
    return false;
}

/* The uninstaller's shortcut in MENU_FOLDER is named in the installer's language
 * ("Uninstall SnapRail.lnk", "卸载 SnapRail.lnk"). The installer writes the one of its
 * language and removes the others; the uninstaller removes them all. */
#ifndef CONSOLE
#define UNINSTALL_LNK_MAX 64
static inline void uninstall_lnk(int lang, WCHAR *out)
{
    lstrcpynW(out, lang_text(lang, S_UNINST_TITLE), UNINSTALL_LNK_MAX - 4);
    lstrcatW(out, L".lnk");
}
#endif

/* Resolve the user's Start menu link to an existing SnapRail.exe. COM must be initialized. */
bool install_find_exe(WCHAR *exe); /* MAX_PATH */

int uninstall_main(bool silent); /* `SnapRail.exe --uninstall [/S]` */
int uninstall_cleanup(const WCHAR *pid_arg, bool silent); /* post-parent cleanup process mode */
