// The menus of Windows apps name keys "Ctrl+Shift+S". On dynOS they say ⇧⌘S, as everywhere: that is what the person presses, and what
// the compositor makes of it is what the app knows (keys.conf). Wine tells this library that the window of a menu was made, right
// before the menu is measured and drawn, and the words behind the tab of each item are changed then. Between two menus nothing of
// this runs. Menus that an app draws itself get the signs from the fonts, where it shapes its text.
//
// Built three times (PKGBUILD): dynos-menus.dll for apps of 64 and of 32 bits, and with RUN dynos-run.exe, which starts an app, has
// Wine call the library, and stays until the app and all that it started are over.
#ifdef TEST                                       // on Linux, without Windows: only what becomes what
#include <stdio.h>
#include <wchar.h>
typedef wchar_t WCHAR;
typedef int     BOOL;
enum { FALSE, TRUE };
#else
#define UNICODE
#include <windows.h>
#endif

#ifndef RUN
#ifndef TEST
static void name(HMENU menu);

// Wine knows this function by its place in the library, and the place has to be the same for both kinds of apps: it stays the first.
__declspec(dllexport) void CALLBACK Made(HWINEVENTHOOK hook, DWORD event, HWND window, LONG object, LONG child, DWORD thread, DWORD time) {
    if (object == OBJID_WINDOW && GetClassLongW(window, GCW_ATOM) == 32768)
        name((HMENU)SendMessageW(window, 0x01E1 /* MN_GETHMENU */, 0, 0));
}

BOOL WINAPI DllMainCRTStartup(HINSTANCE us, DWORD why, void *more) {
    return TRUE;
}
#endif

// How many letters of `text` are this word, whatever their case; 0 when it is another one.
static int is(const WCHAR *text, const char *word) {
    int n = 0;
    for (; word[n]; ++n)
        if ((text[n] >= 'A' && text[n] <= 'Z' ? text[n] + 32 : text[n]) != word[n])
            return 0;
    return n;
}

enum { CONTROL = 1, OPTION = 2, SHIFT = 4, COMMAND = 8 };
static const struct { const char *word; int held; } HELD[] = {{"ctrl", COMMAND}, {"control", COMMAND}, {"ctl", COMMAND}, {"strg", COMMAND}, {"alt", OPTION}, {"shift", SHIFT}, {"umschalt", SHIFT}, {"maj", SHIFT}, {"win", CONTROL}};
static const struct { const char *word; WCHAR sign; int moves; } KEYS[] = {{"left", 0x2190, 1}, {"up", 0x2191, 1}, {"right", 0x2192, 1}, {"down", 0x2193, 1}, {"backspace", 0x232B, 1}, {"delete", 0x2326, 1}, {"del", 0x2326, 1},
                                                                          {"return", 0x21A9, 0}, {"enter", 0x21A9, 0}, {"escape", 0x238B, 0}, {"esc", 0x238B, 0}, {"tab", 0x21E5, 0}};

// Where the desktop keeps a shortcut for itself, the app has the one with Control; through text Option goes by words (keys.conf).
static int command(int others, const WCHAR *key, int length, int moves) {
    const char *kept = others == 0 ? "hm`. " : others == SHIFT ? "q345`" : others == OPTION ? "hdcqt" : others == (OPTION | SHIFT) ? "34" : "";
    if (moves && !(others & OPTION))
        return OPTION;
    if (length == 1)
        for (; *kept; ++kept)
            if (is(key, (const char[]){*kept, 0}))
                return CONTROL;
    return is(key, "space") == length || is(key, "tab") == length || (others == OPTION && (is(key, "e") && length > 1)) ? CONTROL : COMMAND;
}

// "Ctrl+Shift+S" -> "⇧⌘S". What is not a shortcut stays. False when nothing changed.
static BOOL sign(const WCHAR *from, WCHAR *to, int room) {
    BOOL changed = FALSE;
    int  n       = 0;
    while (*from && n < room - 8) {
        int held = 0, length;
        for (int i = 0; i < (int)(sizeof(HELD) / sizeof(*HELD)); ++i) {
            const WCHAR *next = from + (length = is(from, HELD[i].word));
            while (*next == ' ')
                ++next;
            if (length && (*next == '+' || *next == '-') && next[1]) {
                held |= HELD[i].held;
                from = next + 1;
                while (*from == ' ')
                    ++from;
                i = -1;
            }
        }
        for (length = !!*from; from[length] && from[length] != ' ' && from[length] != ',' && from[length] != ')' && from[length] != '/'; ++length) {}
        if (held) {
            WCHAR key = 0;
            int   moves = 0;
            for (int i = 0; i < (int)(sizeof(KEYS) / sizeof(*KEYS)) && !key; ++i)
                if (is(from, KEYS[i].word) == length)
                    key = KEYS[i].sign, moves = KEYS[i].moves;
            if (held & COMMAND)
                held = (held & ~COMMAND) | command(held & (OPTION | SHIFT), from, length, moves);
            if (held & CONTROL) to[n++] = 0x2303;
            if (held & OPTION) to[n++] = 0x2325;
            if (held & SHIFT) to[n++] = 0x21E7;
            if (held & COMMAND) to[n++] = 0x2318;
            if (key) {
                to[n++] = key;
                from += length;
                length = 0;
            }
            changed = TRUE;
        }
        while (length-- > 0 && n < room - 1)
            to[n++] = *from++;
        while ((*from == ' ' || *from == ',' || *from == ')' || *from == '/') && n < room - 1)
            to[n++] = *from++;
    }
    to[n] = 0;
    return changed && !*from;
}

#ifdef TEST
int main(void) {
    static const WCHAR *const PAIRS[][2] = {
        {L"Ctrl+S", L"\x2318S"}, {L"Ctrl+Shift+S", L"\x21E7\x2318S"}, {L"CTRL+ALT+DEL", L"\x2325\x2318\x2326"}, {L"Alt+F4", L"\x2325" L"F4"}, {L"Ctrl+Left", L"\x2325\x2190"}, {L"Ctrl+H", L"\x2303H"},
        {L"Ctrl+Shift+Q", L"\x2303\x21E7Q"}, {L"Ctrl++", L"\x2318+"}, {L"Ctrl+Num +", L"\x2318Num +"}, {L"Ctrl+C, Ctrl+Ins", L"\x2318" L"C, \x2318Ins"}, {L"Ctrl + K", L"\x2318K"}, {L"Shift+Enter", L"\x21E7\x21A9"},
        {L"Ctrl+Tab", L"\x2303\x21E5"}, {L"Ctrl+Space", L"\x2303Space"}, {L"Ctrl+Alt+Esc", L"\x2303\x2325\x238B"}, {L"Ctrl+E", L"\x2318" L"E"}, {L"Ctrl+/", L"\x2318/"}, {L"F5", 0}, {L"Del", 0}, {L"Control", 0}, {L"", 0}};
    int failed = 0;
    for (unsigned i = 0; i < sizeof(PAIRS) / sizeof(*PAIRS); ++i) {
        WCHAR      to[64];
        const BOOL DID = sign(PAIRS[i][0], to, 64);
        BOOL       good = DID == !!PAIRS[i][1];
        for (int n = 0; good && DID && (n == 0 || PAIRS[i][1][n - 1]); ++n)
            good = to[n] == PAIRS[i][1][n];
        failed += !good;
        if (!good) {
            printf("FAILED ");
            for (const WCHAR* c = PAIRS[i][0]; *c; ++c) printf("%c", (char)*c);
            for (const WCHAR* c = to; *c; ++c) printf(" %04X", *c);
            printf("\n");
        }
    }
    printf(failed ? "Some names of keys are wrong.\n" : "OK     names of keys in the menus of Windows apps\n");
    return failed;
}
#else
static void name(HMENU menu) {
    WCHAR text[256];
    for (int i = GetMenuItemCount(menu) - 1; i >= 0; --i) {
        MENUITEMINFOW item = {.cbSize = sizeof(item), .fMask = MIIM_STRING | MIIM_FTYPE, .dwTypeData = text, .cch = 200};
        if (!GetMenuItemInfoW(menu, i, TRUE, &item) || item.fType & (MFT_OWNERDRAW | MFT_BITMAP | MFT_SEPARATOR))
            continue;
        WCHAR *tab = text, signs[256];
        while (*tab && *tab != '\t')
            ++tab;
        if (!*tab || !sign(tab + 1, signs, 256 - (tab + 1 - text)))
            continue;
        for (int n = 0; (tab[n + 1] = signs[n]); ++n) {}
        item.fMask = MIIM_STRING;
        SetMenuItemInfoW(menu, i, TRUE, &item);
    }
}
#endif

#else
// Wine starts these when an app first needs them, so they belong to the job of that app, and they never end.
static const WCHAR *const OWN[] = {L"\\explorer.exe", L"\\rpcss.exe", L"\\services.exe", L"\\svchost.exe", L"\\winedevice.exe", L"\\plugplay.exe", L"\\conhost.exe", L"\\tabtip.exe"};

static BOOL own(DWORD id) {
    WCHAR  path[1024];
    DWORD  length = 1024;
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, id);
    BOOL   is = !process; // it has ended by now
    if (process && QueryFullProcessImageNameW(process, 0, path, &length))
        for (unsigned i = 0; !is && i < sizeof(OWN) / sizeof(*OWN); ++i) {
            const DWORD NAME = lstrlenW(OWN[i]);
            is = length > NAME && !lstrcmpiW(path + length - NAME, OWN[i]);
        }
    if (process)
        CloseHandle(process);
    return is;
}

// Nothing of the app is left. When in doubt it is still there.
static BOOL over(HANDLE job) {
    static struct { JOBOBJECT_BASIC_PROCESS_ID_LIST list; ULONG_PTR more[255]; } there;
    if (!QueryInformationJobObject(job, JobObjectBasicProcessIdList, &there, sizeof(there), NULL) || there.list.NumberOfAssignedProcesses > 256)
        return FALSE;
    for (DWORD i = 0; i < there.list.NumberOfProcessIdsInList; ++i)
        if (!own(there.list.ProcessIdList[i]))
            return FALSE;
    return TRUE;
}

void WINAPI Run(void) {
    WCHAR *command = GetCommandLineW();
    BOOL   inside  = FALSE;
    while (*command && (inside || (*command != ' ' && *command != '\t')))
        inside ^= *command++ == '"';
    while (*command == ' ' || *command == '\t')
        ++command;

    HMODULE menus = LoadLibraryW(L"dynos-menus.dll");
    if (menus)
        SetWinEventHook(EVENT_OBJECT_CREATE, EVENT_OBJECT_CREATE, menus, (WINEVENTPROC)(void *)GetProcAddress(menus, "Made"), 0, 0, WINEVENT_INCONTEXT);

    GetDesktopWindow(); // Wine's explorer.exe comes with the first window: let it be ours and not the app's
    STARTUPINFOW        how = {.cb = sizeof(how)};
    PROCESS_INFORMATION app;
    if (!CreateProcessW(NULL, command, NULL, NULL, FALSE, CREATE_SUSPENDED, NULL, NULL, &how, &app))
        ExitProcess(GetLastError());
    HANDLE job = CreateJobObjectW(NULL, NULL), port = CreateIoCompletionPort(INVALID_HANDLE_VALUE, NULL, 0, 1);
    JOBOBJECT_ASSOCIATE_COMPLETION_PORT ends = {job, port};
    const BOOL ALL = SetInformationJobObject(job, JobObjectAssociateCompletionPortInformation, &ends, sizeof(ends)) && AssignProcessToJobObject(job, app.hProcess);
    ResumeThread(app.hThread);

    DWORD      what = 0, code = 0;
    ULONG_PTR  key;
    OVERLAPPED *process;
    while (ALL && GetQueuedCompletionStatus(port, &what, &key, &process, INFINITE)) // a message for each process that comes or goes
        if (what == JOB_OBJECT_MSG_ACTIVE_PROCESS_ZERO || (what != JOB_OBJECT_MSG_NEW_PROCESS && over(job)))
            break;
    WaitForSingleObject(app.hProcess, INFINITE);
    GetExitCodeProcess(app.hProcess, &code);
    ExitProcess(code);
}
#endif
