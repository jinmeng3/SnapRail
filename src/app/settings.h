/* Preferences window. Runs as `SnapRail.exe --settings` so its DLLs (comctl32,
 * COM, shell) never load into the background process. */
#pragma once
#include "common.h"

/* Recording settings changed, and the property marking Preferences for ipc_find_dialog. */
#define SETTINGS_WM_REC_PREFS (WM_APP + 31)
#define SETTINGS_MARK L"SnapRail.settings"
#define SHORTCUTS_MARK L"SnapRail.shortcuts" /* standalone shortcuts window in older builds */

int settings_main(HINSTANCE inst, const WCHAR *page); /* `SnapRail.exe --settings [page]` */
/* main.c, in the background program: open that window; page selects a named tab. */
bool settings_open(const WCHAR *page);
int shortcuts_main(HINSTANCE inst); /* `SnapRail.exe --shortcuts`: the shortcuts page */
