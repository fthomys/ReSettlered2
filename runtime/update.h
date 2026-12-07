/* Updates of the launcher program from GitHub (update.c). */
#ifndef UPDATE_H
#define UPDATE_H

#include <stdbool.h>
#include <stddef.h>

/* settings.ini "update_channel" */
enum { UPDATE_OFF, UPDATE_STABLE, UPDATE_NIGHTLY };
#define UPDATE_DEFAULT UPDATE_STABLE

typedef enum {
    UPD_IDLE,
    UPD_CHECKING,
    UPD_CURRENT,                /* nothing newer on the channel */
    UPD_AVAILABLE,
    UPD_DOWNLOADING,
    UPD_INSTALLING,
    UPD_RESTART,                /* the new version starts: quit now */
    UPD_FAILED,
} UpdateState;

/* This program can replace itself: the Windows installer put it there, it
 * runs as an AppImage, or it is a macOS app. A program built from the
 * source is updated with git instead. */
bool update_possible(void);
/* Looks on GitHub on a thread of its own; data_dir takes the download. */
void update_check(int channel, const char *data_dir);
/* What the last step came to; the thread's result is taken here, so call
 * it once a frame. */
UpdateState update_state(void);
const char *update_version(void);   /* the version on offer */
const char *update_error(void);     /* after UPD_FAILED */
float update_progress(void);        /* of the download, 0 to 1, or -1 */
/* Downloads the version on offer and installs it; ends in UPD_RESTART or
 * UPD_FAILED. */
void update_start(void);

/* Fetches url into out with the system's curl (Android: Java's HTTPS),
 * waiting for it; false with the reason in err. accept: the Accept
 * header's value. */
bool net_fetch(const char *url, const char *out, const char *accept, char *err, size_t errsz);

#endif
