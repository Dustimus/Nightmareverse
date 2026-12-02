/*
 * Nightmareverse: MM's sky in Termina (mm/README.md "MM's sky").
 *
 * MM's normal sky (z_vr_box.c, z_vr_box_draw.c, z_kankyo.c's Environment_UpdateSkybox) has two sets of
 * five faces, clear (d2_fine_static) and cloudy (d2_cloud_static), on one 256-color palette
 * (d2_fine_pal_static), blended between and tinted by a primitive and environment color pair that
 * follow the hour: per sky config, nine spans of the day, each giving the two faces' sets, the two
 * color pairs and the blend (MM's sTimeBasedSkyboxConfigs, sSkyboxPrimColors, sSkyboxEnvColors). The
 * scene's config (its sky command's) is turned into the day's by MM's Environment_Init: Clock Town's
 * 10 is 25, 26 and 27 for the three days, the second day's cloudy all day.
 *
 * OoT's normal sky has the same box and faces (its func_800AE2C0 builds them as MM's
 * Skybox_CalculateFace128): here, in Termina, the faces are given MM's textures and palette
 * (mm_sky.py), OoT's time table left aside for MM's (Environment_UpdateSkybox, one hook), and the
 * draw given MM's combiner and colors (SkyboxDraw_Draw, one hook).
 */
#include "global.h"
#include "soh/ResourceManagerHelpers.h"
#include <libultraship/bridge/resourcebridge.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int16_t OTRGetRectDimensionFromRightEdge(float v);

#define SKY_TEX(name) "__OTR__mm/textures/sky/" name

typedef struct {
    u16 startTime;
    u16 endTime;
    u8 skybox1Index; // 0 the clear faces, 1 the cloudy
    u8 skybox2Index;
    u8 color1Index;
    u8 color2Index;
} NvMmSkyEntry;

static const NvMmSkyEntry sMmSkyConfigs[28][9] = {
    { // 0
        { 0x0000, 0x2AAA, 0, 0, 3, 3 },
        { 0x2AAA, 0x3555, 0, 1, 3, 4 },
        { 0x3555, 0x4000, 1, 1, 4, 4 },
        { 0x4000, 0x5555, 0, 0, 0, 1 },
        { 0x5555, 0xAAAA, 0, 0, 1, 1 },
        { 0xAAAA, 0xB555, 0, 0, 1, 2 },
        { 0xB555, 0xC000, 0, 0, 2, 2 },
        { 0xC000, 0xCAAA, 0, 0, 2, 3 },
        { 0xCAAA, 0xFFFF, 0, 0, 3, 3 },
    },
    { // 1
        { 0x0000, 0x2AAA, 1, 1, 7, 7 },
        { 0x2AAA, 0x3555, 1, 1, 7, 8 },
        { 0x3555, 0x4000, 1, 1, 8, 8 },
        { 0x4000, 0x5555, 1, 0, 4, 5 },
        { 0x5555, 0xAAAA, 0, 0, 5, 5 },
        { 0xAAAA, 0xB555, 0, 1, 5, 6 },
        { 0xB555, 0xC000, 1, 1, 6, 6 },
        { 0xC000, 0xCAAA, 1, 1, 6, 7 },
        { 0xCAAA, 0xFFFF, 1, 1, 7, 7 },
    },
    { // 2
        { 0x0000, 0x2AAA, 0, 0, 11, 11 },
        { 0x2AAA, 0x3555, 0, 1, 11, 52 },
        { 0x3555, 0x4000, 1, 1, 52, 52 },
        { 0x4000, 0x5555, 1, 1, 8, 9 },
        { 0x5555, 0xAAAA, 1, 1, 9, 9 },
        { 0xAAAA, 0xB555, 1, 0, 9, 10 },
        { 0xB555, 0xC000, 0, 0, 10, 10 },
        { 0xC000, 0xCAAA, 0, 0, 10, 11 },
        { 0xCAAA, 0xFFFF, 0, 0, 11, 11 },
    },
    { // 3
        { 0x0000, 0x2AAA, 0, 0, 15, 15 },
        { 0x2AAA, 0x3555, 0, 1, 15, 16 },
        { 0x3555, 0x4000, 1, 1, 16, 16 },
        { 0x4000, 0x5555, 0, 0, 12, 13 },
        { 0x5555, 0xAAAA, 0, 0, 13, 13 },
        { 0xAAAA, 0xB555, 0, 0, 13, 14 },
        { 0xB555, 0xC000, 0, 0, 14, 14 },
        { 0xC000, 0xCAAA, 0, 0, 14, 15 },
        { 0xCAAA, 0xFFFF, 0, 0, 15, 15 },
    },
    { // 4
        { 0x0000, 0x2AAA, 0, 0, 19, 19 },
        { 0x2AAA, 0x3555, 0, 1, 19, 20 },
        { 0x3555, 0x4000, 1, 1, 20, 20 },
        { 0x4000, 0x5555, 1, 0, 16, 17 },
        { 0x5555, 0xAAAA, 0, 0, 17, 17 },
        { 0xAAAA, 0xB555, 0, 1, 17, 18 },
        { 0xB555, 0xC000, 1, 1, 18, 18 },
        { 0xC000, 0xCAAA, 1, 0, 18, 19 },
        { 0xCAAA, 0xFFFF, 0, 0, 19, 19 },
    },
    { // 5
        { 0x0000, 0x2AAA, 0, 0, 23, 23 },
        { 0x2AAA, 0x3555, 0, 1, 23, 52 },
        { 0x3555, 0x4000, 1, 1, 52, 52 },
        { 0x4000, 0x5555, 1, 1, 20, 21 },
        { 0x5555, 0xAAAA, 1, 1, 21, 21 },
        { 0xAAAA, 0xB555, 1, 0, 21, 22 },
        { 0xB555, 0xC000, 0, 0, 22, 22 },
        { 0xC000, 0xCAAA, 0, 0, 22, 23 },
        { 0xCAAA, 0xFFFF, 0, 0, 23, 23 },
    },
    { // 6
        { 0x0000, 0x2AAA, 0, 0, 27, 27 },
        { 0x2AAA, 0x3555, 0, 1, 27, 28 },
        { 0x3555, 0x4000, 1, 1, 28, 28 },
        { 0x4000, 0x5555, 0, 0, 24, 25 },
        { 0x5555, 0xAAAA, 0, 0, 25, 25 },
        { 0xAAAA, 0xB555, 0, 0, 25, 26 },
        { 0xB555, 0xC000, 0, 0, 26, 26 },
        { 0xC000, 0xCAAA, 0, 0, 26, 27 },
        { 0xCAAA, 0xFFFF, 0, 0, 27, 27 },
    },
    { // 7
        { 0x0000, 0x2AAA, 0, 0, 31, 31 },
        { 0x2AAA, 0x3555, 0, 1, 31, 32 },
        { 0x3555, 0x4000, 1, 1, 32, 32 },
        { 0x4000, 0x5555, 1, 0, 28, 29 },
        { 0x5555, 0xAAAA, 0, 0, 29, 29 },
        { 0xAAAA, 0xB555, 0, 1, 29, 30 },
        { 0xB555, 0xC000, 1, 1, 30, 30 },
        { 0xC000, 0xCAAA, 1, 0, 30, 31 },
        { 0xCAAA, 0xFFFF, 0, 0, 31, 31 },
    },
    { // 8
        { 0x0000, 0x2AAA, 0, 0, 35, 35 },
        { 0x2AAA, 0x3555, 0, 1, 35, 52 },
        { 0x3555, 0x4000, 1, 1, 52, 52 },
        { 0x4000, 0x5555, 1, 1, 32, 33 },
        { 0x5555, 0xAAAA, 1, 1, 33, 33 },
        { 0xAAAA, 0xB555, 1, 0, 33, 34 },
        { 0xB555, 0xC000, 0, 0, 34, 34 },
        { 0xC000, 0xCAAA, 0, 0, 34, 35 },
        { 0xCAAA, 0xFFFF, 0, 0, 35, 35 },
    },
    { // 9
        { 0x0000, 0x2AAA, 0, 0, 39, 39 },
        { 0x2AAA, 0x3555, 0, 1, 39, 40 },
        { 0x3555, 0x4000, 1, 1, 40, 40 },
        { 0x4000, 0x5555, 0, 0, 36, 37 },
        { 0x5555, 0xAAAA, 0, 0, 37, 37 },
        { 0xAAAA, 0xB555, 0, 0, 37, 38 },
        { 0xB555, 0xC000, 0, 0, 38, 38 },
        { 0xC000, 0xCAAA, 0, 0, 38, 39 },
        { 0xCAAA, 0xFFFF, 0, 0, 39, 39 },
    },
    { // 10
        { 0x0000, 0x2AAA, 0, 0, 43, 43 },
        { 0x2AAA, 0x3555, 0, 1, 43, 44 },
        { 0x3555, 0x4000, 1, 1, 44, 44 },
        { 0x4000, 0x5555, 1, 0, 40, 41 },
        { 0x5555, 0xAAAA, 0, 0, 41, 41 },
        { 0xAAAA, 0xB555, 0, 1, 41, 42 },
        { 0xB555, 0xC000, 1, 1, 42, 42 },
        { 0xC000, 0xCAAA, 1, 0, 42, 43 },
        { 0xCAAA, 0xFFFF, 0, 0, 43, 43 },
    },
    { // 11
        { 0x0000, 0x2AAA, 0, 0, 47, 47 },
        { 0x2AAA, 0x3555, 0, 1, 47, 52 },
        { 0x3555, 0x4000, 1, 1, 52, 52 },
        { 0x4000, 0x5555, 1, 1, 44, 45 },
        { 0x5555, 0xAAAA, 1, 1, 45, 45 },
        { 0xAAAA, 0xB555, 1, 0, 45, 46 },
        { 0xB555, 0xC000, 0, 0, 46, 46 },
        { 0xC000, 0xCAAA, 0, 0, 46, 47 },
        { 0xCAAA, 0xFFFF, 0, 0, 47, 47 },
    },
    { // 12
        { 0x0000, 0x2AAA, 1, 1, 51, 51 },
        { 0x2AAA, 0x3555, 1, 1, 51, 48 },
        { 0x3555, 0x4000, 1, 1, 48, 49 },
        { 0x4000, 0x5555, 1, 1, 49, 49 },
        { 0x5555, 0xAAAA, 1, 1, 49, 49 },
        { 0xAAAA, 0xB555, 1, 1, 49, 50 },
        { 0xB555, 0xC000, 1, 1, 50, 50 },
        { 0xC000, 0xCAAA, 1, 1, 50, 51 },
        { 0xCAAA, 0xFFFF, 1, 1, 51, 51 },
    },
    { // 13
        { 0x0000, 0x2AAA, 1, 1, 55, 55 },
        { 0x2AAA, 0x3555, 1, 1, 55, 52 },
        { 0x3555, 0x4000, 1, 1, 52, 52 },
        { 0x4000, 0x5555, 1, 1, 52, 53 },
        { 0x5555, 0xAAAA, 1, 1, 53, 53 },
        { 0xAAAA, 0xB555, 1, 1, 53, 54 },
        { 0xB555, 0xC000, 1, 1, 54, 54 },
        { 0xC000, 0xCAAA, 1, 1, 54, 54 },
        { 0xCAAA, 0xFFFF, 1, 1, 55, 55 },
    },
    { // 14
        { 0x0000, 0x2AAA, 1, 1, 59, 59 },
        { 0x2AAA, 0x3555, 1, 1, 59, 56 },
        { 0x3555, 0x4000, 1, 1, 56, 56 },
        { 0x4000, 0x5555, 1, 1, 56, 57 },
        { 0x5555, 0xAAAA, 1, 1, 57, 57 },
        { 0xAAAA, 0xB555, 1, 1, 57, 58 },
        { 0xB555, 0xC000, 1, 1, 58, 58 },
        { 0xC000, 0xCAAA, 1, 1, 58, 58 },
        { 0xCAAA, 0xFFFF, 1, 1, 59, 59 },
    },
    { // 15
        { 0x0000, 0x2AAA, 1, 1, 63, 63 },
        { 0x2AAA, 0x3555, 1, 1, 63, 60 },
        { 0x3555, 0x4000, 1, 1, 60, 60 },
        { 0x4000, 0x5555, 1, 1, 60, 61 },
        { 0x5555, 0xAAAA, 1, 1, 61, 61 },
        { 0xAAAA, 0xB555, 1, 1, 61, 62 },
        { 0xB555, 0xC000, 1, 1, 62, 62 },
        { 0xC000, 0xCAAA, 1, 1, 62, 62 },
        { 0xCAAA, 0xFFFF, 1, 1, 63, 63 },
    },
    { // 16
        { 0x0000, 0x2AAA, 1, 1, 67, 67 },
        { 0x2AAA, 0x3555, 1, 1, 67, 64 },
        { 0x3555, 0x4000, 1, 1, 64, 64 },
        { 0x4000, 0x5555, 1, 1, 64, 65 },
        { 0x5555, 0xAAAA, 1, 1, 65, 65 },
        { 0xAAAA, 0xB555, 1, 1, 65, 66 },
        { 0xB555, 0xC000, 1, 1, 66, 66 },
        { 0xC000, 0xCAAA, 1, 1, 66, 66 },
        { 0xCAAA, 0xFFFF, 1, 1, 67, 67 },
    },
    { // 17
        { 0x0000, 0x2AAA, 0, 0, 1, 1 },
        { 0x2AAA, 0x3555, 0, 0, 1, 1 },
        { 0x3555, 0x4000, 0, 0, 1, 1 },
        { 0x4000, 0x5555, 0, 0, 1, 1 },
        { 0x5555, 0xAAAA, 0, 0, 1, 1 },
        { 0xAAAA, 0xB555, 0, 0, 1, 1 },
        { 0xB555, 0xC000, 0, 0, 1, 1 },
        { 0xC000, 0xCAAA, 0, 0, 1, 1 },
        { 0xCAAA, 0xFFFF, 0, 0, 1, 1 },
    },
    { // 18
        { 0x0000, 0x2AAA, 0, 0, 71, 71 },
        { 0x2AAA, 0x3555, 0, 1, 71, 72 },
        { 0x3555, 0x4000, 1, 1, 72, 72 },
        { 0x4000, 0x5555, 1, 1, 68, 69 },
        { 0x5555, 0xAAAA, 1, 1, 69, 69 },
        { 0xAAAA, 0xB555, 1, 0, 69, 70 },
        { 0xB555, 0xC000, 0, 0, 70, 70 },
        { 0xC000, 0xCAAA, 0, 0, 70, 71 },
        { 0xCAAA, 0xFFFF, 0, 0, 71, 71 },
    },
    { // 19
        { 0x0000, 0x2AAA, 1, 1, 75, 75 },
        { 0x2AAA, 0x3555, 1, 1, 75, 76 },
        { 0x3555, 0x4000, 1, 1, 76, 76 },
        { 0x4000, 0x5555, 1, 1, 72, 73 },
        { 0x5555, 0xAAAA, 1, 1, 73, 73 },
        { 0xAAAA, 0xB555, 1, 1, 73, 74 },
        { 0xB555, 0xC000, 1, 1, 74, 74 },
        { 0xC000, 0xCAAA, 1, 1, 74, 75 },
        { 0xCAAA, 0xFFFF, 1, 1, 75, 75 },
    },
    { // 20
        { 0x0000, 0x2AAA, 0, 0, 79, 79 },
        { 0x2AAA, 0x3555, 0, 1, 79, 52 },
        { 0x3555, 0x4000, 1, 1, 52, 52 },
        { 0x4000, 0x5555, 1, 1, 76, 77 },
        { 0x5555, 0xAAAA, 1, 1, 77, 77 },
        { 0xAAAA, 0xB555, 1, 0, 77, 78 },
        { 0xB555, 0xC000, 0, 0, 78, 78 },
        { 0xC000, 0xCAAA, 0, 0, 78, 79 },
        { 0xCAAA, 0xFFFF, 0, 0, 79, 79 },
    },
    { // 21
        { 0x0000, 0x2AAA, 0, 0, 83, 83 },
        { 0x2AAA, 0x3555, 0, 1, 83, 84 },
        { 0x3555, 0x4000, 1, 1, 84, 84 },
        { 0x4000, 0x5555, 1, 1, 80, 81 },
        { 0x5555, 0xAAAA, 1, 1, 81, 81 },
        { 0xAAAA, 0xB555, 1, 0, 81, 82 },
        { 0xB555, 0xC000, 0, 0, 82, 82 },
        { 0xC000, 0xCAAA, 0, 0, 82, 83 },
        { 0xCAAA, 0xFFFF, 0, 0, 83, 83 },
    },
    { // 22
        { 0x0000, 0x2AAA, 1, 1, 87, 87 },
        { 0x2AAA, 0x3555, 1, 1, 87, 88 },
        { 0x3555, 0x4000, 1, 1, 88, 88 },
        { 0x4000, 0x5555, 1, 1, 84, 85 },
        { 0x5555, 0xAAAA, 1, 1, 85, 85 },
        { 0xAAAA, 0xB555, 1, 1, 85, 86 },
        { 0xB555, 0xC000, 1, 1, 86, 86 },
        { 0xC000, 0xCAAA, 1, 1, 86, 87 },
        { 0xCAAA, 0xFFFF, 1, 1, 87, 87 },
    },
    { // 23
        { 0x0000, 0x2AAA, 0, 0, 91, 91 },
        { 0x2AAA, 0x3555, 0, 1, 91, 52 },
        { 0x3555, 0x4000, 1, 1, 52, 52 },
        { 0x4000, 0x5555, 1, 1, 88, 89 },
        { 0x5555, 0xAAAA, 1, 1, 89, 89 },
        { 0xAAAA, 0xB555, 1, 0, 89, 90 },
        { 0xB555, 0xC000, 0, 0, 90, 90 },
        { 0xC000, 0xCAAA, 0, 0, 90, 91 },
        { 0xCAAA, 0xFFFF, 0, 0, 91, 91 },
    },
    { // 24
        { 0x0000, 0x2AAA, 0, 0, 11, 11 },
        { 0x2AAA, 0x3555, 0, 0, 11, 11 },
        { 0x3555, 0x4000, 0, 0, 11, 11 },
        { 0x4000, 0x5555, 0, 0, 11, 11 },
        { 0x5555, 0xAAAA, 0, 0, 11, 11 },
        { 0xAAAA, 0xB555, 0, 0, 11, 11 },
        { 0xB555, 0xC000, 0, 0, 11, 11 },
        { 0xC000, 0xCAAA, 0, 0, 11, 11 },
        { 0xCAAA, 0xFFFF, 0, 0, 11, 11 },
    },
    { // 25
        { 0x0000, 0x2AAA, 0, 0, 95, 95 },
        { 0x2AAA, 0x3555, 0, 1, 95, 96 },
        { 0x3555, 0x4000, 1, 1, 96, 96 },
        { 0x4000, 0x5555, 1, 1, 92, 93 },
        { 0x5555, 0xAAAA, 1, 1, 93, 93 },
        { 0xAAAA, 0xB555, 1, 0, 93, 94 },
        { 0xB555, 0xC000, 0, 0, 94, 94 },
        { 0xC000, 0xCAAA, 0, 0, 94, 95 },
        { 0xCAAA, 0xFFFF, 0, 0, 95, 95 },
    },
    { // 26
        { 0x0000, 0x2AAA, 1, 1, 99, 99 },
        { 0x2AAA, 0x3555, 1, 1, 99, 100 },
        { 0x3555, 0x4000, 1, 1, 100, 100 },
        { 0x4000, 0x5555, 1, 1, 96, 97 },
        { 0x5555, 0xAAAA, 1, 1, 97, 97 },
        { 0xAAAA, 0xB555, 1, 1, 97, 98 },
        { 0xB555, 0xC000, 1, 1, 98, 98 },
        { 0xC000, 0xCAAA, 1, 1, 98, 99 },
        { 0xCAAA, 0xFFFF, 1, 1, 99, 99 },
    },
    { // 27
        { 0x0000, 0x2AAA, 0, 0, 103, 103 },
        { 0x2AAA, 0x3555, 0, 1, 103, 52 },
        { 0x3555, 0x4000, 1, 1, 52, 52 },
        { 0x4000, 0x5555, 1, 1, 100, 101 },
        { 0x5555, 0xAAAA, 1, 1, 101, 101 },
        { 0xAAAA, 0xB555, 1, 0, 101, 102 },
        { 0xB555, 0xC000, 0, 0, 102, 102 },
        { 0xC000, 0xCAAA, 0, 0, 102, 103 },
        { 0xCAAA, 0xFFFF, 0, 0, 103, 103 },
    },
};

static const u8 sMmSkyPrimColors[][3] = {
    { 181, 100, 72 },
    { 255, 255, 255 },
    { 255, 164, 63 },
    { 70, 90, 100 },
    { 180, 110, 70 },
    { 140, 120, 90 },
    { 186, 107, 70 },
    { 50, 90, 120 },
    { 160, 104, 125 },
    { 225, 234, 150 },
    { 243, 84, 33 },
    { 112, 37, 55 },
    { 181, 100, 27 },
    { 255, 255, 255 },
    { 186, 107, 69 },
    { 10, 40, 90 },
    { 180, 120, 100 },
    { 140, 120, 110 },
    { 186, 107, 70 },
    { 0, 50, 60 },
    { 160, 104, 215 },
    { 225, 234, 150 },
    { 243, 84, 33 },
    { 100, 25, 45 },
    { 181, 100, 27 },
    { 255, 255, 255 },
    { 186, 107, 69 },
    { 10, 10, 50 },
    { 165, 110, 63 },
    { 150, 120, 90 },
    { 166, 112, 65 },
    { 10, 40, 60 },
    { 160, 104, 215 },
    { 225, 234, 150 },
    { 243, 84, 33 },
    { 100, 20, 40 },
    { 181, 100, 27 },
    { 255, 255, 255 },
    { 186, 107, 69 },
    { 0, 50, 70 },
    { 180, 126, 70 },
    { 150, 140, 120 },
    { 225, 164, 63 },
    { 0, 70, 80 },
    { 160, 104, 215 },
    { 225, 234, 150 },
    { 243, 84, 33 },
    { 100, 40, 65 },
    { 105, 72, 57 },
    { 150, 120, 90 },
    { 80, 56, 21 },
    { 60, 46, 40 },
    { 210, 120, 180 },
    { 210, 120, 180 },
    { 210, 120, 180 },
    { 210, 120, 180 },
    { 100, 90, 110 },
    { 100, 90, 110 },
    { 100, 90, 110 },
    { 100, 90, 110 },
    { 255, 255, 255 },
    { 255, 255, 255 },
    { 255, 255, 255 },
    { 255, 255, 255 },
    { 25, 53, 235 },
    { 25, 53, 235 },
    { 25, 53, 235 },
    { 25, 53, 235 },
    { 198, 121, 88 },
    { 255, 255, 255 },
    { 255, 164, 70 },
    { 55, 53, 91 },
    { 199, 126, 78 },
    { 159, 125, 103 },
    { 186, 107, 59 },
    { 50, 90, 120 },
    { 171, 113, 131 },
    { 225, 234, 180 },
    { 237, 84, 37 },
    { 133, 48, 75 },
    { 198, 121, 88 },
    { 255, 255, 255 },
    { 255, 164, 70 },
    { 55, 53, 91 },
    { 209, 135, 100 },
    { 180, 177, 158 },
    { 196, 127, 79 },
    { 50, 90, 120 },
    { 171, 113, 131 },
    { 225, 234, 180 },
    { 237, 84, 37 },
    { 133, 48, 75 },
    { 198, 121, 88 },
    { 235, 250, 235 },
    { 255, 164, 70 },
    { 55, 53, 91 },
    { 205, 140, 110 },
    { 159, 125, 103 },
    { 186, 107, 59 },
    { 50, 90, 120 },
    { 171, 113, 131 },
    { 225, 234, 180 },
    { 237, 84, 37 },
    { 133, 48, 75 },
};

static const u8 sMmSkyEnvColors[][3] = {
    { 102, 135, 99 },
    { 0, 15, 69 },
    { 110, 55, 110 },
    { 0, 0, 100 },
    { 70, 10, 10 },
    { 40, 0, 10 },
    { 40, 40, 40 },
    { 20, 20, 30 },
    { 60, 0, 10 },
    { 65, 45, 0 },
    { 20, 25, 90 },
    { 0, 5, 25 },
    { 102, 135, 99 },
    { 0, 4, 199 },
    { 60, 65, 89 },
    { 0, 0, 0 },
    { 70, 10, 10 },
    { 20, 0, 30 },
    { 40, 40, 40 },
    { 0, 0, 20 },
    { 60, 0, 10 },
    { 65, 45, 0 },
    { 20, 25, 90 },
    { 0, 0, 30 },
    { 102, 135, 99 },
    { 0, 4, 199 },
    { 60, 65, 89 },
    { 0, 0, 20 },
    { 66, 10, 10 },
    { 46, 5, 2 },
    { 66, 10, 10 },
    { 0, 20, 50 },
    { 60, 0, 10 },
    { 65, 45, 0 },
    { 20, 25, 90 },
    { 0, 0, 20 },
    { 102, 135, 99 },
    { 0, 4, 199 },
    { 60, 65, 89 },
    { 0, 0, 40 },
    { 90, 90, 100 },
    { 60, 20, 30 },
    { 110, 55, 110 },
    { 0, 0, 50 },
    { 60, 0, 10 },
    { 65, 45, 0 },
    { 20, 25, 90 },
    { 0, 0, 25 },
    { 10, 0, 0 },
    { 46, 5, 2 },
    { 34, 14, 10 },
    { 21, 5, 13 },
    { 0, 0, 0 },
    { 0, 0, 0 },
    { 0, 0, 0 },
    { 0, 0, 0 },
    { 50, 20, 10 },
    { 50, 20, 10 },
    { 50, 20, 10 },
    { 50, 20, 10 },
    { 30, 15, 250 },
    { 30, 15, 250 },
    { 30, 15, 250 },
    { 30, 15, 250 },
    { 177, 82, 93 },
    { 177, 82, 93 },
    { 177, 82, 93 },
    { 177, 82, 93 },
    { 90, 82, 102 },
    { 0, 4, 199 },
    { 101, 24, 131 },
    { 26, 7, 0 },
    { 70, 9, 6 },
    { 49, 6, 1 },
    { 40, 15, 59 },
    { 0, 2, 28 },
    { 60, 0, 10 },
    { 75, 45, 0 },
    { 20, 20, 89 },
    { 0, 7, 17 },
    { 90, 82, 102 },
    { 0, 4, 199 },
    { 101, 24, 131 },
    { 26, 7, 0 },
    { 70, 12, 16 },
    { 51, 10, 15 },
    { 50, 15, 58 },
    { 0, 2, 28 },
    { 60, 0, 10 },
    { 75, 45, 0 },
    { 20, 20, 89 },
    { 0, 7, 17 },
    { 90, 82, 102 },
    { 0, 4, 199 },
    { 101, 24, 131 },
    { 26, 7, 0 },
    { 70, 20, 45 },
    { 49, 6, 1 },
    { 40, 15, 59 },
    { 0, 2, 28 },
    { 60, 0, 10 },
    { 75, 45, 0 },
    { 20, 20, 89 },
    { 0, 7, 17 },
};

// MM's time table for the lights (z_kankyo.c's sTimeBasedLightConfigs: the same layout as OoT's
// D_8011FB48), and the day's config (MM's Environment_Init: day 1 0, day 2 3, day 3 4)
typedef struct {
    u16 startTime;
    u16 endTime;
    u8 lightSetting;
    u8 nextLightSetting;
} NvMmLightEntry;

static NvMmLightEntry sMmLightConfigs[7][7] = {
    {
        { 0x0000, 0x2AAA, 3, 3 },
        { 0x2AAA, 0x4000, 3, 12 },
        { 0x4000, 0x5555, 0, 1 },
        { 0x5555, 0xAAAA, 1, 1 },
        { 0xAAAA, 0xB555, 1, 2 },
        { 0xB555, 0xCAAA, 2, 3 },
        { 0xCAAA, 0xFFFF, 3, 3 },
    },
    {
        { 0x0000, 0x2AAA, 7, 7 },
        { 0x2AAA, 0x4000, 7, 8 },
        { 0x4000, 0x5555, 4, 5 },
        { 0x5555, 0xAAAA, 5, 5 },
        { 0xAAAA, 0xB555, 5, 6 },
        { 0xB555, 0xCAAA, 6, 7 },
        { 0xCAAA, 0xFFFF, 7, 7 },
    },
    {
        { 0x0000, 0x2AAA, 11, 11 },
        { 0x2AAA, 0x4000, 11, 8 },
        { 0x4000, 0x5555, 8, 9 },
        { 0x5555, 0xAAAA, 9, 9 },
        { 0xAAAA, 0xB555, 9, 10 },
        { 0xB555, 0xCAAA, 10, 11 },
        { 0xCAAA, 0xFFFF, 11, 11 },
    },
    {
        { 0x0000, 0x2AAA, 15, 15 },
        { 0x2AAA, 0x4000, 15, 16 },
        { 0x4000, 0x5555, 12, 13 },
        { 0x5555, 0xAAAA, 13, 13 },
        { 0xAAAA, 0xB555, 13, 14 },
        { 0xB555, 0xCAAA, 14, 15 },
        { 0xCAAA, 0xFFFF, 15, 15 },
    },
    {
        { 0x0000, 0x2AAA, 19, 19 },
        { 0x2AAA, 0x4000, 19, 16 },
        { 0x4000, 0x5555, 16, 17 },
        { 0x5555, 0xAAAA, 17, 17 },
        { 0xAAAA, 0xB555, 17, 18 },
        { 0xB555, 0xCAAA, 18, 19 },
        { 0xCAAA, 0xFFFF, 19, 19 },
    },
    {
        { 0x0000, 0x2AAA, 23, 23 },
        { 0x2AAA, 0x4000, 23, 20 },
        { 0x4000, 0x5555, 20, 21 },
        { 0x5555, 0xAAAA, 21, 21 },
        { 0xAAAA, 0xB555, 21, 22 },
        { 0xB555, 0xCAAA, 22, 23 },
        { 0xCAAA, 0xFFFF, 23, 23 },
    },
    {
        { 0x0000, 0x2AAA, 27, 27 },
        { 0x2AAA, 0x4000, 27, 24 },
        { 0x4000, 0x5555, 24, 25 },
        { 0x5555, 0xAAAA, 25, 25 },
        { 0xAAAA, 0xB555, 25, 26 },
        { 0xB555, 0xCAAA, 26, 27 },
        { 0xCAAA, 0xFFFF, 27, 27 },
    },
};

static const char* sMmSkyTextures[2][6] = {
    { SKY_TEX("gNvMmSkyClear1Tex"), SKY_TEX("gNvMmSkyClear2Tex"), SKY_TEX("gNvMmSkyClear3Tex"),
      SKY_TEX("gNvMmSkyClear4Tex"), SKY_TEX("gNvMmSkyClear5Tex"), SKY_TEX("gNvMmSkyClear5Tex") },
    { SKY_TEX("gNvMmSkyCloudy1Tex"), SKY_TEX("gNvMmSkyCloudy2Tex"), SKY_TEX("gNvMmSkyCloudy3Tex"),
      SKY_TEX("gNvMmSkyCloudy4Tex"), SKY_TEX("gNvMmSkyCloudy5Tex"), SKY_TEX("gNvMmSkyCloudy5Tex") },
};

static s32 NvMmLight_DayConfig(s32 day);

static s32 sStars;           // the scene's stars (MM's gSkyboxNumStars: mm_scene.py's skybox_stars)
static s32 sActive;          // MM's sky is the scene's
static s32 sSceneConfig;     // the scene's sky config (its command's)
static s32 sConfig;          // the day's (MM's envCtx.skyboxConfig)
static s32 sConfigDay = -1;  // the day it was worked out for
static s32 sTex1 = -1;       // the sets on the two face layers (MM's envCtx.skybox1Index / 2Index)
static s32 sTex2 = -1;
static u8 sPrim[3] = { 145, 120, 155 }; // (MM's Skybox_Setup's)
static u8 sEnv[3] = { 40, 0, 40 };

/** MM's Environment_Init: the scene's sky config for the day. */
static s32 NvMmSky_DayConfig(s32 base, s32 day) {
    s32 dayOffset = (day != 0) ? (day - 1) : 0;
    s32 cfg = dayOffset + base * 3;

    switch (base) {
        case 4:
            cfg = 14;
            break;
        case 5:
            cfg = 16;
            break;
        case 6:
            cfg = 17;
            break;
        case 7:
            cfg = 18 + dayOffset;
            break;
        case 8:
            cfg = 21 + dayOffset;
            break;
        case 9:
            cfg = 24;
            break;
        case 10:
            cfg = 25 + dayOffset;
            break;
        default:
            break;
    }
    if (dayOffset >= 3) {
        cfg = 13;
    }
    return ((cfg < 0) || (cfg >= ARRAY_COUNT(sMmSkyConfigs))) ? 0 : cfg;
}

/** The scene's sky config, from its "MSND" blob's fourth byte (mm_scene.py's sound_blob). */
static s32 NvMmSky_SceneConfig(PlayState* play) {
    s32 NvMmLayer_ResolvePath(char* out, size_t size, const char* prefix, const char* suffix, const char* marker);
    const char* file;
    const u8* data;
    char prefix[200];
    char path[256];

    if ((play->loadedScene == NULL) || ((file = play->loadedScene->sceneFile.fileName) == NULL)) {
        return 0;
    }
    snprintf(prefix, sizeof(prefix), "scenes/shared/%s/%s", file, file);
    NvMmLayer_ResolvePath(path, sizeof(path), prefix, "sound", "spawns");
    if (!ResourceMgr_FileExists(path) || ((data = (const u8*)ResourceGetDataByName(path)) == NULL) ||
        (memcmp(data, "MSND", 4) != 0)) {
        return 0;
    }
    sStars = (ResourceGetSizeByName(path) >= 14) ? (data[12] | (data[13] << 8)) : 0;
    return data[7];
}

static void NvMmSky_SetLayer(SkyboxContext* skyboxCtx, s32 layer, s32 set) {
    s32 i;

    for (i = 0; i < 6; i++) {
        skyboxCtx->textures[layer][i] = (void*)sMmSkyTextures[set][i];
    }
}

/**
 * Skybox_Setup (one hook, at its end): in Termina, the normal sky's faces MM's and its palette MM's
 * one (256 colors, OoT's draw loading it whole).
 */
void NvMmSky_Setup(PlayState* play, SkyboxContext* skyboxCtx, s16 skyboxId) {
    s32 NvMmClock_Day(void);

    sActive = NvMm_IsScene(play->sceneNum) && (skyboxId == SKYBOX_NORMAL_SKY) &&
              (getenv("NV_MM_OOTSKY") == NULL); // (dev: OoT's sky, to compare)
    if (!sActive) {
        return;
    }
    sStars = 0;
    sSceneConfig = NvMmSky_SceneConfig(play);
    sConfigDay = NvMmClock_Day();
    sConfig = NvMmSky_DayConfig(sSceneConfig, sConfigDay);
    sTex1 = 1; // (MM's Skybox_Setup: cloudy, then clear; the hour's set them next)
    sTex2 = 0;
    NvMmSky_SetLayer(skyboxCtx, 0, sTex1);
    NvMmSky_SetLayer(skyboxCtx, 1, sTex2);
    skyboxCtx->palettes[0] = (void*)SKY_TEX("gNvMmSkyTLUT");
    skyboxCtx->palettes[1] = NULL;
    skyboxCtx->palette_size = 256;
    if (getenv("NV_LOG") != NULL) {
        printf("NVMM sky: config %d (the scene's %d, day %d)\n", (int)sConfig, (int)sSceneConfig, (int)sConfigDay);
        fflush(stdout);
    }
}

static f32 NvMmSky_LerpWeight(u16 max, u16 min, u16 val) {
    f32 diff = max - min;

    return (diff != 0.0f) ? (1.0f - ((max - val) / diff)) : 1.0f;
}

/**
 * Environment_UpdateSkybox (one hook): MM's, for MM's sky in Termina (true: OoT's left out). The
 * hour's span gives the two layers' sets, their blend and the colors; a layer whose set changes has
 * its faces rebuilt (SoH's faces hold their textures' paths).
 */
s32 NvMmSky_Update(PlayState* play, EnvironmentContext* envCtx, SkyboxContext* skyboxCtx) {
    s32 NvMmClock_Day(void);
    u16 NvMmClock_Time(void);
    const NvMmSkyEntry* e = NULL;
    u16 t;
    s32 day;
    s32 i;
    u8 blend;
    f32 w;

    if (!sActive || (play->skyboxId != SKYBOX_NORMAL_SKY)) {
        return false;
    }
    if (envCtx->skyboxDisabled) {
        return true;
    }
    day = NvMmClock_Day();
    if (day != sConfigDay) { // (a new day in the scene: MM reloads it at dawn)
        sConfigDay = day;
        sConfig = NvMmSky_DayConfig(sSceneConfig, day);
    }
    t = NvMmClock_Time();
    for (i = 0; i < 9; i++) {
        e = &sMmSkyConfigs[sConfig][i];
        if ((t >= e->startTime) && ((t < e->endTime) || (e->endTime == 0xFFFF))) {
            break;
        }
    }
    if (i == 9) {
        return true;
    }
    w = CLAMP(NvMmSky_LerpWeight(e->endTime, e->startTime, t), 0.0f, 1.0f);
    if (e->skybox1Index != e->skybox2Index) {
        blend = (u8)(w * 255.0f);
    } else {
        blend = ((u8)(w * 255.0f) < 128) ? 255 : 0; // (MM's: one set, the layers the same)
    }
    if ((e->skybox1Index != sTex1) || (e->skybox2Index != sTex2)) {
        sTex1 = e->skybox1Index;
        sTex2 = e->skybox2Index;
        NvMmSky_SetLayer(skyboxCtx, 0, sTex1);
        NvMmSky_SetLayer(skyboxCtx, 1, sTex2);
        Skybox_Update(skyboxCtx);
    }
    envCtx->skyboxBlend = blend;
    if (envCtx->unk_21 == 0) { // (no light change under way: MM's lightConfig for the day)
        envCtx->unk_1F = envCtx->unk_20 = NvMmLight_DayConfig(day);
    }
    for (i = 0; i < 3; i++) {
        sPrim[i] = (u8)(sMmSkyPrimColors[e->color1Index][i] +
                        (sMmSkyPrimColors[e->color2Index][i] - sMmSkyPrimColors[e->color1Index][i]) * w);
        sEnv[i] = (u8)(sMmSkyEnvColors[e->color1Index][i] +
                       (sMmSkyEnvColors[e->color2Index][i] - sMmSkyEnvColors[e->color1Index][i]) * w);
    }
    return true;
}

/**
 * SkyboxDraw_Draw (one hook, before the faces): MM's combiner, the two layers blended by the primitive
 * alpha, then tinted from the environment color to the primitive one by the texel.
 */
Gfx* NvMmSky_Combine(Gfx* gfx, s16 blend) {
    if (!sActive) {
        return gfx;
    }
    gDPSetCombineLERP(gfx++, TEXEL1, TEXEL0, PRIMITIVE_ALPHA, TEXEL0, TEXEL1, TEXEL0, PRIMITIVE, TEXEL0, PRIMITIVE,
                      ENVIRONMENT, COMBINED, ENVIRONMENT, 0, 0, 0, COMBINED);
    gDPSetPrimColor(gfx++, 0, 0, sPrim[0], sPrim[1], sPrim[2], blend);
    gDPSetEnvColor(gfx++, sEnv[0], sEnv[1], sEnv[2], 0);
    return gfx;
}

/** MM's light config for the day (MM's Environment_Init). */
static s32 NvMmLight_DayConfig(s32 day) {
    return (day == 2) ? 3 : (day == 3) ? 4 : 0;
}

/**
 * Environment_Update's light time table (z_kankyo.c, its TIME_ENTRY macros): in Termina MM's, its spans
 * and its days' configs (day 2's lights 12-15, day 3's 16-19, as MM's scenes carry them); elsewhere
 * OoT's.
 */
void* NvMmLight_Entry(PlayState* play, void* ootTable, s32 config, s32 i) {
    if (NvMm_IsScene(play->sceneNum)) {
        if ((config < 0) || (config >= ARRAY_COUNT(sMmLightConfigs))) {
            config = 0;
        }
        return &sMmLightConfigs[config][i];
    }
    return (u8*)ootTable + (config * 7 + i) * sizeof(NvMmLightEntry);
}

// MM's sixteen fixed stars (positions from the eye, then colors) and the others' colors by the 64
// (z_kankyo.c's Environment_DrawSkyboxStarsImpl)
static const Vec3s sMmStarPos[] = {
    { 0x0384, 0x2328, (s16)0xD508 }, { 0x09C4, 0x2328, (s16)0xDA1C }, { 0x0E74, 0x22D8, (s16)0xDA1C },
    { 0x1450, 0x2468, (s16)0xD8F0 }, { 0x1C84, 0x28A0, (s16)0xCBA8 }, { 0x1F40, 0x2134, (s16)0xD8F0 },
    { 0x1F40, 0x28A0, (s16)0xDAE4 }, { (s16)0xE4A8, 0x4A38, 0x4A38 }, { (s16)0xD058, 0x4C2C, 0x3A98 },
    { (s16)0xD8F0, 0x36B0, 0x47E0 }, { (s16)0xD954, 0x3264, 0x3E1C }, { (s16)0xD8F0, 0x3070, 0x37DC },
    { (s16)0xD8F0, 0x1F40, 0x5208 }, { (s16)0xD760, 0x1838, 0x27D8 }, { 0x0000, 0x4E20, 0x4A38 },
    { 0x076C, 0x2328, (s16)0xDCD8 },
};
static const u8 sMmStarColors[][3] = {
    { 65, 164, 255 }, { 131, 164, 230 }, { 98, 205, 255 }, { 82, 82, 255 },
    { 123, 164, 164 }, { 98, 205, 255 }, { 98, 164, 230 }, { 255, 90, 0 },
};
static const u8 sMmStarFieldColors[][3] = {
    { 64, 80, 112 },   { 96, 96, 128 },   { 128, 112, 144 }, { 160, 128, 160 }, { 192, 144, 168 }, { 224, 160, 176 },
    { 224, 160, 176 }, { 104, 104, 136 }, { 136, 120, 152 }, { 168, 136, 168 }, { 200, 152, 184 }, { 232, 168, 184 },
    { 224, 176, 184 }, { 240, 192, 192 }, { 232, 184, 192 }, { 248, 200, 192 },
};

static f32 NvMmStars_RandF(u32* seed) {
    u32 bits;

    *seed = (*seed * 1664525) + 1013904223;
    bits = (*seed >> 9) | 0x3F800000;
    return *(f32*)&bits - 1.0f;
}

/**
 * After the sky (z_play.c, one hook): MM's stars (Environment_SetupSkyboxStars and _DrawSkyboxStarsImpl):
 * the scene's count, while the clear faces are the first layer, fading in from 19:00 to 21:00 and out
 * from 2:00 to 3:00; sixteen fixed ones in their colors (the sixteenth only on every seventh day) and the
 * rest scattered by a seed from the player's name, so the same sky each night. Drawn as MM draws them,
 * a point-sampled rectangle each where it projects on the screen.
 */
void NvMmSky_DrawStars(PlayState* play) {
    u16 NvMmClock_Time(void);
    s32 NvMmClock_Day(void);
    u16 t;
    f32 alpha;
    MtxF view;
    MtxF proj;
    MtxF vp;
    u32 seed;
    s32 i;
    s32 fieldColor = 0;
    f32 xBound = 1.0f;
    s32 day;

    if (!sActive || (sStars == 0) || (sTex1 != 0) || (play->skyboxId != SKYBOX_NORMAL_SKY) ||
        play->envCtx.skyboxDisabled) {
        return;
    }
    t = NvMmClock_Time();
    if ((t >= 0xE000) || (t < 0x1555)) { // 21:00 to 2:00
        alpha = 1.0f;
    } else if (t > 0xCAAA) { // from 19:00
        alpha = 1.0f - ((0xE000 - t) * (1.0f / (0x1555 + 1)));
    } else if (t < 0x2000) { // to 3:00
        alpha = (0x2000 - t) * (1.0f / (0xAAA + 1));
    } else {
        return;
    }
    if (alpha <= 0.0f) {
        return;
    }
    alpha = CLAMP_MAX(alpha, 1.0f);
    day = NvMmClock_Day();

    Matrix_MtxToMtxF(&play->view.viewing, &view);
    Matrix_MtxToMtxF(&play->view.projection, &proj);
    SkinMatrix_MtxFMtxFMult(&proj, &view, &vp);
    if (OTRGetRectDimensionFromRightEdge(SCREEN_WIDTH) > SCREEN_WIDTH) {
        xBound = (f32)(OTRGetRectDimensionFromRightEdge(SCREEN_WIDTH) - (SCREEN_WIDTH / 2)) / (SCREEN_WIDTH / 2);
    }
    seed = ((u32)gSaveContext.playerName[0] << 0x18) ^ ((u32)gSaveContext.playerName[1] << 0x14) ^
           ((u32)gSaveContext.playerName[2] << 0x10) ^ ((u32)gSaveContext.playerName[3] << 0xC) ^
           ((u32)gSaveContext.playerName[4] << 8) ^ ((u32)gSaveContext.playerName[5] << 4) ^
           ((u32)gSaveContext.playerName[6] << 0) ^ ((u32)gSaveContext.playerName[7] >> 4) ^
           ((u32)gSaveContext.playerName[7] << 0x1C);

    OPEN_DISPS(play->state.gfxCtx);
    gDPPipeSync(POLY_OPA_DISP++);
    gDPSetEnvColor(POLY_OPA_DISP++, 255, 255, 255, (u8)(255.0f * alpha));
    gDPSetCombineLERP(POLY_OPA_DISP++, PRIMITIVE, 0, ENVIRONMENT, 0, PRIMITIVE, 0, ENVIRONMENT, 0, PRIMITIVE, 0,
                      ENVIRONMENT, 0, PRIMITIVE, 0, ENVIRONMENT, 0);
    gDPSetOtherMode(POLY_OPA_DISP++,
                    G_AD_DISABLE | G_CD_DISABLE | G_CK_NONE | G_TC_FILT | G_TF_POINT | G_TT_NONE | G_TL_TILE |
                        G_TD_CLAMP | G_TP_NONE | G_CYC_1CYCLE | G_PM_NPRIMITIVE,
                    G_AC_NONE | G_ZS_PRIM | G_RM_XLU_SURF | G_RM_XLU_SURF2);
    for (i = 0; i < sStars; i++) {
        Vec3f pos;
        u32 width;
        f32 w;

        if (i < 16) {
            pos.x = play->view.eye.x + sMmStarPos[i].x;
            pos.y = play->view.eye.y + sMmStarPos[i].y;
            pos.z = play->view.eye.z + sMmStarPos[i].z;
            width = 8;
        } else {
            f32 r1 = NvMmStars_RandF(&seed);
            f32 r2 = (NvMmStars_RandF(&seed) + r1) * 0.5f;

            seed = (seed * 1664525) + 1013904223;
            pos.y = play->view.eye.y + (SQ(r2) * SQ(128.0f)) - 1000.0f;
            pos.x = play->view.eye.x + (Math_SinS(seed) * (1.2f - r2) * SQ(128.0f));
            pos.z = play->view.eye.z + (Math_CosS(seed) * (1.2f - r2) * SQ(128.0f));
            width = (u32)((SQ(NvMmStars_RandF(&seed)) * 8.0f) + 2.0f);
        }
        if ((i < 15) || ((i == 15) && ((day % 7) == 0))) {
            const u8* c = sMmStarColors[i % ARRAY_COUNT(sMmStarColors)];

            gDPSetPrimColor(POLY_OPA_DISP++, 0, 0, c[0], c[1], c[2], 255);
        } else if (((i & 0x3F) == 0) || (i == 16)) {
            const u8* c = sMmStarFieldColors[fieldColor % ARRAY_COUNT(sMmStarFieldColors)];

            gDPSetPrimColor(POLY_OPA_DISP++, 0, 0, c[0], c[1], c[2], 255);
            fieldColor++;
        }
        if (width < 2) {
            continue;
        }
        w = pos.x * vp.mf[0][3] + pos.y * vp.mf[1][3] + pos.z * vp.mf[2][3] + vp.mf[3][3];
        if (w >= 1.0f) {
            f32 x = (pos.x * vp.mf[0][0] + pos.y * vp.mf[1][0] + pos.z * vp.mf[2][0] + vp.mf[3][0]) / w;
            f32 y = (pos.x * vp.mf[0][1] + pos.y * vp.mf[1][1] + pos.z * vp.mf[2][1] + vp.mf[3][1]) / w;

            if ((x > -xBound) && (x < xBound) && (y > -1.0f) && (y < 1.0f)) {
                s32 xl = ((x * (SCREEN_WIDTH / 2)) + (SCREEN_WIDTH / 2)) * 4.0f;
                s32 yl = ((y * -(SCREEN_HEIGHT / 2)) + (SCREEN_HEIGHT / 2)) * 4.0f;

                gSPWideTextureRectangle(POLY_OPA_DISP++, xl, yl, xl + width, yl + 4, 0, 0, 0, 0, 0);
            }
        }
    }
    gDPPipeSync(POLY_OPA_DISP++);
    CLOSE_DISPS(play->state.gfxCtx);
}
