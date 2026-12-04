/*
 * Nightmareverse: MM's rock and bush circles (Obj_Mure2, MM id 0x0B3), ported closely (mm/README.md "The
 * field's scenery"). It makes its ring of MM's rocks (En_Ishi, z_nv_mm_ishi.c) or bushes (En_Kusa,
 * z_nv_mm_kusa.c) as Link comes within 1600 units, takes them away past 1705, and remembers the ones
 * lifted or broken until the room is left.
 */
#include "global.h"

s32 NvMmActor_Id(s32 mmId);

#define MM_EN_KUSA 0x090
#define MM_EN_ISHI 0x0B0

#define OBJ_MURE2_CHILD_MAX 12
#define OBJ_MURE2_GET_CHILD_TYPE(thisx) ((thisx)->params & 3)
#define OBJ_MURE2_GET_CHILD_UPPER_PARAMS(thisx) ((((thisx)->params) >> 8) & 0x1F)

#define OBJ_MURE2_CHILD_COUNT_BUSH_RING 9
#define OBJ_MURE2_CHILD_COUNT_BUSH_SCATTERED 12
#define OBJ_MURE2_CHILD_COUNT_ROCK_RING 8

typedef enum {
    OBJMURE2_CHILDTYPE_BUSH_RING,
    OBJMURE2_CHILDTYPE_BUSH_SCATTERED,
    OBJMURE2_CHILDTYPE_ROCK_RING,
    OBJMURE2_CHILDTYPE_MAX
} Mure2ChildType;

struct NvMmMure2;
typedef void (*NvMmMure2ActionFunc)(struct NvMmMure2*, PlayState*);

typedef struct NvMmMure2 {
    Actor actor;
    NvMmMure2ActionFunc actionFunc;
    Actor* actors[OBJ_MURE2_CHILD_MAX];
    u16 spawnFlags;
    f32 rangeMultiplier;
} NvMmMure2;

const size_t gNvMmMure2Size = sizeof(NvMmMure2);

static void NvMmMure2_WaitForPlayerInRange(NvMmMure2* this, PlayState* play);
static void NvMmMure2_WaitForPlayerOutOfRange(NvMmMure2* this, PlayState* play);

static f32 sActivationRangesSq[OBJMURE2_CHILDTYPE_MAX] = { SQ(1600.0f), SQ(1600.0f), SQ(1600.0f) };
static f32 sDeactivationRangesSq[OBJMURE2_CHILDTYPE_MAX] = { SQ(1705.0f), SQ(1705.0f), SQ(1705.0f) };

static s16 sChildCounts[OBJMURE2_CHILDTYPE_MAX] = {
    OBJ_MURE2_CHILD_COUNT_BUSH_RING,
    OBJ_MURE2_CHILD_COUNT_BUSH_SCATTERED,
    OBJ_MURE2_CHILD_COUNT_ROCK_RING,
};

static s16 sMmActorIds[OBJMURE2_CHILDTYPE_MAX] = { MM_EN_KUSA, MM_EN_KUSA, MM_EN_ISHI };

static struct {
    s16 distance;
    s16 angle;
} sScatteredBushSpawnInfo[OBJ_MURE2_CHILD_MAX] = {
    { 40, 0x0666 }, { 40, 0x2CCC }, { 40, 0x5999 },  { 40, -0x799A }, { 20, -0x4000 }, { 80, 0x1333 },
    { 80, 0x4000 }, { 80, 0x6CCC }, { 80, -0x6CCD }, { 80, -0x5334 }, { 80, -0x399A }, { 60, -0x2000 },
};

static void NvMmMure2_GetBushCircleSpawnPos(Vec3f pos[OBJ_MURE2_CHILD_MAX], NvMmMure2* this) {
    s32 i;

    Math_Vec3f_Copy(&pos[0], &this->actor.world.pos);
    for (i = 1; i < sChildCounts[OBJ_MURE2_GET_CHILD_TYPE(&this->actor)]; i++) {
        Math_Vec3f_Copy(&pos[i], &this->actor.world.pos);
        pos[i].x += 80.0f * Math_SinS((i - 1) * 0x2000);
        pos[i].z += 80.0f * Math_CosS((i - 1) * 0x2000);
    }
}

static void NvMmMure2_GetBushScatteredPos(Vec3f pos[OBJ_MURE2_CHILD_MAX], NvMmMure2* this) {
    s32 i;

    for (i = 0; i < sChildCounts[OBJ_MURE2_GET_CHILD_TYPE(&this->actor)]; i++) {
        Math_Vec3f_Copy(&pos[i], &this->actor.world.pos);
        pos[i].x += sScatteredBushSpawnInfo[i].distance * Math_CosS(sScatteredBushSpawnInfo[i].angle);
        pos[i].z -= sScatteredBushSpawnInfo[i].distance * Math_SinS(sScatteredBushSpawnInfo[i].angle);
    }
}

static void NvMmMure2_GetRocksSpawnPos(Vec3f pos[OBJ_MURE2_CHILD_MAX], NvMmMure2* this) {
    s32 i;

    for (i = 0; i < sChildCounts[OBJ_MURE2_GET_CHILD_TYPE(&this->actor)]; i++) {
        Math_Vec3f_Copy(&pos[i], &this->actor.world.pos);
        pos[i].x += 80.0f * Math_SinS(i * 0x2000);
        pos[i].z += 80.0f * Math_CosS(i * 0x2000);
    }
}

static s16 NvMmMure2_GetChildParams(NvMmMure2* this) {
    s32 upper = OBJ_MURE2_GET_CHILD_UPPER_PARAMS(&this->actor);

    if (OBJ_MURE2_GET_CHILD_TYPE(&this->actor) == OBJMURE2_CHILDTYPE_ROCK_RING) {
        return upper << 4;
    }
    return upper << 8;
}

typedef void (*NvMmMure2SpawnPosFunc)(Vec3f[OBJ_MURE2_CHILD_MAX], NvMmMure2*);
static NvMmMure2SpawnPosFunc sSpawnPosFuncs[OBJMURE2_CHILDTYPE_MAX] = {
    NvMmMure2_GetBushCircleSpawnPos,
    NvMmMure2_GetBushScatteredPos,
    NvMmMure2_GetRocksSpawnPos,
};

static void NvMmMure2_SpawnChildren(NvMmMure2* this, PlayState* play) {
    Mure2ChildType childType = OBJ_MURE2_GET_CHILD_TYPE(&this->actor);
    Vec3f spawnPos[OBJ_MURE2_CHILD_MAX];
    s16 childParams;
    s32 i;

    sSpawnPosFuncs[childType](spawnPos, this);
    childParams = NvMmMure2_GetChildParams(this);
    for (i = 0; i < sChildCounts[childType]; i++) {
        if (this->actors[i] != NULL) {
            continue;
        }
        if (((this->spawnFlags >> i) & 1) == 0) {
            // (MM's Actor_SpawnAsChildAndCutscene: the circle's cutscene and half-days are its own, unused here)
            this->actors[i] = Actor_SpawnAsChild(&play->actorCtx, &this->actor, play,
                                                 NvMmActor_Id(sMmActorIds[childType]), spawnPos[i].x, spawnPos[i].y,
                                                 spawnPos[i].z, this->actor.world.rot.x, 0, this->actor.world.rot.z,
                                                 childParams);
            if (this->actors[i] != NULL) {
                this->actors[i]->room = this->actor.room;
            }
        }
    }
}

static void NvMmMure2_KillChildren(NvMmMure2* this, PlayState* play) {
    s32 i;

    for (i = 0; i < sChildCounts[OBJ_MURE2_GET_CHILD_TYPE(&this->actor)]; i++) {
        if (((this->spawnFlags >> i) & 1) == 0) {
            if (this->actors[i] != NULL) {
                if (Actor_HasParent(this->actors[i], play)) {
                    this->spawnFlags |= 1 << i;
                } else {
                    Actor_Kill(this->actors[i]);
                }
                this->actors[i] = NULL;
            }
        } else {
            this->actors[i] = NULL;
        }
    }
}

static void NvMmMure2_ClearChildrenList(NvMmMure2* this) {
    s32 i;

    for (i = 0; i < sChildCounts[OBJ_MURE2_GET_CHILD_TYPE(&this->actor)]; i++) {
        if (this->actors[i] == NULL) {
            continue;
        }
        if ((((this->spawnFlags >> i) & 1) == 0) && (this->actors[i]->update == NULL)) {
            this->spawnFlags |= (1 << i);
            this->actors[i] = NULL;
        }
    }
}

static InitChainEntry sInitChain[] = {
    ICHAIN_F32(uncullZoneForward, 100, ICHAIN_CONTINUE),
    ICHAIN_F32(uncullZoneScale, 2100, ICHAIN_CONTINUE),
    ICHAIN_F32(uncullZoneDownward, 100, ICHAIN_STOP),
};

void NvMmMure2_Init(Actor* thisx, PlayState* play) {
    NvMmMure2* this = (NvMmMure2*)thisx;

    Actor_ProcessInitChain(&this->actor, sInitChain);
    if (play->csCtx.state != CS_STATE_IDLE) {
        this->actor.uncullZoneForward += 1200.0f;
    }
    this->actionFunc = NvMmMure2_WaitForPlayerInRange;
}

void NvMmMure2_Destroy(Actor* thisx, PlayState* play) {
}

static void NvMmMure2_WaitForPlayerInRange(NvMmMure2* this, PlayState* play) {
    if (Math3D_Dist1DSq(this->actor.projectedPos.x, this->actor.projectedPos.z) <
        sActivationRangesSq[OBJ_MURE2_GET_CHILD_TYPE(&this->actor)] * this->rangeMultiplier) {
        this->actor.flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED;
        NvMmMure2_SpawnChildren(this, play);
        this->actionFunc = NvMmMure2_WaitForPlayerOutOfRange;
    }
}

static void NvMmMure2_WaitForPlayerOutOfRange(NvMmMure2* this, PlayState* play) {
    NvMmMure2_ClearChildrenList(this);

    if ((sDeactivationRangesSq[OBJ_MURE2_GET_CHILD_TYPE(&this->actor)] * this->rangeMultiplier) <=
        Math3D_Dist1DSq(this->actor.projectedPos.x, this->actor.projectedPos.z)) {
        this->actor.flags &= ~ACTOR_FLAG_UPDATE_CULLING_DISABLED;
        NvMmMure2_KillChildren(this, play);
        this->actionFunc = NvMmMure2_WaitForPlayerInRange;
    }
}

void NvMmMure2_Update(Actor* thisx, PlayState* play) {
    NvMmMure2* this = (NvMmMure2*)thisx;

    if (play->csCtx.state == CS_STATE_IDLE) {
        this->rangeMultiplier = 1.0f;
    } else {
        this->rangeMultiplier = 4.0f;
    }
    this->actionFunc(this, play);
}
