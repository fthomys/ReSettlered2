/* Process setup: guest address space, image load, guest thread start. */
#include <dirent.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

#include <SDL3/SDL_messagebox.h>
#include <SDL3/SDL_stdinc.h>
#ifdef __ANDROID__
#include <sys/stat.h>
#include <android/log.h>
#include <SDL3/SDL_filesystem.h>
/* SDL's Java side calls SDL_main, which this header makes of main */
#include <SDL3/SDL_main.h>
#endif

#include "host.h"
#ifdef __ANDROID__
#include "launcher.h"
#endif
#include "module.h"
#include "rt.h"

CPU cpu;
int log_level = LOG_WARN;
bool opt_res;
int opt_ui_scale;
int opt_map_scale;
int opt_fullscreen = -1;
const char *game_dir;
static const char *opt_gen_dir;
static const char *opt_ds_maps;
static const char *opt_install;
const GameModule *game;
bool opt_sound = true;
bool opt_headless;
bool opt_launched;
bool opt_play;
bool opt_prepare;
const char *opt_shot_dir;
const char *opt_script;
int opt_shot_ms;
double opt_quit_after;
static int guest_argc;
static char **guest_argv;

/* The log goes to stderr and, once the data folder is known, to
 * resettlered.log in it, with at least the info lines: started from a
 * desktop icon, and on Windows always, there is no terminal, and a player
 * reporting a problem can send the file. */
static FILE *log_file;
static char log_path[1100];

static void log_open(void)
{
    const char *dir = user_dir();
    if (!dir)
        return;
    char prev[1100];
    snprintf(log_path, sizeof log_path, "%sresettlered.log", dir);
    snprintf(prev, sizeof prev, "%sresettlered-previous.log", dir);
    /* The last start's log stays, in case that one went wrong; a game the
     * launcher window started writes on in the window's log. Both
     * processes append, so neither writes over the other's lines. */
    if (!opt_launched) {
        remove(prev);
        rename(log_path, prev);
    }
    log_file = fopen(log_path, "a");
    if (!log_file) {
        WARN("cannot write %s", log_path);
        return;
    }
    INFO("ReSettlered II %s, %s %s", rt_revision, rt_platform, rt_arch);
    if (user_portable())
        INFO("portable: the data folder is %s", dir);
}

const char *rt_log_path(void)
{
    return log_file ? log_path : "";
}

#ifdef __ANDROID__
/* The launcher moved the data folder: this run's log goes on in the new
 * one. A log that folder kept from an earlier run becomes its previous log,
 * else the previous log comes along from the old folder. */
bool rt_log_move(const char *dir)
{
    char log[1100], prev[1100], old_prev[1100];
    snprintf(log, sizeof log, "%sresettlered.log", dir);
    snprintf(prev, sizeof prev, "%sresettlered-previous.log", dir);
    const char *slash = strrchr(log_path, '/');
    struct stat now, there;
    if (!log_file || !slash ||
        (!stat(log_path, &now) && !stat(log, &there) && now.st_dev == there.st_dev && now.st_ino == there.st_ino))
        return true;
    snprintf(old_prev, sizeof old_prev, "%.*s/resettlered-previous.log", (int)(slash - log_path), log_path);
    fflush(log_file);
    if (SDL_GetPathInfo(log, NULL)) {
        SDL_RemovePath(prev);
        SDL_RenamePath(log, prev);
    } else if (SDL_GetPathInfo(old_prev, NULL)) {
        SDL_CopyFile(old_prev, prev);
    }
    FILE *f = SDL_CopyFile(log_path, log) ? fopen(log, "a") : NULL;
    if (!f)
        return false;
    FILE *old = log_file;
    log_file = f;
    fclose(old);
    remove(log_path);
    remove(old_prev);
    snprintf(log_path, sizeof log_path, "%s", log);
    return true;
}
#endif

static void log_line(FILE *f, const char *tag, const char *msg)
{
    /* one call per line, so lines from different threads do not mix */
    fprintf(f, "[%s] %s\n", tag, msg);
    if (f == log_file)
        fflush(f);
}

void rt_log(int level, const char *fmt, ...)
{
    bool to_err = level <= log_level;
    bool to_file = log_file && (level <= LOG_INFO || level <= log_level);
    if (!to_err && !to_file)
        return;
    static const char *tag[] = {"error", "warn", "info", "debug", "trace"};
    char msg[2048];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof msg, fmt, ap);
    va_end(ap);
#ifdef __ANDROID__
    /* an app's stderr goes nowhere; logcat is where adb reads it */
    static const int prio[] = {ANDROID_LOG_ERROR, ANDROID_LOG_WARN, ANDROID_LOG_INFO,
                               ANDROID_LOG_DEBUG, ANDROID_LOG_VERBOSE};
    if (to_err || level <= LOG_INFO)
        __android_log_write(prio[level], "ReSettlered", msg);
#else
    if (to_err)
        log_line(stderr, tag[level], msg);
#endif
    if (to_file)
        log_line(log_file, tag[level], msg);
}

static volatile bool guest_started;

/* The shadow stack holds the return address of every active guest call,
 * which makes it an exact backtrace. */
static void backtrace_guest(FILE *f)
{
    fprintf(f, "        guest call stack (innermost first):");
    unsigned n = 0;
    for (uint32_t i = rt_shadow_top; i-- > 0 && n < 24; n++)
        fprintf(f, " %08x", rt_shadow[i]);
    fputc('\n', f);
}

static void guest_state(FILE *f)
{
    fprintf(f, "        eax=%08x ebx=%08x ecx=%08x edx=%08x esi=%08x edi=%08x ebp=%08x esp=%08x\n",
            EAX, EBX, ECX, EDX, ESI, EDI, EBP, ESP);
    backtrace_guest(f);
}

/* Started without a terminal, the player would see the program vanish, so
 * a window says what went wrong and where the log is. The message stays in
 * English like the log: it is meant for a bug report as much as for the
 * player. */
void fatal(const char *fmt, ...)
{
    static volatile int entered;
    if (__sync_lock_test_and_set(&entered, 1)) {
        /* another thread is already reporting; let it finish */
        for (;;)
            host_sleep_us(1000000);
    }
    char msg[2048];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof msg, fmt, ap);
    va_end(ap);
    fflush(stdout);                 /* what the game printed before, for the launcher window */
    log_line(stderr, "fatal", msg);
    if (log_file)
        log_line(log_file, "fatal", msg);
    if (guest_started) {
        guest_state(stderr);
        if (log_file) {
            guest_state(log_file);
            fflush(log_file);
        }
    }
    /* the launcher window reads the line above and shows it */
    if (!opt_headless && !opt_launched) {
        char text[3300];
        if (log_file)
            snprintf(text, sizeof text, "%s\n\nThe log is in %s", msg, log_path);
        else
            snprintf(text, sizeof text, "%s", msg);
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "ReSettlered II", text, NULL);
    }
    _exit(1);
}

void sound_shutdown(void);

void rt_exit(int code)
{
    INFO("game exited with code %d", code);
    sound_shutdown();
#ifdef __ANDROID__
    /* there is no launcher window behind the game to show it */
    if (dos_game_error() && !opt_headless) {
        char text[1400];
        snprintf(text, sizeof text, "%s\n\n%s", tr(T_GAME_FAILED), dos_game_error());
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "ReSettlered II", text, NULL);
    }
#endif
    if (log_level >= LOG_DEBUG)
        backtrace_guest(stderr);
    fflush(stdout);
    _exit(code);
}

/* The whole 4 GiB guest space is reserved up front so every 32-bit guest
 * address maps to MEM + addr; only used ranges are made accessible, so a
 * stray pointer faults instead of silently scribbling. */
static void mem_reserve(void)
{
    if (!host_reserve(MEM, 0x100000000ULL + 0x10000))
        fatal("cannot reserve the 4 GiB guest address space at %#llx", MEMBASE);
}

void mem_commit(uint32_t base, uint32_t size)
{
    uint32_t start = base & ~0xFFFu;
    uint64_t end = ((uint64_t)base + size + 0xFFF) & ~0xFFFull;
    if (!host_commit(MEM + start, end - start))
        fatal("cannot commit guest memory %#x+%#x", base, size);
}

static void load_image(void)
{
    for (unsigned i = 0; i < game->object_count; i++) {
        const ImageObject *o = &game->objects[i];
        mem_commit(o->base, o->size);
        memcpy(MEM + o->base, game->data + o->offset, o->size);
    }
}

static void fault_report(uint64_t a, int sig)
{
    if (a >= MEMBASE && a < MEMBASE + 0x100010000ULL)
        fatal("guest memory fault (signal %d) at guest address %#llx",
              sig, (unsigned long long)(a - MEMBASE));
    fatal("host fault (signal %d) at %#llx", sig, (unsigned long long)a);
}

static void *guest_thread(void *arg)
{
    (void)arg;
    memset(&cpu, 0, sizeof cpu);
    FNINIT();
    cpu.ifl = 1;
    rt_load_seg(SEG_CS, SEL_CODE);
    rt_load_seg(SEG_DS, SEL_DATA);
    rt_load_seg(SEG_SS, SEL_DATA);
    rt_load_seg(SEG_ES, SEL_PSP);   /* DOS/4GW starts programs with ES = PSP */
    ESP = game->esp;
    INFO("starting guest at %#x, esp %#x", game->entry, game->esp);
    guest_started = true;
    PUSH32(0);                       /* the entry point never returns */
    GuestFn entry = find_guest_fn(game->entry);
    if (!entry)
        fatal("entry point %#x not translated", game->entry);
    entry();
    fatal("guest entry point returned");
}

static void usage(const char *prog)
{
    fprintf(stderr,
            "usage: %s [options] [-- game arguments]\n"
            "  -g DIR      game directory with DATA/, GFX/, ... (default: .; resettlered-tcc\n"
            "              opens its launcher window instead, unless headless)\n"
            "  -v          more log output (repeat for more)\n"
            "  -q          errors only\n"
            "  --res WxH   start in WxH, e.g. 1920x1080 or 3440x1440 (the resolution menu offers\n"
            "              modern widescreen sizes too)\n"
            "  --ui-scale P  override UI scale percentage (100 to 300)\n"
            "  --map-scale P override map scale percentage (50 to 300, independent of UI)\n"
            "  --scroll-speed P  right-drag map scrolling in percent (default 100 = original)\n"
            "  --fullscreen, --window  start that way (Alt+Enter switches and is remembered)\n"
            "  --fps       show frame rates and times in the window (also a setting)\n"
            "  --nosound   start without sound and music\n"
            "  --wav FILE  record the game's digital audio to a WAV file\n"
            "  --soundfont F  SoundFont (.sf2) for the music\n"
            "  --music M   auto (default), fm, gm, ds (the music of Die Siedler DS) or off;\n"
            "              auto follows DRIVERS\\MDI.INI\n"
            "  --headless  no window; use with --shots/--script for tests\n"
            "  --user-dir DIR  data folder for saved games and settings (default: the\n"
            "              platform's, e.g. ~/.local/share/ReSettlered2, or portable/\n"
            "              beside the program if that folder exists; none headless)\n"
            "  --shots DIR save screenshots to DIR (PrintScreen, script, --shot-ms)\n"
            "  --shot-ms N in headless mode, save a screenshot every N ms\n"
            "  --script F  timed input script (see runtime/platform_sdl.c)\n"
            "  --quit-after S  exit after S seconds (the launcher window hands it to the game)\n"
            "  --gen DIR   (resettlered-tcc) compile the game code in DIR instead of\n"
            "              translating S2.EXE into the data folder\n"
            "  --ds-maps F copy the maps of a Die Siedler DS cartridge image F into\n"
            "              the data folder and exit\n"
            "  --install D (resettlered-tcc) copy the game in folder D into the data\n"
            "              folder and exit; without -g that copy is played\n"
            "  --play      (resettlered-tcc) play that copy at once, without the window\n"
            "  --prepare   (resettlered-tcc) RecompLauncher's setup step: copy, translate and\n"
            "              build without a window, printing the progress. Takes --game=D,\n"
            "              --ds-maps=F, --soundfont=F and --get-soundfont (GeneralUser GS)\n"
            "  --game D, --game=D  the same as -g\n", prog);
    exit(2);
}

/* The binary carries one build of the game's code, so it only fits the
 * S2.EXE it was made from: another build (another language, say) has its
 * code and data at other addresses and would crash or misbehave. */
static void check_game_exe(void)
{
    DIR *d = opendir(game_dir);
    if (!d)
        fatal("cannot open the game directory %s", game_dir);
    char path[4096] = "";
    struct dirent *e;
    while ((e = readdir(d)))
        if (!strcasecmp(e->d_name, "S2.EXE")) {
            snprintf(path, sizeof path, "%s/%s", game_dir, e->d_name);
            break;
        }
    closedir(d);
    if (!path[0]) {
        WARN("no S2.EXE in %s, cannot check that it is the game this binary was built for", game_dir);
        return;
    }
    FILE *f = fopen(path, "rb");
    if (!f)
        fatal("cannot read %s", path);
    uint64_t h = 0xcbf29ce484222325ull;
    int c;
    while ((c = getc(f)) != EOF)
        h = (h ^ (uint8_t)c) * 0x100000001b3ull;
    fclose(f);
    if (h != game->exe_fnv)
        fatal("%s is another build of the game than the one this binary was made from "
              "(S2.EXE with sha256 %.16s...). Build it for this game: make GAME=%s",
              path, game->sha256, game_dir);
}

int main(int argc, char **argv)
{
    module_init(argc, argv);
    bool music_given = false, get_soundfont = false;
    int i;
    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--")) { i++; break; }
        if ((!strcmp(argv[i], "-g") || !strcmp(argv[i], "--game")) && i + 1 < argc) game_dir = argv[++i];
        /* RecompLauncher leaves out an argument whose file is missing, so
         * these come in one piece */
        else if (!strncmp(argv[i], "--game=", 7) && argv[i][7]) game_dir = argv[i] + 7;
        else if (!strncmp(argv[i], "--ds-maps=", 10) && argv[i][10]) opt_ds_maps = argv[i] + 10;
        else if (!strncmp(argv[i], "--soundfont=", 12) && argv[i][12]) opt_soundfont = argv[i] + 12;
        else if (!strcmp(argv[i], "--get-soundfont")) get_soundfont = true;
        else if (!strcmp(argv[i], "--prepare")) opt_prepare = opt_headless = true;
        else if (!strcmp(argv[i], "--play")) opt_play = true;
        else if (!strcmp(argv[i], "-v")) log_level++;
        else if (!strcmp(argv[i], "-q")) log_level = LOG_ERR;
        else if (!strcmp(argv[i], "--nosound")) opt_sound = false;
        else if (!strcmp(argv[i], "--fullscreen")) opt_fullscreen = 1;
        else if (!strcmp(argv[i], "--window")) opt_fullscreen = 0;
        else if (!strcmp(argv[i], "--fps")) opt_fps = true;
        else if (!strcmp(argv[i], "--scroll-speed") && i + 1 < argc) {
            opt_scroll_speed = atoi(argv[++i]);
            if (opt_scroll_speed < 5 || opt_scroll_speed > 1000)
                fatal("--scroll-speed expects a percentage between 5 and 1000");
        }
        else if (!strcmp(argv[i], "--wav") && i + 1 < argc) opt_wav = argv[++i];
        else if (!strcmp(argv[i], "--soundfont") && i + 1 < argc) opt_soundfont = argv[++i];
        else if (!strcmp(argv[i], "--music") && i + 1 < argc) {
            const char *m = argv[++i];
            music_given = true;
            if (!strcmp(m, "auto")) opt_music = MUSIC_AUTO;
            else if (!strcmp(m, "fm")) opt_music = MUSIC_FM;
            else if (!strcmp(m, "gm")) opt_music = MUSIC_GM;
            else if (!strcmp(m, "off")) opt_music = MUSIC_OFF;
            else if (!strcmp(m, "ds")) opt_music = MUSIC_DS;
            else fatal("--music expects auto, fm, gm, ds or off");
        }
        else if (!strcmp(argv[i], "--res") && i + 1 < argc) {
            unsigned w, h;
            if (sscanf(argv[++i], "%ux%u", &w, &h) != 2 || w < 640 || h < 480 ||
                w > VIDEO_MAX_W || h > VIDEO_MAX_H)
                fatal("--res expects WIDTHxHEIGHT between 640x480 and %dx%d",
                      VIDEO_MAX_W, VIDEO_MAX_H);
            video_custom_w = w;
            video_custom_h = h;
            opt_res = true;
        }
        else if (!strcmp(argv[i], "--ui-scale") && i + 1 < argc) {
            opt_ui_scale = atoi(argv[++i]);
            if (opt_ui_scale < 100 || opt_ui_scale > 300)
                fatal("--ui-scale expects a percentage between 100 and 300");
        }
        else if (!strcmp(argv[i], "--map-scale") && i + 1 < argc) {
            opt_map_scale = atoi(argv[++i]);
            if (opt_map_scale < 50 || opt_map_scale > 300)
                fatal("--map-scale expects a percentage between 50 and 300");
        }
        else if (!strcmp(argv[i], "--headless")) opt_headless = true;
        else if (!strcmp(argv[i], "--launched")) opt_launched = true;
        else if (!strcmp(argv[i], "--gen") && i + 1 < argc) opt_gen_dir = argv[++i];
        else if (!strcmp(argv[i], "--ds-maps") && i + 1 < argc) opt_ds_maps = argv[++i];
        else if (!strcmp(argv[i], "--install") && i + 1 < argc) opt_install = argv[++i];
        else if (!strcmp(argv[i], "--user-dir") && i + 1 < argc) opt_user_dir = argv[++i];
        else if (!strcmp(argv[i], "--shots") && i + 1 < argc) opt_shot_dir = argv[++i];
        else if (!strcmp(argv[i], "--shot-ms") && i + 1 < argc) opt_shot_ms = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--script") && i + 1 < argc) opt_script = argv[++i];
        else if (!strcmp(argv[i], "--quit-after") && i + 1 < argc) opt_quit_after = atof(argv[++i]);
        else usage(argv[0]);
    }
    /* The game sizes its heap from HEAP_MAX_SIZE (default 11 MB), and the
     * screen buffers come out of that heap. The resolution can change while
     * the game runs, so the heap is sized for the largest one unless the
     * player set it. */
    bool heap_set = false;
    for (int k = i; k < argc; k++)
        if (!strncasecmp(argv[k], "HEAP_MAX_SIZE=", 14) || !strncasecmp(argv[k], "HEAPMAXSIZE=", 12))
            heap_set = true;
    static char heap_arg[48];
    static char *args[64];
    guest_argc = 0;
    for (int k = i; k < argc && guest_argc < 62; k++)
        args[guest_argc++] = argv[k];
    if (!heap_set) {
        unsigned long heap = 32ul * 1024 * 1024 + 8ul * VIDEO_MAX_W * VIDEO_MAX_H;
        snprintf(heap_arg, sizeof heap_arg, "HEAP_MAX_SIZE=%lu", heap);
        args[guest_argc++] = heap_arg;
    }
    guest_argv = args;
    if (getenv("S2R_LOG"))
        log_level = atoi(getenv("S2R_LOG"));
    /* its view for a sofa or a Steam Deck, where a window would be lost */
    const char *mode = SDL_getenv("RECOMPLAUNCHER_MODE");
    if (opt_fullscreen < 0 && mode && !strcmp(mode, "bigpicture"))
        opt_fullscreen = 1;
    log_open();
    if (opt_prepare)
        exit(launcher_prepare(game_dir, opt_ds_maps, opt_soundfont, get_soundfont));
    if (opt_ds_maps) {
        const char *dir = user_dir();
        if (!dir)
            fatal("no data folder for the DS maps: give --user-dir DIR");
        char out[1100], err[1200];
        snprintf(out, sizeof out, "%sdsmaps", dir);
        if (dsmaps_import(opt_ds_maps, out, err, sizeof err) < 0)
            fatal("%s", err);
        exit(0);
    }
    if (opt_install) {
        char err[4400];
        if (module_install(opt_install, NULL, err, sizeof err))
            fatal("%s", err);
        printf("Copied the game in %s into the data folder\n", opt_install);
        exit(0);
    }
    if (!game_dir && !opt_gen_dir && !opt_headless) {
        int code = launcher_run(argc, argv);
        if (code >= 0)
            exit(code);
        /* on Android the window starts the game in this process */
        opt_gen_dir = launcher_gen_dir();
    }
    if (!game_dir)
        game_dir = module_game_dir();

    game = module_load(opt_gen_dir);
    check_game_exe();
    settings_load();
    language_load();
    if (!music_given) {
        /* the ReSettlered II page stores the choice for the next start */
        int m = settings_get("music", MUSIC_AUTO);
        if (m >= MUSIC_AUTO && m <= MUSIC_DS)
            opt_music = m;
    }
    /* chosen once, and the folder lost the pieces since */
    if (opt_music == MUSIC_DS && !dsmusic_imported()) {
        WARN("the music of Die Siedler DS is not in the data folder, using automatic music");
        opt_music = MUSIC_AUTO;
    }
    host_fault_handler(fault_report);
    mem_reserve();
    mem_commit(0, LOWMEM_END);
    /* BIOS data area fields programs read directly */
    WW(BDA_BASE + 0x10, 0x0021);    /* equipment: FPU, colour 80x25 */
    WW(BDA_BASE + 0x13, 640);       /* conventional memory in KiB */
    WW(BDA_BASE + 0x63, 0x3D4);     /* CRT controller port (colour) */
    WB(BDA_BASE + 0x84, 24);        /* text rows - 1 */
    load_image();
    dispatch_init();
    dpmi_init();
    dos_init(guest_argc, guest_argv);
    user_data_init();
    video_init();
    input_init();
    platform_init();
    if (opt_sound)
        sound_init();
    irq_init();
    discord_init();
    mods_start();

    /* Guest calls nest on the host stack, so give that thread plenty. */
    if (!host_thread(guest_thread, 256u << 20))
        fatal("cannot start guest thread");

    platform_run();
    rt_exit(0);
    /* not reached; on Android main is SDL_main, which C gives no implicit
     * return value */
    return 0;
}
