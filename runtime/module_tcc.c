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

#include <SDL3/SDL.h>

#include "../recomp/recomp.h"
#include "../third_party/tinycc/libtcc.h"
#include "host.h"
#include "launcher.h"
#include "mod.h"
#include "module.h"
#include "rt.h"

#define S(name) {#name, (const void *)&name},
static const struct { const char *name; const void *addr; } exports[] = {
    /* runtime */
    S(cpu) S(log_level) S(rt_irq_pending) S(rt_shadow) S(rt_shadow_top)
    S(rt_bad_jump) S(rt_bad_ret) S(rt_call) S(rt_cli) S(rt_div0) S(rt_ds_warning)
    S(rt_fallthrough) S(rt_hlt) S(rt_in8) S(rt_in16) S(rt_in32) S(rt_int) S(rt_int_rm)
    S(rt_jump) S(rt_load_seg) S(rt_log) S(rt_out8) S(rt_out16) S(rt_out32)
    S(rt_ret_mismatch) S(rt_service_irq) S(rt_special) S(rt_sti) S(rt_unimpl) S(rt_register_cb)
    S(rt_revision) S(rt_platform) S(rt_arch) S(fatal)
    S(mod_alloc) S(mod_log) S(mod_note_replace) S(mod_register)
    S(settings_get) S(settings_set) S(platform_base_dir) S(platform_set_fullscreen)
    S(platform_set_smooth) S(platform_output_size) S(platform_display_size)
    S(platform_display_scale_pct) S(platform_open_options) S(platform_set_language)
    S(platform_notify_change) S(platform_take_changes)
    S(dpmi_in_heap) S(user_dir) S(dos_count) S(dos_mount) S(dos_to_host)
    S(discord_show) S(dsmusic_scene) S(dsmusic_imported) S(discord_logo_text) S(host_time_us) S(video_custom_w) S(video_custom_h) S(video_dynamic_default) S(video_frame_end) S(video_frame_shift) S(video_frame_map) S(video_set_panel_tile) S(video_set_custom_mode_cb) S(opt_res) S(opt_ui_scale) S(opt_map_scale)
    S(desktop_w) S(desktop_h) S(input_drag_percent) S(input_game_pointer)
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
 * changes ("+" in its revision) may carry another recompiler under the
 * same name, so it translates again at every start. */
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
    snprintf(out, n, "ReSettlered II %s\nS2.EXE %s\n", rt_revision, digest);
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
        fresh = !strcmp((const char *)old, stamp) && !strchr(rt_revision, '+');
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

const GameModule *module_load(const char *gen_dir)
{
    static GameModule module;
    static char translated[1024];
    if (!gen_dir) {
        const char *data = user_dir();
        if (!data)
            fatal("no data folder to translate the game into: give --user-dir DIR (or --gen DIR)");
        snprintf(translated, sizeof translated, "%sgen", data);
        char err[1400];
        if (module_translated(game_dir, translated))
            INFO("the translated game in %s is up to date", translated);
        else if (!module_translate(game_dir, translated, err, sizeof err))
            fatal("%s", err);
        gen_dir = translated;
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
    snprintf(path, sizeof path, "%s/image.bin", gen_dir);
    uint8_t *image;
    size_t image_size;
    if (!read_file(path, &image, &image_size))
        fatal("cannot read %s", path);
    module.data = image;
    /* the state stays alive: the code TinyCC made lives in it */
    INFO("compiled the game code with TinyCC in %llu ms",
         (unsigned long long)((host_time_us() - t0) / 1000));
    return &module;
}
