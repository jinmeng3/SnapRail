/* Update check and download (GitHub releases). Only ever runs in short-lived
 * helper processes, never in the background process. */
#pragma once
#include "common.h"

#ifndef UPDATE_REPO /* a test build may point elsewhere */
#define UPDATE_REPO L"/jinmeng3/SnapRail"
#endif
#define UPDATE_HOST L"github.com"
/* Full installer payload shared by the updater and the compatibility bootstrap. */
#ifndef SETUP_FULL_FILE
#define SETUP_FULL_FILE L"SnapRail_setup_full_amd64.exe"
#endif
#define UPDATE_TAG_CAP 32

typedef enum {
    UPD_ERROR,  /* no network, GitHub unreachable, ... */
    UPD_NONE,   /* no release published yet */
    UPD_LATEST, /* this is the newest version */
    UPD_NEWER,  /* tag holds a newer release */
} UpdState;

typedef struct {
    UpdState state;
    WCHAR tag[UPDATE_TAG_CAP]; /* e.g. "v1.0.1" */
} UpdateResult;
typedef enum {
    UPDATE_DOWNLOAD_FAILED,
    UPDATE_DOWNLOAD_FULL,
    UPDATE_DOWNLOAD_PATCH,
} UpdateDownloadResult;

int version_cmp(const WCHAR *a, const WCHAR *b); /* compares every dot-separated numeric part */

/* Blocking (a few seconds at most); call from a worker thread. */
void update_check(UpdateResult *r);

/* Prefer a base-version-matched, SHA-256-verified patch; fall back to the full installer.
 * progress(percent, ctx) is called from the worker thread. Blocking. */
UpdateDownloadResult update_download(const WCHAR *tag, WCHAR *path, int cap, void (*progress)(int, void *), void *ctx);
/* Download the tagged full installer for the compatibility bootstrap. */
bool update_download_full_setup(const WCHAR *tag, WCHAR *path, int cap, void (*progress)(int, void *), void *ctx);

/* GET https://host/path, following redirects; the body goes to sink piece by piece
 * (false from it ends the transfer). Each call receives Content-Length, or 0 if
 * unknown. headers: extra request headers ending in CR LF, or NULL. *status is set
 * before the first piece: 200, or 206 for a range. True when the whole body passed. */
bool http_fetch(const WCHAR *host, const WCHAR *path, const WCHAR *headers, DWORD *status,
                bool (*sink)(const void *data, DWORD n, DWORD content_length, void *ctx), void *ctx);

/* Installed copies have the program's Start menu shortcut; portable copies may also
 * contain SnapRail.com, so the shortcut target distinguishes them. */
bool update_installed_copy(void);
/* Start the downloaded setup in installed or portable update mode. */
bool update_launch(const WCHAR *setup, bool portable, bool patch, PROCESS_INFORMATION *process);
/* Start a downloaded installer with an explicit command line. */
bool update_launch_command(const WCHAR *setup, WCHAR *cmd, PROCESS_INFORMATION *process);

/* `SnapRail.exe --update-check`: if a newer release exists, tell the background process. */
#ifndef SETUP
int update_check_main(void);
#endif
