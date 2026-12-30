#pragma once
#include <cstdio>
#include <ctime>
#ifdef __WIIU__
#include <coreinit/time.h>
#endif

// Append-only timestamped boot log. On Wii U, clock() is unusable (it returns
// a saturated/constant value), so use the console monotonic wall clock.
// The log file is truncated exactly once, by main() at startup, before any
// other initialization runs -- so the first line after a hang always shows
// precisely how far this run got.
static inline long bootLogMs() {
#ifdef __WIIU__
    return (long)OSTicksToMilliseconds(OSGetTime());
#else
    return (long)((clock() * 1000) / CLOCKS_PER_SEC);
#endif
}

static inline void bootLogLine(const char* tag, const char* msg) {
    long ms = bootLogMs();
    FILE* f = fopen("fs:/vol/external01/wiiu/apps/loaderthemes_boot.log", "a");
    if (!f) f = fopen("sd:/wiiu/apps/loaderthemes_boot.log", "a");
    if (f) {
        fprintf(f, "[%ldms][%s] %s\n", ms, tag, msg);
        fflush(f);
        fclose(f);
    }
}

static inline void bootLogTruncate(const char* tag, const char* msg) {
    long ms = bootLogMs();
    FILE* f = fopen("fs:/vol/external01/wiiu/apps/loaderthemes_boot.log", "w");
    if (!f) f = fopen("sd:/wiiu/apps/loaderthemes_boot.log", "w");
    if (f) {
        fprintf(f, "[%ldms][%s] %s\n", ms, tag, msg);
        fflush(f);
        fclose(f);
    }
}
