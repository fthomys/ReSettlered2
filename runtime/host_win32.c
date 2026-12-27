/* host.h for Windows. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "host.h"

#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x2
#endif

static uint64_t reserved_base, reserved_size;

bool host_reserve(void *base, uint64_t size)
{
    void *p = VirtualAlloc(base, size, MEM_RESERVE, PAGE_NOACCESS);
    if (p != base) {
        if (p)
            VirtualFree(p, 0, MEM_RELEASE);
        return false;
    }
    reserved_base = (uint64_t)(uintptr_t)base;
    reserved_size = size;
    return true;
}

/* Committed pages are zero until first touched, like fresh mmap pages, but
 * they count against the commit limit right away. */
bool host_commit(void *p, uint64_t size)
{
    return VirtualAlloc(p, size, MEM_COMMIT, PAGE_READWRITE) == p;
}

typedef struct {
    void *(*fn)(void *);
} ThreadStart;

static DWORD WINAPI thread_start(void *arg)
{
    ThreadStart start = *(ThreadStart *)arg;
    HeapFree(GetProcessHeap(), 0, arg);
    start.fn(NULL);
    return 0;
}

bool host_thread(void *(*fn)(void *), uint64_t stack_size)
{
    ThreadStart *start = HeapAlloc(GetProcessHeap(), 0, sizeof *start);
    if (!start)
        return false;
    start->fn = fn;
    /* Without the flag the size is committed at once instead of reserved */
    HANDLE t = CreateThread(NULL, (SIZE_T)stack_size, thread_start, start,
                            STACK_SIZE_PARAM_IS_A_RESERVATION, NULL);
    if (!t) {
        HeapFree(GetProcessHeap(), 0, start);
        return false;
    }
    CloseHandle(t);
    return true;
}

static void (*fault_report)(uint64_t, int);

static int fault_signal(DWORD code)
{
    switch (code) {
    case EXCEPTION_ACCESS_VIOLATION:
    case EXCEPTION_IN_PAGE_ERROR:
    case EXCEPTION_STACK_OVERFLOW:
        return SIGSEGV;
    case EXCEPTION_ILLEGAL_INSTRUCTION:
    case EXCEPTION_PRIV_INSTRUCTION:
        return SIGILL;
    case EXCEPTION_INT_DIVIDE_BY_ZERO:
    case EXCEPTION_INT_OVERFLOW:
        return SIGFPE;
    default:
        return 0;
    }
}

static uint64_t fault_address(EXCEPTION_RECORD *er)
{
    if ((er->ExceptionCode == EXCEPTION_ACCESS_VIOLATION
         || er->ExceptionCode == EXCEPTION_IN_PAGE_ERROR)
        && er->NumberParameters >= 2)
        return (uint64_t)er->ExceptionInformation[1];
    return (uint64_t)(uintptr_t)er->ExceptionAddress;
}

/* Vectored handlers see first-chance exceptions, including ones that SDL or
 * a graphics driver catch themselves. A fault inside the guest range is
 * always ours and always fatal, so that is reported here; everything else
 * waits until nobody handled it. */
static LONG WINAPI on_guest_fault(EXCEPTION_POINTERS *ep)
{
    EXCEPTION_RECORD *er = ep->ExceptionRecord;
    if (er->ExceptionCode != EXCEPTION_ACCESS_VIOLATION || er->NumberParameters < 2)
        return EXCEPTION_CONTINUE_SEARCH;
    uint64_t a = (uint64_t)er->ExceptionInformation[1];
    if (a >= reserved_base && a - reserved_base < reserved_size)
        fault_report(a, SIGSEGV);
    return EXCEPTION_CONTINUE_SEARCH;
}

static LONG WINAPI on_unhandled(EXCEPTION_POINTERS *ep)
{
    EXCEPTION_RECORD *er = ep->ExceptionRecord;
    int sig = fault_signal(er->ExceptionCode);
    if (sig)
        fault_report(fault_address(er), sig);
    return EXCEPTION_CONTINUE_SEARCH;
}

void host_fault_handler(void (*report)(uint64_t host_addr, int sig))
{
    fault_report = report;
    AddVectoredExceptionHandler(1, on_guest_fault);
    SetUnhandledExceptionFilter(on_unhandled);
}

void host_pass_focus(unsigned pid)
{
    AllowSetForegroundWindow(pid);
}

uint64_t host_time_us(void)
{
    static LARGE_INTEGER freq;
    LARGE_INTEGER now;
    if (!freq.QuadPart)
        QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&now);
    return (uint64_t)(now.QuadPart / freq.QuadPart) * 1000000u
           + (uint64_t)(now.QuadPart % freq.QuadPart) * 1000000u / (uint64_t)freq.QuadPart;
}

/* Sleep() waits in whole timer ticks (often 15.6 ms), too coarse for 60 fps
 * pacing. A high-resolution waitable timer (Windows 10 1803 and later) waits
 * to about half a millisecond; one per thread, as a timer has one due time. */
void host_sleep_us(uint64_t us)
{
    static __thread HANDLE timer;
    static __thread bool tried;
    if (!tried) {
        tried = true;
        timer = CreateWaitableTimerExW(NULL, NULL, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
                                       TIMER_ALL_ACCESS);
    }
    if (timer) {
        LARGE_INTEGER due;
        due.QuadPart = -(LONGLONG)(us * 10);    /* relative, in 100 ns units */
        if (SetWaitableTimer(timer, &due, 0, NULL, NULL, FALSE)) {
            WaitForSingleObject(timer, INFINITE);
            return;
        }
    }
    Sleep((DWORD)((us + 999) / 1000));
}

void host_sleep_until_us(uint64_t deadline)
{
    uint64_t now = host_time_us();
    if (deadline > now)
        host_sleep_us(deadline - now);
}

/* Quoted so that the C runtime's command line parser gives back each argument as it was. */
static char *join_args(const char *const *args)
{
    size_t cap = 1;
    for (int i = 0; args[i]; i++)
        cap += 2 * strlen(args[i]) + 3;
    char *s = malloc(cap), *p = s;
    if (!s)
        return NULL;
    for (int i = 0; args[i]; i++) {
        const char *a = args[i];
        if (i)
            *p++ = ' ';
        if (*a && !strpbrk(a, " \t\n\v\"")) {
            size_t len = strlen(a);
            memcpy(p, a, len);
            p += len;
            continue;
        }
        *p++ = '"';
        for (;; a++) {
            size_t bs = 0;
            while (*a == '\\') {
                a++;
                bs++;
            }
            /* backslashes double only before a quote, the closing one included */
            size_t out = !*a ? 2 * bs : *a == '"' ? 2 * bs + 1 : bs;
            memset(p, '\\', out);
            p += out;
            if (!*a)
                break;
            *p++ = *a;
        }
        *p++ = '"';
    }
    *p = 0;
    return s;
}

static wchar_t *widen(const char *s)
{
    int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, NULL, 0);
    wchar_t *w = n > 0 ? malloc((size_t)n * sizeof *w) : NULL;
    if (w && !MultiByteToWideChar(CP_UTF8, 0, s, -1, w, n)) {
        free(w);
        return NULL;
    }
    return w;
}

/* this process's environment with dir in front of PATH */
static wchar_t *env_with_path(const char *dir)
{
    wchar_t *wdir = widen(dir), *env = GetEnvironmentStringsW();
    if (!wdir || !env) {
        free(wdir);
        if (env)
            FreeEnvironmentStringsW(env);
        return NULL;
    }
    size_t len = 0;
    while (env[len])
        len += wcslen(env + len) + 1;
    size_t dlen = wcslen(wdir);
    /* room for a PATH entry of its own when there is none */
    wchar_t *block = malloc((len + dlen + 8) * sizeof *block), *p = block;
    bool have_path = false;
    for (const wchar_t *v = env; block && *v; v += wcslen(v) + 1) {
        if (!_wcsnicmp(v, L"PATH=", 5)) {
            have_path = true;
            p += swprintf(p, len + dlen + 8 - (size_t)(p - block), L"PATH=%ls;%ls", wdir, v + 5) + 1;
        } else {
            wcscpy(p, v);
            p += wcslen(v) + 1;
        }
    }
    if (block && !have_path)
        p += swprintf(p, len + dlen + 8 - (size_t)(p - block), L"PATH=%ls", wdir) + 1;
    if (block)
        *p = 0;
    FreeEnvironmentStringsW(env);
    free(wdir);
    return block;
}

/* A console program started by one without a console (the launcher) gets a console window
 * of its own, which SDL's processes do not prevent; gcc would open one per file. */
bool host_run_hidden(const char *const *args, const char *dir_first, char **out, size_t *n, int *code)
{
    *out = NULL;
    *n = 0;
    char *line = join_args(args);
    wchar_t *cmd = line ? widen(line) : NULL;
    wchar_t *env = dir_first ? env_with_path(dir_first) : NULL;
    free(line);
    SECURITY_ATTRIBUTES sa = {sizeof sa, NULL, TRUE};
    HANDLE rd = NULL, wr = NULL, nul = INVALID_HANDLE_VALUE;
    LPPROC_THREAD_ATTRIBUTE_LIST list = NULL;
    PROCESS_INFORMATION pi = {0};
    bool started = false;
    DWORD error = ERROR_OUTOFMEMORY;
    if (!cmd || (dir_first && !env))
        goto done;
    if (!CreatePipe(&rd, &wr, &sa, 0) || !SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0)) {
        error = GetLastError();
        goto done;
    }
    nul = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, NULL);
    if (nul == INVALID_HANDLE_VALUE) {
        error = GetLastError();
        goto done;
    }
    /* only these two handles go to the child: gcc runs on several threads at once, and a
     * write end another child inherited would keep that pipe open until it exits */
    HANDLE inherit[2] = {wr, nul};
    SIZE_T size = 0;
    InitializeProcThreadAttributeList(NULL, 1, 0, &size);
    list = malloc(size);
    if (!list || !InitializeProcThreadAttributeList(list, 1, 0, &size)) {
        error = list ? GetLastError() : ERROR_OUTOFMEMORY;
        free(list);
        list = NULL;
        goto done;
    }
    if (!UpdateProcThreadAttribute(list, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, inherit, sizeof inherit, NULL,
                                   NULL)) {
        error = GetLastError();
        goto done;
    }
    STARTUPINFOEXW si = {0};
    si.StartupInfo.cb = sizeof si;
    si.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    si.StartupInfo.hStdInput = nul;
    si.StartupInfo.hStdOutput = wr;
    si.StartupInfo.hStdError = wr;
    si.lpAttributeList = list;
    started = CreateProcessW(NULL, cmd, NULL, NULL, TRUE,
                             CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT | EXTENDED_STARTUPINFO_PRESENT, env,
                             NULL, &si.StartupInfo, &pi);
    if (!started)
        error = GetLastError();
done:
    /* the child holds its own copies; without ours the pipe ends when it exits */
    if (wr)
        CloseHandle(wr);
    if (nul != INVALID_HANDLE_VALUE)
        CloseHandle(nul);
    if (list) {
        DeleteProcThreadAttributeList(list);
        free(list);
    }
    free(cmd);
    free(env);
    if (!started) {
        if (rd)
            CloseHandle(rd);
        *code = (int)error;
        return false;
    }
    size_t len = 0, cap = 4096;
    char *buf = malloc(cap + 1);
    DWORD got;
    while (buf && ReadFile(rd, buf + len, (DWORD)(cap - len), &got, NULL) && got) {
        len += got;
        if (len == cap) {
            char *more = realloc(buf, 2 * cap + 1);
            if (!more)
                break;
            buf = more;
            cap *= 2;
        }
    }
    CloseHandle(rd);
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD rc = 1;
    GetExitCodeProcess(pi.hProcess, &rc);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    if (buf)
        buf[len] = 0;
    *out = buf;
    *n = buf ? len : 0;
    *code = (int)rc;
    return true;
}
