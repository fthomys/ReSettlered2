/* Operating system services the runtime needs. host_posix.c implements
 * them for Linux and macOS; a Windows port only has to provide this file's
 * functions again (VirtualAlloc, CreateThread, a vectored exception
 * handler). */
#ifndef S2R_HOST_H
#define S2R_HOST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Reserve 4 GiB + 64 KiB of address space at MEMBASE, inaccessible. */
bool host_reserve(void *base, uint64_t size);
/* Make [p, p+size) readable and writable. */
bool host_commit(void *p, uint64_t size);
/* Run fn on a new thread with the given stack size. */
bool host_thread(void *(*fn)(void *), uint64_t stack_size);
/* Report faults inside the guest range with the guest address. */
void host_fault_handler(void (*report)(uint64_t host_addr, int sig));
uint64_t host_time_us(void);
#ifdef _WIN32
/* Lets the process with this id bring its window to the front. Windows
 * allows that only to what the program in front started, and the game is
 * started by a program without a window (--play). */
void host_pass_focus(unsigned pid);
#endif
void host_sleep_us(uint64_t us);
/* Sleep until an absolute host_time_us() deadline. */
void host_sleep_until_us(uint64_t deadline);

#ifdef _WIN32
/* Runs a console program to its end without a console window, dir_first (or NULL) ahead of
 * PATH; standard output and error together in *out (free()), false with the error in *code. */
bool host_run_hidden(const char *const *args, const char *dir_first, char **out, size_t *n, int *code);
#endif

#endif
