/* Update check: GitHub answers /releases/latest with a redirect to
 * /releases/tag/<newest tag>, so one request without following redirects gives
 * the newest version: no API, no JSON, no rate limit worries. The installer is
 * then at /releases/download/<tag>/SnapRail_setup_full_amd64.exe.
 * The release check tries gh.koful.cyou first and falls back to GitHub directly;
 * installer and patch payloads remain direct GitHub downloads.
 * WinHTTP is loaded on demand and uses the system proxy settings. */
#include "update.h"
#include "install.h"
#include <winhttp.h>
#include <bcrypt.h>
#include <objbase.h>

#define UPDATE_MIRROR_HOST L"gh.koful.cyou"
#define UPDATE_MIRROR_PREFIX L"/https://github.com"

#ifndef WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY
#define WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY 4
#endif

typedef HINTERNET(WINAPI *PFN_Open)(LPCWSTR, DWORD, LPCWSTR, LPCWSTR, DWORD);
typedef HINTERNET(WINAPI *PFN_Connect)(HINTERNET, LPCWSTR, INTERNET_PORT, DWORD);
typedef HINTERNET(WINAPI *PFN_OpenRequest)(HINTERNET, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR *, DWORD);
typedef BOOL(WINAPI *PFN_SetOption)(HINTERNET, DWORD, LPVOID, DWORD);
typedef BOOL(WINAPI *PFN_SetTimeouts)(HINTERNET, int, int, int, int);
typedef BOOL(WINAPI *PFN_Send)(HINTERNET, LPCWSTR, DWORD, LPVOID, DWORD, DWORD, DWORD_PTR);
typedef BOOL(WINAPI *PFN_Receive)(HINTERNET, LPVOID);
typedef BOOL(WINAPI *PFN_QueryHeaders)(HINTERNET, DWORD, LPCWSTR, LPVOID, LPDWORD, LPDWORD);
typedef BOOL(WINAPI *PFN_ReadData)(HINTERNET, LPVOID, DWORD, LPDWORD);
typedef BOOL(WINAPI *PFN_Close)(HINTERNET);

static struct {
    PFN_Open open;
    PFN_Connect connect;
    PFN_OpenRequest request;
    PFN_SetOption set_option;
    PFN_SetTimeouts timeouts;
    PFN_Send send;
    PFN_Receive receive;
    PFN_QueryHeaders headers;
    PFN_ReadData read;
    PFN_Close close;
} WH;

static BOOL CALLBACK wh_init(PINIT_ONCE once, void *param, void **ctx)
{
    (void)once;
    (void)param;
    (void)ctx;
    /* from System32: by name alone the program's folder is searched first */
    HMODULE h = LoadLibraryExW(L"winhttp.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!h)
        return false;
#define GET(field, name) WH.field = (void *)GetProcAddress(h, name)
    GET(open, "WinHttpOpen");
    GET(connect, "WinHttpConnect");
    GET(request, "WinHttpOpenRequest");
    GET(set_option, "WinHttpSetOption");
    GET(timeouts, "WinHttpSetTimeouts");
    GET(send, "WinHttpSendRequest");
    GET(receive, "WinHttpReceiveResponse");
    GET(headers, "WinHttpQueryHeaders");
    GET(read, "WinHttpReadData");
#undef GET
    PFN_Close close = (PFN_Close)(void *)GetProcAddress(h, "WinHttpCloseHandle");
    if (!WH.open || !WH.connect || !WH.request || !WH.set_option || !WH.timeouts || !WH.send || !WH.receive ||
        !WH.headers || !WH.read || !close) {
        FreeLibrary(h);
        return FALSE;
    }
    WH.close = close;
    return TRUE;
}

static bool wh_load(void)
{
    static INIT_ONCE once = INIT_ONCE_STATIC_INIT;
    return InitOnceExecuteOnce(&once, wh_init, NULL, NULL) != 0;
}

typedef struct {
    HINTERNET s, c, r;
} Http;

static void http_close(Http *h)
{
    if (h->r) WH.close(h->r);
    if (h->c) WH.close(h->c);
    if (h->s) WH.close(h->s);
    memset(h, 0, sizeof *h);
}

/* headers: more request headers, each ending in CR LF, or NULL */
static bool http_get(Http *h, const WCHAR *host, const WCHAR *path, const WCHAR *headers, bool follow, DWORD *status)
{
    memset(h, 0, sizeof *h);
    *status = 0;
    const WCHAR *ua = L"SnapRail/" SNAPRAIL_VERSION;
    h->s = WH.open(ua, WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!h->s) /* before Windows 8.1 */
        h->s = WH.open(ua, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!h->s)
        return false;
    WH.timeouts(h->s, 8000, 8000, 15000, 15000);
    h->c = WH.connect(h->s, host, INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (h->c)
        h->r = WH.request(h->c, L"GET", path, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    if (!h->r)
        return false;
    if (!follow) {
        DWORD f = WINHTTP_DISABLE_REDIRECTS;
        WH.set_option(h->r, WINHTTP_OPTION_DISABLE_FEATURE, &f, sizeof f);
    }
    if (!WH.send(h->r, headers, headers ? (DWORD)-1 : 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) || !WH.receive(h->r, NULL))
        return false;
    DWORD sz = sizeof *status;
    return WH.headers(h->r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, status,
                      &sz, WINHTTP_NO_HEADER_INDEX) != 0;
}

static bool update_mirror_path(WCHAR *out, int cap, const WCHAR *path)
{
    int prefix_len = COUNTOF(UPDATE_MIRROR_PREFIX) - 1;
    int path_len = lstrlenW(path);
    if (prefix_len + path_len >= cap)
        return false;
    memcpy(out, UPDATE_MIRROR_PREFIX, (size_t)prefix_len * sizeof(WCHAR));
    memcpy(out + prefix_len, path, ((size_t)path_len + 1) * sizeof(WCHAR));
    return true;
}

static bool update_check_get(Http *h, const WCHAR *path, DWORD *status)
{
    WCHAR mirror_path[512];
    if (update_mirror_path(mirror_path, COUNTOF(mirror_path), path)) {
        bool ok = http_get(h, UPDATE_MIRROR_HOST, mirror_path, NULL, false, status);
        if (ok && *status >= 300 && *status < 400)
            return true;
        http_close(h);
    }
    return http_get(h, UPDATE_HOST, path, NULL, false, status);
}

/* ---- versions ------------------------------------------------------------------- */

static unsigned version_part(const WCHAR **s)
{
    unsigned n = 0;
    while (**s >= L'0' && **s <= L'9') {
        if (n < 100000)
            n = n * 10 + (*(*s) - L'0');
        (*s)++;
    }
    return n;
}

int version_cmp(const WCHAR *a, const WCHAR *b)
{
    if (*a == L'v' || *a == L'V')
        a++;
    if (*b == L'v' || *b == L'V')
        b++;
    for (;;) {
        unsigned x = version_part(&a), y = version_part(&b);
        if (x != y)
            return x < y ? -1 : 1;
        bool more_a = *a == L'.', more_b = *b == L'.';
        if (!more_a && !more_b)
            return 0;
        a = more_a ? a + 1 : L"";
        b = more_b ? b + 1 : L"";
    }
}

static bool tag_char_ok(WCHAR c)
{
    return (c >= L'0' && c <= L'9') || (c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') || c == L'.' ||
           c == L'-' || c == L'_';
}

/* ---- check ------------------------------------------------------------------------- */

void update_check(UpdateResult *r)
{
    memset(r, 0, sizeof *r);
    r->state = UPD_ERROR;
    if (!wh_load())
        return;
    Http h;
    DWORD status;
    if (update_check_get(&h, UPDATE_REPO L"/releases/latest", &status)) {
        if (status >= 300 && status < 400) {
            WCHAR loc[1024];
            DWORD sz = sizeof loc;
            if (WH.headers(h.r, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX, loc, &sz, WINHTTP_NO_HEADER_INDEX)) {
                const WCHAR *t = wcsstr(loc, L"/releases/tag/");
                if (t) {
                    t += 14;
                    int n = 0;
                    while (n < COUNTOF(r->tag) - 1 && tag_char_ok(t[n]))
                        n++;
                    memcpy(r->tag, t, (size_t)n * sizeof(WCHAR));
                    r->tag[n] = 0;
                    if (n > 0 && !tag_char_ok(t[n]))
                        r->state = version_cmp(r->tag, SNAPRAIL_VERSION) > 0 ? UPD_NEWER : UPD_LATEST;
                } else {
                    r->state = UPD_NONE; /* sent to /releases: nothing published yet */
                }
            }
        } else if (status == 404) {
            r->state = UPD_NONE;
        }
    }
    http_close(&h);
}

/* ---- download ----------------------------------------------------------------------- */

enum { DOWNLOAD_MIN = 32 * 1024, DOWNLOAD_LIMIT = 256u * 1024 * 1024, PATCH_MANIFEST_CHARS = 192 };

typedef struct {
    WCHAR base[UPDATE_TAG_CAP], target[UPDATE_TAG_CAP], sha256[65];
    DWORD size;
} PatchManifest;

typedef struct {
    WCHAR text[PATCH_MANIFEST_CHARS];
    DWORD used;
} PatchManifestText;

typedef NTSTATUS(WINAPI *PFN_BCryptOpenAlgorithmProvider)(BCRYPT_ALG_HANDLE *, LPCWSTR, LPCWSTR, ULONG);
typedef NTSTATUS(WINAPI *PFN_BCryptGetProperty)(BCRYPT_ALG_HANDLE, LPCWSTR, PUCHAR, ULONG, ULONG *, ULONG);
typedef NTSTATUS(WINAPI *PFN_BCryptCreateHash)(BCRYPT_ALG_HANDLE, BCRYPT_HASH_HANDLE *, PUCHAR, ULONG, PUCHAR,
                                              ULONG, ULONG);
typedef NTSTATUS(WINAPI *PFN_BCryptHashData)(BCRYPT_HASH_HANDLE, PUCHAR, ULONG, ULONG);
typedef NTSTATUS(WINAPI *PFN_BCryptFinishHash)(BCRYPT_HASH_HANDLE, PUCHAR, ULONG, ULONG);
typedef NTSTATUS(WINAPI *PFN_BCryptDestroyHash)(BCRYPT_HASH_HANDLE);
typedef NTSTATUS(WINAPI *PFN_BCryptCloseAlgorithmProvider)(BCRYPT_ALG_HANDLE, ULONG);

static struct {
    HMODULE dll;
    PFN_BCryptOpenAlgorithmProvider open;
    PFN_BCryptGetProperty property;
    PFN_BCryptCreateHash create;
    PFN_BCryptHashData data;
    PFN_BCryptFinishHash finish;
    PFN_BCryptDestroyHash destroy;
    PFN_BCryptCloseAlgorithmProvider close;
} CNG;

typedef struct {
    BCRYPT_ALG_HANDLE algorithm;
    BCRYPT_HASH_HANDLE hash;
    BYTE *object;
} Sha256;

static bool cng_load(void)
{
    if (CNG.dll)
        return CNG.open && CNG.property && CNG.create && CNG.data && CNG.finish && CNG.destroy && CNG.close;
    CNG.dll = LoadLibraryExW(L"bcrypt.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!CNG.dll)
        return false;
#define CNG_GET(field, name) CNG.field = (void *)GetProcAddress(CNG.dll, name)
    CNG_GET(open, "BCryptOpenAlgorithmProvider");
    CNG_GET(property, "BCryptGetProperty");
    CNG_GET(create, "BCryptCreateHash");
    CNG_GET(data, "BCryptHashData");
    CNG_GET(finish, "BCryptFinishHash");
    CNG_GET(destroy, "BCryptDestroyHash");
    CNG_GET(close, "BCryptCloseAlgorithmProvider");
#undef CNG_GET
    return CNG.open && CNG.property && CNG.create && CNG.data && CNG.finish && CNG.destroy && CNG.close;
}

static void sha256_close(Sha256 *s)
{
    if (s->hash && CNG.destroy)
        CNG.destroy(s->hash);
    if (s->algorithm && CNG.close)
        CNG.close(s->algorithm, 0);
    mem_free(s->object);
    memset(s, 0, sizeof *s);
}

static bool sha256_open(Sha256 *s)
{
    memset(s, 0, sizeof *s);
    if (!cng_load() || CNG.open(&s->algorithm, BCRYPT_SHA256_ALGORITHM, NULL, 0) < 0)
        return false;
    ULONG size = 0, got = 0;
    if (CNG.property(s->algorithm, BCRYPT_OBJECT_LENGTH, (PUCHAR)&size, sizeof size, &got, 0) < 0 || !size)
        goto failed;
    s->object = mem_alloc(size);
    if (!s->object || CNG.create(s->algorithm, &s->hash, s->object, size, NULL, 0, 0) < 0)
        goto failed;
    return true;
failed:
    sha256_close(s);
    return false;
}

static bool sha256_update(Sha256 *s, const BYTE *data, DWORD size)
{
    return CNG.data(s->hash, (PUCHAR)data, size, 0) >= 0;
}

static int hex_value(WCHAR c)
{
    if (c >= L'0' && c <= L'9') return c - L'0';
    if (c >= L'a' && c <= L'f') return c - L'a' + 10;
    if (c >= L'A' && c <= L'F') return c - L'A' + 10;
    return -1;
}

static bool sha256_matches(Sha256 *s, const WCHAR *hex)
{
    BYTE digest[32];
    if (lstrlenW(hex) != 64 || CNG.finish(s->hash, digest, sizeof digest, 0) < 0)
        return false;
    for (int i = 0; i < COUNTOF(digest); i++) {
        int a = hex_value(hex[i * 2]), b = hex_value(hex[i * 2 + 1]);
        if (a < 0 || b < 0 || digest[i] != (BYTE)((a << 4) | b))
            return false;
    }
    return true;
}

static bool manifest_sink(const void *data, DWORD n, DWORD content_length, void *ctx)
{
    PatchManifestText *m = ctx;
    if (m->used >= COUNTOF(m->text) || (content_length && content_length > COUNTOF(m->text) - 1) ||
        n > COUNTOF(m->text) - 1 - m->used)
        return false;
    const BYTE *bytes = data;
    for (DWORD i = 0; i < n; i++) {
        if (bytes[i] > 0x7f)
            return false;
        m->text[m->used++] = (WCHAR)bytes[i];
    }
    m->text[m->used] = 0;
    return true;
}

static bool manifest_line(WCHAR **p, WCHAR *out, int cap)
{
    int n = 0;
    while (**p && **p != L'\r' && **p != L'\n') {
        if (n + 1 >= cap)
            return false;
        out[n++] = *(*p)++;
    }
    if (**p == L'\r') (*p)++;
    if (**p == L'\n') (*p)++;
    out[n] = 0;
    return true;
}

static bool manifest_value(const WCHAR *line, const WCHAR *key, WCHAR *out, int cap)
{
    int n = lstrlenW(key);
    if (lstrlenW(line) <= n || memcmp(line, key, (size_t)n * sizeof(WCHAR)) || line[n] != L'=' ||
        !line[n + 1] || lstrlenW(line + n + 1) >= cap)
        return false;
    lstrcpyW(out, line + n + 1);
    return true;
}

static bool parse_patch_manifest(PatchManifestText *text, const WCHAR *tag, PatchManifest *m)
{
    WCHAR line[96], number[16];
    WCHAR *p = text->text;
    const WCHAR *target = tag[0] == L'v' || tag[0] == L'V' ? tag + 1 : tag;
    if (!manifest_line(&p, line, COUNTOF(line)) || lstrcmpW(line, L"SNAPRAIL-PATCH/1") ||
        !manifest_line(&p, line, COUNTOF(line)) || !manifest_value(line, L"base", m->base, COUNTOF(m->base)) ||
        lstrcmpW(m->base, SNAPRAIL_VERSION) ||
        !manifest_line(&p, line, COUNTOF(line)) || !manifest_value(line, L"target", m->target, COUNTOF(m->target)) ||
        lstrcmpW(m->target, target) ||
        !manifest_line(&p, line, COUNTOF(line)) || !manifest_value(line, L"size", number, COUNTOF(number)))
        return false;
    DWORD size = 0;
    for (const WCHAR *q = number; *q; q++) {
        if (*q < L'0' || *q > L'9' || size > ((DWORD)DOWNLOAD_LIMIT - (DWORD)(*q - L'0')) / 10u)
            return false;
        size = size * 10 + (*q - L'0');
    }
    if (size < DOWNLOAD_MIN)
        return false;
    m->size = size;
    if (!manifest_line(&p, line, COUNTOF(line)) || !manifest_value(line, L"sha256", m->sha256, COUNTOF(m->sha256)) ||
        lstrlenW(m->sha256) != 64 || *p)
        return false;
    for (int i = 0; i < 64; i++)
        if (hex_value(m->sha256[i]) < 0)
            return false;
    return true;
}

static bool fetch_patch_manifest(const WCHAR *tag, const WCHAR *name, PatchManifest *manifest)
{
    WCHAR url[256];
    wsprintfW(url, L"%s/releases/download/%s/%s", UPDATE_REPO, tag, name);
    PatchManifestText text = {0};
    DWORD status = 0;
    return http_fetch(UPDATE_HOST, url, NULL, &status, manifest_sink, &text) && status == 200 &&
           parse_patch_manifest(&text, tag, manifest);
}

static bool download_asset(const WCHAR *tag, const WCHAR *asset, WCHAR *path, int cap,
                           const PatchManifest *manifest, void (*progress)(int, void *), void *ctx)
{
    WCHAR tmp[MAX_PATH], reserved[MAX_PATH], candidate[MAX_PATH], url[256];
    DWORD n = GetTempPathW(MAX_PATH, tmp);
    if (!n || n >= MAX_PATH - 16 || cap < MAX_PATH)
        return false;
    wsprintfW(url, L"%s/releases/download/%s/%s", UPDATE_REPO, tag, asset);

    Http h;
    DWORD status = 0;
    bool response = http_get(&h, UPDATE_HOST, url, NULL, true, &status) && status == 200;
    bool ok = false;
    DWORD len = 0, header_size = sizeof len;
    if (response && !WH.headers(h.r, WINHTTP_QUERY_CONTENT_LENGTH | WINHTTP_QUERY_FLAG_NUMBER,
                                WINHTTP_HEADER_NAME_BY_INDEX, &len, &header_size, WINHTTP_NO_HEADER_INDEX))
        len = 0;
    if (len && (len < DOWNLOAD_MIN || len > DOWNLOAD_LIMIT || (manifest && len != manifest->size)))
        response = false;
    enum { BUF = 64 * 1024 };
    BYTE *buf = response ? mem_alloc(BUF) : NULL;
    HANDLE f = INVALID_HANDLE_VALUE;
    if (buf && GetTempFileNameW(tmp, L"Snp", 0, reserved)) {
        lstrcpyW(candidate, reserved);
        lstrcpyW(candidate + lstrlenW(candidate) - 3, L"exe");
        f = CreateFileW(candidate, GENERIC_WRITE | DELETE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
        DeleteFileW(reserved);
    }
    Sha256 hash = {0};
    if (f != INVALID_HANDLE_VALUE) {
        FILE_DISPOSITION_INFO del = {TRUE};
        DWORD total = 0, got = 0, written = 0;
        DWORD limit = manifest ? manifest->size : len ? len : DOWNLOAD_LIMIT;
        BYTE head[2] = {0, 0};
        ok = SetFileInformationByHandle(f, FileDispositionInfo, &del, sizeof del) &&
             (!manifest || sha256_open(&hash));
        while (ok) {
            if (!WH.read(h.r, buf, BUF, &got)) { ok = false; break; }
            if (!got) break;
            if (got > BUF || got > limit - total || !WriteFile(f, buf, got, &written, NULL) || written != got ||
                (manifest && !sha256_update(&hash, buf, got))) {
                ok = false;
                break;
            }
            if (total < 2)
                memcpy(head + total, buf, MINI(2 - total, got));
            total += got;
            if (progress) {
                DWORD measure = len ? len : manifest ? manifest->size : 0;
                int pct = measure ? (int)((unsigned long long)total * 100 / measure) : -1;
                if (pct > 99) pct = 99;
                progress(pct, ctx);
            }
        }
        ok = ok && head[0] == 'M' && head[1] == 'Z' && total >= DOWNLOAD_MIN &&
             (!len || total == len) && (!manifest || (total == manifest->size && sha256_matches(&hash, manifest->sha256)));
        if (ok) {
            del.DeleteFile = FALSE;
            ok = SetFileInformationByHandle(f, FileDispositionInfo, &del, sizeof del) != 0;
        }
        if (!CloseHandle(f) || !ok) {
            DeleteFileW(candidate);
            ok = false;
        } else {
            lstrcpyW(path, candidate);
        }
        if (manifest)
            sha256_close(&hash);
    }
    if (buf)
        mem_free(buf);
    http_close(&h);
    if (ok && progress)
        progress(100, ctx);
    return ok;
}

static bool prepare_download(const WCHAR *tag, WCHAR *path, int cap)
{
    if (!path || cap < MAX_PATH)
        return false;
    path[0] = 0;
    if (!tag)
        return false;
    int n = 0;
    while (n < UPDATE_TAG_CAP && tag_char_ok(tag[n]))
        n++;
    return n > 0 && n < UPDATE_TAG_CAP && !tag[n] && wh_load();
}

UpdateDownloadResult update_download(const WCHAR *tag, WCHAR *path, int cap, void (*progress)(int, void *), void *ctx)
{
    if (!prepare_download(tag, path, cap))
        return UPDATE_DOWNLOAD_FAILED;

    const WCHAR *target = tag[0] == L'v' || tag[0] == L'V' ? tag + 1 : tag;
    WCHAR patch[MAX_PATH], manifest_name[MAX_PATH];
    wsprintfW(patch, L"SnapRail_patch_%s_from_%s.exe", target, SNAPRAIL_VERSION);
    wsprintfW(manifest_name, L"SnapRail_patch_%s_from_%s.manifest", target, SNAPRAIL_VERSION);
    PatchManifest manifest = {0};
    if (fetch_patch_manifest(tag, manifest_name, &manifest) &&
        download_asset(tag, patch, path, cap, &manifest, progress, ctx))
        return UPDATE_DOWNLOAD_PATCH;
    if (download_asset(tag, SETUP_FULL_FILE, path, cap, NULL, progress, ctx))
        return UPDATE_DOWNLOAD_FULL;
    return UPDATE_DOWNLOAD_FAILED;
}
bool update_download_full_setup(const WCHAR *tag, WCHAR *path, int cap, void (*progress)(int, void *), void *ctx)
{
    return prepare_download(tag, path, cap) && download_asset(tag, SETUP_FULL_FILE, path, cap, NULL, progress, ctx);
}

bool http_fetch(const WCHAR *host, const WCHAR *path, const WCHAR *headers, DWORD *status,
                bool (*sink)(const void *data, DWORD n, DWORD content_length, void *ctx), void *ctx)
{
    *status = 0;
    if (!wh_load())
        return false;
    enum { BUF = 64 * 1024 };
    BYTE *buf = mem_alloc(BUF);
    Http h;
    bool ok = buf && http_get(&h, host, path, headers, true, status) && (*status == 200 || *status == 206);
    DWORD content_length = 0, size = sizeof content_length;
    if (ok && !WH.headers(h.r, WINHTTP_QUERY_CONTENT_LENGTH | WINHTTP_QUERY_FLAG_NUMBER,
                          WINHTTP_HEADER_NAME_BY_INDEX, &content_length, &size, WINHTTP_NO_HEADER_INDEX))
        content_length = 0;
    for (DWORD got = 0; ok;) {
        ok = WH.read(h.r, buf, BUF, &got) != 0;
        if (!ok || !got)
            break; /* failed, or the end */
        if (!sink(buf, got, content_length, ctx)) {
            ok = false; /* the caller has enough, or gave up */
            break;
        }
    }
    if (buf)
        http_close(&h);
    mem_free(buf);
    return ok;
}

/* this program's folder, ending in a backslash; 0 when it cannot be told */
static int own_dir(WCHAR *dir)
{
    DWORD n = GetModuleFileNameW(NULL, dir, MAX_PATH);
    if (n >= MAX_PATH)
        n = 0;
    while (n > 0 && dir[n - 1] != L'\\')
        n--;
    dir[n] = 0;
    return (int)n;
}

bool update_installed_copy(void)
{
    WCHAR dir[MAX_PATH], exe[MAX_PATH];
    int n = own_dir(dir);
    if (!n)
        return false;
    HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    if (FAILED(hr) && hr != RPC_E_CHANGED_MODE)
        return false;
    bool installed = install_find_exe(exe) && (wcsrchr(exe, L'\\') - exe) + 1 == n &&
                     CompareStringOrdinal(dir, n, exe, n, TRUE) == CSTR_EQUAL;
    if (SUCCEEDED(hr))
        CoUninitialize();
    return installed;
}

bool update_launch_command(const WCHAR *setup, WCHAR *cmd, PROCESS_INFORMATION *process)
{
    HANDLE guard = CreateFileW(setup, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (guard == INVALID_HANDLE_VALUE)
        return false;
    STARTUPINFOW si = {sizeof si};
    bool started = CreateProcessW(setup, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, process) != 0;
    CloseHandle(guard);
    return started;
}

bool update_launch(const WCHAR *setup, bool portable, bool patch, PROCESS_INFORMATION *process)
{
    WCHAR dir[MAX_PATH];
    int n = own_dir(dir);
    if (n <= 3)
        return false;
    dir[n - 1] = 0; /* without the last backslash */
    WCHAR cmd[2 * MAX_PATH + COUNTOF(L" /portable-update /patch-update /patch-base=" SNAPRAIL_VERSION L" \"/D=\"\"\"")];
    wsprintfW(cmd, L"\"%s\" %s%s \"/D=%s\"", setup, portable ? L"/portable-update" : L"/update",
              patch ? L" /patch-update /patch-base=" SNAPRAIL_VERSION : L"", dir);
    return update_launch_command(setup, cmd, process);
}

#ifndef SETUP /* the installer and its bootstrap do not run the check */
int update_check_main(void)
{
    UpdateResult r;
    update_check(&r);
    if (r.state != UPD_NEWER)
        return EXIT_NOTHING;
    HWND d = ipc_find();
    if (d) {
        WCHAR *argv[2] = {L"_update", r.tag};
        Str reply = {0};
        ipc_call(d, 2, argv, &reply);
        str_free(&reply);
    }
    return EXIT_OK;
}

#endif
