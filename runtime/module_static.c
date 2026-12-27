/* module.h for the build with make: gen/ is linked into the program. */
#include <stdio.h>

#include "module.h"
#include "rt.h"

void module_init(int argc, char **argv)
{
    (void)argc;
    (void)argv;
}

const char *module_game_dir(void)
{
    return ".";
}

int module_install(const char *from_dir, struct Progress *progress, char *err, size_t errsz)
{
    (void)from_dir;
    (void)progress;
    snprintf(err, errsz, "--install is for the launcher build (make tcc), which translates "
             "the game itself");
    return LAUNCH_COPY_FAILED;
}

int launcher_prepare(const char *game, const char *ds, const char *soundfont, bool get_soundfont)
{
    (void)game;
    (void)ds;
    (void)soundfont;
    (void)get_soundfont;
    fprintf(stderr, "--prepare is for the launcher build (make tcc)\n");
    return 1;
}

/* the build with make has no launcher window and plays a game directory */
int launcher_run(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    return -1;
}

const char *launcher_gen_dir(void)
{
    return NULL;
}

const GameModule *module_load(const char *gen_dir)
{
    (void)gen_dir;
    return &game_module;
}
