/* What the main menu shows about this build (patches/s2/name.c) */
#include "rt.h"
#include "version.h"

const char rt_revision[] = RESETTLERED_REV;
const char rt_version[] = RESETTLERED_SHOWN;
const long long rt_revision_time = RESETTLERED_TIME;

#if defined(_WIN32)
const char rt_platform[] = "Windows";
#elif defined(__APPLE__)
const char rt_platform[] = "macOS";
#elif defined(__ANDROID__)
const char rt_platform[] = "Android";
#elif defined(__linux__)
const char rt_platform[] = "Linux";
#else
const char rt_platform[] = "Unix";
#endif

#if defined(__x86_64__) || defined(_M_X64)
const char rt_arch[] = "x86-64";
#elif defined(__aarch64__) || defined(_M_ARM64)
const char rt_arch[] = "ARM64";
#elif defined(__i386__) || defined(_M_IX86)
const char rt_arch[] = "x86";
#elif defined(__riscv)
const char rt_arch[] = "RISC-V";
#else
const char rt_arch[] = "unknown CPU";
#endif
