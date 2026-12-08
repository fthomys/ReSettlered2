/* The recompiled game as the runtime sees it. The recompiler writes it
 * as game_module into gen/image.c. The build with make links gen/ in
 * (module_static.c); the launcher compiles gen/ with TinyCC when it
 * starts (module_tcc.c). */
#ifndef S2R_MODULE_H
#define S2R_MODULE_H

#include "image.h"
#include "rm.h"

typedef struct GameModule {
    const char *sha256;
    uint64_t exe_fnv;               /* FNV-1a 64 of the S2.EXE file */
    uint32_t entry, esp;
    const ImageObject *objects;
    unsigned object_count;
    const uint8_t *data;            /* NULL: module_load() reads image.bin */
    uint32_t mouse_xy;              /* 0 when unknown for this version */
    /* What the game writes and the runtime keeps in the player's data
     * folder (config "user_data", userdata.c): the folder's name for this
     * version, the game's save directory and where a new one is filled
     * from, and single files; the files the game cannot start without,
     * as name, content, name, content, ... (save_defaults). Empty strings
     * and lists when not configured. */
    const char *user_dir, *save_dir;
    const char *const *save_from, *const *user_files, *const *save_defaults;
    const GuestFunc *funcs;
    unsigned func_count;
    const RmDriver *const *drivers;
    unsigned driver_count;
    /* The return addresses of the calls to the game's setjmp, where its
     * longjmp lands (config "setjmp", rt_ret_mismatch) */
    const uint32_t *resume;
    unsigned resume_count;
} GameModule;

extern const GameModule game_module;
extern const GameModule *game;

/* First thing in main. The launcher build remembers how it was started,
 * and when it was started as its own translator (--translate GAME_DIR
 * OUT_DIR) it recompiles that S2.EXE and exits instead of returning. */
void module_init(int argc, char **argv);

/* Where the game is when no -g names it and the launcher window does not
 * open (headless, or --gen alone). The launcher build plays its copy in
 * the data folder (game/, made by module_install) and is fatal without
 * one; the build with make plays the current directory. */
const char *module_game_dir(void);

/* The launcher build checks that from_dir holds a supported S2.EXE and
 * copies what the game reads into game/ in the data folder (install.c),
 * reporting to progress unless it is NULL (launcher.h). Returns 0, or
 * LAUNCH_* (rt.h) with the reason in err. */
struct Progress;
int module_install(const char *from_dir, struct Progress *progress, char *err, size_t errsz);

/* The game module: linked in, or compiled from the generated sources in
 * gen_dir. Without gen_dir the launcher build translates the S2.EXE in
 * game_dir into the data folder first. Fatal on failure. */
const GameModule *module_load(const char *gen_dir);

#endif
