#pragma once
#include <cstdio>
#include <ctime>

// Append-only timestamped boot log (ms since process start via clock()).
// The log file is truncated exactly once, by main() at startup, before any
// other initialization runs -- so the first line after a hang always shows
// precisely how far this run got.
static inline void bootLogLine(const char* tag, const char* msg) {
    long ms = (long)((clock() * 1000) / CLOCKS_PER_SEC);
    FILE* f = fopen("fs:/vol/external01/wiiu/apps/loaderthemes_boot.log", "a");
    if (!f) f = fopen("sd:/wiiu/apps/loaderthemes_boot.log", "a");
    if (f) {
        fprintf(f, "[%ldms][%s] %s\n", ms, tag, msg);
        fflush(f);
        fclose(f);
    }
}

static inline void bootLogTruncate(const char* tag, const char* msg) {
    long ms = (long)((clock() * 1000) / CLOCKS_PER_SEC);
    FILE* f = fopen("fs:/vol/external01/wiiu/apps/loaderthemes_boot.log", "w");
    if (!f) f = fopen("sd:/wiiu/apps/loaderthemes_boot.log", "w");
    if (f) {
        fprintf(f, "[%ldms][%s] %s\n", ms, tag, msg);
        fflush(f);
        fclose(f);
    }
}
