/* Deus Ex (GOTY 1.112fm) with DXController on Wine-NX: what the game folder and the
 * card's registry need, done once on the console from one program, like the
 * Condemned pack's setup. It lives in the game's System folder, next to deusex.exe;
 * the "Deus Ex: Setup" NSP starts it.
 *
 * - The pack's files are checked: the mod's launcher, DeusEx.u and DXController.u,
 *   the pack's SDL3.dll, DXVK's d3d9.dll and the Visual C++ 2015-2022 runtime.
 * - Fire.dll (water and fire textures) gets the fix for Wine-NX's Box64, which does
 *   not see its self-modifying code: without it the game crashes loading Liberty
 *   Island (deusex_setup_core.h, fire_patch).
 * - With the Russian translation, DeusEx.rut_u is rebuilt from the mod's DeusEx.u
 *   and the translation's strings: the engine loads it in place of DeusEx.u, and the
 *   translation's own copy is the stock package, which the mod cannot use.
 * - DeusEx.ini / User.ini: first start marked done, the Direct3D 9 renderer
 *   (through DXVK), 1280x720 in real fullscreen (DXVK applies the game's
 *   brightness, a gamma ramp, only there), the launcher's raw input off and 60 fps,
 *   the pad's A/B and X/Y as labelled on the Switch, belt items on keys.
 * - DirectSound registered, as regsvr32 would: the game's Galaxy sound creates it
 *   through CoCreateInstance, and Wine's first-run setup does not run on the Switch.
 *
 * The originals are kept as NAME.orig (once). Each step is reported to
 * wine-nx-runtime.log as a [DEUSEX SETUP] line and the outcome in a message box; the
 * exit code is 0 when every step worked. Running it again is harmless and puts the
 * pack's settings back. */
#define COBJMACROS
#include <windows.h>
#include <winternl.h>
#include <ole2.h>

/* Built without a C runtime; the compiler still expects these. */
void *memset( void *dst, int c, size_t n )
{
    unsigned char *p = dst;
    while (n--) *p++ = (unsigned char)c;
    return dst;
}

void *memcpy( void *dst, const void *src, size_t n )
{
    unsigned char *d = dst;
    const unsigned char *s = src;
    while (n--) *d++ = *s++;
    return dst;
}

void *memmove( void *dst, const void *src, size_t n )
{
    unsigned char *d = dst;
    const unsigned char *s = src;
    if (d < s) while (n--) *d++ = *s++;
    else while (n--) d[n] = s[n];
    return dst;
}

#include "deusex_setup_core.h"

__declspec(dllimport) NTSTATUS NTAPI NtDisplayString( const UNICODE_STRING *str );

#define SETUP_BUILD 3

#define LAUNCHER_SHA     "7517156551f5a6d0351eeaa995395e6d9331efdde483a29f785750a9d1c4d629"   /* DXController 1.6.1 DeusEx.exe */
#define DXCONTROLLER_SHA "e397dcf482be35c3664428dc38db0fda3639d27e682e1e5d83d4f6e5872206f8"   /* DXController 1.6.1 DXController.u */
#define SDL3_SHA         "3b28455e1c36f3ca9bbb92eae62df71149061f8b63e84daaa9bbb012d3e488d1"   /* the pack's SDL3.dll */

static const GUID clsid_directsound =
    { 0x47d4d946, 0x62e8, 0x11cf, { 0x93, 0xbc, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00 } };
static const GUID iid_idirectsound =
    { 0x279afa83, 0x4981, 0x11ce, { 0xa5, 0x21, 0x00, 0x20, 0xaf, 0x0b, 0xe5, 0x60 } };

/* One line: "[DEUSEX SETUP] <label> <name>: <result> 0x<value>". The runtime ends
 * each NtDisplayString line itself. */
static void report( const char *label, const WCHAR *name, const char *result, DWORD value )
{
    static const char hex[] = "0123456789abcdef";
    const char *prefix = "[DEUSEX SETUP] ";
    WCHAR buffer[400];
    UNICODE_STRING str;
    unsigned int n = 0, i;

    while (*prefix) buffer[n++] = *prefix++;
    while (*label && n < 100) buffer[n++] = *label++;
    if (name)
    {
        buffer[n++] = ' ';
        while (*name && n < 300) buffer[n++] = *name++;
    }
    buffer[n++] = ':';
    buffer[n++] = ' ';
    while (*result && n < 380) buffer[n++] = *result++;
    buffer[n++] = ' ';
    buffer[n++] = '0';
    buffer[n++] = 'x';
    for (i = 0; i < 8; i++) buffer[n++] = hex[(value >> (28 - i * 4)) & 15];
    str.Buffer = buffer;
    str.Length = n * sizeof(WCHAR);
    str.MaximumLength = str.Length;
    NtDisplayString( &str );
}

/* ---- the game's System folder: this program's own folder ---- */

static WCHAR game_dir[MAX_PATH];
static unsigned int game_dir_len;

static void find_game_dir( void )
{
    unsigned int i;

    game_dir_len = GetModuleFileNameW( NULL, game_dir, MAX_PATH - 32 );
    for (i = game_dir_len; i; i--) if (game_dir[i - 1] == '\\' || game_dir[i - 1] == '/') break;
    game_dir_len = i;
    game_dir[i] = 0;
}

/* path = game folder + name (+ suffix) */
static const WCHAR *game_file( WCHAR *path, const WCHAR *name, const WCHAR *suffix )
{
    unsigned int n = 0;

    while (n < game_dir_len) { path[n] = game_dir[n]; n++; }
    while (*name && n < MAX_PATH - 8) path[n++] = *name++;
    while (suffix && *suffix && n < MAX_PATH - 1) path[n++] = *suffix++;
    path[n] = 0;
    return path;
}

/* ---- files ---- */

static void *alloc( DWORD size ) { return HeapAlloc( GetProcessHeap(), 0, size ); }
static void release( void *p ) { if (p) HeapFree( GetProcessHeap(), 0, p ); }

/* The whole file, with extra bytes of room after it; NULL when it is missing. */
static uint8_t *read_file( const WCHAR *name, DWORD *size, DWORD extra )
{
    WCHAR path[MAX_PATH];
    HANDLE file = CreateFileW( game_file( path, name, NULL ), GENERIC_READ, FILE_SHARE_READ, NULL,
                               OPEN_EXISTING, 0, NULL );
    uint8_t *data;
    DWORD got = 0;

    if (file == INVALID_HANDLE_VALUE) return NULL;
    *size = GetFileSize( file, NULL );
    if (*size == INVALID_FILE_SIZE || !(data = alloc( *size + extra + 1 )))
    {
        CloseHandle( file );
        report( "read", path, "failed, error", GetLastError() );
        return NULL;
    }
    if (!ReadFile( file, data, *size, &got, NULL ) || got != *size)
    {
        report( "read", path, "failed, error", GetLastError() );
        CloseHandle( file );
        release( data );
        return NULL;
    }
    CloseHandle( file );
    return data;
}

static BOOL exists( const WCHAR *name )
{
    WCHAR path[MAX_PATH];
    return GetFileAttributesW( game_file( path, name, NULL ) ) != INVALID_FILE_ATTRIBUTES;
}

/* The original kept once as NAME.orig; TRUE when it is there. */
static BOOL keep_original( const WCHAR *name )
{
    WCHAR path[MAX_PATH], orig[MAX_PATH];

    game_file( path, name, NULL );
    game_file( orig, name, L".orig" );
    if (GetFileAttributesW( orig ) != INVALID_FILE_ATTRIBUTES) return TRUE;
    if (CopyFileW( path, orig, TRUE )) return TRUE;
    report( "keep a copy of", path, "failed, error", GetLastError() );
    return FALSE;
}

/* Writes the file and reads it back. */
static BOOL write_file( const WCHAR *name, const uint8_t *data, DWORD size )
{
    WCHAR path[MAX_PATH];
    HANDLE file = CreateFileW( game_file( path, name, NULL ), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                               FILE_ATTRIBUTE_NORMAL, NULL );
    DWORD put = 0, back_size = 0, i;
    uint8_t *back;
    BOOL same;

    if (file == INVALID_HANDLE_VALUE)
    {
        report( "write", path, "failed, error", GetLastError() );
        return FALSE;
    }
    if (!WriteFile( file, data, size, &put, NULL ) || put != size)
    {
        report( "write", path, "failed, error", GetLastError() );
        CloseHandle( file );
        return FALSE;
    }
    CloseHandle( file );
    if (!(back = read_file( name, &back_size, 0 ))) return FALSE;
    same = back_size == size;
    for (i = 0; same && i < size; i++) same = back[i] == data[i];
    release( back );
    if (!same) report( "read back", path, "DIFFERENT from what was written, size", back_size );
    return same;
}

/* ---- the steps ---- */

/* The pack's own files, which the game's folder has only once the pack is copied over it. */
static BOOL check_pack( void )
{
    static const struct { const WCHAR *name; const char *sha; } files[] =
    {
        { L"DeusEx.exe", LAUNCHER_SHA },
        { L"DeusEx.u", MOD_DEUSEX_U_SHA },
        { L"DXController.u", DXCONTROLLER_SHA },
        { L"SDL3.dll", SDL3_SHA },
        { L"d3d9.dll", NULL },
        { L"msvcp140.dll", NULL },
        { L"vcruntime140.dll", NULL },
    };
    WCHAR path[MAX_PATH];
    unsigned int i;
    BOOL ok = TRUE;

    for (i = 0; i < sizeof(files) / sizeof(files[0]); i++)
    {
        DWORD size = 0;
        uint8_t *data;

        game_file( path, files[i].name, NULL );
        if (!files[i].sha)
        {
            BOOL here = exists( files[i].name );
            report( "check", path, here ? "present" : "MISSING", 0 );
            ok &= here;
            continue;
        }
        if (!(data = read_file( files[i].name, &size, 0 )))
        {
            report( "check", path, "MISSING", 0 );
            ok = FALSE;
            continue;
        }
        if (sha256_is( data, size, files[i].sha )) report( "check", path, "the pack's, size", size );
        else
        {
            report( "check", path, "NOT the pack's (copy the pack over the game), size", size );
            ok = FALSE;
        }
        release( data );
    }
    return ok;
}

enum fire_state { FIRE_FIXED_NOW, FIRE_ALREADY, FIRE_MISSING, FIRE_UNKNOWN, FIRE_FAILED };

static enum fire_state fix_fire( void )
{
    WCHAR path[MAX_PATH];
    DWORD size = 0;
    uint8_t *data = read_file( L"Fire.dll", &size, 0 ), *out = NULL;
    uint32_t *relocs = NULL;
    enum fire_state state;
    int rc;

    game_file( path, L"Fire.dll", NULL );
    if (!data)
    {
        report( "open", path, "MISSING", 0 );
        return FIRE_MISSING;
    }
    if (size == FIRE_FIXED_SIZE && sha256_is( data, size, FIRE_FIXED_SHA ))
    {
        report( "Fire.dll", path, "already fixed, size", size );
        release( data );
        return FIRE_ALREADY;
    }
    if (size != FIRE_SIZE || !sha256_is( data, size, FIRE_STOCK_SHA ))
    {
        report( "Fire.dll", path, "an unknown version, left as it is; size", size );
        release( data );
        return FIRE_UNKNOWN;
    }
    out = alloc( FIRE_FIXED_SIZE );
    relocs = alloc( FIRE_MAX_RELOCS * sizeof(uint32_t) );
    if (!out || !relocs) rc = -1;
    else rc = fire_patch( data, size, out, relocs );
    if (rc) report( "Fire.dll", path, "the fix FAILED at check", (DWORD)rc );
    if (!rc && keep_original( L"Fire.dll" ) && write_file( L"Fire.dll", out, FIRE_FIXED_SIZE ))
    {
        report( "Fire.dll", path, "fixed, size", FIRE_FIXED_SIZE );
        state = FIRE_FIXED_NOW;
    }
    else state = FIRE_FAILED;
    release( data );
    release( out );
    release( relocs );
    return state;
}

enum rut_state { RUT_BUILT_NOW, RUT_READY, RUT_NONE, RUT_NEED_PACK, RUT_UNKNOWN, RUT_FAILED };

static enum rut_state build_rut( void )
{
    WCHAR path[MAX_PATH];
    DWORD rut_size = 0, mod_size = 0;
    uint8_t *rut = read_file( L"DeusEx.rut_u", &rut_size, 0 ), *mod = NULL, *out = NULL;
    enum rut_state state;
    int rc;

    game_file( path, L"DeusEx.rut_u", NULL );
    if (!rut)
    {
        report( "DeusEx.rut_u", path, "not there: no Russian translation, nothing to do", 0 );
        return RUT_NONE;
    }
    if (rut_size == MOD_U_SIZE && sha256_is( rut, rut_size, RUT_BUILT_SHA ))
    {
        report( "DeusEx.rut_u", path, "already built for the mod, size", rut_size );
        release( rut );
        return RUT_READY;
    }
    if (rut_size != RUT_SIZE || !sha256_is( rut, rut_size, RUT_TRANSLATION_SHA ))
    {
        report( "DeusEx.rut_u", path, "an unknown version, left as it is; size", rut_size );
        release( rut );
        return RUT_UNKNOWN;
    }
    mod = read_file( L"DeusEx.u", &mod_size, 0 );
    out = alloc( MOD_U_SIZE );
    if (!mod || !out) rc = -1;
    else rc = rut_build( rut, rut_size, mod, mod_size, out );
    if (rc == 2 || !mod)
    {
        report( "DeusEx.rut_u", path, "not built: DeusEx.u is not the mod's (copy the pack over the game)", 0 );
        state = RUT_NEED_PACK;
    }
    else if (rc)
    {
        report( "DeusEx.rut_u", path, "the build FAILED at check", (DWORD)rc );
        state = RUT_FAILED;
    }
    else if (keep_original( L"DeusEx.rut_u" ) && write_file( L"DeusEx.rut_u", out, MOD_U_SIZE ))
    {
        report( "DeusEx.rut_u", path, "built for the mod, size", MOD_U_SIZE );
        state = RUT_BUILT_NOW;
    }
    else state = RUT_FAILED;
    release( rut );
    release( mod );
    release( out );
    return state;
}

/* name gets the changes; a missing file starts from template (the game's default). */
static BOOL set_ini( const WCHAR *name, const WCHAR *template_name, const struct ini_section *changes,
                     unsigned int count )
{
    WCHAR path[MAX_PATH];
    DWORD size = 0, cap;
    BOOL fresh = !exists( name ), ok = FALSE;
    uint8_t *in = read_file( fresh ? template_name : name, &size, 0 ), *out;
    struct ini_line *lines = alloc( INI_MAX_LINES * sizeof(*lines) );
    uint32_t written;

    game_file( path, name, NULL );
    if (!in || !lines)
    {
        report( "settings", path, "no file and no template, error", GetLastError() );
        release( in );
        release( lines );
        return FALSE;
    }
    cap = size + 4096;
    if ((out = alloc( cap )) && (written = ini_patch( in, size, out, cap, changes, count, lines )) &&
        (fresh || keep_original( name )) && write_file( name, out, written ))
    {
        report( fresh ? "settings written from the default" : "settings written", path, "size", written );
        ok = TRUE;
    }
    else report( "settings", path, "NOT written, size", size );
    release( in );
    release( out );
    release( lines );
    return ok;
}

/* What regsvr32 does for a DLL: load it and call its DllRegisterServer. */
static BOOL register_dll( const WCHAR *name )
{
    HRESULT (WINAPI *register_server)(void);
    HMODULE module;
    HRESULT hr;

    if (!(module = LoadLibraryW( name )))
    {
        report( "load", name, "failed, error", GetLastError() );
        return FALSE;
    }
    if (!(register_server = (void *)GetProcAddress( module, "DllRegisterServer" )))
    {
        report( "register", name, "has no DllRegisterServer, error", GetLastError() );
        FreeLibrary( module );
        return FALSE;
    }
    hr = register_server();
    report( "register", name, SUCCEEDED(hr) ? "ok, hr" : "failed, hr", (DWORD)hr );
    FreeLibrary( module );
    return SUCCEEDED(hr);
}

/* The call Galaxy.dll makes for its sound device. */
static BOOL check_directsound( void )
{
    IUnknown *sound = NULL;
    HRESULT hr = CoCreateInstance( &clsid_directsound, NULL, CLSCTX_INPROC_SERVER,
                                   &iid_idirectsound, (void **)&sound );

    report( "CoCreateInstance", L"CLSID_DirectSound", SUCCEEDED(hr) ? "ok, hr" : "failed, hr", (DWORD)hr );
    if (sound) IUnknown_Release( sound );
    return SUCCEEDED(hr);
}

/* ---- the message at the end ---- */

static WCHAR message[1536];
static unsigned int message_len;

static void say( const WCHAR *text )
{
    while (*text && message_len < sizeof(message) / sizeof(message[0]) - 1) message[message_len++] = *text++;
    message[message_len] = 0;
}

void __stdcall start(void)
{
    static const WCHAR *const fire_lines[] =
    {
        L"Fire.dll: fixed / исправлен\n",
        L"Fire.dll: OK\n",
        L"Fire.dll: NOT FOUND, copy the game into this folder / НЕ НАЙДЕН, скопируйте игру в эту папку\n",
        L"Fire.dll: unknown version, not changed (GOG 1.112fm needed) / неизвестная версия, не изменён (нужна GOG 1.112fm)\n",
        L"Fire.dll: FAILED / ОШИБКА (wine-nx-runtime.log)\n",
    };
    static const WCHAR *const rut_lines[] =
    {
        L"Russian: made for the mod / русский перевод подготовлен для мода\n",
        L"Russian: OK / русский перевод: OK\n",
        L"No Russian translation: the game stays in English / перевода нет, игра будет на английском\n",
        L"Russian: copy the pack over the game first / русский: сначала скопируйте пак поверх игры\n",
        L"Russian: unknown translation, not changed / неизвестный перевод, не изменён\n",
        L"Russian: FAILED / русский: ОШИБКА (wine-nx-runtime.log)\n",
    };
    enum fire_state fire;
    enum rut_state rut;
    BOOL ok, pack, settings, sound;
    HRESULT hr;

    report( "start", NULL, "build", SETUP_BUILD );
    find_game_dir();

    pack = check_pack();
    fire = fix_fire();
    rut = build_rut();
    settings = set_ini( L"DeusEx.ini", L"Default.ini", deusex_ini, sizeof(deusex_ini) / sizeof(deusex_ini[0]) );
    settings &= set_ini( L"User.ini", L"DefUser.ini", user_ini, sizeof(user_ini) / sizeof(user_ini[0]) );

    hr = OleInitialize( NULL );
    report( "OleInitialize", NULL, SUCCEEDED(hr) ? "ok, hr" : "failed, hr", (DWORD)hr );
    sound = register_dll( L"dsound.dll" );
    sound &= check_directsound();
    if (SUCCEEDED(hr)) OleUninitialize();

    ok = pack && fire <= FIRE_ALREADY && rut <= RUT_NONE && settings && sound;
    report( ok ? "done, all steps worked" : "done, a step FAILED (see above)", NULL, "exit code", !ok );

    say( ok ? L"Setup done, start Deus Ex.\nНастройка завершена, запускайте Deus Ex.\n\n"
            : L"Setup found problems:\nНастройка нашла проблемы:\n\n" );
    say( pack ? L"Pack files: OK / файлы пака: OK\n"
              : L"Pack files missing: copy the pack over the game / нет файлов пака: скопируйте пак поверх игры\n" );
    say( fire_lines[fire] );
    say( rut_lines[rut] );
    say( settings ? L"DeusEx.ini, User.ini: OK\n" : L"DeusEx.ini, User.ini: FAILED / ОШИБКА\n" );
    say( sound ? L"DirectSound: OK\n" : L"DirectSound: FAILED / ОШИБКА (wine-nx-runtime.log)\n" );
    MessageBoxW( NULL, message, L"Deus Ex: Setup", ok ? MB_OK | MB_ICONINFORMATION : MB_OK | MB_ICONWARNING );
    ExitProcess( !ok );
}
