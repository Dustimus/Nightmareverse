/*
 * Nightmareverse: MM's scripted cutscenes (mm/README.md "MM's scripted cutscenes"), from MM's
 * z_demo.c (the script player) and cutscene_camera.c (its spline camera), zeldaret/mm.
 *
 * A scene's actor cutscene can name a script (its scriptIndex) from the scene's script list (command
 * 0x17): MM's cutscene data, a list of command lists run frame by frame. Actor cues (what each actor
 * does when), the player's cue, text, the camera's splines, screen fills, misc effects. Here the
 * scripts come from mm_scene.py ("<scene>_scene_csscripts", "MCSC": each script's fields already
 * little-endian, so MM's command structs read straight); NvMmCsMgr_Start (z_nv_mm_csmgr.c) starts
 * one as MM's CutsceneManager_Start does, and this runs it each frame (NvMmCsMgr_Update) on the
 * manager's sub-camera. The ported actors read their cues with NvMmCutscene_* (MM's Cutscene_*).
 *
 * Adapted: OoT's Player doesn't know MM's player cues (MM's sPlayerCueToCsActionMap): here Link is held
 * and put where each cue says (placed at its start, moved along to its end), without MM's animations.
 * Music: MM's own (z_nv_mm_audio.c). Not here: MM's ambience, light settings, rumble, motion blur, the
 * destinations (scene changes; logged), the ocarina staff, the time command (logged).
 */
#include "global.h"
#include "z_nv_mm_cutscene.h"
#include "soh/ResourceManagerHelpers.h"
#include <libultraship/bridge/resourcebridge.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NV_MM_TEXT(id) (0xB000 + (id))
#define CAM_DEG_TO_BINANG(deg) ((s16)((deg) * 182.04167f + .5f))
#define LERPIMP(v0, v1, t) ((v0) + (((v1) - (v0)) * (t)))

// MM's command types (z64cutscene.h)
#define CS_CMD_TEXT 10
#define CS_CMD_CAMERA_SPLINE 90
#define CS_CMD_MISC 0x96
#define CS_CMD_LIGHT_SETTING 0x97
#define CS_CMD_TRANSITION 0x98
#define CS_CMD_TIME 0x9D
#define CS_CMD_PLAYER_CUE 200
#define CS_CMD_ACTOR_CUE_201 201
#define CS_CMD_DESTINATION 350
#define CS_CMD_START_SEQ 300
#define CS_CMD_STOP_SEQ 301
#define CS_CMD_FADE_OUT_SEQ 0x9C
#define CS_CAM_STOP 0xFFFFFFFF

// MM's CS_MISC_*
#define CS_MISC_STOP_CUTSCENE 0x05
#define CS_MISC_EARTHQUAKE_MEDIUM 0x08
#define CS_MISC_EARTHQUAKE_STOP 0x09
#define CS_MISC_HALT_ALL_ACTORS 0x0E
#define CS_MISC_RESUME_ALL_ACTORS 0x0F
#define CS_MISC_EARTHQUAKE_STRONG 0x1A
#define CS_MISC_EARTHQUAKE_WEAK 0x24
#define CS_MISC_FINALE 0x28

// MM's CS_TRANS_*
enum {
    CS_TRANS_GRAY_FILL_IN = 1,
    CS_TRANS_BLUE_FILL_IN,
    CS_TRANS_RED_FILL_OUT,
    CS_TRANS_GREEN_FILL_OUT,
    CS_TRANS_GRAY_FILL_OUT,
    CS_TRANS_BLUE_FILL_OUT,
    CS_TRANS_RED_FILL_IN,
    CS_TRANS_GREEN_FILL_IN,
    CS_TRANS_TRIGGER_INSTANCE,
    CS_TRANS_BLACK_FILL_OUT,
    CS_TRANS_BLACK_FILL_IN,
    CS_TRANS_GRAY_TO_BLACK,
    CS_TRANS_BLACK_TO_GRAY
};

#define CS_TEXT_OCARINA_ACTION 2
#define CS_TEXT_TYPE_1 1
#define CS_TEXT_TYPE_3 3

typedef struct {
    u16 type;
    u16 startFrame;
    u16 endFrame;
    u16 pad;
} CsCmdGeneric; // MM's 8-byte commands (misc, transition, ...)

typedef struct {
    u16 textId;
    u16 startFrame;
    u16 endFrame;
    u16 type;
    u16 altTextId1;
    u16 altTextId2;
} CsCmdText;

typedef struct {
    s16 numEntries;
    s16 unk_02;
    s16 unk_04;
    s16 duration;
} CsCmdCamSpline;

typedef struct {
    u8 interpType;
    u8 weight;
    s16 duration;
    Vec3s pos;
    s16 relativeTo;
} CsCmdCamPoint;

typedef struct {
    s16 unused0;
    s16 roll;
    s16 fov;
    s16 unused1;
} CsCmdCamMisc;

typedef struct {
    Vec3f curPos;
    Vec3f initPos;
    f32 initFov;
    f32 initRoll;
    f32 unk_20;
    s16 curFrame;
    s16 waypoint;
    s16 duration;
    s16 numEntries;
    u8 curPoint;
    u8 type;
} CutsceneCameraInterp;

typedef struct { // the camera MM's cutscene camera moves (here: applied to OoT's sub-camera each frame)
    Vec3f eye;
    Vec3f at;
    f32 fov;
    s16 roll;
    Actor* target;
    PlayState* play;
} NvCsCam;

typedef struct {
    s16 splineIndex;
    s16 cmdIndex;
    s16 splineNeedsInit;
    s16 state;
    s16 nextSplineTimer;
    s16 updateSplineTimer;
    s16 duration;
    CutsceneCameraInterp eyeInterp;
    CutsceneCameraInterp atInterp;
    const CsCmdCamPoint* atCmd;
    const CsCmdCamPoint* eyeCmd;
    const CsCmdCamMisc* miscCmd;
    NvCsCam* camera;
} CutsceneCamera;

enum {
    CS_CAM_STATE_UPDATE_ALL,
    CS_CAM_STATE_UPDATE_SPLINE,
    CS_CAM_STATE_PAUSE,
    CS_CAM_STATE_DONE_SPLINE,
    CS_CAM_STATE_DONE = 999
};

enum { CS_CAM_INTERP_NONE, CS_CAM_INTERP_SET, CS_CAM_INTERP_LINEAR, CS_CAM_INTERP_SCALE, CS_CAM_INTERP_MP_CUBIC,
       CS_CAM_INTERP_MP_QUAD, CS_CAM_INTERP_GEO, CS_CAM_INTERP_OFF };

enum { CS_CAM_REL_0, CS_CAM_REL_1, CS_CAM_REL_2, CS_CAM_REL_3, CS_CAM_REL_4, CS_CAM_REL_5 };

/* ---------------------------------------------------------------------------------------------- */
/* The scene's scripts                                                                             */

typedef struct {
    s32 offset;
    s32 length;
    s16 nextEntrance;
    u8 spawn;
    u8 spawnFlags;
} NvMmScriptHead;

static const NvMmScriptHead* sScripts;
static s32 sScriptCount;
static const u8* sScriptData;

static NvMmCutsceneContext sCsCtx;
static u16 sCueTypeList[10];
static s32 sTrigger;  // MM's gSaveContext.cutsceneTrigger
static s32 sScripted; // MM's gSaveContext.save.cutsceneIndex >= 0xFFF0
static u16 sCurTextId;
static u16 sCurOcarinaAction;
static s16 sQuakeIndex;
static CutsceneCamera sCutsceneCameraInfo;
static CutsceneCamera* sCurCsCamera = &sCutsceneCameraInfo;
static NvCsCam sCsCam;
static const NvMmCsActorCue* sLastPlayerCue;

NvMmCutsceneContext* NvMmCutscene_Ctx(void) {
    return &sCsCtx;
}

/** At a scene's start (z_nv_mm_csmgr.c): its scripts, and MM's Cutscene_InitContext. */
void NvMmCutscene_Load(PlayState* play) {
    const char* file;
    size_t len;
    char path[256];
    const u8* data = NULL;
    s32 i;

    sScripts = NULL;
    sScriptCount = 0;
    sScriptData = NULL;
    if ((play->loadedScene != NULL) && ((file = play->loadedScene->sceneFile.fileName) != NULL) &&
        ((len = strlen(file)) > 6)) {
        s32 NvMmLayer_ResolvePath(char* out, size_t size, const char* prefix, const char* suffix,
                                  const char* marker);
        char prefix[200];

        snprintf(prefix, sizeof(prefix), "scenes/shared/%s/%s", file, file);
        NvMmLayer_ResolvePath(path, sizeof(path), prefix, "csscripts", "spawns"); // (MM's scene layer's, if any)
        data = ResourceMgr_FileExists(path) ? (const u8*)ResourceGetDataByName(path) : NULL;
    }
    if ((data != NULL) && (memcmp(data, "MCSC", 4) == 0)) {
        memcpy(&sScriptCount, data + 4, 4);
        sScripts = (const NvMmScriptHead*)(data + 8);
        sScriptData = data + 8 + sizeof(NvMmScriptHead) * sScriptCount;
    }
    memset(&sCsCtx, 0, sizeof(sCsCtx));
    sCsCtx.state = NV_MM_CS_STATE_IDLE;
    for (i = 0; i < ARRAY_COUNT(sCueTypeList); i++) {
        sCueTypeList[i] = 0;
    }
    sTrigger = false;
    sScripted = false;
    sLastPlayerCue = NULL;
}

s32 NvMmCutscene_ScriptCount(void) {
    return sScriptCount;
}

/** A script's spawn (the entrance it plays on, 255 none) and its spawn flags. */
s32 NvMmCutscene_ScriptSpawn(s32 scriptIndex, u8* spawnFlags) {
    if ((scriptIndex < 0) || (scriptIndex >= sScriptCount)) {
        *spawnFlags = 255;
        return 255;
    }
    *spawnFlags = sScripts[scriptIndex].spawnFlags;
    return sScripts[scriptIndex].spawn;
}

/** MM's Cutscene_StartScripted (from NvMmCsMgr_Start). */
void NvMmCutscene_StartScripted(PlayState* play, u8 scriptIndex) {
    if (scriptIndex < sScriptCount) {
        sCsCtx.scriptIndex = scriptIndex;
        sCsCtx.script = sScriptData + sScripts[scriptIndex].offset;
        sTrigger = true;
        if (getenv("NV_LOG") != NULL) {
            printf("NVMM script %d starts (%d bytes)\n", (int)scriptIndex, (int)sScripts[scriptIndex].length);
            fflush(stdout);
        }
    }
}

/* ---------------------------------------------------------------------------------------------- */
/* MM's cutscene_camera.c                                                                          */

static VecSph Cs_Geo(Vec3f* from, Vec3f* to) { // MM's OLib_Vec3fDiffToVecGeo
    VecSph g;

    OLib_Vec3fDiffToVecSphGeo(&g, from, to);
    return g;
}

static Vec3f Cs_AddGeo(Vec3f* a, VecSph* g) { // MM's OLib_AddVecGeoToVec3f
    Vec3f v;

    OLib_VecSphGeoToVec3f(&v, g);
    v.x += a->x;
    v.y += a->y;
    v.z += a->z;
    return v;
}

static void Cs_Diff(PosRot* a, Vec3f* b, Vec3f* dest, s32 offset) { // MM's OLib_Vec3fDiff (OFFSET or plain)
    if (offset) {
        VecSph g = Cs_Geo(&a->pos, b);

        g.yaw -= a->rot.y;
        OLib_VecSphGeoToVec3f(dest, &g);
    } else {
        dest->x = b->x - a->pos.x;
        dest->y = b->y - a->pos.y;
        dest->z = b->z - a->pos.z;
    }
}

static void Cs_Add(PosRot* a, Vec3f* b, Vec3f* dest, s32 offset) { // MM's OLib_Vec3fAdd (OFFSET or plain)
    if (offset) {
        Vec3f zero = { 0.0f, 0.0f, 0.0f };
        VecSph g = Cs_Geo(&zero, b);

        g.yaw += a->rot.y;
        *dest = Cs_AddGeo(&a->pos, &g);
    } else {
        dest->x = a->pos.x + b->x;
        dest->y = a->pos.y + b->y;
        dest->z = a->pos.z + b->z;
    }
}

static f32 func_80163660(Actor* actor) {
    s32 NvMmForm_Get(void);

    if (actor->category != ACTORCAT_PLAYER) {
        return 38.0f - (actor->focus.pos.y - actor->world.pos.y);
    }
    switch (NvMmForm_Get()) { // 0 FD, 1 Goron, 2 Zora, 3 Deku, 4 human
        case 3:
            return -8.0f;
        case 1:
            return 23.0f;
        case 2:
            return 27.0f;
        case 0:
            return 17.0f;
        default:
            return 0.0f;
    }
}

typedef s16 (*CsCamInterpolateCallback)(Vec3f*, f32*, s16*, const CsCmdCamPoint*, const CsCmdCamMisc*,
                                        CutsceneCameraInterp*);

static s16 CutsceneCamera_Interp_Off(Vec3f* camPos, f32* camFov, s16* camRoll, const CsCmdCamPoint* pointCmd,
                                     const CsCmdCamMisc* miscCmd, CutsceneCameraInterp* interpState) {
    return 0;
}

static void CutsceneCamera_Init(NvCsCam* camera, CutsceneCamera* csCamera) {
    csCamera->camera = camera;
    csCamera->nextSplineTimer = csCamera->updateSplineTimer = 0;
    csCamera->cmdIndex = 0;
    csCamera->splineIndex = -1;
    csCamera->splineNeedsInit = true;
    csCamera->state = CS_CAM_STATE_UPDATE_ALL;
    sCurCsCamera = csCamera;
    memset(&csCamera->eyeInterp, 0, sizeof(CutsceneCameraInterp));
    memset(&csCamera->atInterp, 0, sizeof(CutsceneCameraInterp));
    csCamera->eyeInterp.type = csCamera->atInterp.type = CS_CAM_INTERP_OFF;
}

static s16 CutsceneCamera_Interp_Linear(Vec3f* camPos, f32* camFov, s16* camRoll, const CsCmdCamPoint* pointCmd,
                                        const CsCmdCamMisc* miscCmd, CutsceneCameraInterp* interpState) {
    f32 lerp;

    if (interpState->type != CS_CAM_INTERP_LINEAR) {
        interpState->type = CS_CAM_INTERP_LINEAR;
        interpState->waypoint = 0;
        interpState->curFrame = 0;
        interpState->duration = 1;
        if (camPos != NULL) {
            interpState->initPos = *camPos;
        }
        if (camFov != NULL) {
            interpState->initFov = *camFov;
        }
        if (camRoll != NULL) {
            interpState->initRoll = *camRoll;
        }
    }
    interpState->curFrame++;
    lerp = ((f32)interpState->curFrame / pointCmd->duration) * (pointCmd->weight / 100.0f);
    if (camPos != NULL) {
        camPos->x = LERPIMP(interpState->initPos.x, pointCmd->pos.x, lerp);
        camPos->y = LERPIMP(interpState->initPos.y, pointCmd->pos.y, lerp);
        camPos->z = LERPIMP(interpState->initPos.z, pointCmd->pos.z, lerp);
    }
    if (camFov != NULL) {
        *camFov = LERPIMP(interpState->initFov, miscCmd->fov, lerp);
    }
    if (camRoll != NULL) {
        s16 targetRoll = CAM_DEG_TO_BINANG(miscCmd->roll);
        s16 rollDiffToTarget = (s16)(targetRoll - (s16)interpState->initRoll);

        *camRoll = (s16)interpState->initRoll + (s16)(rollDiffToTarget * lerp);
    }
    if (interpState->curFrame >= pointCmd->duration) {
        interpState->type = CS_CAM_INTERP_OFF;
        return 1;
    }
    return 0;
}

static s16 CutsceneCamera_Interp_Scale(Vec3f* camPos, f32* camFov, s16* camRoll, const CsCmdCamPoint* pointCmd,
                                       const CsCmdCamMisc* miscCmd, CutsceneCameraInterp* interpState) {
    f32 lerp;
    f32 tmp1;
    f32 tmp2;

    if (interpState->type != CS_CAM_INTERP_SCALE) {
        interpState->type = CS_CAM_INTERP_SCALE;
        interpState->waypoint = 0;
        interpState->curFrame = 0;
        interpState->duration = 1;
        if (camPos != NULL) {
            interpState->initPos = *camPos;
        }
        if (camFov != NULL) {
            interpState->initFov = *camFov;
        }
        if (camRoll != NULL) {
            interpState->initRoll = *camRoll;
        }
    }
    tmp2 = (((pointCmd->weight + 100) * (pointCmd->duration / 2)) +
            (((pointCmd->weight + 100) / 2) * (pointCmd->duration & 1)));
    if (pointCmd->duration < 2) {
        lerp = 1.0f;
    } else {
        tmp1 = (f32)(pointCmd->weight - 100) / (pointCmd->duration - 1);
        lerp = ((interpState->curFrame * tmp1) + 100.0f) / tmp2;
    }
    interpState->curFrame++;
    if (camPos != NULL) {
        camPos->x += (pointCmd->pos.x - interpState->initPos.x) * lerp;
        camPos->y += (pointCmd->pos.y - interpState->initPos.y) * lerp;
        camPos->z += (pointCmd->pos.z - interpState->initPos.z) * lerp;
    }
    if (camFov != NULL) {
        *camFov += (miscCmd->fov - interpState->initFov) * lerp;
    }
    if (camRoll != NULL) {
        s16 targetRoll = CAM_DEG_TO_BINANG(miscCmd->roll);
        s16 rollDiffToTarget = (s16)(targetRoll - (s16)interpState->initRoll);

        *camRoll += (s16)(rollDiffToTarget * lerp);
    }
    if (interpState->curFrame >= pointCmd->duration) {
        interpState->type = CS_CAM_INTERP_OFF;
        return 1;
    }
    return 0;
}

static s16 CutsceneCamera_Interp_Geo(Vec3f* camPos, f32* camFov, s16* camRoll, const CsCmdCamPoint* pointCmd,
                                     const CsCmdCamMisc* miscCmd, CutsceneCameraInterp* interpState) {
    VecSph sp40;
    f32 lerp;
    f32 tmp1;
    f32 tmp2;

    if (interpState->type != CS_CAM_INTERP_GEO) {
        interpState->type = CS_CAM_INTERP_GEO;
        interpState->waypoint = 0;
        interpState->curFrame = 0;
        interpState->duration = 1;
        if (camPos != NULL) {
            interpState->unk_20 = Math_Vec3f_DistXYZ(&interpState->curPos, camPos) * tanf(DEG_TO_RAD(*camFov));
        }
        if (camFov != NULL) {
            interpState->initFov = *camFov;
        }
        if (camRoll != NULL) {
            interpState->initRoll = *camRoll;
        }
    }
    tmp2 = (((pointCmd->weight + 100) * (pointCmd->duration / 2)) +
            (((pointCmd->weight + 100) / 2) * (pointCmd->duration & 1)));
    if (pointCmd->duration < 2) {
        lerp = 1.0f;
    } else {
        tmp1 = (f32)(pointCmd->weight - 100) / (pointCmd->duration - 1);
        lerp = ((interpState->curFrame * tmp1) + 100.0f) / tmp2;
    }
    interpState->curFrame++;
    if ((camPos != NULL) && (camFov != NULL)) {
        sp40 = Cs_Geo(&interpState->curPos, camPos);
        sp40.r = interpState->unk_20 / tanf(DEG_TO_RAD(*camFov));
        *camPos = Cs_AddGeo(&interpState->curPos, &sp40);
    }
    if (camFov != NULL) {
        *camFov += (miscCmd->fov - interpState->initFov) * lerp;
    }
    if (camRoll != NULL) {
        s16 targetRoll = CAM_DEG_TO_BINANG(miscCmd->roll);
        s16 rollDiffToTarget = (s16)(targetRoll - (s16)interpState->initRoll);

        *camRoll += (s16)(rollDiffToTarget * lerp);
    }
    if (interpState->curFrame >= pointCmd->duration) {
        interpState->type = CS_CAM_INTERP_OFF;
        return 1;
    }
    return 0;
}

static s16 CutsceneCamera_Interp_None(Vec3f* camPos, f32* camFov, s16* camRoll, const CsCmdCamPoint* pointCmd,
                                      const CsCmdCamMisc* miscCmd, CutsceneCameraInterp* interpState) {
    if (interpState->type != CS_CAM_INTERP_NONE) {
        interpState->type = CS_CAM_INTERP_NONE;
        interpState->waypoint = 0;
        interpState->curFrame = 0;
        interpState->duration = 1;
    }
    interpState->curFrame++;
    if (interpState->curFrame >= pointCmd->duration) {
        interpState->type = CS_CAM_INTERP_OFF;
        return 1;
    }
    return 0;
}

static s16 CutsceneCamera_Interp_Set(Vec3f* camPos, f32* camFov, s16* camRoll, const CsCmdCamPoint* pointCmd,
                                     const CsCmdCamMisc* miscCmd, CutsceneCameraInterp* interpState) {
    if (interpState->type != CS_CAM_INTERP_SET) {
        interpState->type = CS_CAM_INTERP_SET;
        interpState->waypoint = 0;
        interpState->curFrame = 0;
        interpState->duration = 1;
        if (camFov != NULL) {
            *camFov = miscCmd->fov;
        }
        if (camRoll != NULL) {
            *camRoll = CAM_DEG_TO_BINANG(miscCmd->roll);
        }
    }
    if (camPos != NULL) {
        camPos->x = pointCmd->pos.x;
        camPos->y = pointCmd->pos.y;
        camPos->z = pointCmd->pos.z;
    }
    interpState->curFrame++;
    if (interpState->curFrame >= pointCmd->duration) {
        interpState->type = CS_CAM_INTERP_OFF;
        return 1;
    }
    return 0;
}

static void func_801624EC(f32 u, f32* coeff) {
    f32 u1 = 1.0f - u;

    coeff[0] = u1 * u1 * 0.5f;
    coeff[1] = u * u1 + 0.5f;
    coeff[2] = u * u * 0.5f;
}

static s16 CutsceneCamera_Interp_MultiPointQuadratic(Vec3f* camPos, f32* camFov, s16* camRoll,
                                                     const CsCmdCamPoint* pointCmd, const CsCmdCamMisc* miscCmd,
                                                     CutsceneCameraInterp* interpState) {
    f32 u;
    f32 coeff[3];
    s32 waypoints[3];
    s32 i;

    if (interpState->type != CS_CAM_INTERP_MP_QUAD) {
        interpState->type = CS_CAM_INTERP_MP_QUAD;
        interpState->waypoint = 0;
        interpState->duration = pointCmd->duration;
        interpState->curFrame = 0;
    }
    u = (f32)interpState->curFrame / pointCmd[interpState->waypoint + 1].duration;
    for (i = 0; i < 3; i++) {
        waypoints[i] = ((interpState->waypoint + i) < (interpState->duration - 1)) ? (interpState->waypoint + i)
                                                                                   : (interpState->duration - 1);
    }
    func_801624EC(u, coeff);
    if (camPos != NULL) {
        camPos->x = (coeff[0] * pointCmd[waypoints[0]].pos.x) + (coeff[1] * pointCmd[waypoints[1]].pos.x) +
                    (coeff[2] * pointCmd[waypoints[2]].pos.x);
        camPos->y = (coeff[0] * pointCmd[waypoints[0]].pos.y) + (coeff[1] * pointCmd[waypoints[1]].pos.y) +
                    (coeff[2] * pointCmd[waypoints[2]].pos.y);
        camPos->z = (coeff[0] * pointCmd[waypoints[0]].pos.z) + (coeff[1] * pointCmd[waypoints[1]].pos.z) +
                    (coeff[2] * pointCmd[waypoints[2]].pos.z);
    }
    if (camFov != NULL) {
        *camFov = (coeff[0] * miscCmd[waypoints[0]].fov) + (coeff[1] * miscCmd[waypoints[1]].fov) +
                  (coeff[2] * miscCmd[waypoints[2]].fov);
    }
    if (camRoll != NULL) {
        s16 targetRolls[3];
        s32 sp28[2];

        for (i = 0; i < 3; i++) {
            targetRolls[i] = CAM_DEG_TO_BINANG(miscCmd[waypoints[i]].roll);
        }
        sp28[0] = (s16)(targetRolls[1] - targetRolls[0]);
        sp28[1] = sp28[0] + (s16)(targetRolls[2] - targetRolls[1]);
        *camRoll = targetRolls[0] + (s32)((coeff[1] * sp28[0]) + (coeff[2] * sp28[1]));
    }
    interpState->curFrame++;
    if (interpState->curFrame == pointCmd[interpState->waypoint + 1].duration) {
        interpState->waypoint++;
        interpState->curFrame = 0;
        if (interpState->waypoint >= (interpState->duration - 2)) {
            interpState->type = CS_CAM_INTERP_OFF;
            return interpState->duration;
        }
    }
    return 0;
}

static void func_801629BC(f32 u, f32* coeff) {
    coeff[0] = (1.0f - u) * (1.0f - u) * (1.0f - u) * (1.0f / 6.0f);
    coeff[1] = ((u * u * u * 0.5f) - u * u) + (2.0f / 3.0f);
    coeff[2] = (u * u * u * -0.5f) + (u * u * 0.5f) + (u * 0.5f) + (1.0f / 6.0f);
    coeff[3] = u * u * u * (1.0f / 6.0f);
}

static s16 CutsceneCamera_Interp_MultiPointCubic(Vec3f* camPos, f32* camFov, s16* camRoll,
                                                 const CsCmdCamPoint* pointCmd, const CsCmdCamMisc* miscCmd,
                                                 CutsceneCameraInterp* interpState) {
    f32 u;
    f32 coeff[4];
    s32 waypoints[4];
    s32 i;

    if (interpState->type != CS_CAM_INTERP_MP_CUBIC) {
        interpState->type = CS_CAM_INTERP_MP_CUBIC;
        interpState->waypoint = 0;
        interpState->duration = pointCmd->duration;
        interpState->curFrame = 0;
    }
    u = (f32)interpState->curFrame / pointCmd[interpState->waypoint + 1].duration;
    for (i = 0; i < 4; i++) {
        waypoints[i] = ((interpState->waypoint + i) < (interpState->duration - 1)) ? (interpState->waypoint + i)
                                                                                   : (interpState->duration - 1);
    }
    func_801629BC(u, coeff);
    if (camPos != NULL) {
        camPos->x = (coeff[0] * pointCmd[waypoints[0]].pos.x) + (coeff[1] * pointCmd[waypoints[1]].pos.x) +
                    (coeff[2] * pointCmd[waypoints[2]].pos.x) + (coeff[3] * pointCmd[waypoints[3]].pos.x);
        camPos->y = (coeff[0] * pointCmd[waypoints[0]].pos.y) + (coeff[1] * pointCmd[waypoints[1]].pos.y) +
                    (coeff[2] * pointCmd[waypoints[2]].pos.y) + (coeff[3] * pointCmd[waypoints[3]].pos.y);
        camPos->z = (coeff[0] * pointCmd[waypoints[0]].pos.z) + (coeff[1] * pointCmd[waypoints[1]].pos.z) +
                    (coeff[2] * pointCmd[waypoints[2]].pos.z) + (coeff[3] * pointCmd[waypoints[3]].pos.z);
    }
    if (camFov != NULL) {
        *camFov = (coeff[0] * miscCmd[waypoints[0]].fov) + (coeff[1] * miscCmd[waypoints[1]].fov) +
                  (coeff[2] * miscCmd[waypoints[2]].fov) + (coeff[3] * miscCmd[waypoints[3]].fov);
    }
    if (camRoll != NULL) {
        s16 targetRolls[4];
        s32 sp2C[3];

        for (i = 0; i < 4; i++) {
            targetRolls[i] = CAM_DEG_TO_BINANG(miscCmd[waypoints[i]].roll);
        }
        sp2C[0] = (s16)(targetRolls[1] - targetRolls[0]);
        sp2C[1] = sp2C[0] + (s16)(targetRolls[2] - targetRolls[1]);
        sp2C[2] = sp2C[1] + (s16)(targetRolls[3] - targetRolls[2]);
        *camRoll = targetRolls[0] + (s32)((coeff[1] * sp2C[0]) + (coeff[2] * sp2C[1]) + (coeff[3] * sp2C[2]));
    }
    interpState->curFrame++;
    if (interpState->curFrame == pointCmd[interpState->waypoint + 1].duration) {
        interpState->curFrame = 0;
        interpState->waypoint++;
        if (interpState->waypoint >= (interpState->duration - 3)) {
            interpState->type = CS_CAM_INTERP_OFF;
            return interpState->duration;
        }
    }
    return 0;
}

static CsCamInterpolateCallback CutsceneCamera_Interpolate(u8 interpType) {
    switch (interpType) {
        case CS_CAM_INTERP_NONE:
            return CutsceneCamera_Interp_None;
        case CS_CAM_INTERP_MP_QUAD:
            return CutsceneCamera_Interp_MultiPointQuadratic;
        case CS_CAM_INTERP_MP_CUBIC:
            return CutsceneCamera_Interp_MultiPointCubic;
        case CS_CAM_INTERP_SET:
            return CutsceneCamera_Interp_Set;
        case CS_CAM_INTERP_LINEAR:
            return CutsceneCamera_Interp_Linear;
        case CS_CAM_INTERP_SCALE:
            return CutsceneCamera_Interp_Scale;
        case CS_CAM_INTERP_GEO:
            return CutsceneCamera_Interp_Geo;
        default: // CS_CAM_INTERP_OFF (and MM's unused one)
            return CutsceneCamera_Interp_Off;
    }
}

/** MM's relativeTo: the point is relative to Link (1-3) or the camera's target (4, 5). */
static void Cs_RelBefore(s16 rel, Vec3f* pos, Player* player, Actor* target) {
    switch (rel) {
        case CS_CAM_REL_2:
            Cs_Diff(&player->actor.world, pos, pos, false);
            break;
        case CS_CAM_REL_1:
        case CS_CAM_REL_3:
            Cs_Diff(&player->actor.world, pos, pos, true);
            break;
        case CS_CAM_REL_4:
            if (target != NULL) {
                Cs_Diff(&target->world, pos, pos, true);
            }
            break;
        case CS_CAM_REL_5:
            if (target != NULL) {
                Cs_Diff(&target->world, pos, pos, false);
            }
            break;
    }
}

static void Cs_RelAfter(s16 rel, Vec3f* pos, Player* player, Actor* target) {
    switch (rel) {
        case CS_CAM_REL_2:
            Cs_Add(&player->actor.world, pos, pos, false);
            break;
        case CS_CAM_REL_3:
            Cs_Add(&player->actor.world, pos, pos, true);
            pos->y += func_80163660(&player->actor);
            break;
        case CS_CAM_REL_1:
            Cs_Add(&player->actor.world, pos, pos, true);
            break;
        case CS_CAM_REL_4:
            if (target != NULL) {
                Cs_Add(&target->world, pos, pos, true);
            }
            break;
        case CS_CAM_REL_5:
            if (target != NULL) {
                Cs_Add(&target->world, pos, pos, false);
            }
            break;
    }
}

static u8 CutsceneCamera_ProcessSpline(CutsceneCamera* csCamera) {
    s32 eyeFirst = true; // MM's sp5C: which of eye or at carries the fov and roll
    f32* camFov;
    s16* camRoll;
    CsCamInterpolateCallback interpHandler;
    Player* player;
    Actor* target;
    s16 numPoints;
    const CsCmdCamPoint* at;
    const CsCmdCamPoint* eye;

    if (csCamera->state == CS_CAM_STATE_DONE_SPLINE) {
        return false;
    }
    player = GET_PLAYER(csCamera->camera->play);
    target = csCamera->camera->target;
    if (csCamera->eyeCmd[csCamera->atInterp.curPoint].interpType <
        csCamera->atCmd[csCamera->eyeInterp.curPoint].interpType) {
        eyeFirst = false;
    }
    csCamera->eyeInterp.curPos = csCamera->camera->eye;
    csCamera->atInterp.curPos = csCamera->camera->at;

    camFov = eyeFirst ? NULL : &csCamera->camera->fov;
    camRoll = eyeFirst ? NULL : &csCamera->camera->roll;
    at = &csCamera->atCmd[csCamera->eyeInterp.curPoint];
    interpHandler = CutsceneCamera_Interpolate(at->interpType);
    Cs_RelBefore(at->relativeTo, &csCamera->camera->at, player, target);
    numPoints = interpHandler(&csCamera->camera->at, camFov, camRoll, at,
                              &csCamera->miscCmd[csCamera->eyeInterp.curPoint], &csCamera->eyeInterp);
    Cs_RelAfter(at->relativeTo, &csCamera->camera->at, player, target);
    csCamera->eyeInterp.curPoint += numPoints;

    camFov = eyeFirst ? &csCamera->camera->fov : NULL;
    camRoll = eyeFirst ? &csCamera->camera->roll : NULL;
    eye = &csCamera->eyeCmd[csCamera->atInterp.curPoint];
    interpHandler = CutsceneCamera_Interpolate(eye->interpType);
    Cs_RelBefore(eye->relativeTo, &csCamera->camera->eye, player, target);
    numPoints = interpHandler(&csCamera->camera->eye, camFov, camRoll, eye,
                              &csCamera->miscCmd[csCamera->atInterp.curPoint], &csCamera->atInterp);
    Cs_RelAfter(eye->relativeTo, &csCamera->camera->eye, player, target);
    csCamera->atInterp.curPoint += numPoints;

    if ((csCamera->eyeInterp.curPoint >= csCamera->eyeInterp.numEntries) ||
        (csCamera->atInterp.curPoint >= csCamera->atInterp.numEntries)) {
        return false;
    }
    return true;
}

static s32 CutsceneCamera_UpdateSplines(const u8* script, CutsceneCamera* csCamera) {
    const CsCmdCamSpline* spline;

    switch (csCamera->state) {
        case CS_CAM_STATE_DONE:
            return 0;
        case CS_CAM_STATE_PAUSE:
            return csCamera->nextSplineTimer;
        case CS_CAM_STATE_UPDATE_SPLINE:
            if (csCamera->updateSplineTimer <= csCamera->duration) {
                csCamera->updateSplineTimer++;
                if (csCamera->updateSplineTimer <= csCamera->duration) {
                    if (!CutsceneCamera_ProcessSpline(csCamera)) {
                        csCamera->state = CS_CAM_STATE_DONE_SPLINE;
                    }
                }
            }
            break;
        case CS_CAM_STATE_DONE_SPLINE:
            break;
        default: // CS_CAM_STATE_UPDATE_ALL
            if (csCamera->splineNeedsInit == true) {
                spline = (const CsCmdCamSpline*)&script[csCamera->cmdIndex];
                csCamera->atInterp.numEntries = csCamera->eyeInterp.numEntries = spline->numEntries;
                csCamera->duration = spline->duration;
                csCamera->cmdIndex += sizeof(CsCmdCamSpline);
                csCamera->atCmd = (const CsCmdCamPoint*)&script[csCamera->cmdIndex];
                csCamera->cmdIndex += (s16)(csCamera->eyeInterp.numEntries * sizeof(CsCmdCamPoint));
                csCamera->eyeCmd = (const CsCmdCamPoint*)&script[csCamera->cmdIndex];
                csCamera->cmdIndex += (s16)(csCamera->eyeInterp.numEntries * sizeof(CsCmdCamPoint));
                csCamera->miscCmd = (const CsCmdCamMisc*)&script[csCamera->cmdIndex];
                csCamera->cmdIndex += (s16)(csCamera->eyeInterp.numEntries * sizeof(CsCmdCamMisc));
                csCamera->eyeInterp.curPoint = csCamera->atInterp.curPoint = 0;
                csCamera->splineNeedsInit = false;
                csCamera->splineIndex++;
                csCamera->state = CS_CAM_STATE_UPDATE_ALL;
                csCamera->nextSplineTimer = csCamera->updateSplineTimer = 0;
                csCamera->eyeInterp.type = csCamera->atInterp.type = CS_CAM_INTERP_OFF;
            }
            csCamera->nextSplineTimer++;
            if (csCamera->updateSplineTimer <= csCamera->duration) {
                csCamera->updateSplineTimer++;
                if (csCamera->updateSplineTimer <= csCamera->duration) {
                    if (!CutsceneCamera_ProcessSpline(csCamera)) {
                        csCamera->state = CS_CAM_STATE_DONE_SPLINE;
                    }
                }
            }
            break;
    }
    if (csCamera->nextSplineTimer > csCamera->duration) {
        csCamera->splineNeedsInit = true;
        spline = (const CsCmdCamSpline*)&script[csCamera->cmdIndex];
        if (spline->numEntries == -1) {
            csCamera->state = CS_CAM_STATE_DONE;
            return 0;
        }
    }
    return csCamera->nextSplineTimer;
}

static void CutsceneCamera_SetState(s16 state) {
    if (sCurCsCamera->state == CS_CAM_STATE_UPDATE_ALL) {
        sCurCsCamera->state = state;
    }
}

static void CutsceneCamera_Reset(void) {
    sCurCsCamera->state = CS_CAM_STATE_UPDATE_ALL;
}

/* ---------------------------------------------------------------------------------------------- */
/* MM's z_demo.c: the commands                                                                     */

static void CutsceneCmd_Misc(PlayState* play, NvMmCutsceneContext* csCtx, const CsCmdGeneric* cmd) {
    s32 isFirstFrame;

    if (!((csCtx->curFrame >= cmd->startFrame) &&
          ((csCtx->curFrame < cmd->endFrame) || (cmd->endFrame == cmd->startFrame)))) {
        return;
    }
    isFirstFrame = (csCtx->curFrame == cmd->startFrame);
    switch (cmd->type) {
        case CS_MISC_STOP_CUTSCENE:
            if (isFirstFrame && (csCtx->state != NV_MM_CS_STATE_RUN_UNSTOPPABLE)) {
                csCtx->state = NV_MM_CS_STATE_STOP;
            }
            break;
        case CS_MISC_EARTHQUAKE_MEDIUM:
        case CS_MISC_EARTHQUAKE_STRONG:
        case CS_MISC_EARTHQUAKE_WEAK:
            if (isFirstFrame) {
                sQuakeIndex = Quake_Add(GET_ACTIVE_CAM(play), 6);
                Quake_SetSpeed(sQuakeIndex, (cmd->type == CS_MISC_EARTHQUAKE_STRONG) ? 30000 : 22000);
                if (cmd->type == CS_MISC_EARTHQUAKE_STRONG) {
                    Quake_SetQuakeValues(sQuakeIndex, 20, 10, 0, 0);
                } else if (cmd->type == CS_MISC_EARTHQUAKE_MEDIUM) {
                    Quake_SetQuakeValues(sQuakeIndex, 6, 4, 0, 0);
                } else {
                    Quake_SetQuakeValues(sQuakeIndex, 2, 1, 0, 0);
                }
                Quake_SetCountdown(sQuakeIndex, 800);
            }
            break;
        case CS_MISC_EARTHQUAKE_STOP:
            if (isFirstFrame) {
                Quake_RemoveFromIdx(sQuakeIndex);
            }
            break;
        case CS_MISC_HALT_ALL_ACTORS:
        case CS_MISC_RESUME_ALL_ACTORS: // (OoT has no haltAllActors: MM's cutscenes hold Link only here)
            break;
        case CS_MISC_FINALE:
            csCtx->curFrame = cmd->startFrame - 1; // (runs on)
            break;
        default:
            break;
    }
}

static void CutsceneCmd_Transition(PlayState* play, NvMmCutsceneContext* csCtx, const CsCmdGeneric* cmd) {
    f32 lerp;
    u8 rgb[3] = { 0, 0, 0 };
    s32 in;

    if (!((csCtx->curFrame >= cmd->startFrame) && (cmd->endFrame >= csCtx->curFrame))) {
        return;
    }
    play->envCtx.fillScreen = true;
    lerp = Environment_LerpWeight(cmd->endFrame, cmd->startFrame, csCtx->curFrame);
    switch (cmd->type) {
        case CS_TRANS_GRAY_FILL_IN:
        case CS_TRANS_GRAY_FILL_OUT:
            rgb[0] = rgb[1] = rgb[2] = 160;
            in = (cmd->type == CS_TRANS_GRAY_FILL_IN);
            break;
        case CS_TRANS_BLUE_FILL_IN:
        case CS_TRANS_BLUE_FILL_OUT:
            rgb[2] = 255;
            in = (cmd->type == CS_TRANS_BLUE_FILL_IN);
            break;
        case CS_TRANS_RED_FILL_OUT:
        case CS_TRANS_RED_FILL_IN:
            rgb[0] = 255;
            in = (cmd->type == CS_TRANS_RED_FILL_IN);
            break;
        case CS_TRANS_GREEN_FILL_OUT:
        case CS_TRANS_GREEN_FILL_IN:
            rgb[1] = 255;
            in = (cmd->type == CS_TRANS_GREEN_FILL_IN);
            break;
        case CS_TRANS_BLACK_FILL_OUT:
        case CS_TRANS_BLACK_FILL_IN:
            in = (cmd->type == CS_TRANS_BLACK_FILL_IN);
            break;
        case CS_TRANS_GRAY_TO_BLACK:
            play->envCtx.screenFillColor[0] = play->envCtx.screenFillColor[1] = play->envCtx.screenFillColor[2] =
                (1.0f - lerp) * 160.0f;
            play->envCtx.screenFillColor[3] = 255;
            return;
        case CS_TRANS_BLACK_TO_GRAY:
            play->envCtx.screenFillColor[0] = play->envCtx.screenFillColor[1] = play->envCtx.screenFillColor[2] =
                160.0f * lerp;
            play->envCtx.screenFillColor[3] = 255;
            return;
        default: // (CS_TRANS_TRIGGER_INSTANCE: MM's transition instance; not here)
            return;
    }
    play->envCtx.screenFillColor[0] = rgb[0];
    play->envCtx.screenFillColor[1] = rgb[1];
    play->envCtx.screenFillColor[2] = rgb[2];
    play->envCtx.screenFillColor[3] = in ? (255.0f * lerp) : ((1.0f - lerp) * 255.0f);
}

static void CutsceneCmd_Text(PlayState* play, NvMmCutsceneContext* csCtx, const CsCmdText* cmd) {
    static s32 sCutsceneTextboxType = 0;
    u8 talkState;
    u16 endFrame;

    if ((csCtx->curFrame <= cmd->startFrame) || (csCtx->curFrame > cmd->endFrame)) {
        return;
    }
    if (cmd->type != CS_TEXT_OCARINA_ACTION) {
        if (sCurTextId != cmd->textId) {
            if (sCutsceneTextboxType == CS_TEXT_TYPE_3) {
                csCtx->curFrame--;
            }
            sCutsceneTextboxType = CS_TEXT_TYPE_1;
            sCurTextId = cmd->textId;
            Message_StartTextbox(play, NV_MM_TEXT(cmd->textId), NULL); // (MM's masks/remains choices: the plain id)
            return;
        }
    } else {
        if (sCurOcarinaAction != cmd->textId) { // (MM's ocarina staff: not here)
            sCutsceneTextboxType = CS_TEXT_OCARINA_ACTION;
            sCurOcarinaAction = cmd->textId;
            return;
        }
    }
    if (csCtx->curFrame >= cmd->endFrame) {
        // a textbox still open holds the cutscene on its last frame
        endFrame = csCtx->curFrame;
        talkState = Message_GetState(&play->msgCtx);
        if ((talkState != TEXT_STATE_CLOSING) && (talkState != TEXT_STATE_NONE) &&
            (talkState != TEXT_STATE_SONG_DEMO_DONE) && (talkState != TEXT_STATE_8)) {
            csCtx->curFrame--;
            if ((talkState == TEXT_STATE_CHOICE) && Message_ShouldAdvance(play)) {
                u16 next = (play->msgCtx.choiceIndex == 0) ? cmd->altTextId1 : cmd->altTextId2;
                u16 other = (play->msgCtx.choiceIndex == 0) ? cmd->altTextId2 : cmd->altTextId1;

                if (next != 0xFFFF) {
                    Message_ContinueTextbox(play, NV_MM_TEXT(next));
                    if (cmd->type == CS_TEXT_TYPE_3) {
                        sCutsceneTextboxType = CS_TEXT_TYPE_3;
                        if (other != 0xFFFF) {
                            csCtx->curFrame++;
                        }
                    }
                } else {
                    Message_CloseTextbox(play);
                    csCtx->curFrame++;
                }
            }
        }
        if ((talkState == TEXT_STATE_CLOSING) && (sCutsceneTextboxType == CS_TEXT_TYPE_3)) {
            csCtx->curFrame--;
            sCurTextId++;
        }
        if (endFrame == csCtx->curFrame) {
            sCurTextId = 0;
            sCurOcarinaAction = 0;
            CutsceneCamera_Reset();
        } else {
            CutsceneCamera_SetState(CS_CAM_STATE_UPDATE_SPLINE);
        }
    }
}

static void Cutscene_SetActorCue(NvMmCutsceneContext* csCtx, const u8** script, s16 cueChannel) {
    s32 i;
    s32 numCues;

    memcpy(&numCues, *script, sizeof(numCues));
    *script += sizeof(numCues);
    for (i = 0; i < numCues; i++) {
        const NvMmCsActorCue* cue = (const NvMmCsActorCue*)(*script);

        if ((csCtx->curFrame >= cue->startFrame) && (csCtx->curFrame < cue->endFrame)) {
            csCtx->actorCues[cueChannel] = cue;
        }
        *script += sizeof(NvMmCsActorCue);
    }
}

static s32 Cs_CmdSize(u32 cmdType) { // each command's size (MM's structs)
    switch (cmdType) {
        case CS_CMD_TEXT:
        case 0x9B: // CS_CMD_TRANSITION_GENERAL
        case 0x9C: // CS_CMD_FADE_OUT_SEQ
        case CS_CMD_TIME:
        case 400: // CS_CMD_RUMBLE
            return 12;
        default:
            return 8;
    }
}

/** MM's Cutscene_ProcessScript: every command list, once a frame. */
static void Cutscene_ProcessScript(PlayState* play, NvMmCutsceneContext* csCtx, const u8* script) {
    s32 i;
    s32 j;
    s32 totalEntries;
    u32 cmdType;
    s32 cmdEntries;
    s32 csFrameCount;

    memcpy(&totalEntries, script, 4);
    script += 4;
    memcpy(&csFrameCount, script, 4);
    script += 4;
    if ((csCtx->curFrame > (u16)csFrameCount) && (play->transitionTrigger != TRANS_TRIGGER_START) &&
        (csCtx->state != NV_MM_CS_STATE_RUN_UNSTOPPABLE)) {
        csCtx->state = NV_MM_CS_STATE_STOP;
        return;
    }
    for (i = 0; i < totalEntries; i++) {
        memcpy(&cmdType, script, 4);
        script += 4;
        if (cmdType == CS_CAM_STOP) {
            break;
        }
        if (((cmdType >= 100) && (cmdType <= 149)) || (cmdType == CS_CMD_ACTOR_CUE_201) ||
            ((cmdType >= 450) && (cmdType <= 599))) { // an actor cue list: on the channel for its type
            for (j = 0; j < ARRAY_COUNT(sCueTypeList); j++) {
                if ((sCueTypeList[j] == (u16)cmdType) || (sCueTypeList[j] == 0)) {
                    sCueTypeList[j] = cmdType;
                    Cutscene_SetActorCue(csCtx, &script, j);
                    break;
                }
            }
            continue;
        }
        switch (cmdType) {
            case CS_CMD_CAMERA_SPLINE: {
                s32 cmdBytes;

                memcpy(&cmdBytes, script, 4);
                CutsceneCamera_UpdateSplines(script + 4, &sCutsceneCameraInfo);
                script += cmdBytes + 4;
                break;
            }
            case CS_CMD_PLAYER_CUE:
                memcpy(&cmdEntries, script, 4);
                script += 4;
                for (j = 0; j < cmdEntries; j++) {
                    const NvMmCsActorCue* cue = (const NvMmCsActorCue*)script;

                    if ((cue->startFrame <= csCtx->curFrame) && (csCtx->curFrame < cue->endFrame)) {
                        csCtx->playerCue = cue;
                    }
                    script += sizeof(NvMmCsActorCue);
                }
                break;
            default:
                memcpy(&cmdEntries, script, 4);
                script += 4;
                for (j = 0; j < cmdEntries; j++) {
                    switch (cmdType) {
                        case CS_CMD_MISC:
                            CutsceneCmd_Misc(play, csCtx, (const CsCmdGeneric*)script);
                            break;
                        case CS_CMD_TRANSITION:
                            CutsceneCmd_Transition(play, csCtx, (const CsCmdGeneric*)script);
                            break;
                        case CS_CMD_TEXT:
                            if (((const CsCmdText*)script)->textId != 0xFFFF) {
                                CutsceneCmd_Text(play, csCtx, (const CsCmdText*)script);
                            }
                            break;
                        case CS_CMD_START_SEQ: { // MM's CutsceneCmd_StartSequence
                            void NvMmAudio_CsStartSeq(s32 mmSeqId);
                            const CsCmdGeneric* c = (const CsCmdGeneric*)script;

                            if (csCtx->curFrame == c->startFrame) {
                                NvMmAudio_CsStartSeq(c->type - 1);
                            }
                            break;
                        }
                        case CS_CMD_STOP_SEQ: {
                            void NvMmAudio_CsStopSeq(s32 mmSeqId);
                            const CsCmdGeneric* c = (const CsCmdGeneric*)script;

                            if ((csCtx->curFrame >= c->startFrame) && (csCtx->curFrame <= c->endFrame)) {
                                NvMmAudio_CsStopSeq(c->type - 1);
                            }
                            break;
                        }
                        case CS_CMD_FADE_OUT_SEQ: {
                            void NvMmAudio_CsFadeOutSeq(s32 fanfare, u8 frames);
                            const CsCmdGeneric* c = (const CsCmdGeneric*)script;

                            if ((csCtx->curFrame == c->startFrame) && (csCtx->curFrame < c->endFrame)) {
                                NvMmAudio_CsFadeOutSeq(c->type == 2, c->endFrame - c->startFrame); // (MM: 2 the fanfare)
                            }
                            break;
                        }
                        case CS_CMD_DESTINATION:
                        case CS_CMD_TIME: {
                            const CsCmdGeneric* c = (const CsCmdGeneric*)script;

                            if ((csCtx->curFrame == c->startFrame) && (getenv("NV_LOG") != NULL)) {
                                printf("NVMM script command %u (not here) at frame %u\n", (unsigned)cmdType,
                                       (unsigned)c->startFrame);
                                fflush(stdout);
                            }
                            break;
                        }
                        default: // (sequences, ambience, light settings, rumble, ...: not here)
                            break;
                    }
                    script += Cs_CmdSize(cmdType);
                }
                break;
        }
    }
}

/* ---------------------------------------------------------------------------------------------- */
/* MM's handlers                                                                                   */

static s32 Cutscene_StepTimer(NvMmCutsceneContext* csCtx, f32 target) {
    return Math_StepToF(&csCtx->timer, target, 0.1f);
}

/** Link where his cue puts him (OoT's Player doesn't know MM's cues: placed, and moved along). */
static void NvMmCutscene_PlayerCue(PlayState* play) {
    Player* player = GET_PLAYER(play);
    const NvMmCsActorCue* cue = sCsCtx.playerCue;

    player->actor.freezeTimer = 2;
    if (cue == NULL) {
        return;
    }
    if ((cue != sLastPlayerCue) || (cue->startPos[0] != cue->endPos[0]) || (cue->startPos[1] != cue->endPos[1]) ||
        (cue->startPos[2] != cue->endPos[2])) {
        f32 lerp = Environment_LerpWeight(cue->endFrame, cue->startFrame, sCsCtx.curFrame);

        player->actor.world.pos.x = LERPIMP((f32)cue->startPos[0], (f32)cue->endPos[0], lerp);
        player->actor.world.pos.y = LERPIMP((f32)cue->startPos[1], (f32)cue->endPos[1], lerp);
        player->actor.world.pos.z = LERPIMP((f32)cue->startPos[2], (f32)cue->endPos[2], lerp);
        player->actor.shape.rot.y = player->actor.world.rot.y = player->yaw = cue->rot[1];
        player->actor.prevPos = player->actor.world.pos;
    }
    sLastPlayerCue = cue;
}

static void CutsceneHandler_RunScript(PlayState* play) {
    if (sScripted) {
        sCsCtx.curFrame++;
        Cutscene_ProcessScript(play, &sCsCtx, sCsCtx.script);
    }
}

static void Cutscene_SetupScripted(PlayState* play) {
    if (sTrigger && (sCsCtx.state == NV_MM_CS_STATE_IDLE)) {
        sScripted = true;
    }
    if (sScripted && (sCsCtx.state == NV_MM_CS_STATE_IDLE)) {
        s16 NvMmCsMgr_GetCurrentSubCamId(s16 csId);
        Camera* cam;
        s32 i;

        sCurTextId = 0;
        sCurOcarinaAction = 0;
        sCsCtx.playerCue = NULL;
        sLastPlayerCue = NULL;
        for (i = 0; i < ARRAY_COUNT(sCsCtx.actorCues); i++) {
            sCsCtx.actorCues[i] = NULL;
        }
        sCsCtx.state = NV_MM_CS_STATE_START;
        sCsCtx.curFrame = 0xFFFF;
        sCsCtx.subCamId = NvMmCsMgr_GetCurrentSubCamId(127);
        cam = Play_GetCamera(play, sCsCtx.subCamId);
        sCsCam.play = play;
        sCsCam.target = (cam != NULL) ? cam->target : NULL;
        sCsCam.eye = (cam != NULL) ? cam->eye : GET_PLAYER(play)->actor.world.pos;
        sCsCam.at = (cam != NULL) ? cam->at : GET_PLAYER(play)->actor.world.pos;
        sCsCam.fov = (cam != NULL) ? cam->fov : 60.0f;
        sCsCam.roll = 0;
        CutsceneCamera_Init(&sCsCam, &sCutsceneCameraInfo);
        CutsceneHandler_RunScript(play);
        sTrigger = false;
    }
}

/** Each frame in Termina (from NvMmCsMgr_Update): MM's Cutscene_UpdateScripted. */
void NvMmCutscene_Update(PlayState* play) {
    Camera* cam;

    if (sTrigger && (play->transitionTrigger == TRANS_TRIGGER_START)) {
        sTrigger = false;
    }
    if (!sScripted && !sTrigger) {
        return;
    }
    Cutscene_SetupScripted(play);
    switch (sCsCtx.state) {
        case NV_MM_CS_STATE_START: // MM's CutsceneHandler_StartScript
            CutsceneHandler_RunScript(play);
            Interface_ChangeHudVisibilityMode(HUD_VISIBILITY_NOTHING);
            Letterbox_SetSizeTarget(32);
            if (Cutscene_StepTimer(&sCsCtx, 1.0f)) {
                sCsCtx.state = NV_MM_CS_STATE_RUN;
            }
            break;
        case NV_MM_CS_STATE_RUN:
        case NV_MM_CS_STATE_RUN_UNSTOPPABLE:
            CutsceneHandler_RunScript(play);
            break;
        case NV_MM_CS_STATE_STOP: // MM's CutsceneHandler_StopScript
            if (Cutscene_StepTimer(&sCsCtx, 0.0f)) {
                s16 NvMmCsMgr_Stop(s16 csId);
                s32 i;

                sCsCtx.playerCue = NULL;
                for (i = 0; i < ARRAY_COUNT(sCsCtx.actorCues); i++) {
                    sCsCtx.actorCues[i] = NULL;
                }
                sScripted = false;
                NvMmCsMgr_Stop(127); // CS_ID_GLOBAL_END
                sCsCtx.state = NV_MM_CS_STATE_IDLE;
                play->envCtx.fillScreen = false;
                if (getenv("NV_LOG") != NULL) {
                    printf("NVMM script %d ends\n", (int)sCsCtx.scriptIndex);
                    fflush(stdout);
                }
                return;
            }
            break;
        default:
            break;
    }
    if (sCsCtx.state != NV_MM_CS_STATE_IDLE) {
        NvMmCutscene_PlayerCue(play);
        cam = Play_GetCamera(play, sCsCtx.subCamId);
        if ((cam != NULL) && (sCsCtx.subCamId != CAM_ID_MAIN) &&
            (sCutsceneCameraInfo.splineIndex >= 0)) { // (the script's camera on the cutscene's sub-camera)
            Play_CameraSetAtEye(play, sCsCtx.subCamId, &sCsCam.at, &sCsCam.eye);
            Play_CameraSetFov(play, sCsCtx.subCamId, sCsCam.fov);
            cam->roll = sCsCam.roll;
        }
    }
}

/* ---------------------------------------------------------------------------------------------- */
/* For the actors (MM's actor utilities)                                                           */

static void Cs_CuePos(const NvMmCsActorCue* cue, Vec3f* start, Vec3f* end) {
    start->x = cue->startPos[0];
    start->y = cue->startPos[1];
    start->z = cue->startPos[2];
    end->x = cue->endPos[0];
    end->y = cue->endPos[1];
    end->z = cue->endPos[2];
}

void NvMmCutscene_ActorTranslate(Actor* actor, PlayState* play, s32 cueChannel) {
    const NvMmCsActorCue* cue = sCsCtx.actorCues[cueChannel];
    Vec3f startPos;
    Vec3f endPos;
    f32 lerp;

    Cs_CuePos(cue, &startPos, &endPos);
    lerp = Environment_LerpWeight(cue->endFrame, cue->startFrame, sCsCtx.curFrame);
    actor->world.pos.x = LERPIMP(startPos.x, endPos.x, lerp);
    actor->world.pos.y = LERPIMP(startPos.y, endPos.y, lerp);
    actor->world.pos.z = LERPIMP(startPos.z, endPos.z, lerp);
}

void NvMmCutscene_ActorTranslateAndYaw(Actor* actor, PlayState* play, s32 cueChannel) {
    NvMmCutscene_ActorTranslate(actor, play, cueChannel);
    actor->world.rot.y = sCsCtx.actorCues[cueChannel]->rot[1];
    actor->shape.rot.y = actor->world.rot.y;
}

void NvMmCutscene_ActorTranslateAndYawSmooth(Actor* actor, PlayState* play, s32 cueChannel) {
    Vec3f startPos;
    Vec3f endPos;

    Cs_CuePos(sCsCtx.actorCues[cueChannel], &startPos, &endPos);
    NvMmCutscene_ActorTranslate(actor, play, cueChannel);
    Math_SmoothStepToS(&actor->world.rot.y, Math_Vec3f_Yaw(&startPos, &endPos), 10, 0x3E8, 1);
    actor->shape.rot.y = actor->world.rot.y;
}

void NvMmCutscene_ActorTranslateXZAndYawSmooth(Actor* actor, PlayState* play, s32 cueChannel) {
    const NvMmCsActorCue* cue = sCsCtx.actorCues[cueChannel];
    Vec3f startPos;
    Vec3f endPos;
    f32 lerp;

    Cs_CuePos(cue, &startPos, &endPos);
    lerp = Environment_LerpWeight(cue->endFrame, cue->startFrame, sCsCtx.curFrame);
    actor->world.pos.x = startPos.x + (endPos.x - startPos.x) * lerp;
    actor->world.pos.z = startPos.z + (endPos.z - startPos.z) * lerp;
    Math_SmoothStepToS(&actor->world.rot.y, Math_Vec3f_Yaw(&startPos, &endPos), 10, 0x3E8, 1);
    actor->shape.rot.y = actor->world.rot.y;
}

s32 NvMmCutscene_GetCueChannel(PlayState* play, u16 cueType) {
    s32 i;
    s32 cueChannel = -1;

    for (i = 0; i < ARRAY_COUNT(sCueTypeList); i++) {
        if (cueType == sCueTypeList[i]) {
            cueChannel = i;
        }
    }
    return cueChannel;
}

s32 NvMmCutscene_IsCueInChannel(PlayState* play, u16 cueType) {
    if (sCsCtx.state != NV_MM_CS_STATE_IDLE) {
        s32 cueChannel = NvMmCutscene_GetCueChannel(play, cueType);

        if (cueChannel != -1) {
            return sCsCtx.actorCues[cueChannel] != NULL;
        }
    }
    return false;
}

u8 NvMmCutscene_IsPlaying(PlayState* play) {
    return sTrigger || (sCsCtx.state != NV_MM_CS_STATE_IDLE);
}
