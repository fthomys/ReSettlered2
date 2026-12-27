/* module.h for the launcher: the program translates the player's S2.EXE
 * with the recompiler linked into it, and TinyCC compiles the generated
 * sources and the patches into memory when the program starts
 * (docs/launcher.md), so the program carries nothing derived from the game.
 *
 * Everything the recompiler and TinyCC read comes with the program, under
 * tcc/ next to it: config/ (one JSON per game version), include/ (TinyCC's
 * own headers and runtime/tcclibc), runtime/ (the headers of the runtime),
 * patches/ and lib/ (TinyCC's helper functions). The game code calls the
 * runtime and the C library through the table below, which works the same
 * on every system. */
#include <dirent.h>
#include <math.h>
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#ifdef __ANDROID__
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

#include <SDL3/SDL.h>

#include "../recomp/recomp.h"
#include "../third_party/tinycc/libtcc.h"
#include "host.h"
#include "launcher.h"
#include "mod.h"
#include "module.h"
#include "rt.h"

/* S a function, D a variable: the module gcc builds on Windows needs a jump
 * for a function and only the pointer for a variable (gcc_imports) */
#define S(name) {#name, (const void *)&name, false},
#define D(name) {#name, (const void *)&name, true},
static const struct { const char *name; const void *addr; bool data; } exports[] = {
    /* runtime */
    D(cpu) D(log_level) D(rt_irq_pending) D(rt_shadow) D(rt_shadow_top)
    S(rt_bad_jump) S(rt_bad_ret) S(rt_call) S(rt_cli) S(rt_div0) S(rt_ds_warning)
    S(rt_fallthrough) S(rt_hlt) S(rt_in8) S(rt_in16) S(rt_in32) S(rt_int) S(rt_int_rm)
    S(rt_jump) S(rt_load_seg) S(rt_log) S(rt_out8) S(rt_out16) S(rt_out32)
    S(rt_ret_mismatch) S(rt_service_irq) S(rt_special) S(rt_sti) S(rt_unimpl) S(rt_register_cb)
    D(rt_revision) D(rt_version) D(rt_platform) D(rt_arch) S(fatal)
    S(mod_alloc) S(mod_log) S(mod_note_replace) S(mod_register)
    S(settings_get) S(settings_set) S(platform_base_dir) S(platform_set_fullscreen)
    S(platform_set_smooth) S(platform_output_size) S(platform_display_size)
    S(platform_display_scale_pct) S(platform_open_options) S(platform_set_language) S(language_now)
    S(platform_notify_change) S(platform_take_changes)
    S(dpmi_in_heap) S(user_dir) S(user_contained) S(dos_count) S(dos_mount) S(dos_to_host)
    S(discord_show) S(dsmusic_scene) S(dsmusic_imported) S(discord_logo_text) S(host_time_us) D(video_custom_w) D(video_custom_h) D(video_dynamic_default) S(video_frame_end) S(video_frame_shift) S(video_frame_map) S(video_set_panel_tile) S(video_set_custom_mode_cb) D(opt_res) D(opt_ui_scale) D(opt_map_scale)
    D(desktop_w) D(desktop_h) D(input_drag_percent) S(input_game_pointer)
    S(input_key_held) S(input_mouse_buttons) S(input_take_wheel) S(input_drag_board) S(input_host_pointer)
    S(rt_exit)
    /* C library, as declared in runtime/tcclibc */
    S(memcpy) S(memmove) S(memset) S(memcmp) S(strlen) S(strcmp) S(strncmp)
    S(strcpy) S(strncpy) S(strcat) S(strchr) S(strrchr) S(strstr)
    S(strcasecmp) S(strncasecmp)
    S(fopen) S(fclose) S(fprintf) S(fscanf) S(fgets) S(fputs) S(fread) S(fwrite)
    S(snprintf) S(vsnprintf) S(sscanf)
    S(malloc) S(calloc) S(realloc) S(free) S(qsort) S(abs) S(atoi) S(strtol) S(time)
    S(floor) S(ceil) S(trunc) S(nearbyint) S(fabs) S(sqrt) S(sin) S(cos) S(tan)
    S(atan2) S(exp2) S(log2) S(remainder) S(frexp) S(ldexp) S(scalbn) S(ilogb)
#ifdef FPREG_80
    S(floorl) S(ceill) S(truncl) S(nearbyintl) S(fabsl) S(sqrtl) S(sinl) S(cosl)
    S(tanl) S(atan2l) S(exp2l) S(log2l) S(remainderl) S(ldexpl) S(scalbnl) S(ilogbl)
#endif
};
#undef S
#undef D

static void on_error(void *opaque, const char *msg)
{
    (void)opaque;
    WARN("tcc: %s", msg);
}

static const char *self;        /* argv[0]: the program starts itself to translate */

static void rc_fatal_to_runtime(const char *msg)
{
    fatal("%s", msg);
}

void module_init(int argc, char **argv)
{
    self = argv[0];
    if (argc != 4 || strcmp(argv[1], "--translate")) {
        rc_fatal_handler = rc_fatal_to_runtime;
        return;
    }
    char config[1024];
    snprintf(config, sizeof config, "%stcc/config", platform_base_dir());
    recomp_run(argv[2], argv[3], config);
    fflush(stdout);
    exit(0);
}

/* What the generated sources were made from. A build with uncommitted
 * changes ("+" in its revision) shares its name with the next one, so the
 * program file's time goes in as well: each such build translates once
 * (and gcc builds its module once), not at every start. */
static void source_stamp(const char *game, char *out, size_t n)
{
    char digest[65] = "none";
    char *exe = find_file(game, "S2.EXE");
    uint8_t *data;
    size_t size;
    if (exe && read_file(exe, &data, &size)) {
        sha256_hex(data, size, digest);
        free(data);
    }
    free(exe);
    char build[48] = "";
    SDL_PathInfo info;
    if (strchr(rt_revision, '+'))
        snprintf(build, sizeof build, " built %lld",
                 self && SDL_GetPathInfo(self, &info) ? (long long)info.modify_time : -1LL);
    snprintf(out, n, "ReSettlered II %s%s\nS2.EXE %s\n", rt_revision, build, digest);
}

bool module_translated(const char *game, const char *gen_dir)
{
    char stamp_path[2048], stamp[256];
    snprintf(stamp_path, sizeof stamp_path, "%s/source.txt", gen_dir);
    source_stamp(game, stamp, sizeof stamp);
    uint8_t *old;
    size_t old_size;
    bool fresh = false;
    if (read_file(stamp_path, &old, &old_size)) {
        fresh = !strcmp((const char *)old, stamp) && !strstr(stamp, " built -1");
        free(old);
    }
    return fresh;
}

/* Translating takes a second or two, and the recompiler never frees its
 * memory (some 150 MB), so it runs as a process of its own: this program,
 * started again with --translate. A crash there ends only that process.
 * The sources stay in the data folder until S2.EXE or the program
 * changes. The launcher window calls this on a thread of its own. */
#ifdef __ANDROID__
/* An app cannot start itself as a second process, so on Android the
 * recompiler runs on the caller's thread and leaves its memory behind. Its
 * fatal errors come back here instead of ending the app. */
static jmp_buf translate_failed;
static char translate_msg[1024];

static void rc_fatal_to_translate(const char *msg)
{
    snprintf(translate_msg, sizeof translate_msg, "%s", msg);
    longjmp(translate_failed, 1);
}

static bool translate_here(const char *game, const char *gen_dir, char *err, size_t errsz)
{
    char config[1024];
    snprintf(config, sizeof config, "%stcc/config", platform_base_dir());
    void (*before)(const char *) = rc_fatal_handler;
    rc_fatal_handler = rc_fatal_to_translate;
    bool ok = !setjmp(translate_failed);
    if (ok)
        recomp_run(game, gen_dir, config);
    else
        snprintf(err, errsz, "translating the S2.EXE in %s failed: %s", game, translate_msg);
    rc_fatal_handler = before;
    return ok;
}
#endif

bool module_translate(const char *game, const char *gen_dir, char *err, size_t errsz)
{
    char stamp_path[2048], stamp[256];
    /* new code wants a new module from gcc, and translating again tries
     * a failed build once more */
    snprintf(stamp_path, sizeof stamp_path, "%s/gcc/built.txt", gen_dir);
    remove(stamp_path);
    snprintf(stamp_path, sizeof stamp_path, "%s/gcc/failed.txt", gen_dir);
    remove(stamp_path);
    snprintf(stamp_path, sizeof stamp_path, "%s/source.txt", gen_dir);
    remove(stamp_path);
    source_stamp(game, stamp, sizeof stamp);
    uint64_t t0 = host_time_us();
#ifdef __ANDROID__
    if (!translate_here(game, gen_dir, err, errsz))
        return false;
#else
    const char *args[] = {self, "--translate", game, gen_dir, NULL};
    SDL_PropertiesID props = SDL_CreateProperties();
    SDL_SetPointerProperty(props, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, (void *)args);
    SDL_SetNumberProperty(props, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_APP);
    SDL_SetBooleanProperty(props, SDL_PROP_PROCESS_CREATE_STDERR_TO_STDOUT_BOOLEAN, true);
    SDL_Process *proc = SDL_CreateProcessWithProperties(props);
    SDL_DestroyProperties(props);
    if (!proc) {
        snprintf(err, errsz, "cannot start %s to translate S2.EXE: %s", self, SDL_GetError());
        return false;
    }
    size_t n;
    int code = -1;
    char *out = SDL_ReadProcess(proc, &n, &code);
    SDL_DestroyProcess(proc);
    /* every line goes to the log; the last one says what went wrong */
    const char *last = "";
    for (char *line = out ? strtok(out, "\r\n") : NULL; line; line = strtok(NULL, "\r\n")) {
        INFO("translate: %s", line);
        last = line;
    }
    if (code != 0)
        snprintf(err, errsz, "translating the S2.EXE in %s failed: %s", game,
                 last[0] ? last : "no message");
    SDL_free(out);
    if (code != 0)
        return false;
#endif
    FILE *f = fopen(stamp_path, "wb");
    if (f) {
        fputs(stamp, f);
        fclose(f);
    }
    INFO("translated S2.EXE into %s in %llu ms", gen_dir,
         (unsigned long long)((host_time_us() - t0) / 1000));
    return true;
}

/* gen/files.mk, which the recompiler writes for make, also says which sources
 * and which patches belong to the module: "KEY := value" lines. */
static const char *mk_value(const char *mk, const char *key, char *out, size_t outsz)
{
    size_t kl = strlen(key);
    for (const char *p = mk; *p; p = strchr(p, '\n') ? strchr(p, '\n') + 1 : p + strlen(p)) {
        if (strncmp(p, key, kl) || strncmp(p + kl, " := ", 4))
            continue;
        p += kl + 4;
        size_t n = strcspn(p, "\r\n");
        if (n >= outsz)
            fatal("gen/files.mk: %s too long", key);
        memcpy(out, p, n);
        out[n] = 0;
        return out;
    }
    out[0] = 0;
    return out;
}

static void add_file(TCCState *s, const char *path)
{
    DEBUG("tcc: compiling %s", path);
    if (tcc_add_file(s, path) < 0)
        fatal("TinyCC could not compile %s (see the messages above)", path);
}

/* ---- the game module gcc/clang builds ----
 *
 * TinyCC does not optimize, and the game's renderer ran four to twelve
 * times slower in its code than in gcc's: in a large window, with the map
 * dragged and a window open, under 20 frames a second (docs/launcher.md,
 * "The GCC module"). With gcc/ beside the program (tools/gcc-bundle.sh,
 * Windows and Linux) or bundled clang/lld on Android (tools/android-clang.py),
 * the program compiles gen/ and the patches once more after a translation,
 * into gen/gcc/game.dll or game.so, and loads that instead. gen/gcc/built.txt
 * or failed.txt get gen/source.txt's text after a build, so a failed build is
 * not tried again for the same code, and the game runs on TinyCC's code as
 * before. */
#ifdef _WIN32
#define GCC_EXE "gcc.exe"
#define GCC_MODULE "gcc/game.dll"
#elif defined(__ANDROID__)
#define GCC_EXE "libclang.so"
#define LLD_EXE "liblld.so"
#define GCC_MODULE "gcc/game.so"
#else
#define GCC_EXE "gcc"
#define GCC_MODULE "gcc/game.so"
#endif

static bool exists(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (f)
        fclose(f);
    return f != NULL;
}

/* a missing file reads as empty */
static char *read_text(const char *dir, const char *name)
{
    char path[2048];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    uint8_t *data = NULL;
    size_t n = 0;
    if (!read_file(path, &data, &n))
        n = 0;
    char *s = malloc(n + 1);
    if (n)
        memcpy(s, data, n);
    s[n] = 0;
    free(data);
    return s;
}

static bool write_text(const char *path, const char *text)
{
    FILE *f = fopen(path, "wb");
    if (!f)
        return false;
    bool ok = fputs(text, f) >= 0;
    return fclose(f) == 0 && ok;
}

/* whether gen/NAME holds gen/source.txt's text; sources the program did
 * not translate itself (--gen with make's gen/) have none and never match */
static bool stamped(const char *gen, const char *name)
{
    char *source = read_text(gen, "source.txt"), *mark = read_text(gen, name);
    bool same = source[0] && !strcmp(source, mark);
    free(source);
    free(mark);
    return same;
}

/* the compiler shipped with the program; macOS gets none */
static bool gcc_here(char *bin, size_t n)
{
#ifdef __APPLE__
    (void)bin;
    (void)n;
    return false;
#elif defined(__ANDROID__)
    const char *lib = android_lib_dir();
    if (!lib[0])
        return false;
    snprintf(bin, n, "%s", lib);
    char clang[1200], lld[1200];
    snprintf(clang, sizeof clang, "%s" GCC_EXE, bin);
    snprintf(lld, sizeof lld, "%s" LLD_EXE, bin);
    return exists(clang) && exists(lld);
#else
    snprintf(bin, n, "%sgcc/bin/", platform_base_dir());
    char path[1200];
    snprintf(path, sizeof path, "%s" GCC_EXE, bin);
    return exists(path);
#endif
}

bool module_gcc_wanted(const char *gen_dir)
{
    char bin[1100], path[2048];
    if (!gcc_here(bin, sizeof bin) || stamped(gen_dir, "gcc/failed.txt"))
        return false;
    snprintf(path, sizeof path, "%s/" GCC_MODULE, gen_dir);
    return !exists(path) || !stamped(gen_dir, "gcc/built.txt");
}

/* Runs a program to its end; its output goes to the log, the last line
 * into err. */
static bool run(const char *const *args, const char *const *envp, char *err, size_t errsz)
{
    size_t n = 0;
    int code = -1;
#ifdef _WIN32
    (void)envp;
    /* the toolchain's DLLs lie in gcc/bin, which cc1 deeper down does not
     * search; and started through SDL, every gcc would open a console
     * window of its own from a launcher that has none */
    char bin[1200];
    snprintf(bin, sizeof bin, "%sgcc\\bin", platform_base_dir());
    char *out;
    if (!host_run_hidden(args, bin, &out, &n, &code)) {
        snprintf(err, errsz, "cannot start %s: Windows error %d", args[0], code);
        return false;
    }
#elif defined(__ANDROID__)
    /* SDL3 does not implement SDL_CreateProcess on Android, so launch the
     * bundled compiler tools directly with pipe2 + fork + execve. */
    int pfd[2];
    if (pipe2(pfd, O_CLOEXEC) != 0) {
        snprintf(err, errsz, "cannot create pipe for %s: %s", args[0], strerror(errno));
        return false;
    }
    pid_t pid = fork();
    if (pid < 0) {
        int e = errno;
        close(pfd[0]);
        close(pfd[1]);
        snprintf(err, errsz, "cannot fork for %s: %s", args[0], strerror(e));
        return false;
    }
    if (pid == 0) {
        dup2(pfd[1], STDOUT_FILENO);
        dup2(pfd[1], STDERR_FILENO);
        close(pfd[0]);
        close(pfd[1]);
        execve(args[0], (char *const *)args, (char *const *)envp);
        _exit(127);
    }
    close(pfd[1]);
    size_t cap = 4096;
    char *out = malloc(cap);
    if (!out) {
        close(pfd[0]);
        while (waitpid(pid, NULL, 0) < 0 && errno == EINTR) {}
        snprintf(err, errsz, "out of memory reading output of %s", args[0]);
        return false;
    }
    for (;;) {
        if (n + 1 >= cap) {
            cap *= 2;
            char *bigger = realloc(out, cap);
            if (!bigger)
                break;
            out = bigger;
        }
        ssize_t r = read(pfd[0], out + n, cap - 1 - n);
        if (r > 0)
            n += (size_t)r;
        else if (r == 0 || (r < 0 && errno != EINTR))
            break;
    }
    close(pfd[0]);
    int status = 0;
    while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {}
    if (WIFEXITED(status))
        code = WEXITSTATUS(status);
    else if (WIFSIGNALED(status))
        code = 128 + WTERMSIG(status);
    if (out)
        out[n] = 0;
#else
    (void)envp;
    SDL_PropertiesID props = SDL_CreateProperties();
    SDL_SetPointerProperty(props, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, (void *)args);
    SDL_SetNumberProperty(props, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_APP);
    SDL_SetBooleanProperty(props, SDL_PROP_PROCESS_CREATE_STDERR_TO_STDOUT_BOOLEAN, true);
    SDL_Process *proc = SDL_CreateProcessWithProperties(props);
    SDL_DestroyProperties(props);
    if (!proc) {
        snprintf(err, errsz, "cannot start %s: %s", args[0], SDL_GetError());
        return false;
    }
    char *out = SDL_ReadProcess(proc, &n, &code);
    SDL_DestroyProcess(proc);
#endif
    /* line by line by hand: strtok is not for several threads */
    const char *last = "";
    for (char *p = out, *end = out ? out + n : NULL; p && p < end;) {
        char *nl = p;
        while (nl < end && *nl != '\n' && *nl != '\r')
            nl++;
        *nl = 0;
        if (*p) {
            INFO("gcc: %s", p);
            last = p;
        }
        p = nl + 1;
    }
    if (code != 0)
        snprintf(err, errsz, "%s failed (%d): %s", args[0], code, last[0] ? last : "no message");
#if defined(_WIN32) || defined(__ANDROID__)
    free(out);
#else
    SDL_free(out);
#endif
    return code == 0;
}

typedef struct {
    const char *gcc, *b, *inc, *rt, *gen_inc, *addr_inc;
    const char *const *envp;
    char **src, **obj;
    int n;
    SDL_AtomicInt next, failed;
    SDL_Mutex *lock;
    Progress *progress;
    char err[1024];
} GccJob;

static int SDLCALL compile_files(void *data)
{
    GccJob *j = data;
    for (int i; !SDL_GetAtomicInt(&j->failed) && (i = SDL_AddAtomicInt(&j->next, 1)) < j->n;) {
        /* make's flags for gen/, with the headers TinyCC gets: the module
         * takes the C library from the program, like TinyCC's code */
#ifdef __ANDROID__
#ifdef __aarch64__
#define CLANG_TARGET "--target=aarch64-linux-android29"
#elif defined(__x86_64__)
#define CLANG_TARGET "--target=x86_64-linux-android29"
#else
#error "unsupported Android ABI"
#endif
        const char *args[] = {j->gcc, CLANG_TARGET, "-fno-stack-protector",
                              "-nostdinc", "-isystem", j->inc, j->rt, j->gen_inc, j->addr_inc,
                              "-O2", "-g0", "-std=gnu11", "-fno-strict-aliasing", "-fwrapv", "-w",
                              "-DS2R_GCC_MODULE", "-DS2R_IMAGE_FILE=1", "-fPIC",
                              "-c", "-o", j->obj[i], j->src[i], NULL};
#else
        const char *args[] = {j->gcc, j->b, "-nostdinc", "-isystem", j->inc, j->rt, j->gen_inc, j->addr_inc,
                              "-O2", "-g0", "-std=gnu11", "-fno-strict-aliasing", "-fwrapv", "-w",
                              "-DS2R_GCC_MODULE", "-DS2R_IMAGE_FILE=1",
#ifndef _WIN32
                              "-fPIC",
#endif
                              "-c", "-o", j->obj[i], j->src[i], NULL};
#endif
        char err[1024];
        if (!run(args, j->envp, err, sizeof err)) {
            SDL_LockMutex(j->lock);
            if (!SDL_GetAtomicInt(&j->failed))
                snprintf(j->err, sizeof j->err, "%s", err);
            SDL_SetAtomicInt(&j->failed, 1);
            SDL_UnlockMutex(j->lock);
        }
        if (j->progress)
            SDL_AddAtomicInt(&j->progress->done, 1);
    }
    return 0;
}

#ifdef _WIN32
/* The module takes the runtime and the C library from the program, through
 * the same table TinyCC gets, so its code calls what TinyCC's would. Each
 * name gets a pointer __imp_NAME that the program fills in (gcc_open): a
 * variable is read through it (RT_DATA, cpu.h), a function is reached by a
 * jump through it. The C library's printf family is not in ucrtbase.dll
 * under its own name, so an import library for that would not do.
 *
 * Without gcc's start files the module also needs its entry point, the
 * constructor call (the patches register in theirs, mod.h; the linker
 * gathers them between __CTOR_LIST__'s -1 and 0) and the stack probe gcc
 * calls for frames of 4 KiB and more: it touches each page below the
 * caller's stack pointer in turn, so Windows moves the guard page along. */
static bool gcc_imports(const char *path)
{
    FILE *f = fopen(path, "wb");
    if (!f)
        return false;
    fputs("/* written by ReSettlered II for gcc (runtime/module_tcc.c) */\n", f);
    for (size_t i = 0; i < sizeof exports / sizeof exports[0]; i++)
        fprintf(f, "void *__imp_%s;\n", exports[i].name);
    fputs("__asm__(\".text\\n\"\n", f);
    for (size_t i = 0; i < sizeof exports / sizeof exports[0]; i++)
        if (!exports[i].data)
            fprintf(f, "    \".globl %s\\n%s: jmp *__imp_%s(%%rip)\\n\"\n", exports[i].name, exports[i].name,
                    exports[i].name);
    fputs("    \".globl ___chkstk_ms\\n___chkstk_ms:\\n\"\n"
          "    \"push %rcx\\npush %rax\\nlea 24(%rsp), %rcx\\n\"\n"
          "    \"1: cmp $0x1000, %rax\\njb 2f\\nsub $0x1000, %rcx\\norq $0, (%rcx)\\n\"\n"
          "    \"sub $0x1000, %rax\\njmp 1b\\n\"\n"
          "    \"2: sub %rax, %rcx\\norq $0, (%rcx)\\npop %rax\\npop %rcx\\nret\\n\");\n",
          f);
    fputs("const struct { const char *name; void **slot; } s2r_imports[] = {\n", f);
    for (size_t i = 0; i < sizeof exports / sizeof exports[0]; i++)
        fprintf(f, "    {\"%s\", &__imp_%s},\n", exports[i].name, exports[i].name);
    fputs("    {0, 0}};\n"
          "extern void (*__CTOR_LIST__[])(void);\n"
          "void s2r_run_ctors(void)\n"
          "{\n"
          "    for (void (**p)(void) = __CTOR_LIST__ + 1; *p; p++)\n"
          "        (*p)();\n"
          "}\n"
          "int __stdcall DllMainCRTStartup(void *dll, unsigned reason, void *reserved)\n"
          "{\n"
          "    (void)dll;\n"
          "    (void)reason;\n"
          "    (void)reserved;\n"
          "    return 1;\n"
          "}\n",
          f);
    return fclose(f) == 0;
}
#endif

static Sint64 file_size(const char *path)
{
    SDL_PathInfo info;
    return SDL_GetPathInfo(path, &info) ? (Sint64)info.size : 0;
}

static void add_source(GccJob *j, const char *obj_dir, const char *dir, const char *name, const char *prefix)
{
    char path[2048];
    j->src = realloc(j->src, (size_t)(j->n + 1) * sizeof *j->src);
    j->obj = realloc(j->obj, (size_t)(j->n + 1) * sizeof *j->obj);
    snprintf(path, sizeof path, "%s/%s", dir, name);
    j->src[j->n] = SDL_strdup(path);
    snprintf(path, sizeof path, "%s/%s%.*s.o", obj_dir, prefix, (int)strlen(name) - 2, name);
    j->obj[j->n] = SDL_strdup(path);
    j->n++;
}

bool module_build_gcc(const char *gen_dir, Progress *progress, char *err, size_t errsz)
{
    uint64_t t0 = host_time_us();
    char bin[1100], base[1100], dir[2048], obj_dir[2048], out[2048], tmp[2100];
    if (!gcc_here(bin, sizeof bin)) {
        snprintf(err, errsz, "no gcc in %sgcc", platform_base_dir());
        return false;
    }
    snprintf(base, sizeof base, "%stcc", platform_base_dir());
    snprintf(dir, sizeof dir, "%s/gcc", gen_dir);
    snprintf(obj_dir, sizeof obj_dir, "%s/gcc/obj", gen_dir);
    SDL_CreateDirectory(obj_dir);
    snprintf(tmp, sizeof tmp, "%s/gcc/built.txt", gen_dir);
    remove(tmp);
    snprintf(tmp, sizeof tmp, "%s/gcc/failed.txt", gen_dir);
    remove(tmp);

    char *mk = read_text(gen_dir, "files.mk");
    static char srcs[16384];
    char patch_dir[512], patch_addr[512];
    mk_value(mk, "GEN_FILES", srcs, sizeof srcs);
    mk_value(mk, "PATCH_DIR", patch_dir, sizeof patch_dir);
    mk_value(mk, "PATCH_ADDR", patch_addr, sizeof patch_addr);
    free(mk);

    char gcc[1200], b[1200], inc[1200], rt[1200], gen_inc[2100], addr_inc[1700];
    snprintf(gcc, sizeof gcc, "%s" GCC_EXE, bin);
    snprintf(b, sizeof b, "-B%s", bin);
    snprintf(inc, sizeof inc, "%s/include", base);
    snprintf(rt, sizeof rt, "-I%s/runtime", base);
    snprintf(gen_inc, sizeof gen_inc, "-I%s", gen_dir);
    snprintf(addr_inc, sizeof addr_inc, "-I%s/%s", base, patch_addr);
    GccJob j = {.gcc = gcc, .b = b, .inc = inc, .rt = rt, .gen_inc = gen_inc, .addr_inc = addr_inc,
                .progress = progress};
    for (char *tok = strtok(srcs, " "); tok; tok = strtok(NULL, " "))
        add_source(&j, obj_dir, gen_dir, tok, "");
    if (patch_dir[0]) {
        char pdir[1700];
        snprintf(pdir, sizeof pdir, "%s/%s", base, patch_dir);
        DIR *d = opendir(pdir);
        for (struct dirent *e; d && (e = readdir(d));) {
            size_t n = strlen(e->d_name);
            if (n > 2 && !strcmp(e->d_name + n - 2, ".c"))
                add_source(&j, obj_dir, pdir, e->d_name, "patch_");
        }
        if (d)
            closedir(d);
    }
    /* the largest first: a big file started last would keep one core busy
     * long after the others are done */
    for (int i = 1; i < j.n; i++)
        for (int k = i; k > 0 && file_size(j.src[k]) > file_size(j.src[k - 1]); k--) {
            char *t = j.src[k];
            j.src[k] = j.src[k - 1];
            j.src[k - 1] = t;
            t = j.obj[k];
            j.obj[k] = j.obj[k - 1];
            j.obj[k - 1] = t;
        }
    bool ok = j.n > 0;
    if (!ok)
        snprintf(err, errsz, "%s/files.mk names no sources", gen_dir);
#ifdef _WIN32
    char imports[2100], def[2100];
    snprintf(imports, sizeof imports, "%s/imports.c", dir);
    snprintf(def, sizeof def, "%s/exports.def", dir);
    if (ok && (!gcc_imports(imports) ||
               !write_text(def, "EXPORTS\ngame_module DATA\ns2r_imports DATA\ns2r_run_ctors\n"))) {
        snprintf(err, errsz, "cannot write into %s", dir);
        ok = false;
    }
    if (ok)
        add_source(&j, obj_dir, dir, "imports.c", "");
#endif
    if (progress) {
        SDL_SetAtomicInt(&progress->total, j.n + 1);
        SDL_SetAtomicInt(&progress->done, 0);
    }

    /* three quarters of the cores, so the machine stays usable meanwhile */
    int jobs = SDL_GetNumLogicalCPUCores() * 3 / 4;
    const char *const *envp = NULL;
#ifdef __ANDROID__
    /* Each clang process maps LLVM and holds an AST; cap at 4 so Android's
     * memory killer leaves the app alone during compilation. */
    if (jobs > 4)
        jobs = 4;
    char lib_dir[1100], env_ld[1200], env_tmp[2200];
    snprintf(lib_dir, sizeof lib_dir, "%s", bin);
    size_t lib_len = strlen(lib_dir);
    if (lib_len > 1 && lib_dir[lib_len - 1] == '/')
        lib_dir[lib_len - 1] = 0;
    snprintf(env_ld, sizeof env_ld, "LD_LIBRARY_PATH=%s", lib_dir);
    snprintf(tmp, sizeof tmp, "%s/gcc/tmp", gen_dir);
    SDL_CreateDirectory(tmp);
    snprintf(env_tmp, sizeof env_tmp, "TMPDIR=%s", tmp);
    const char *android_env[] = {env_ld, env_tmp, NULL};
    envp = android_env;
    j.envp = envp;
#endif
    jobs = jobs < 1 ? 1 : jobs > 64 ? 64 : jobs > j.n ? j.n : jobs;
    if (ok) {
        j.lock = SDL_CreateMutex();
        SDL_Thread *threads[64];
        for (int i = 0; i < jobs; i++)
            threads[i] = SDL_CreateThread(compile_files, "gcc", &j);
        for (int i = 0; i < jobs; i++)
            SDL_WaitThread(threads[i], NULL);
        SDL_DestroyMutex(j.lock);
        if (SDL_GetAtomicInt(&j.failed)) {
            snprintf(err, errsz, "%s", j.err);
            ok = false;
        }
    }

    snprintf(out, sizeof out, "%s/" GCC_MODULE, gen_dir);
    snprintf(tmp, sizeof tmp, "%s.new", out);
    const char **args = calloc((size_t)j.n + 16, sizeof *args);
    int na = 0;
#ifdef __ANDROID__
    char lld[1200], lib_flag[1200];
    snprintf(lld, sizeof lld, "%s" LLD_EXE, bin);
    snprintf(lib_flag, sizeof lib_flag, "-L%s", lib_dir);
    args[na++] = lld;
    args[na++] = "-flavor";
    args[na++] = "gnu";
    args[na++] = "-shared";
    /* Resolve calls within game.so directly and keep 16 KiB ELF alignment
     * for devices with 16 KiB pages. */
    args[na++] = "-Bsymbolic";
    args[na++] = "-z";
    args[na++] = "max-page-size=16384";
    args[na++] = "--allow-shlib-undefined";
    args[na++] = "-o";
    args[na++] = tmp;
    for (int i = 0; i < j.n; i++)
        args[na++] = j.obj[i];
    args[na++] = lib_flag;
    args[na++] = "-lmain";
    args[na] = NULL;
#else
    args[na++] = gcc;
    args[na++] = b;
    args[na++] = "-nostdlib";
    args[na++] = "-shared";
    /* the bundle has no LTO plugin */
    args[na++] = "-fno-use-linker-plugin";
#ifdef _WIN32
    args[na++] = "-Wl,-e,DllMainCRTStartup";
    args[na++] = def;
#else
    /* calls between the module's own functions go straight there, not
     * through the PLT */
    args[na++] = "-Wl,-Bsymbolic";
#endif
    args[na++] = "-o";
    args[na++] = tmp;
    for (int i = 0; i < j.n; i++)
        args[na++] = j.obj[i];
    args[na] = NULL;
#endif
    ok = ok && run(args, envp, err, errsz);
    free(args);
    for (int i = 0; i < j.n; i++) {
        SDL_free(j.src[i]);
        SDL_free(j.obj[i]);
    }
    free(j.src);
    free(j.obj);
    /* a module the game still has loaded cannot be replaced on Windows */
    remove(out);
    if (ok && rename(tmp, out) != 0) {
        snprintf(err, errsz, "cannot replace %s (is the game still running?)", out);
        ok = false;
    }
#ifdef __ANDROID__
    if (ok)
        chmod(out, 0555);
#endif
    char *stamp = read_text(gen_dir, "source.txt");
    snprintf(tmp, sizeof tmp, "%s/gcc/%s", gen_dir, ok ? "built.txt" : "failed.txt");
    write_text(tmp, stamp);
    free(stamp);
    if (progress)
        SDL_SetAtomicInt(&progress->done, SDL_GetAtomicInt(&progress->total));
    if (ok)
        INFO("gcc compiled the game code into %s on %d cores in %llu ms", out, jobs,
             (unsigned long long)((host_time_us() - t0) / 1000));
    else
        WARN("gcc did not build the game module, TinyCC compiles the game instead: %s", err);
    return ok;
}

/* The module gcc built from this gen/, or false: then TinyCC compiles the
 * game as before. */
static bool gcc_open(const char *gen_dir, GameModule *module)
{
    char path[2048];
    snprintf(path, sizeof path, "%s/" GCC_MODULE, gen_dir);
    if (!exists(path))
        return false;
    if (!stamped(gen_dir, "gcc/built.txt")) {
        INFO("%s was built from other game code; TinyCC compiles the game", path);
        return false;
    }
    uint64_t t0 = host_time_us();
    SDL_SharedObject *so = SDL_LoadObject(path);
    if (!so) {
        WARN("cannot load %s, TinyCC compiles the game instead: %s", path, SDL_GetError());
        return false;
    }
#ifdef _WIN32
    typedef struct { const char *name; void **slot; } Import;
    const Import *imports = (const Import *)(void *)SDL_LoadFunction(so, "s2r_imports");
    void (*run_ctors)(void) = (void (*)(void))SDL_LoadFunction(so, "s2r_run_ctors");
    if (!imports || !run_ctors) {
        WARN("%s lacks its import table, TinyCC compiles the game instead", path);
        SDL_UnloadObject(so);
        return false;
    }
    for (const Import *imp = imports; imp->name; imp++) {
        size_t i = 0, n = sizeof exports / sizeof exports[0];
        while (i < n && strcmp(exports[i].name, imp->name))
            i++;
        if (i == n) {
            WARN("%s takes %s, which this program lacks; TinyCC compiles the game instead", path, imp->name);
            SDL_UnloadObject(so);
            return false;
        }
        *imp->slot = (void *)exports[i].addr;
    }
    /* the constructors that register patches and mods (mod.h); on Linux
     * they ran when the module was loaded */
    run_ctors();
#endif
    const GameModule *m = (const GameModule *)(void *)SDL_LoadFunction(so, "game_module");
    if (!m)
        fatal("%s has no game_module", path);
    *module = *m;
    INFO("loaded the game code gcc built (%s) in %llu ms", path,
         (unsigned long long)((host_time_us() - t0) / 1000));
    return true;
}

/* gen/image.bin: the module was compiled with S2R_IMAGE_FILE, as TinyCC's
 * ARM64 assembler has no .incbin */
static void load_image(const char *gen_dir, GameModule *module)
{
    char path[2048];
    snprintf(path, sizeof path, "%s/image.bin", gen_dir);
    uint8_t *image;
    size_t image_size;
    if (!read_file(path, &image, &image_size))
        fatal("cannot read %s", path);
    module->data = image;
}

const GameModule *module_load(const char *gen_dir)
{
    static GameModule module;
    static char translated[1024];
    if (!gen_dir) {
        const char *data = user_app_dir();
        if (!data)
            fatal("no data folder to translate the game into: give --user-dir DIR (or --gen DIR)");
        snprintf(translated, sizeof translated, "%sgen", data);
        char err[1400];
        if (module_translated(game_dir, translated))
            INFO("the translated game in %s is up to date", translated);
        else if (!module_translate(game_dir, translated, err, sizeof err))
            fatal("%s", err);
        /* started with -g, not by the launcher, which builds it beforehand */
        if (module_gcc_wanted(translated))
            module_build_gcc(translated, NULL, err, sizeof err);
        gen_dir = translated;
    }
    if (gcc_open(gen_dir, &module)) {
        load_image(gen_dir, &module);
        return &module;
    }
    uint64_t t0 = host_time_us();
    char base[1024], path[2048], mk_path[2048];
    snprintf(base, sizeof base, "%stcc", platform_base_dir());

    uint8_t *mk;
    size_t mk_size;
    snprintf(mk_path, sizeof mk_path, "%s/files.mk", gen_dir);
    if (!read_file(mk_path, &mk, &mk_size))
        fatal("cannot read %s", mk_path);
    static char srcs[16384], patch_dir[512], patch_addr[512];
    mk_value((const char *)mk, "GEN_FILES", srcs, sizeof srcs);
    mk_value((const char *)mk, "PATCH_DIR", patch_dir, sizeof patch_dir);
    mk_value((const char *)mk, "PATCH_ADDR", patch_addr, sizeof patch_addr);
    free(mk);

    TCCState *s = tcc_new();
    if (!s)
        fatal("cannot start TinyCC");
    tcc_set_error_func(s, NULL, on_error);
    tcc_set_lib_path(s, base);
    tcc_set_options(s, "-nostdinc -nostdlib -w");
    tcc_set_output_type(s, TCC_OUTPUT_MEMORY);
    snprintf(path, sizeof path, "%s/include", base);
    tcc_add_sysinclude_path(s, path);
    snprintf(path, sizeof path, "%s/runtime", base);
    tcc_add_include_path(s, path);
    tcc_add_include_path(s, gen_dir);
    if (patch_addr[0]) {
        snprintf(path, sizeof path, "%s/%s", base, patch_addr);
        tcc_add_include_path(s, path);
    }
    /* TinyCC's ARM64 assembler has no .incbin; the image comes from the file */
    tcc_define_symbol(s, "S2R_IMAGE_FILE", "1");
#ifdef __ANDROID__
    /* for cpu.h: the runtime keeps the x87 registers as double here */
    tcc_define_symbol(s, "__ANDROID__", "1");
#endif

    /* generated sources by name; GEN_SRCS holds the full paths for make,
     * which split wrongly where the data folder's path has a space */
    if (!srcs[0])
        fatal("%s names no generated sources", mk_path);
    for (char *tok = strtok(srcs, " "); tok; tok = strtok(NULL, " ")) {
        snprintf(path, sizeof path, "%s/%s", gen_dir, tok);
        add_file(s, path);
    }
    if (patch_dir[0]) {
        char dir[1536];
        snprintf(dir, sizeof dir, "%s/%s", base, patch_dir);
        DIR *d = opendir(dir);
        if (!d)
            fatal("cannot open %s", dir);
        struct dirent *e;
        while ((e = readdir(d))) {
            size_t n = strlen(e->d_name);
            if (n > 2 && !strcmp(e->d_name + n - 2, ".c")) {
                snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
                add_file(s, path);
            }
        }
        closedir(d);
    }
    snprintf(path, sizeof path, "%s/lib/builtin.c", base);
    add_file(s, path);
#ifdef __x86_64__
    /* x86-64 has no instruction for unsigned 64-bit to double or for 80-bit
     * long double to 64-bit integer, so TinyCC calls helpers for them
     * (__floatundidf, __fixxfdi); ARM64 converts in hardware */
    snprintf(path, sizeof path, "%s/lib/libtcc1.c", base);
    add_file(s, path);
#endif
#if defined(__aarch64__) && !defined(__APPLE__)
    /* Linux and Android on ARM64 give long double 128 bits, which the
     * hardware lacks; TinyCC calls its helpers for them (__extenddftf2,
     * __getf2). On macOS long double is a double. */
    snprintf(path, sizeof path, "%s/lib/lib-arm64.c", base);
    add_file(s, path);
#endif
#ifdef _WIN32
    /* On Windows TinyCC calls __chkstk to set up stack frames of 4 KiB and
     * more, page by page; its own version builds the frame as well, so the
     * C library's would not do */
    snprintf(path, sizeof path, "%s/lib/chkstk.S", base);
    add_file(s, path);
#endif
    /* TinyCC's linker names the constructor table as in its runmain.c:
     * with one underscore less where C names get a leading one (macOS) */
    if (tcc_compile_string(s,
            "#ifdef __leading_underscore\n# define _(s) s\n#else\n# define _(s) _##s\n#endif\n"
            "extern void (*_(_init_array_start)[])(void);\n"
            "extern void (*_(_init_array_end)[])(void);\n"
            "void s2r_run_ctors(void)\n"
            "{ for (void (**p)(void) = _(_init_array_start); p != _(_init_array_end); p++) (*p)(); }\n") < 0)
        fatal("TinyCC could not compile the constructor call");

    for (size_t i = 0; i < sizeof exports / sizeof exports[0]; i++)
        tcc_add_symbol(s, exports[i].name, exports[i].addr);
    if (tcc_relocate(s) < 0)
        fatal("TinyCC could not link the game code (see the messages above)");

    /* the constructors that register patches and mods (mod.h) */
    void (*run_ctors)(void) = tcc_get_symbol(s, "s2r_run_ctors");
    if (!run_ctors)
        fatal("TinyCC did not link s2r_run_ctors");
    run_ctors();

    const GameModule *m = tcc_get_symbol(s, "game_module");
    if (!m)
        fatal("the generated code in %s has no game_module", gen_dir);
    module = *m;
    load_image(gen_dir, &module);
    /* the state stays alive: the code TinyCC made lives in it */
    INFO("compiled the game code with TinyCC in %llu ms",
         (unsigned long long)((host_time_us() - t0) / 1000));
    return &module;
}
