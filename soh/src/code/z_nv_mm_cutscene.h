#ifndef Z_NV_MM_CUTSCENE_H
#define Z_NV_MM_CUTSCENE_H
/*
 * Nightmareverse: MM's scripted cutscenes (z_nv_mm_cutscene.c), MM's z_demo.c for the ported actors:
 * the same names after the prefix (MM's play->csCtx is NvMmCutscene_Ctx()).
 */
#include "global.h"

typedef struct {
    /* 0x00 */ u16 id; // "dousa": what the actor does now
    /* 0x02 */ u16 startFrame;
    /* 0x04 */ u16 endFrame;
    /* 0x06 */ u16 rot[3]; // MM's Vec3us rot (x, y, z)
    /* 0x0C */ s32 startPos[3];
    /* 0x18 */ s32 endPos[3];
    /* 0x24 */ f32 normal[3];
} NvMmCsActorCue; // MM's CsCmdActorCue, size 0x30

typedef enum {
    NV_MM_CS_STATE_IDLE,
    NV_MM_CS_STATE_START,
    NV_MM_CS_STATE_RUN,
    NV_MM_CS_STATE_STOP,
    NV_MM_CS_STATE_RUN_UNSTOPPABLE
} NvMmCutsceneState;

typedef struct {
    u8 state;
    u16 curFrame;
    f32 timer;
    s16 subCamId;
    s32 scriptIndex;
    const u8* script;
    const NvMmCsActorCue* playerCue;
    const NvMmCsActorCue* actorCues[10];
} NvMmCutsceneContext; // MM's CutsceneContext (the parts actors read)

NvMmCutsceneContext* NvMmCutscene_Ctx(void);
s32 NvMmCutscene_GetCueChannel(PlayState* play, u16 cueType);
s32 NvMmCutscene_IsCueInChannel(PlayState* play, u16 cueType);
u8 NvMmCutscene_IsPlaying(PlayState* play);
void NvMmCutscene_ActorTranslate(Actor* actor, PlayState* play, s32 cueChannel);
void NvMmCutscene_ActorTranslateAndYaw(Actor* actor, PlayState* play, s32 cueChannel);
void NvMmCutscene_ActorTranslateAndYawSmooth(Actor* actor, PlayState* play, s32 cueChannel);
void NvMmCutscene_ActorTranslateXZAndYawSmooth(Actor* actor, PlayState* play, s32 cueChannel);

// (for z_nv_mm_csmgr.c)
void NvMmCutscene_Load(PlayState* play);
void NvMmCutscene_StartScripted(PlayState* play, u8 scriptIndex);
void NvMmCutscene_Update(PlayState* play);
s32 NvMmCutscene_ScriptCount(void);
s32 NvMmCutscene_ScriptSpawn(s32 scriptIndex, u8* spawnFlags);

#endif
