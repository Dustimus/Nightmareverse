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
 * as MM's), and MM's darker light through OoT's light adjustments. The cloudy sky is MM's own sky
 * config for the day (z_nv_mm_sky.c: Clock Town's second day is cloudy all day). The storm's sounds are MM's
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
static s32 sDarkened; // the rain's light adjustments are set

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

    // the light: MM darkens it while it rains (func_800F6CEC: ambient -50/-100/-100, the lights -100,
    // the fog to (30, 30, 45)), here through OoT's light adjustments, as strong as the rain is; left to
    // a lightning strike's flash while it lasts (OoT's adds to and clears them)
    if (gLightningStrike.state == LIGHTNING_STRIKE_WAIT) {
        f32 k = (storm && (sRainMax > 0)) ? (sRainMax / (f32)MM_RAIN_MAX) : 0.0f;
        EnvironmentContext* env = &play->envCtx;
        s32 i;

        if ((k > 0.0f) || sDarkened) {
            env->adjAmbientColor[0] = -50 * k;
            env->adjAmbientColor[1] = env->adjAmbientColor[2] = -100 * k;
            env->adjLight1Color[0] = env->adjLight1Color[1] = env->adjLight1Color[2] = -100 * k;
            for (i = 0; i < 3; i++) {
                env->adjFogColor[i] = ((i == 2 ? 45 : 30) - env->lightSettings.fogColor[i]) * k;
            }
            sDarkened = (k > 0.0f);
        }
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
