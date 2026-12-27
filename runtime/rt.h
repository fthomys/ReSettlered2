/* Shared declarations of the native runtime that replaces DOS, DOS/4GW
 * and the PC hardware for the recompiled game. */
#ifndef S2R_RT_H
#define S2R_RT_H

#include <stdbool.h>
#include <stdio.h>
#include "cpu.h"

/* Guest memory map (linear addresses).
 * The low megabyte mirrors a PC so real-mode style buffers and the VGA
 * window work; the image is relocated to 4 MiB by the recompiler. */
#define BDA_BASE      0x00000400u   /* BIOS data area, 0x46C = tick count */
#define PSP_SEG       0x1000u
#define PSP_BASE      (PSP_SEG << 4)
#define ENV_SEG       0x1010u
#define ENV_BASE      (ENV_SEG << 4)
#define DOSMEM_START  0x00020000u   /* DPMI 0100h allocations */
#define DOSMEM_END    0x000A0000u
#define VGA_WINDOW    0x000A0000u
#define ROM_BASE      0x000C0000u   /* VBE strings and mode list live here */
#define LOWMEM_END    0x00110000u
#define HEAP_START    0x01000000u   /* DPMI 0501h allocations */
#define HEAP_END      0x40000000u
#define MODMEM_BASE   0x40000000u   /* mod_alloc(): objects mods create */
#define MODMEM_END    0x50000000u
#define LFB_BASE      0xE0000000u
#define VRAM_SIZE     0x02000000u   /* 32 MiB: room for ultrawide and 5K/6K at 8 bpp */
#define VIDEO_MAX_W   6144
#define VIDEO_MAX_H   3840

/* Addresses no guest code lives at. Calling or jumping to one runs a
 * native routine, e.g. the default handler for an interrupt vector that
 * the game chains to. */
#define MAGIC_BASE    0xFFFF0000u
#define MAGIC_ISR(n)  (MAGIC_BASE + (uint32_t)(n) * 16u)
#define MAGIC_RM_CB(n) (MAGIC_BASE + 0x1000u + (uint32_t)(n) * 16u)
#define MAGIC_END     0xFFFF2000u

#define SEL_CODE 0x0008
#define SEL_DATA 0x0010
#define SEL_PSP  0x0018
#define SEL_ENV  0x0020

/* Register view handed to the int 10h/21h/2Fh/33h services. In real-mode
 * calls (DPMI 0300h) segment values are paragraphs, otherwise selectors. */
typedef struct {
    uint32_t eax, ebx, ecx, edx, esi, edi, ebp;
    uint16_t es, ds, fs, gs;
    uint32_t cf, zf;
    bool rm;
} Regs;

#define R_AL(r) ((uint8_t)(r)->eax)
#define R_AH(r) ((uint8_t)((r)->eax >> 8))
#define R_AX(r) ((uint16_t)(r)->eax)
#define R_BL(r) ((uint8_t)(r)->ebx)
#define R_BH(r) ((uint8_t)((r)->ebx >> 8))
#define R_BX(r) ((uint16_t)(r)->ebx)
#define R_CL(r) ((uint8_t)(r)->ecx)
#define R_CH(r) ((uint8_t)((r)->ecx >> 8))
#define R_CX(r) ((uint16_t)(r)->ecx)
#define R_DL(r) ((uint8_t)(r)->edx)
#define R_DH(r) ((uint8_t)((r)->edx >> 8))
#define R_DX(r) ((uint16_t)(r)->edx)
static inline void set_ax(Regs *r, uint16_t v) { r->eax = (r->eax & 0xFFFF0000u) | v; }
static inline void set_bx(Regs *r, uint16_t v) { r->ebx = (r->ebx & 0xFFFF0000u) | v; }
static inline void set_cx(Regs *r, uint16_t v) { r->ecx = (r->ecx & 0xFFFF0000u) | v; }
static inline void set_dx(Regs *r, uint16_t v) { r->edx = (r->edx & 0xFFFF0000u) | v; }
static inline void set_al(Regs *r, uint8_t v) { r->eax = (r->eax & 0xFFFFFF00u) | v; }
static inline void set_ah(Regs *r, uint8_t v) { r->eax = (r->eax & 0xFFFF00FFu) | ((uint32_t)v << 8); }

/* Linear address of seg:off for the current call mode. */
uint32_t regs_lin(const Regs *r, uint16_t seg, uint32_t off);

/* logging */
extern RT_DATA int log_level;
void rt_log(int level, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
#define LOG_ERR 0
#define LOG_WARN 1
#define LOG_INFO 2
#define LOG_DEBUG 3
#define LOG_TRACE 4
#define WARN(...) rt_log(LOG_WARN, __VA_ARGS__)
#define INFO(...) rt_log(LOG_INFO, __VA_ARGS__)
#define DEBUG(...) do { if (log_level >= LOG_DEBUG) rt_log(LOG_DEBUG, __VA_ARGS__); } while (0)
#define TRACE(...) do { if (log_level >= LOG_TRACE) rt_log(LOG_TRACE, __VA_ARGS__); } while (0)
_Noreturn void fatal(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

/* settings.c: the runtime's own preferences (not headless) */
void settings_load(void);
int settings_get(const char *key, int fallback);
void settings_set(const char *key, int value);
bool settings_get_text(const char *key, char *out, size_t n);
void settings_set_text(const char *key, const char *value);

/* language.c: the language of ReSettlered II's own texts, in the launcher
 * window, the overlay and the pages in the game (docs/launcher.md,
 * Languages). The tables of all three are indexed by these. */
enum { LANG_EN, LANG_DE, LANG_IT, LANG_COUNT };
typedef struct {
    const char *code;   /* ISO 639-1: matched against the system's locales, saved as the setting */
    const char *name;   /* in the language itself */
    const char *date;   /* strftime's format for a day and time */
} Language;
extern const Language languages[LANG_COUNT];
void language_load(void);       /* after settings_load */
void language_choose(int lang); /* the language window's choice, saved */
int language_now(void);
extern int opt_fullscreen;          /* -1 remembered choice, 0 window, 1 fullscreen */

/* version.c: git revision of the build ("+" if it had changes), OS, CPU */
extern RT_DATA const char rt_revision[], rt_platform[], rt_arch[];
/* what the player reads: "v1.2.6 (c1188f8)" in a release, else rt_revision */
extern RT_DATA const char rt_version[];
/* the commit's time in seconds since 1970, 0 outside a git checkout */
extern RT_DATA const long long rt_revision_time;

/* mod.c: checks the mods' replacements and runs their init hooks */
void mods_start(void);

/* main.c */
void mem_commit(uint32_t base, uint32_t size);
void rt_exit(int code);
/* resettlered.log in the data folder, "" when there is none */
const char *rt_log_path(void);
#ifdef __ANDROID__
/* the data folder moved to dir (ending in a slash): the log goes on there */
bool rt_log_move(const char *dir);
#endif
extern const char *game_dir;
extern bool opt_sound;
extern bool opt_headless;
extern const char *opt_shot_dir;
extern const char *opt_script;
extern int opt_shot_ms;
extern double opt_quit_after;

/* dispatch.c */
GuestFn find_guest_fn(uint32_t addr);
void call_guest_isr(uint32_t handler);
void guest_call_checked(uint32_t target, uint32_t ret);
void dispatch_init(void);
uint32_t rt_register_cb(GuestFn fn);

/* dpmi.c */
void dpmi_init(void);
void dpmi_int31(void);
uint32_t sel_base(uint16_t sel);
uint16_t sel_alloc(uint32_t base, uint32_t limit);
uint32_t pm_vector_get(int n, uint16_t *sel);
bool pm_vector_hooked(int n);
void pm_vector_set(int n, uint16_t sel, uint32_t off);
uint32_t rm_vector_get(int n);   /* seg << 16 | off */
uint32_t dosmem_alloc(uint32_t paras, uint16_t *seg, uint16_t *sel);
uint32_t dosmem_largest(void);
int dosmem_find(uint16_t id, bool rm);  /* by selector, or by segment in real mode */
void dosmem_free(int block);
bool dosmem_resize(int block, uint32_t paras, uint32_t *most);
void dpmi_call_rm_int(int n, uint32_t regs_addr);
/* True if [addr, addr + size) lies inside an active committed DPMI heap block */
bool dpmi_in_heap(uint32_t addr, uint32_t size);

/* dos.c */
void dos_init(int argc, char **argv);
void dos_int21(Regs *r);
/* Host path of a DOS path in the game directory, matched case-insensitively.
 * With must_exist false only the directories have to exist. */
bool dos_to_host(const char *dos, char *host, size_t hostsz, bool must_exist);
#ifdef __ANDROID__
/* the game's own error lines once it gave up, NULL otherwise */
const char *dos_game_error(void);
#endif
/* Let the DOS path `path` below the game directory (a directory or a
 * file, such as "SAVE" or "DATA\REMAP.DAT") stand for the host path `host` */
void dos_mount(const char *path, const char *host);
/* Files in the DOS directory `dir` matching the 8.3 pattern, as the
 * game's own search would find them */
int dos_count(const char *dir, const char *pattern);
/* n bytes of DOS text (code page 437) as UTF-8, cut to fit outsz */
void dos_text_utf8(const uint8_t *p, size_t n, char *out, size_t outsz);

/* little-endian numbers in a file read into memory (the DS image) */
static inline uint16_t le16(const uint8_t *p)
{
    return (uint16_t)(p[0] | p[1] << 8);
}
static inline uint32_t le32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

/* runtime/dsmaps.c: copies the maps of a Die Siedler DS cartridge image
 * into out_dir and lists them on stdout and in the log. Returns how many
 * it wrote, or with the reason in err LAUNCH_NOT_DS when the file is no
 * readable image of Die Siedler DS, LAUNCH_NOT_SAVED when out_dir cannot
 * take the maps. The cartridge's two music pieces go into dsmusic/ next to
 * out_dir. */
int dsmaps_import(const char *nds, const char *out_dir, char *err, size_t errsz);
/* one map file (.swd, .wld) into dir under a free DOS name: 0 with the
 * name, or LAUNCH_NOT_MAP / LAUNCH_NOT_SAVED with the reason in err */
int map_import(const char *file, const char *dir, char *name, size_t namesz, char *err, size_t errsz);

/* Why an action of the launcher failed: install.c, dsmaps.c */
enum {
    LAUNCH_CANCELLED = -1,      /* nothing chosen */
    LAUNCH_NOT_DS = -2,         /* not an image of Die Siedler DS */
    LAUNCH_NOT_SAVED = -3,      /* the maps could not be written */
    LAUNCH_NO_EXE = -4,         /* the folder has no S2.EXE */
    LAUNCH_UNKNOWN_EXE = -5,    /* an S2.EXE of a version no config knows */
    LAUNCH_INCOMPLETE = -6,     /* folders or files of the game missing */
    LAUNCH_COPY_FAILED = -7,    /* copying into the data folder failed */
    LAUNCH_NOT_MAP = -8,        /* not a map of the game */
    LAUNCH_NOT_SOUNDFONT = -9,  /* not a SoundFont 2 file */
    LAUNCH_DOWNLOAD_FAILED = -10, /* nothing came, or not what was asked for */
};
/* runtime/launcher.c: the launcher window, which the launcher build opens
 * when it is started without a game to play. Returns the program's exit
 * code; -1 in the build with make, which has no window and plays the
 * current directory, and on Android when the player chose to play: an app
 * cannot start a process of its own, so the game runs on in this one, in
 * game_dir with the translation in launcher_gen_dir() (NULL otherwise). */
int launcher_run(int argc, char **argv);
const char *launcher_gen_dir(void);
/* started by the launcher window to play (--launched): the window shows
 * fatal errors itself, and the log goes on in the window's file */
extern bool opt_launched;
/* --play: the game at once, the window only to show progress or an error */
extern bool opt_play;

/* runtime/recomplauncher.c: RecompLauncher's setup step (--prepare), which
 * does the launcher's first start without a window. game, ds and soundfont
 * are the player's files or NULL; get_soundfont downloads GeneralUser GS.
 * Returns the program's exit code. */
extern bool opt_prepare;
int launcher_prepare(const char *game, const char *ds, const char *soundfont, bool get_soundfont);

/* The name of ReSettlered II's folders on disk (data folder, screenshots):
 * no space, and apart from a ReSettlered for another game */
#define RT_DIR_NAME "ReSettlered2"

/* runtime/userdata.c: the player's data folder for ReSettlered II, ending in
 * a slash (--user-dir, RecompLauncher's RECOMPLAUNCHER_DATA, portable/
 * beside the program, SDL's pref path, or on Android the folder the player
 * chose and the app's storage until then); NULL when headless without the
 * first two, so tests do not touch it */
extern const char *opt_user_dir;
const char *user_dir(void);
/* Where the copy of the game and its translation go, ending in a slash:
 * the data folder, but on Android the app's own storage, since shared
 * storage cannot run code and any app with file access could change it */
const char *user_app_dir(void);
#ifdef __ANDROID__
/* the launcher moved the data folder to dir */
void user_dir_set(const char *dir);
/* runtime/android.c: the folder the player chose, without the slash, and
 * whether it can be written; dir is empty when none was chosen */
bool android_data_folder(char *dir, size_t n);
#endif
/* the data folder is portable/ beside the program */
bool user_portable(void);
/* nothing goes outside the data folder, screenshots neither: portable/, or
 * the folder RecompLauncher names */
bool user_contained(void);
/* Mounts what the game writes (config "user_data") into the data folder,
 * filling a new save directory from the game's own */
void user_data_init(void);

/* runtime/discord.c: what Discord shows under the player's name. details
 * and state are UTF-8 lines, start the Unix time the clock counts from (0
 * for none); details NULL takes ReSettlered II out of Discord. Any thread. */
void discord_init(void);
void discord_show(const char *details, const char *state, int64_t start);
/* the line Discord shows when the pointer rests on the logo */
void discord_logo_text(const char *text);
void dos_int2f(Regs *r);

/* video.c */
void video_init(void);
void video_int10(Regs *r);
uint8_t video_port_in(uint16_t port);
void video_port_out(uint16_t port, uint8_t v);
void video_frame_tick(void);
/* For patches: the game has finished a frame. In banked modes this then
 * replaces the guess that a switch back to bank 0 ends one. */
void video_frame_end(void);
/* For patches: in the frame being drawn, the rectangle x, y, w, h of the
 * screen shows the map, which is dx, dy of the game's pixels further on
 * than the game could draw it (fractions, below 1 in size). The window
 * shows that part shifted by them, so scrolling is smooth where a game
 * pixel covers several of the display's. pixels and pitch are the map's
 * own picture (its top left at x, y): where the screen differs from it,
 * something is drawn over the map and stays in place. Holds for the next
 * frame only. */
void video_frame_shift(int x, int y, int w, int h, float dx, float dy, uint32_t pixels, int pitch);
/* For patches: separate high-resolution map buffer composited under the UI
 * at presentation time (independent UI scale vs map detail). Pixels in the
 * UI framebuffer inside (x, y, w, h) matching `key` (and outside every excl
 * rectangle) become transparent so the high-res map shows through. Passing
 * NULL disables the high-res layer. */
#define VIDEO_MAP_EXCL 24
typedef struct {
    int x, y, w, h;             /* map viewport in UI screen pixels */
    uint32_t pixels;            /* guest address of high-res map pixels */
    int map_w, map_h, pitch;    /* size and row stride of the high-res buffer */
    float src_x, src_y;         /* crop origin in high-res map pixels */
    float src_w, src_h;         /* crop size in high-res map pixels */
    uint8_t key;                /* sentinel palette index for transparent UI pixels */
    int nexcl;                  /* opaque UI rectangles (the game's open windows) */
    int excl[VIDEO_MAP_EXCL][4];    /* x, y, w, h in UI screen pixels */
    bool remap_on;              /* map pixels go through remap before the palette */
    uint8_t remap[256];
} VideoMapLayer;
void video_frame_map(const VideoMapLayer *layer);
/* Supplies the game's in-game window background pattern (patter01) in indexed
 * pixels so the live overlay matches Settlers II's native windows. */
void video_set_panel_tile(uint32_t pixels, int w, int h);
/* Called before VBE queries mode 0x107 so patches can refresh video_custom_w/h
 * from the live window or display size right before a mode switch. */
void video_set_custom_mode_cb(void (*cb)(void));
void video_vbe_window_fn(void);
int video_width(void);
extern RT_DATA uint32_t video_custom_w, video_custom_h;
extern RT_DATA bool opt_res;                /* --res given: start in that size */
extern RT_DATA int video_dynamic_default;   /* 0 when upgrading with a saved size, else 1 */
extern RT_DATA int opt_ui_scale;            /* --ui-scale override, 0 for settings.ini */
extern RT_DATA int opt_map_scale;           /* --map-scale override, 0 for settings.ini */
extern RT_DATA int desktop_w, desktop_h;    /* 0 when unknown (headless) */
int video_height(void);

/* input.c */
void input_init(void);
void input_int33(Regs *r);
void input_int16(Regs *r);
uint8_t kbd_port_in(uint16_t port);
void kbd_port_out(uint16_t port, uint8_t v);
void input_service(void);

/* sound.c, music.c, opl.c */
void sound_init(void);
void sound_int66(Regs *r);
extern const char *opt_wav;
extern const char *opt_soundfont;
/* The SoundFont General MIDI plays with, into out: --soundfont,
 * S2R_SOUNDFONT, the one the launcher put into USER_SOUNDFONTS in the data
 * folder, then the game's folder (game, may be NULL), soundfonts/ next to
 * the program and the system's places. false when there is none. */
#define USER_SOUNDFONTS "soundfonts"
bool music_soundfont(const char *game, char *out, size_t outsz);
/* MUSIC_DS: the two pieces of Die Siedler DS (dsmusic.c) */
enum { MUSIC_AUTO, MUSIC_FM, MUSIC_GM, MUSIC_OFF, MUSIC_DS };
extern int opt_music;
/* dsmusic.c: whether the DS music is in the data folder, playing it, and
 * what it follows: the scene (patches/s2/discord.c) and the game's notes */
enum { DSMUSIC_NONE, DSMUSIC_MENUS, DSMUSIC_GAME };
bool dsmusic_imported(void);
bool dsmusic_open(void);
void dsmusic_close(void);
void dsmusic_scene(int scene);
void dsmusic_note(void);
void dsmusic_volume(int cc7);
bool opl_port_in(uint16_t port, uint8_t *v);
bool opl_port_out(uint16_t port, uint8_t v);

/* Run a recompiled real-mode driver's int 66h entry with the registers of
 * a DPMI 0300h call (dispatch.c). */
struct RmDriver;
void rm_driver_call(const struct RmDriver *drv, uint16_t seg, Regs *r);

/* irq.c */
void irq_init(void);
uint8_t pit_port_in(uint16_t port);
void pit_port_out(uint16_t port, uint8_t v);
uint8_t pic_port_in(uint16_t port);
void pic_port_out(uint16_t port, uint8_t v);
void bios_tick(void);
/* holds the guest thread still (any thread) while any of these holds */
enum {
    RT_PAUSE_BACKGROUND = 1,    /* a phone app off the screen */
    RT_PAUSE_UPRIGHT = 2,       /* a tablet held upright */
};
void rt_pause(int why, bool on);
extern volatile int in_isr;

/* platform_sdl.c (main thread side) */
typedef struct {
    int width, height;
    uint32_t *pixels;           /* ARGB8888 */
} Frame;
void platform_init(void);
void platform_run(void);        /* main thread loop, returns on quit */
void platform_submit_frame(const uint8_t *indexed, int w, int h, int pitch, const uint32_t *pal);
/* How many submitted pictures the presenting side has taken so far, and the
 * display's refresh rate (0 before the first present or when unknown) */
int platform_frames_taken(void);
int platform_display_hz(void);
/* video.c: the shift of video_frame_shift for the next submitted picture,
 * with a mask of w * h bytes, 1 where the screen shows the map (NULL for
 * no shift) */
void platform_frame_shift(int x, int y, int w, int h, float dx, float dy, const uint8_t *mask);
/* video.c: high-resolution map layer composited behind the UI texture.
 * Call platform_map_begin() on the guest thread to obtain the staging
 * ARGB8888 buffer when map pixels changed, fill it, then pass pixels_dirty =
 * true to platform_frame_map(). Passing pixels_dirty = false reuses the
 * previously uploaded map texture while updating the crop rect and alpha
 * mask. alpha_mask has w * h bytes (1 where UI is transparent and map shows,
 * 0 where UI is opaque). Passing NULL turns the layer off. */
typedef struct {
    int x, y, w, h;
    int map_w, map_h;
    float src_x, src_y, src_w, src_h;
    bool pixels_dirty;
    const uint8_t *alpha_mask;
} PlatformMapLayer;
uint32_t *platform_map_begin(int map_w, int map_h);
void platform_frame_map(const PlatformMapLayer *layer);
/* Draws the high-resolution map behind the UI texture; same transform as
 * platform_draw_map_layer. */
void platform_draw_map_bg(float ox, float oy, float kx, float ky);
/* Draws the map's pixels of the picture on screen moved by the shift, over
 * it; ox, oy, kx, ky place the game's pixels on the output (the desktop's
 * logical presentation: 0, 0, 1, 1; hud.c on a phone) */
void platform_draw_map_layer(float ox, float oy, float kx, float ky);
/* video.c: whether shifting the map by fractions shows: a game pixel covers
 * more than one and a half of the display's */
bool platform_shift_useful(void);
/* Waits up to ms for the picture after `before` (a platform_frames_taken
 * value) to be taken; true once it is */
bool platform_wait_taken(int before, int ms);

/* framestats.c: frame times; video.c reports game frames, the presenting
 * side its presents, and stats_draw puts the numbers in the window */
extern bool opt_fps;
void stats_game_frame(uint64_t work_us, uint64_t convert_us);
void stats_present(uint64_t upload_us, bool new_frame, int refresh_hz);
void stats_headless_tick(void);
struct SDL_Renderer;
void stats_draw(struct SDL_Renderer *r);
void platform_set_title(const char *t);
void platform_set_fullscreen(bool on);  /* any thread; remembered in settings.ini */
void platform_set_smooth(bool on);      /* same, linear instead of pixel art scaling */
/* Live window/display geometry in physical pixels (0 when unknown, e.g.
 * headless without S2R_DESKTOP). Output is the current window render target
 * (or display in fullscreen), and display is the monitor the window sits on. */
void platform_output_size(int *w, int *h);
void platform_display_size(int *w, int *h);
/* Expected UI content scale for the window's current display in percent
 * (e.g. 200 on a 2x Retina display, 100 on a standard 1x monitor). */
int platform_display_scale_pct(void);
/* Directory of the ReSettlered II program, ending in a slash; data that comes
 * with it (maps/) lives there */
const char *platform_base_dir(void);
/* runtime/android.c: on Android the app's internal storage, holding the
 * files the APK brought along, and nativeLibraryDir with bundled tools */
const char *android_base_dir(void);
const char *android_lib_dir(void);
/* for each new window: landscape and over the system bars */
void android_window_flags(uint64_t *flags);
/* a tablet held upright, which Android does not turn for the app */
bool android_upright(void);
/* the launcher's folder dialog, which SDL lacks on Android: the folder
 * comes copied into the app's cache, to the callback of SDL's dialogs */
typedef void (*android_pick_cb)(void *data, const char *const *files, int filter);
void android_pick_folder(android_pick_cb answer, void *data);
/* url into the file path, by Android's HTTPS (the update check; an app has
 * no curl); NULL when that worked, else what went wrong, in a buffer that
 * stays until the next call */
const char *android_fetch(const char *url, const char *path, const char *accept);
/* the window icon, also for the launcher window */
struct SDL_Window;
void platform_set_icon(struct SDL_Window *w);
/* runtime/touch.c: finger events in the game's pixels, and a call every
 * frame for the finger that is held */
union SDL_Event;
void touch_event(const union SDL_Event *e);
void touch_poll(void);
/* runtime/hud.c, the phone's Speed and Pause buttons over the game:
 * drawing them with the game's picture, and the finger events, which it
 * takes (true) or turns into game pixels */
struct SDL_Renderer;
struct SDL_Texture;
void hud_init(struct SDL_Window *w, struct SDL_Renderer *r);
void hud_present(struct SDL_Texture *tex, int fw, int fh);
bool hud_event(union SDL_Event *e);
/* instead of the launcher's page or the game, between ui.c's begin and end */
void hud_turn_hint(void);

/* runtime/overlay.c: live in-game ReSettlered II options overlay */
enum {
    PLATFORM_CHANGE_UI_SCALE    = 1u << 0,
    PLATFORM_CHANGE_DYNAMIC_RES = 1u << 1,
    PLATFORM_CHANGE_SPEED       = 1u << 2,
    PLATFORM_CHANGE_DISCORD     = 1u << 3,
};
void platform_open_options(void);
void platform_set_language(int german);      /* language.c: the game's own language */
void platform_notify_change(uint32_t bits);
uint32_t platform_take_changes(void);
void overlay_init(struct SDL_Window *w, struct SDL_Renderer *r);
void overlay_set_panel_tile(const uint32_t *argb, int w, int h);
bool overlay_is_open(void);
void overlay_toggle(void);
void overlay_close(void);
bool overlay_event(union SDL_Event *e);
void overlay_draw(bool standalone);

/* input events produced by the platform thread for the guest thread */
void input_push_key(int scancode, bool down);
void input_push_mouse(int x, int y, int buttons);
void input_push_mouse_rel(int dx, int dy, int buttons);
int input_game_pointer(int *x, int *y);
/* Where the host pointer is, in the game's screen pixels. The game holds
 * its own pointer still while the right button is down, so a grab of the
 * map follows this one. While the right button captures the pointer it
 * moves by the relative motion and may lie past the screen edge. */
int input_host_pointer(int *x, int *y);
/* Mouse wheel steps since the last call, positive away from the player */
bool input_key_held(int scancode);
int input_mouse_buttons(void);
/* Right-drag grabs the map (patches/s2/camera.c) instead of the game's own
 * camera scrolling: the setting drag_board, which follows the way of
 * playing chosen in the launcher until it is set itself */
bool input_drag_board(void);
void input_push_wheel(int steps);
int input_take_wheel(void);
/* Percentage applied to right-drag map scrolling, for zoom */
extern RT_DATA int input_drag_percent;
extern int opt_scroll_speed;   /* 0 if unknown for this version */

#endif
