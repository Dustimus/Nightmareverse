/*
 * Nightmareverse: MM's alternate scene layers (mm/README.md "MM's scene layers").
 *
 * An MM scene can have alternate headers (command 0x18): MM loads layer N (gSaveContext.sceneLayer)
 * when Link arrives with a cutscene index 0xFFF0 + N - 1, e.g. South Clock Town's layer 2, the
 * clock tower opening at midnight on the last night. A layer has its own actors, objects, actor
 * cutscenes, scripts and spawns; a room with no header of its own for the layer keeps its main one.
 *
 * Here: mm_scene.py writes each layer's parts beside the main ones ("..._layerN_actors" for a room:
 * its objects and OoT actor entries; "..._scene_layerN_csmgr" / "_csscripts" / "_spawns"), and
 * the loaders ask NvMmLayer_ResolvePath for the layer's file before the main one. The layer to load
 * is set with NvMmLayer_SetNext before the transition (MM's nextCutsceneIndex), taken up as the
 * scene starts (z_play.c, one hook), and each room's actor list swapped for the layer's as the room
 * loads (z_scene_otr.cpp, one hook). OoT's own alternate headers are not used: SoH's XML reader for
 * them never fills its list, and they're shared with OoT's scenes.
 */
#include "global.h"
#include "soh/ResourceManagerHelpers.h"
#include <libultraship/bridge/resourcebridge.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static s32 sNextLayer = -1; // the layer the next scene loads (MM: nextCutsceneIndex 0xFFF0 + N - 1)
static s32 sLayer;          // the current scene's (MM's gSaveContext.sceneLayer)

s32 NvMmLayer_Get(void) {
    return sLayer;
}

/** The layer the next scene loads (0 the main one). */
void NvMmLayer_SetNext(s32 layer) {
    sNextLayer = layer;
}

/** As each scene starts (z_play.c, before it spawns): the layer asked for, else the main one. */
void NvMmLayer_SceneStart(PlayState* play) {
    static s32 sDevDone;

    if (!sDevDone && (getenv("NV_MM_LAYER") != NULL)) { // dev: NV_MM_LAYER=2, the first scene in that layer
        sDevDone = true;
        sNextLayer = atoi(getenv("NV_MM_LAYER"));
    }
    sLayer = (sNextLayer > 0) ? sNextLayer : 0;
    sNextLayer = -1;
    {
        void NvMmAudio_SceneStart(PlayState* play);

        NvMmAudio_SceneStart(play); // (Termina's effects MM's, elsewhere OoT's: z_nv_mm_audio.c)
    }
    if ((sLayer != 0) && (getenv("NV_LOG") != NULL)) {
        printf("NVMM scene layer %d\n", (int)sLayer);
        fflush(stdout);
    }
}

/**
 * "<prefix>_layerN_<suffix>" when the scene or room has a header of its own for the current layer
 * (its "<prefix>_layerN_<marker>" there: "spawns" for a scene, "actors" for a room), else
 * "<prefix>_<suffix>" (the main header's). Returns whether it's the layer's.
 */
s32 NvMmLayer_ResolvePath(char* out, size_t size, const char* prefix, const char* suffix, const char* marker) {
    if (sLayer > 0) {
        snprintf(out, size, "%s_layer%d_%s", prefix, (int)sLayer, marker);
        if (ResourceMgr_FileExists(out)) {
            snprintf(out, size, "%s_layer%d_%s", prefix, (int)sLayer, suffix);
            return true;
        }
    }
    snprintf(out, size, "%s_%s", prefix, suffix);
    return false;
}

/** The scene's file path prefix ("scenes/shared/x_scene/x_scene"), or the room's ("..._room_NN"). */
static s32 NvMmLayer_Prefix(PlayState* play, char* out, size_t size, s32 room) {
    const char* file;
    size_t len;

    if ((play->loadedScene == NULL) || ((file = play->loadedScene->sceneFile.fileName) == NULL) ||
        ((len = strlen(file)) <= 6) || (strcmp(file + len - 6, "_scene") != 0)) {
        return false;
    }
    if (room >= 0) {
        snprintf(out, size, "scenes/shared/%s/%.*s_room_%02d", file, (int)(len - 6), file, (int)room);
    } else {
        snprintf(out, size, "scenes/shared/%s/%s", file, file);
    }
    return true;
}

/**
 * As a room's commands have run (z_scene_otr.cpp): in a layer, the room's actor list is the
 * layer's (and its objects loaded), as MM's alternate room header gives.
 */
void NvMmLayer_RoomLoaded(PlayState* play) {
    char prefix[200];
    char path[256];
    const u8* data;
    s32 nObj;
    s32 nAct;
    s32 i;

    if ((sLayer <= 0) || !NvMmLayer_Prefix(play, prefix, sizeof(prefix), play->roomCtx.curRoom.num) ||
        !NvMmLayer_ResolvePath(path, sizeof(path), prefix, "actors", "actors")) {
        return;
    }
    data = (const u8*)ResourceGetDataByName(path);
    if ((data == NULL) || (memcmp(data, "MLYR", 4) != 0)) {
        return;
    }
    memcpy(&nObj, data + 4, 4);
    for (i = 0; i < nObj; i++) {
        s16 id;

        memcpy(&id, data + 8 + 2 * i, 2);
        if (Object_GetIndex(&play->objectCtx, id) < 0) {
            Object_Spawn(&play->objectCtx, id);
        }
    }
    memcpy(&nAct, data + 8 + 2 * nObj, 4);
    play->numSetupActors = nAct;
    play->setupActorList = (ActorEntry*)(data + 12 + 2 * nObj);
    if (getenv("NV_LOG") != NULL) {
        printf("NVMM room %d: layer %d's actors (%d)\n", (int)play->roomCtx.curRoom.num, (int)sLayer, (int)nAct);
        fflush(stdout);
    }
}

/** At the scene's start in a layer (z_nv_mm_csmgr.c): Link where the layer's spawn puts him. */
void NvMmLayer_PlacePlayer(PlayState* play) {
    char prefix[200];
    char path[256];
    const u8* data;
    s32 n;
    Player* player = GET_PLAYER(play);

    if ((sLayer <= 0) || (player == NULL) || !NvMmLayer_Prefix(play, prefix, sizeof(prefix), -1) ||
        !NvMmLayer_ResolvePath(path, sizeof(path), prefix, "spawns", "spawns") || (gSaveContext.respawnFlag > 0)) {
        return;
    }
    data = (const u8*)ResourceGetDataByName(path);
    if ((data == NULL) || (memcmp(data, "MSPN", 4) != 0)) {
        return;
    }
    memcpy(&n, data + 4, 4);
    if ((play->curSpawn >= 0) && (play->curSpawn < n)) {
        s16 v[4];

        memcpy(v, data + 8 + 8 * play->curSpawn, 8);
        player->actor.world.pos.x = player->actor.home.pos.x = v[0];
        player->actor.world.pos.y = player->actor.home.pos.y = v[1];
        player->actor.world.pos.z = player->actor.home.pos.z = v[2];
        player->actor.prevPos = player->actor.world.pos;
        player->actor.shape.rot.y = player->actor.world.rot.y = player->yaw = v[3];
    }
}

/**
 * Each frame in Termina (z_nv_mm.c): MM's En_Test4 at midnight on the final night. In South Clock
 * Town the bell's stroke takes Link to the scene's layer 2, the tower opening (MM: entrance 0 with
 * cutscene index 0xFFF1), where he was kept to come back to (MM's RESPAWN_MODE_RETURN).
 */
void NvMmLayer_Update(PlayState* play) {
    s32 NvMmClock_Day(void);
    u16 NvMmClock_Time(void);
    static u16 sPrevTime;
    static PlayState* sPrevPlay;
    u16 now = NvMmClock_Time();

    if (sPrevPlay != play) {
        sPrevPlay = play;
        sPrevTime = now;
        return;
    }
    if ((sLayer == 0) && (play->sceneNum == SCENE_MM_Z2_CLOCKTOWER) && (NvMmClock_Day() == 3) &&
        (sPrevTime >= 0xC000) && (now < 0x4000) && (play->transitionTrigger == TRANS_TRIGGER_OFF)) {
        Play_SetupRespawnPoint(play, RESPAWN_MODE_RETURN, 0xDFF);
        NvMmLayer_SetNext(2);
        play->nextEntranceIndex = ENTR_MM_Z2_CLOCKTOWER_0;
        play->transitionTrigger = TRANS_TRIGGER_START;
        play->transitionType = TRANS_TYPE_FADE_BLACK;
        gSaveContext.nextTransitionType = TRANS_TYPE_FADE_BLACK;
        GET_PLAYER(play)->actor.freezeTimer = 30;
        if (getenv("NV_LOG") != NULL) {
            printf("NVMM midnight on the final night: the tower opening\n");
            fflush(stdout);
        }
    }
    sPrevTime = now;
}
