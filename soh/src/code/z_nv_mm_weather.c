/*
 * Nightmareverse: MM's weather in Termina (mm/README.md "MM's weather").
 *
 * MM's second day rains: from 7:00 to 17:30 on day 2 (MM's En_Test4, EnTest4_UpdateWeatherClear and
 * _UpdateWeatherRainy) wherever the room lets the storm in (MM's envCtx.stormState, from its room
 * behaviour: mm_scene.py's storm_rooms), with lightning, and the storm's sounds on the ambience
 * (MM's Environment_PlayStormNatureAmbience). At 17:30 the lightning's last strike, the rain thinning
 * out (MM: its PRECIP_RAIN_MAX down by one every 4 frames, the storm's sounds stopped at 8).
 *
 * Here OoT's own: its rain (envCtx.unk_EE[0] the drops wanted, [1] those drawn, stepping toward it as
 * MM's PRECIP_RAIN_CUR does), its lightning (lightningMode, OoT's Environment_UpdateLightningStrike
 * as MM's). The gray light and cloudy sky are MM's own for the day (z_nv_mm_sky.c: the second day's
 * light settings and sky config; MM's rain offsets, func_800F6CEC, only touch light config 1, which
 * its days don't use). The storm's sounds are MM's
 * (z_nv_mm_audio.c), the thunder sent as each strike's flash peaks, as MM's.
 */
#include "global.h"
#include <stdio.h>
#include <stdlib.h>

#define MM_RAIN_MAX 60
#define MM_TIME_7_00 0x4AAA  // CLOCK_TIME(7, 0)
#define MM_TIME_17_30 0xBAAA // CLOCK_TIME(17, 30)

static s32 sRaining;    // MM's gWeatherMode RAIN: kept from scene to scene, as MM's
static s32 sRainMax;    // MM's PRECIP_RAIN_MAX (OoT's unk_EE[0])
static s32 sStormSound; // the storm's sounds on
static PlayState* sPlay;
static s16 sScene = -1;
static u8 sPrevStrike;

static void NvMmWeather_Log(const char* what) {
    if (getenv("NV_LOG") != NULL) {
        printf("NVMM weather: %s\n", what);
        fflush(stdout);
    }
}

static void NvMmWeather_Storm(s32 on) {
    void NvMmAudio_SetStorm(s32 on);

    sStormSound = on;
    NvMmAudio_SetStorm(on);
}

/** Each frame in Termina (z_nv_mm.c). */
void NvMmWeather_Update(PlayState* play) {
    s32 NvMmClock_Day(void);
    u16 NvMmClock_Time(void);
    u32 NvMmAudio_StormRooms(void);
    void NvMmAudio_Thunder(void);
    s32 day = NvMmClock_Day();
    u16 t = NvMmClock_Time();
    s32 room = play->roomCtx.curRoom.num;
    s32 storm = (room >= 0) && (room < 32) && (NvMmAudio_StormRooms() & (1u << room));
    s32 window = (day == 2) && (t >= MM_TIME_7_00) && (t < MM_TIME_17_30);

    if ((sPlay != play) || (sScene != play->sceneNum)) {
        // a new scene (MM's Environment_Init): the rain kept on where it's still the day's, at once
        sPlay = play;
        sScene = play->sceneNum;
        sPrevStrike = gLightningStrike.state;
        if (sRaining && window) {
            sRainMax = MM_RAIN_MAX;
            play->envCtx.unk_EE[1] = storm ? MM_RAIN_MAX : 0;
        } else {
            sRaining = false;
            sRainMax = 0;
        }
        sStormSound = -1; // (set below)
    }

    if (!sRaining) {
        if (window && storm) { // MM's EnTest4_UpdateWeatherClear
            sRaining = true;
            sRainMax = MM_RAIN_MAX;
            play->envCtx.lightningMode = LIGHTNING_MODE_ON;
            NvMmWeather_Log("rain");
        } else if ((sRainMax != 0) && ((play->state.frames % 4) == 0)) {
            sRainMax--;
        }
    } else if (!window) { // MM's EnTest4_UpdateWeatherRainy: the rain ends
        sRaining = false;
        play->envCtx.lightningMode = LIGHTNING_MODE_LAST;
        NvMmWeather_Log("the rain ends");
    }

    // the drops (OoT's: unk_EE[1] steps toward unk_EE[0] by 2 every 8 frames) where the storm reaches
    play->envCtx.unk_EE[0] = storm ? sRainMax : 0;
    if (!storm) {
        play->envCtx.unk_EE[1] = 0;
        if (play->envCtx.lightningMode == LIGHTNING_MODE_ON) {
            play->envCtx.lightningMode = LIGHTNING_MODE_OFF;
        }
    } else if (sRaining && (play->envCtx.lightningMode == LIGHTNING_MODE_OFF)) {
        play->envCtx.lightningMode = LIGHTNING_MODE_ON;
    }

    // the storm's sounds (MM: on with the rain, off once its drops are down to 8)
    {
        s32 sound = storm && (sRainMax > 8);

        if (sound != sStormSound) {
            NvMmWeather_Storm(sound);
        }
    }

    // the thunder as each strike's flash peaks (OoT's sends it to its own ambience: not ours)
    if ((gLightningStrike.state == LIGHTNING_STRIKE_END) && (sPrevStrike != LIGHTNING_STRIKE_END)) {
        NvMmAudio_Thunder();
    }
    sPrevStrike = gLightningStrike.state;
}

/** MM's func_800FE9B4: whether it's pouring here (a planted bean is watered by it: z_nv_mm_bean.c). */
s32 NvMmWeather_IsRaining(PlayState* play) {
    return (play->envCtx.unk_EE[0] == 60) && (play->envCtx.unk_EE[1] >= 32); // (MM: precipitation max 60, now 32+)
}
