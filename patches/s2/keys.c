/* The game window's key handler, shared by speed.c and camera.c.
 *
 * 0x443ffc gets EAX the game window and EDX the key event, with the key
 * code at +0xa: set 1 scancodes, bit 7 set when the key is let go, the
 * arrow keys as 0x66 (up), 0x68 (left), 0x69 (right) and 0x6b (down). It
 * always returns 0, after handing the window's queue to 0x486f40. */
#include <string.h>

#include "features.h"

static void init(void)
{
    /* Share the game's status action without changing the key event seen by text fields. */
    uint32_t status_s = GAME_KEY_TABLE + 4 * (0x1f - 2);
    uint32_t status_x = GAME_KEY_TABLE + 4 * (0x2d - 2);
    WD(status_x, RD(status_s));
}

MOD("keys", init);

MOD_REPLACE(FN_GAME_KEY)
{
    uint32_t game = EAX;
    int key = RB(EDX + 0xa);
    CPU saved = cpu;
    bool swallow = camera_key(game, key);
    cpu = saved;
    if (swallow) {
        EAX = game;
        MOD_CALL(FN_WINDOW_QUEUE);
        EAX = 0;
        MOD_RETURN(0);
    }
    int before = speed_get();
    MOD_ORIGINAL(FN_GAME_KEY);
    speed_after_key(key, before);
}

MOD_REPLACE(FN_FILE_READ)
{
    uint32_t buffer = EDX, size = EBX;
    const char *path = (const char *)(MEM + EAX + 7);
    bool key_help = RD(ESP) == RET_HELP_READ &&
                    (!strcmp(path, "DATA\\TXT2\\KEYS.GER") ||
                     !strcmp(path, "DATA\\TXT2\\KEYS.ENG"));
    MOD_ORIGINAL(FN_FILE_READ);
    if (!key_help || EAX > size)
        return;

    /* Change the label in the help window's copy of the file. */
    static const char prefix[] = "\nS:..........";
    size_t len = sizeof prefix - 1;
    char *text = (char *)(MEM + buffer);
    for (size_t i = 0; i + len <= EAX; i++) {
        if (memcmp(text + i, prefix, len) == 0) {
            text[i + 1] = 'X';
            break;
        }
    }
}
