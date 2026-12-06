#ifndef Z_NV_LOG_H
#define Z_NV_LOG_H
/*
 * Nightmareverse: the mod's debug lines (z_nv_log.c). Included after <stdio.h> by the files that
 * print them, it routes their printf through NvLog_Printf, which prints as before (the headless
 * runs' logs are stdout) and also keeps the last of them in memory, so a spot marked in play
 * (hold L, D-pad down: z_nv_dev.c) carries what had just happened even without a console.
 */
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

int NvLog_Printf(const char* fmt, ...);
/** The lines kept, oldest first, into f. */
void NvLog_Dump(FILE* f);

#ifdef __cplusplus
}
#endif

#define printf NvLog_Printf

#endif
