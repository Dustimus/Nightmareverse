/*
 * Nightmareverse: the mod's debug lines, printed as ever and the last NV_LOG_KEEP bytes of them
 * kept in a ring (z_nv_log.h). The spot marker (z_nv_dev.c) writes the ring out with each spot.
 */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#define NV_LOG_KEEP (64 * 1024)

static char sNvLogRing[NV_LOG_KEEP];
static size_t sNvLogAt;    // where the next byte goes
static int sNvLogWrapped; // the ring has gone round: the oldest bytes start at sNvLogAt

static void NvLog_Keep(const char* s, size_t n) {
    while (n > 0) {
        size_t room = NV_LOG_KEEP - sNvLogAt;
        size_t k = (n < room) ? n : room;

        memcpy(sNvLogRing + sNvLogAt, s, k);
        sNvLogAt += k;
        s += k;
        n -= k;
        if (sNvLogAt == NV_LOG_KEEP) {
            sNvLogAt = 0;
            sNvLogWrapped = 1;
        }
    }
}

int NvLog_Printf(const char* fmt, ...) {
    char line[1024];
    va_list ap;
    int n;

    va_start(ap, fmt);
    n = vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    if (n < 0) {
        return n;
    }
    if (n >= (int)sizeof(line)) { // (cut long ones; the console gets the same)
        n = (int)sizeof(line) - 1;
    }
    fputs(line, stdout);
    NvLog_Keep(line, (size_t)n);
    return n;
}

void NvLog_Dump(FILE* f) {
    size_t start = 0;

    if (sNvLogWrapped) { // (from the first whole line after the oldest byte)
        const char* nl = memchr(sNvLogRing + sNvLogAt, '\n', NV_LOG_KEEP - sNvLogAt);

        if (nl != NULL) {
            fwrite(nl + 1, 1, (size_t)(sNvLogRing + NV_LOG_KEEP - (nl + 1)), f);
        }
    }
    fwrite(sNvLogRing + start, 1, sNvLogAt, f);
}
