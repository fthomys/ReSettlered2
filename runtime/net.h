/* Downloads and background processes of the launcher (net.c) */
#ifndef S2R_NET_H
#define S2R_NET_H

#include <stdbool.h>
#include <stddef.h>

/* Fetches url into out with the system's curl (Android: Java's HTTPS),
 * waiting for it; false with the reason in err. accept: the Accept
 * header's value. */
bool net_fetch(const char *url, const char *out, const char *accept, char *err, size_t errsz);

/* Runs a program in the background, so Windows opens no console window
 * for it, and waits for it unless it should run on after this program
 * quits; false when it could not start. */
bool net_spawn(const char *const *args, bool wait);

#endif
