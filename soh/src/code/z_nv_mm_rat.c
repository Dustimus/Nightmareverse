/*
 * Nightmareverse: MM's Real Bombchus (En_Rat, MM id 0x16F), ported closely (mm/README.md "MM's enemies"):
 * MM's model and animations (object_rat: a rat with a bomb for a tail, its fuse sparking), running about
 * its spot on any surface (walls and ceilings too: it turns onto the poly it runs into) until it sees
 * Link within its range (not with the Stone Mask), then rearing up and racing at him, blowing up when it
 * touches him or an enemy, is hit, runs off its surface, or after 150 frames (the field's kind); bounced
 * off his shield it flies back and blows up where it lands. Nuts stun it; the hookshot pulls it in. The
 * field's kind leaves a drop and tunnels back up at its spot 10 seconds later. Params: 0x8000 for the
 * field's kind, the low byte its range (x20 units; 0 or 0xFF: 350).
 * Not yet (mm/BACKLOG.md): MM's PLAYER_STATE3_100 (Deku Link hidden in a flower: it loses him), Tatl's
 * hint.
 */
#include "global.h"
#include <stdio.h>
#include <stdlib.h>
#include "nv_mm_sfx.h"
#include "nv_mm_enemy.h"
#include "overlays/actors/ovl_En_Bom/z_en_bom.h"

#define RAT(name) ("__OTR__mm/objects/object_rat/" name)
#define KEEP(name) ("__OTR__mm/objects/gameplay_keep/" name)
#define ANIM(name) ((AnimationHeader*)RAT(name))

MtxF* Matrix_GetCurrent(void);                                       // (sys_matrix.c: not in a header)
void func_800430A0(CollisionContext* colCtx, s32 bgId, Actor* actor); // MM's DynaPolyActor_TransformCarriedActor

#define EN_RAT_IS_OVERWORLD_TYPE(thisx) ((thisx)->params & 0x8000)
#define EN_RAT_GET_TYPE(thisx) ((thisx)->params)
#define EN_RAT_GET_ATTACK_RANGE(thisx) ((thisx)->params & 0xFF)

#define EN_RAT_TYPE_DUNGEON 0
#define EN_RAT_TYPE_OVERWORLD 1

#define REAL_BOMBCHU_LIMB_BODY 1
#define REAL_BOMBCHU_LIMB_TAIL_END 5
#define REAL_BOMBCHU_LIMB_MAX 10

#define EN_RAT_HOOK_STARTED -2
#define EN_RAT_HOOKED -1

struct NvMmRat;
typedef void (*NvMmRatFunc)(struct NvMmRat*, PlayState*);

typedef struct NvMmRat {
    Actor actor;
    SkelAnime skelAnime;
    NvMmRatFunc actionFunc;
    u8 hasLostTrackOfPlayer;
    u8 shouldRotateOntoSurfaces;
    s16 animLoopCounter;
    s16 timer; // Used for both exploding and reviving
    union {
        s16 stunTimer;
        s16 hookedState;
    } damageReaction;
    Vec3s jointTable[REAL_BOMBCHU_LIMB_MAX];
    Vec3s morphTable[REAL_BOMBCHU_LIMB_MAX];
    Vec3f axisForwards;
    Vec3f axisUp;
    Vec3f axisLeft;
    Vec3f smokePos;
    Vec3f sparkOffsets[2];
    f32 visualJitter;
    f32 attackRange;
    f32 revivePosY;
    s32 blure1Index;
    s32 blure2Index;
    ColliderJntSph collider; // MM's ColliderSphere: a joint-sphere collider with one sphere
    ColliderJntSphElement colliderElements[1];
} NvMmRat;

const size_t gNvMmRatSize = sizeof(NvMmRat);

void NvMmRat_Draw(Actor* thisx, PlayState* play);

static void NvMmRat_InitializeAxes(NvMmRat* this);
static void NvMmRat_UpdateRotation(NvMmRat* this);
static void NvMmRat_Revive(NvMmRat* this, PlayState* play);
static void NvMmRat_SetupIdle(NvMmRat* this);
static void NvMmRat_Idle(NvMmRat* this, PlayState* play);
static void NvMmRat_SetupSpottedPlayer(NvMmRat* this);
static void NvMmRat_SpottedPlayer(NvMmRat* this, PlayState* play);
static void NvMmRat_SetupChasePlayer(NvMmRat* this);
static void NvMmRat_ChasePlayer(NvMmRat* this, PlayState* play);
static void NvMmRat_Bounced(NvMmRat* this, PlayState* play);
static void NvMmRat_Explode(NvMmRat* this, PlayState* play);
static void NvMmRat_PostDetonation(NvMmRat* this, PlayState* play);

static Vec3f sZeroVec = { 0.0f, 0.0f, 0.0f };

static void NvMmRat_Log(NvMmRat* this, const char* what) {
    if (getenv("NV_LOG") != NULL) {
        printf("NVMM bombchu: %s (%.0f %.0f %.0f)\n", what, this->actor.world.pos.x, this->actor.world.pos.y,
               this->actor.world.pos.z);
        fflush(stdout);
    }
}

static ColliderJntSphElementInit sJntSphElementsInit[1] = {
    { { ELEMTYPE_UNK0, { 0xF7CFFFFF, 0x00, 0x08 }, { 0xF7CFFFFF, 0x00, 0x00 }, TOUCH_ON | TOUCH_SFX_HARD,
        BUMP_ON | BUMP_HOOKABLE, OCELEM_ON },
      { 1, { { 0, 0, 0 }, 23 }, 100 } },
};

static ColliderJntSphInit sJntSphInit = {
    { COLTYPE_NONE, AT_ON | AT_TYPE_ENEMY, AC_ON | AC_TYPE_PLAYER, OC1_ON | OC1_TYPE_ALL, OC2_TYPE_1,
      COLSHAPE_JNTSPH },
    ARRAY_COUNT(sJntSphElementsInit),
    sJntSphElementsInit,
};

#define EN_RAT_DMGEFF_NONE 0
#define EN_RAT_DMGEFF_STUN 1
#define EN_RAT_DMGEFF_HOOKSHOT 0xF // Pulls the Real Bombchu towards the player

static const u8 sDamageTable[32] = {
    /* Deku Nut       */ NV_MM_DMG_ENTRY(0, EN_RAT_DMGEFF_STUN),
    /* Deku Stick     */ NV_MM_DMG_ENTRY(1, EN_RAT_DMGEFF_NONE),
    /* Horse trample  */ NV_MM_DMG_ENTRY(1, EN_RAT_DMGEFF_NONE),
    /* Explosives     */ NV_MM_DMG_ENTRY(1, EN_RAT_DMGEFF_NONE),
    /* Zora boomerang */ NV_MM_DMG_ENTRY(1, EN_RAT_DMGEFF_NONE),
    /* Normal arrow   */ NV_MM_DMG_ENTRY(1, EN_RAT_DMGEFF_NONE),
    /* UNK_DMG_0x06   */ NV_MM_DMG_ENTRY(0, EN_RAT_DMGEFF_NONE),
    /* Hookshot       */ NV_MM_DMG_ENTRY(0, EN_RAT_DMGEFF_HOOKSHOT),
    /* Goron punch    */ NV_MM_DMG_ENTRY(1, EN_RAT_DMGEFF_NONE),
    /* Sword          */ NV_MM_DMG_ENTRY(1, EN_RAT_DMGEFF_NONE),
    /* Goron pound    */ NV_MM_DMG_ENTRY(1, EN_RAT_DMGEFF_NONE),
    /* Fire arrow     */ NV_MM_DMG_ENTRY(2, EN_RAT_DMGEFF_NONE),
    /* Ice arrow      */ NV_MM_DMG_ENTRY(2, EN_RAT_DMGEFF_NONE),
    /* Light arrow    */ NV_MM_DMG_ENTRY(2, EN_RAT_DMGEFF_NONE),
    /* Goron spikes   */ NV_MM_DMG_ENTRY(1, EN_RAT_DMGEFF_NONE),
    /* Deku spin      */ NV_MM_DMG_ENTRY(1, EN_RAT_DMGEFF_NONE),
    /* Deku bubble    */ NV_MM_DMG_ENTRY(1, EN_RAT_DMGEFF_NONE),
    /* Deku launch    */ NV_MM_DMG_ENTRY(2, EN_RAT_DMGEFF_NONE),
    /* UNK_DMG_0x12   */ NV_MM_DMG_ENTRY(0, EN_RAT_DMGEFF_STUN),
    /* Zora barrier   */ NV_MM_DMG_ENTRY(1, EN_RAT_DMGEFF_NONE),
    /* Normal shield  */ NV_MM_DMG_ENTRY(0, EN_RAT_DMGEFF_NONE),
    /* Light ray      */ NV_MM_DMG_ENTRY(0, EN_RAT_DMGEFF_NONE),
    /* Thrown object  */ NV_MM_DMG_ENTRY(1, EN_RAT_DMGEFF_NONE),
    /* Zora punch     */ NV_MM_DMG_ENTRY(1, EN_RAT_DMGEFF_NONE),
    /* Spin attack    */ NV_MM_DMG_ENTRY(1, EN_RAT_DMGEFF_NONE),
    /* Sword beam     */ NV_MM_DMG_ENTRY(0, EN_RAT_DMGEFF_NONE),
    /* Normal Roll    */ NV_MM_DMG_ENTRY(0, EN_RAT_DMGEFF_NONE),
    /* UNK_DMG_0x1B   */ NV_MM_DMG_ENTRY(0, EN_RAT_DMGEFF_NONE),
    /* UNK_DMG_0x1C   */ NV_MM_DMG_ENTRY(0, EN_RAT_DMGEFF_NONE),
    /* Unblockable    */ NV_MM_DMG_ENTRY(0, EN_RAT_DMGEFF_NONE),
    /* UNK_DMG_0x1E   */ NV_MM_DMG_ENTRY(0, EN_RAT_DMGEFF_NONE),
    /* Powder Keg     */ NV_MM_DMG_ENTRY(1, EN_RAT_DMGEFF_NONE),
};

static CollisionCheckInfoInit sColChkInfoInit = { 1, 30, 30, 50 };

static const char* sSparkTextures[] = {
    KEEP("gElectricSpark1Tex"),
    KEEP("gElectricSpark2Tex"),
    KEEP("gElectricSpark3Tex"),
    KEEP("gElectricSpark4Tex"),
};

static InitChainEntry sInitChain[] = {
    ICHAIN_VEC3F_DIV1000(scale, 15, ICHAIN_CONTINUE),
    ICHAIN_F32(targetArrowOffset, 5000, ICHAIN_STOP),
};

static EffectBlureInit2 sBlureInit = {
    0,
    0,
    0,
    { 250, 0, 0, 250 },
    { 200, 0, 0, 130 },
    { 150, 0, 0, 100 },
    { 100, 0, 0, 50 },
    16,
    0,
    0, // EFF_BLURE_DRAW_MODE_SIMPLE
    0,
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
};

/** MM's ColliderSphere: its one sphere set where MM's would be. */
static void NvMmRat_SetSphere(NvMmRat* this) {
    Sphere16* sph = &this->collider.elements[0].dim.worldSphere;

    sph->center.x = this->actor.world.pos.x + (this->axisUp.x * 10.0f);
    sph->center.y = this->actor.world.pos.y + (this->axisUp.y * 10.0f);
    sph->center.z = this->actor.world.pos.z + (this->axisUp.z * 10.0f);
    sph->radius = sJntSphElementsInit[0].dim.modelSphere.radius;
}

void NvMmRat_Init(Actor* thisx, PlayState* play) {
    NvMmRat* this = (NvMmRat*)thisx;
    s32 attackRange;

    Actor_ProcessInitChain(&this->actor, sInitChain);
    Collider_InitJntSph(play, &this->collider);
    Collider_SetJntSph(play, &this->collider, &this->actor, &sJntSphInit, this->colliderElements);
    this->collider.elements[0].dim.worldSphere.radius = sJntSphElementsInit[0].dim.modelSphere.radius;

    attackRange = EN_RAT_GET_ATTACK_RANGE(&this->actor);
    if (EN_RAT_IS_OVERWORLD_TYPE(&this->actor)) {
        this->actor.params = EN_RAT_TYPE_OVERWORLD;
    } else {
        this->actor.params = EN_RAT_TYPE_DUNGEON;
    }

    SkelAnime_InitFlex(play, &this->skelAnime, (FlexSkeletonHeader*)RAT("gRealBombchuSkel"),
                       ANIM("gRealBombchuRunAnim"), this->jointTable, this->morphTable, REAL_BOMBCHU_LIMB_MAX);
    ActorShape_Init(&this->actor.shape, 0.0f, ActorShadow_DrawCircle, 25.0f);

    if (EN_RAT_GET_TYPE(&this->actor) == EN_RAT_TYPE_DUNGEON) {
        Effect_Add(play, &this->blure1Index, EFFECT_BLURE2, 0, 0, &sBlureInit);
        Effect_Add(play, &this->blure2Index, EFFECT_BLURE2, 0, 0, &sBlureInit);
        this->timer = 30;
    } else {
        this->timer = 150;
    }

    CollisionCheck_SetInfo(&this->actor.colChkInfo, &gNvMmNoDamageTable, &sColChkInfoInit);
    NvMmRat_InitializeAxes(this);
    NvMmRat_UpdateRotation(this);

    if ((attackRange == 255) || (attackRange == 0)) {
        this->attackRange = 350.0f;
    } else if (EN_RAT_GET_TYPE(&this->actor) == EN_RAT_TYPE_DUNGEON) {
        this->attackRange = attackRange * 0.1f * 40.0f;
    } else {
        this->attackRange = attackRange * 0.5f * 40.0f;
    }

    this->actor.targetMode = 2;
    this->actor.draw = NvMmRat_Draw;
    NvMmRat_SetupIdle(this);
}

void NvMmRat_Destroy(Actor* thisx, PlayState* play) {
    NvMmRat* this = (NvMmRat*)thisx;

    if (EN_RAT_GET_TYPE(&this->actor) == EN_RAT_TYPE_DUNGEON) {
        Effect_Delete(play, this->blure1Index);
        Effect_Delete(play, this->blure2Index);
    }

    Collider_DestroyJntSph(play, &this->collider);
}

static void NvMmRat_InitializeAxes(NvMmRat* this) {
    Vec3f x1 = { 1.0f, 0.0f, 0.0f };
    Vec3f y1 = { 0.0f, 1.0f, 0.0f };
    Vec3f z1 = { 0.0f, 0.0f, 1.0f };

    Matrix_RotateY(BINANG_TO_RAD(this->actor.shape.rot.y), MTXMODE_NEW);
    Matrix_RotateX(BINANG_TO_RAD(this->actor.shape.rot.x), MTXMODE_APPLY);
    Matrix_RotateZ(BINANG_TO_RAD(this->actor.shape.rot.z), MTXMODE_APPLY);

    Matrix_MultVec3f(&z1, &this->axisForwards);
    Matrix_MultVec3f(&y1, &this->axisUp);
    Matrix_MultVec3f(&x1, &this->axisLeft);
}

/**
 * Returns true if floorPoly is valid for the Real Bombchu to move on, false otherwise.
 */
static s32 NvMmRat_UpdateFloorPoly(NvMmRat* this, CollisionPoly* floorPoly, PlayState* play) {
    Vec3f normal;
    Vec3f vec;
    f32 angle;
    f32 magnitude;
    f32 normDotUp;

    this->actor.floorPoly = floorPoly;

    if (floorPoly != NULL) {
        normal.x = COLPOLY_GET_NORMAL(floorPoly->normal.x);
        normal.y = COLPOLY_GET_NORMAL(floorPoly->normal.y);
        normal.z = COLPOLY_GET_NORMAL(floorPoly->normal.z);
    } else {
        normal.x = 0.0f;
        normal.z = 0.0f;
        normal.y = 1.0f;
    }

    normDotUp = DOTXYZ(normal, this->axisUp);
    if (fabsf(normDotUp) >= 0.999f) {
        return false;
    }

    angle = Math_FAcosF(normDotUp);
    if (angle < 0.001f) {
        return false;
    }

    Math3D_Vec3f_Cross(&this->axisUp, &normal, &vec);

    magnitude = Math3D_Vec3fMagnitude(&vec);
    if (magnitude < 0.001f) {
        NvMmRat_Explode(this, play);
        return false;
    }

    Math_Vec3f_Scale(&vec, 1.0f / magnitude);
    Matrix_RotateAxis(angle, &vec, MTXMODE_NEW);
    Matrix_MultVec3f(&this->axisLeft, &vec);
    Math_Vec3f_Copy(&this->axisLeft, &vec);
    Math3D_Vec3f_Cross(&this->axisLeft, &normal, &this->axisForwards);

    magnitude = Math3D_Vec3fMagnitude(&this->axisForwards);
    if (magnitude < 0.001f) {
        NvMmRat_Explode(this, play);
        return false;
    }

    Math_Vec3f_Scale(&this->axisForwards, 1.0f / magnitude);
    Math_Vec3f_Copy(&this->axisUp, &normal);
    return true;
}

static void NvMmRat_UpdateRotation(NvMmRat* this) {
    MtxF mf;

    mf.xx = this->axisLeft.x;
    mf.yx = this->axisLeft.y;
    mf.zx = this->axisLeft.z;

    mf.xy = this->axisUp.x;
    mf.yy = this->axisUp.y;
    mf.zy = this->axisUp.z;

    mf.xz = this->axisForwards.x;
    mf.yz = this->axisForwards.y;
    mf.zz = this->axisForwards.z;

    Matrix_MtxFToYXZRotS(&mf, &this->actor.world.rot, false);
    this->actor.world.rot.x = -this->actor.world.rot.x;
}

/**
 * Chooses to either look at the player (if the Real Bombchu has spotted the player or
 * is chasing after them) or at some other semi-random point (if the Bombchu is idle).
 */
static void NvMmRat_ChooseDirection(NvMmRat* this) {
    Vec3f newAxisForwards;
    s16 angle;

    if (this->actionFunc != NvMmRat_Idle) {
        angle = this->actor.yawTowardsPlayer - this->actor.shape.rot.y;
        if (this->axisUp.y < -0.25f) {
            angle -= 0x8000;
        }
    } else {
        if (Actor_WorldDistXYZToPoint(&this->actor, &this->actor.home.pos) > 50.0f) {
            Vec3f homeInHome;
            Vec3f worldInHome;
            Vec3f worldPlusForwardInHome;
            Vec3f upInHome;

            // Set up matrix to unrotate, to make the "home rot" the new basis triad
            Matrix_RotateZ(BINANG_TO_RAD(-this->actor.home.rot.z), MTXMODE_NEW);
            Matrix_RotateX(BINANG_TO_RAD(-this->actor.home.rot.x), MTXMODE_APPLY);
            Matrix_RotateY(BINANG_TO_RAD(-this->actor.home.rot.y), MTXMODE_APPLY);

            Matrix_MultVec3f(&this->axisUp, &upInHome);
            Math_Vec3f_Sum(&this->actor.world.pos, &this->axisForwards, &homeInHome);
            Matrix_MultVec3f(&homeInHome, &worldPlusForwardInHome);
            Matrix_MultVec3f(&this->actor.home.pos, &homeInHome);
            Matrix_MultVec3f(&this->actor.world.pos, &worldInHome);

            angle = Math_Vec3f_Yaw(&worldInHome, &homeInHome) - Math_Vec3f_Yaw(&worldInHome, &worldPlusForwardInHome);
            if (upInHome.y < -0.25f) {
                angle -= 0x8000;
            }

            angle += (s16)(s32)Rand_CenteredFloat(0x800);
        } else {
            angle = (Rand_ZeroOne() < 0.1f) ? (s16)(s32)Rand_CenteredFloat(0x800) : 0;
        }
    }

    angle = CLAMP(angle, -0x800, 0x800);
    Matrix_RotateAxis(BINANG_TO_RAD(angle), &this->axisUp, MTXMODE_NEW);
    Matrix_MultVec3f(&this->axisForwards, &newAxisForwards);
    Math_Vec3f_Copy(&this->axisForwards, &newAxisForwards);
    Math3D_Vec3f_Cross(&this->axisUp, &this->axisForwards, &this->axisLeft);
    this->shouldRotateOntoSurfaces = true;
}

/**
 * Returns true if the Real Bombchu is on a collision poly or is on the water's surface.
 */
static s32 NvMmRat_IsOnCollisionPoly(PlayState* play, Vec3f* posA, Vec3f* posB, Vec3f* posResult,
                                     CollisionPoly** poly, s32* bgId) {
    WaterBox* waterBox;
    s32 isOnWater;
    f32 waterSurface;

    if (WaterBox_GetSurface1(play, &play->colCtx, posB->x, posB->z, &waterSurface, &waterBox) &&
        (waterSurface <= posA->y) && (posB->y <= waterSurface)) {
        isOnWater = true;
    } else {
        isOnWater = false;
    }

    if (BgCheck_EntityLineTest1(&play->colCtx, posA, posB, posResult, poly, 1, 1, 1, 1, bgId)) {
        if (!(SurfaceType_GetWallFlags(&play->colCtx, *poly, *bgId) & WALL_FLAG_CRAWLSPACE) &&
            (!isOnWater || (waterSurface <= posResult->y))) {
            return true;
        }
    }

    if (isOnWater) {
        posResult->x = posB->x;
        posResult->y = waterSurface;
        posResult->z = posB->z;
        *poly = NULL;
        *bgId = BGCHECK_SCENE;
        return true;
    }

    return false;
}

static s32 NvMmRat_IsTouchingSurface(NvMmRat* this, PlayState* play) {
    CollisionPoly* polySide = NULL;
    CollisionPoly* polyUpDown = NULL;
    s32 bgIdSide;
    s32 bgIdUpDown;
    s32 i;
    f32 lineLength;
    Vec3f posA;
    Vec3f posB;
    Vec3f posSide;
    Vec3f posUpDown;

    bgIdUpDown = bgIdSide = BGCHECK_SCENE;

    lineLength = 2.0f * this->actor.speedXZ;

    posA.x = this->actor.world.pos.x + (this->axisUp.x * 5.0f);
    posA.y = this->actor.world.pos.y + (this->axisUp.y * 5.0f);
    posA.z = this->actor.world.pos.z + (this->axisUp.z * 5.0f);

    posB.x = this->actor.world.pos.x - (this->axisUp.x * 4.0f);
    posB.y = this->actor.world.pos.y - (this->axisUp.y * 4.0f);
    posB.z = this->actor.world.pos.z - (this->axisUp.z * 4.0f);

    if (NvMmRat_IsOnCollisionPoly(play, &posA, &posB, &posUpDown, &polyUpDown, &bgIdUpDown)) {
        posB.x = (this->axisForwards.x * lineLength) + posA.x;
        posB.y = (this->axisForwards.y * lineLength) + posA.y;
        posB.z = (this->axisForwards.z * lineLength) + posA.z;

        if (NvMmRat_IsOnCollisionPoly(play, &posA, &posB, &posSide, &polySide, &bgIdSide)) {
            if ((polySide != NULL) && this->hasLostTrackOfPlayer) {
                return false;
            }

            this->shouldRotateOntoSurfaces |= NvMmRat_UpdateFloorPoly(this, polySide, play);
            Math_Vec3f_Copy(&this->actor.world.pos, &posSide);
            this->actor.floorBgId = bgIdSide;
            this->actor.speedXZ = 0.0f;
        } else {
            if (polyUpDown != this->actor.floorPoly) {
                this->shouldRotateOntoSurfaces |= NvMmRat_UpdateFloorPoly(this, polyUpDown, play);
            }

            Math_Vec3f_Copy(&this->actor.world.pos, &posUpDown);
            this->actor.floorBgId = bgIdUpDown;
        }
    } else {
        this->actor.speedXZ = 0.0f;
        lineLength *= 3.0f;
        Math_Vec3f_Copy(&posA, &posB);

        for (i = 0; i < 3; i++) {
            if (i == 0) {
                // backwards
                posB.x = posA.x - (this->axisForwards.x * lineLength);
                posB.y = posA.y - (this->axisForwards.y * lineLength);
                posB.z = posA.z - (this->axisForwards.z * lineLength);
            } else if (i == 1) {
                // left
                posB.x = posA.x + (this->axisLeft.x * lineLength);
                posB.y = posA.y + (this->axisLeft.y * lineLength);
                posB.z = posA.z + (this->axisLeft.z * lineLength);
            } else {
                // right
                posB.x = posA.x - (this->axisLeft.x * lineLength);
                posB.y = posA.y - (this->axisLeft.y * lineLength);
                posB.z = posA.z - (this->axisLeft.z * lineLength);
            }

            if (NvMmRat_IsOnCollisionPoly(play, &posA, &posB, &posSide, &polySide, &bgIdSide)) {
                this->shouldRotateOntoSurfaces |= NvMmRat_UpdateFloorPoly(this, polySide, play);
                Math_Vec3f_Copy(&this->actor.world.pos, &posSide);
                this->actor.floorBgId = bgIdSide;
                break;
            }
        }

        if (i == 3) {
            // no collision nearby
            return false;
        }
    }

    return true;
}

/**
 * Transform coordinates from actor coordinate space to world space, according to current orientation.
 */
static void NvMmRat_ActorCoordsToWorld(NvMmRat* this, Vec3f* offset, Vec3f* pos) {
    f32 x = offset->x + this->visualJitter;

    pos->x = this->actor.world.pos.x + (this->axisLeft.x * x) + (this->axisUp.x * offset->y) +
             (this->axisForwards.x * offset->z);
    pos->y = this->actor.world.pos.y + (this->axisLeft.y * x) + (this->axisUp.y * offset->y) +
             (this->axisForwards.y * offset->z);
    pos->z = this->actor.world.pos.z + (this->axisLeft.z * x) + (this->axisUp.z * offset->y) +
             (this->axisForwards.z * offset->z);
}

/** Splashes and ripples as it runs across the water's surface. */
static void NvMmRat_SpawnWaterEffects(NvMmRat* this, PlayState* play) {
    Vec3f splashPos;

    EffectSsGRipple_Spawn(play, &this->actor.world.pos, 70, 500, 0);
    splashPos.x = this->actor.world.pos.x - (this->axisForwards.x * 10.0f);
    splashPos.z = this->actor.world.pos.z - (this->axisForwards.z * 10.0f);
    splashPos.y = this->actor.world.pos.y + 5.0f;
    EffectSsGSplash_Spawn(play, &splashPos, NULL, NULL, 1, 450);
}

static void NvMmRat_HandleNonSceneCollision(NvMmRat* this, PlayState* play) {
    s16 yaw = this->actor.shape.rot.y;
    f32 sin;
    f32 cos;
    f32 tempX;

    func_800430A0(&play->colCtx, this->actor.floorBgId, &this->actor);

    if (yaw != this->actor.shape.rot.y) {
        yaw = this->actor.shape.rot.y - yaw;

        sin = Math_SinS(yaw);
        cos = Math_CosS(yaw);

        tempX = this->axisForwards.x;
        this->axisForwards.x = (sin * this->axisForwards.z) + (cos * tempX);
        this->axisForwards.z = (cos * this->axisForwards.z) - (sin * tempX);

        tempX = this->axisUp.x;
        this->axisUp.x = (sin * this->axisUp.z) + (cos * tempX);
        this->axisUp.z = (cos * this->axisUp.z) - (sin * tempX);

        tempX = this->axisLeft.x;
        this->axisLeft.x = (sin * this->axisLeft.z) + (cos * tempX);
        this->axisLeft.z = (cos * this->axisLeft.z) - (sin * tempX);
    }
}

static Vec3f sSmokeAccel = { 0.0f, 0.6f, 0.0f };
static Color_RGBA8 sSmokeColor = { 255, 255, 255, 255 };

static void NvMmRat_SpawnSmoke(NvMmRat* this, PlayState* play) {
    func_8002836C(play, &this->smokePos, &sZeroVec, &sSmokeAccel, &sSmokeColor, &sSmokeColor, 75, 7, 8);
}

static void NvMmRat_SetupRevive(NvMmRat* this) {
    this->hasLostTrackOfPlayer = false;
    this->timer = 200;
    this->damageReaction.stunTimer = 0;
    Math_Vec3f_Copy(&this->actor.world.pos, &this->actor.home.pos);
    this->actor.shape.yOffset = 0.0f;
    this->actor.shape.rot.x = this->actor.home.rot.x;
    this->actor.shape.rot.y = this->actor.home.rot.y;
    this->actor.shape.rot.z = this->actor.home.rot.z;
    NvMmRat_InitializeAxes(this);
    NvMmRat_UpdateRotation(this);
    this->actor.flags &= ~ACTOR_FLAG_ATTENTION_ENABLED;
    this->actor.speedXZ = 0.0f;
    Animation_PlayLoopSetSpeed(&this->skelAnime, ANIM("gRealBombchuSpotAnim"), 0.0f);
    this->revivePosY = 2666.6667f;
    this->actor.draw = NULL;
    this->actor.shape.shadowDraw = NULL;
    this->actionFunc = NvMmRat_Revive;
}

/**
 * Makes the Real Bombchu respawn after a certain amount of time by tunneling up from underground.
 * Used only by Overworld-type Bombchu.
 */
static void NvMmRat_Revive(NvMmRat* this, PlayState* play) {
    if (this->timer > 0) {
        this->timer--;
        if (this->timer == 0) {
            this->actor.flags |= ACTOR_FLAG_ATTENTION_ENABLED;
            this->actor.draw = NvMmRat_Draw;
            this->skelAnime.playSpeed = 1.0f;
            NvMmRat_Log(this, "back");
        }
    } else {
        Math_StepToF(&this->revivePosY, 0.0f, 666.6667f);
        if (Animation_OnFrame(&this->skelAnime, 2.0f)) {
            func_800286CC(play, &this->actor.world.pos, &this->axisUp, &sZeroVec, 600, 100);
            this->actor.shape.shadowDraw = ActorShadow_DrawCircle;
        }

        if (Animation_OnFrame(&this->skelAnime, 0.0f)) {
            this->actor.flags &= ~ACTOR_FLAG_UPDATE_CULLING_DISABLED;
            this->timer = 150;
            NvMmRat_SetupIdle(this);
        }
    }
}

static void NvMmRat_SetupIdle(NvMmRat* this) {
    Animation_PlayLoop(&this->skelAnime, ANIM("gRealBombchuRunAnim"));
    this->animLoopCounter = 5;
    this->actor.speedXZ = 2.0f;
    this->actionFunc = NvMmRat_Idle;
}

/**
 * Move around randomly near the Bombchu's home until it spots the player.
 */
static void NvMmRat_Idle(NvMmRat* this, PlayState* play) {
    this->actor.speedXZ = 2.0f;
    if (Animation_OnFrame(&this->skelAnime, 0.0f)) {
        Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_BOMCHU_WALK);
        if (this->animLoopCounter != 0) {
            this->animLoopCounter--;
        }
    }

    if ((this->animLoopCounter == 0) && (Rand_ZeroOne() < 0.05f)) {
        Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_BOMCHU_VOICE);
        this->animLoopCounter = 5;
    }

    // (MM's PLAYER_STATE3_100, Deku Link in a flower, has no OoT match)
    if ((this->actor.xzDistToPlayer < this->attackRange) && (NvMmMask_Worn() != MM_PLAYER_MASK_STONE) &&
        Actor_IsFacingPlayer(&this->actor, 0x3800)) {
        NvMmRat_SetupSpottedPlayer(this);
    }
}

static void NvMmRat_SetupSpottedPlayer(NvMmRat* this) {
    this->actor.flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED;
    Animation_MorphToLoop(&this->skelAnime, ANIM("gRealBombchuSpotAnim"), -5.0f);
    this->animLoopCounter = 3;
    this->actor.speedXZ = 0.0f;
    NvMmRat_Log(this, "spots Link");
    this->actionFunc = NvMmRat_SpottedPlayer;
}

/**
 * Play the "spotted" animation a few times, then start chasing the player.
 */
static void NvMmRat_SpottedPlayer(NvMmRat* this, PlayState* play) {
    if ((this->animLoopCounter == 3) && Animation_OnFrame(&this->skelAnime, 5.0f)) {
        Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_BOMCHU_AIM);
    }

    if (Animation_OnFrame(&this->skelAnime, 0.0f)) {
        this->animLoopCounter--;
        if (this->animLoopCounter == 0) {
            NvMmRat_SetupChasePlayer(this);
        }
    }
}

static void NvMmRat_UpdateSparkOffsets(NvMmRat* this) {
    s32 i;
    Vec3f* ptr;

    for (i = 0; i < ARRAY_COUNT(this->sparkOffsets); i++) {
        ptr = &this->sparkOffsets[i];
        ptr->x = Rand_CenteredFloat(6.0f);
        ptr->y = Rand_CenteredFloat(6.0f);
        ptr->z = Rand_CenteredFloat(6.0f);
    }
}

static void NvMmRat_SetupChasePlayer(NvMmRat* this) {
    Animation_MorphToLoop(&this->skelAnime, ANIM("gRealBombchuRunAnim"), -5.0f);
    this->actor.speedXZ = 6.1f;
    NvMmRat_UpdateSparkOffsets(this);
    NvMmRat_Log(this, "chases Link");
    this->actionFunc = NvMmRat_ChasePlayer;
}

static Vec3f sBlureP1Offset = { 0.0f, 10.5f, -9.0f };
static Vec3f sBlureP2LeftOffset = { 18.0f, 0.0f, -7.5f };
static Vec3f sBlureP2RightOffset = { -18.0f, 0.0f, -7.5f };
static Vec3f sDustVelocity = { 0.0f, 3.0f, 0.0f };

/**
 * Run towards the player. If the player puts on the Stone Mask, the Real Bombchu will lose track of the
 * player and run in a straight line.
 */
static void NvMmRat_ChasePlayer(NvMmRat* this, PlayState* play) {
    Vec3f blureP1;
    Vec3f blureP2;

    this->actor.speedXZ = 6.1f;
    if (this->hasLostTrackOfPlayer) {
        if ((NvMmMask_Worn() != MM_PLAYER_MASK_STONE) && Actor_IsFacingPlayer(&this->actor, 0x3000)) {
            this->hasLostTrackOfPlayer = false;
        }
    } else if (NvMmMask_Worn() == MM_PLAYER_MASK_STONE) {
        this->hasLostTrackOfPlayer = true;
    }

    if (Animation_OnFrame(&this->skelAnime, 0.0f)) {
        if (this->animLoopCounter != 0) {
            this->animLoopCounter--;
        }

        Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_BOMCHU_WALK);
    }

    DECR(this->timer);

    if ((this->timer == 0) && (EN_RAT_GET_TYPE(&this->actor) == EN_RAT_TYPE_DUNGEON)) {
        this->timer = 30;
    }

    NvMmRat_SpawnSmoke(this, play);
    this->visualJitter =
        (5.0f + (Rand_ZeroOne() * 3.0f)) * Math_SinS(((Rand_ZeroOne() * 0x200) + 0x3000) * this->timer);

    if (EN_RAT_GET_TYPE(&this->actor) == EN_RAT_TYPE_DUNGEON) {
        NvMmRat_ActorCoordsToWorld(this, &sBlureP1Offset, &blureP1);

        NvMmRat_ActorCoordsToWorld(this, &sBlureP2LeftOffset, &blureP2);
        EffectBlure_AddVertex(Effect_GetByIndex(this->blure1Index), &blureP1, &blureP2);

        NvMmRat_ActorCoordsToWorld(this, &sBlureP2RightOffset, &blureP2);
        EffectBlure_AddVertex(Effect_GetByIndex(this->blure2Index), &blureP1, &blureP2);
    } else if ((this->actor.floorPoly != NULL) && ((play->gameplayFrames % 4) == 0)) {
        func_800286CC(play, &this->actor.world.pos, &sDustVelocity, &sZeroVec, 550, 50);
    }

    if ((this->actor.floorPoly == NULL) && Animation_OnFrame(&this->skelAnime, 0.0f)) {
        NvMmRat_SpawnWaterEffects(this, play);
    }

    if ((this->animLoopCounter == 0) && (Rand_ZeroOne() < 0.05f)) {
        Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_BOMCHU_AIM);
        this->animLoopCounter = 5;
    }

    Actor_PlaySfx_Flagged(&this->actor, NV_MM_SE_EN_BOMCHU_RUN - SFX_FLAG);
    NvMmRat_UpdateSparkOffsets(this);
}

static void NvMmRat_SetupBounced(NvMmRat* this) {
    this->actor.speedXZ = 5.0f;
    this->actor.velocity.y = 8.0f;
    this->actor.world.rot.y = this->actor.yawTowardsPlayer + 0x8000;
    this->actor.gravity = -1.0f;
    NvMmRat_UpdateSparkOffsets(this);
    this->actor.bgCheckFlags &= ~(BGCHECKFLAG_GROUND | BGCHECKFLAG_WALL | BGCHECKFLAG_CEILING);
    NvMmRat_Log(this, "bounced off the shield");
    this->actionFunc = NvMmRat_Bounced;
}

/**
 * Fly backwards until the Real Bombchu touches a wall, ceiling, or floor, then explode.
 */
static void NvMmRat_Bounced(NvMmRat* this, PlayState* play) {
    this->actor.shape.rot.x -= 0x700;
    Math_StepToF(&this->actor.shape.yOffset, 1700.0f, 170.0f);
    this->timer--;
    if (this->timer == 0) {
        this->timer = 30;
    }

    if (this->actor.bgCheckFlags & (BGCHECKFLAG_GROUND | BGCHECKFLAG_WALL | BGCHECKFLAG_CEILING)) {
        NvMmRat_Explode(this, play);
    }
}

static void NvMmRat_Explode(NvMmRat* this, PlayState* play) {
    EnBom* bomb = (EnBom*)Actor_Spawn(&play->actorCtx, play, ACTOR_EN_BOM, this->actor.world.pos.x,
                                      this->actor.world.pos.y, this->actor.world.pos.z, 0, 0, 0, BOMB_BODY);

    if (bomb != NULL) {
        bomb->timer = 0;
    }

    if (EN_RAT_GET_TYPE(&this->actor) == EN_RAT_TYPE_OVERWORLD) {
        NvMmEnemy_DropRandom(play, &this->actor, &this->actor.world.pos, 0x100);
    }

    NvMmRat_Log(this, "blows up");
    this->actor.speedXZ = 0.0f;
    this->actionFunc = NvMmRat_PostDetonation;
}

/**
 * If the Real Bombchu is an Overworld-type Bombchu, this will set it up to revive.
 * Otherwise, it will simply kill the Bombchu.
 */
static void NvMmRat_PostDetonation(NvMmRat* this, PlayState* play) {
    if (EN_RAT_GET_TYPE(&this->actor) == EN_RAT_TYPE_OVERWORLD) {
        NvMmRat_SetupRevive(this);
    } else {
        Actor_Kill(&this->actor);
    }
}

void NvMmRat_Update(Actor* thisx, PlayState* play) {
    NvMmRat* this = (NvMmRat*)thisx;

    this->shouldRotateOntoSurfaces = false;
    if (this->damageReaction.stunTimer == 0) {
        SkelAnime_Update(&this->skelAnime);
    }

    if (this->collider.base.atFlags & AT_HIT) {
        this->collider.base.atFlags &= ~AT_HIT;
        this->collider.base.acFlags &= ~AC_HIT;
        this->collider.base.ocFlags1 &= ~OC1_HIT;
        if (this->collider.base.atFlags & AT_BOUNCED) {
            NvMmRat_SetupBounced(this);
        } else {
            NvMmRat_Explode(this, play);
            return;
        }
    } else if (this->collider.base.acFlags & AC_HIT) {
        this->collider.base.acFlags &= ~AC_HIT;
        if (!NvMmEnemy_TakeDamage(&this->actor, &this->collider.elements[0].info, sDamageTable)) {
            // MM leaves a hit its table ignores alone
        } else if (this->actor.colChkInfo.damageEffect == EN_RAT_DMGEFF_HOOKSHOT) {
            this->damageReaction.hookedState = EN_RAT_HOOK_STARTED;
        } else if (this->actor.colChkInfo.damageEffect == EN_RAT_DMGEFF_STUN) {
            Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_COMMON_FREEZE);
            Actor_SetColorFilter(&this->actor, 0, 120, 0, 40);
            if (this->actionFunc == NvMmRat_Bounced) {
                this->actor.speedXZ = 0.0f;
                if (this->actor.velocity.y > 0.0f) {
                    this->actor.velocity.y = 0.0f;
                }
            } else {
                this->damageReaction.stunTimer = 40;
            }
        } else {
            NvMmRat_Explode(this, play);
            return;
        }
    } else if (((this->collider.base.ocFlags1 & OC1_HIT) && (this->collider.base.oc != NULL) &&
                ((this->collider.base.oc->category == ACTORCAT_ENEMY) ||
                 (this->collider.base.oc->category == ACTORCAT_BOSS) ||
                 (this->collider.base.oc->category == ACTORCAT_PLAYER))) ||
               ((this->actionFunc == NvMmRat_ChasePlayer) && (this->timer == 0))) {
        this->collider.base.ocFlags1 &= ~OC1_HIT;
        NvMmRat_Explode(this, play);
        return;
    }

    this->actionFunc(this, play);

    if ((this->actionFunc != NvMmRat_PostDetonation) && (this->actionFunc != NvMmRat_Revive)) {
        if (this->damageReaction.stunTimer > 0) {
            this->damageReaction.stunTimer--;
        } else if (this->damageReaction.hookedState < 0) {
            if (this->damageReaction.hookedState == EN_RAT_HOOK_STARTED) {
                // The player just hit the Real Bombchu with the Hookshot.
                this->damageReaction.hookedState = EN_RAT_HOOKED;
            } else if (!CHECK_FLAG_ALL(this->actor.flags, ACTOR_FLAG_HOOKSHOT_ATTACHED)) {
                // Hooked for more than a frame, and the Hookshot let go of it.
                NvMmRat_Explode(this, play);
                return;
            }
        } else if (this->actionFunc != NvMmRat_Bounced) {
            if (this->actor.floorBgId != BGCHECK_SCENE) {
                NvMmRat_HandleNonSceneCollision(this, play);
            }

            if (!this->hasLostTrackOfPlayer) {
                NvMmRat_ChooseDirection(this);
            }

            if ((this->actionFunc != NvMmRat_SpottedPlayer) && !NvMmRat_IsTouchingSurface(this, play)) {
                NvMmRat_Explode(this, play);
                return;
            }

            if (this->shouldRotateOntoSurfaces) {
                NvMmRat_UpdateRotation(this);
                this->actor.shape.rot.x = -this->actor.world.rot.x;
                this->actor.shape.rot.y = this->actor.world.rot.y;
                this->actor.shape.rot.z = this->actor.world.rot.z;
            }

            Actor_MoveXYZ(&this->actor); // MM's Actor_MoveWithoutGravity
            this->actor.floorHeight = this->actor.world.pos.y;
        } else {
            Actor_MoveXZGravity(&this->actor);
            Actor_UpdateBgCheckInfo(play, &this->actor, 20.0f, 30.0f, 60.0f, 1 | 2 | 4);
        }

        if (SurfaceType_IsWallDamage(&play->colCtx, this->actor.floorPoly, this->actor.floorBgId)) {
            NvMmRat_Explode(this, play);
            return;
        }

        NvMmRat_SetSphere(this);

        if (this->actionFunc != NvMmRat_Revive) {
            if (this->damageReaction.stunTimer == 0) {
                CollisionCheck_SetAT(play, &play->colChkCtx, &this->collider.base);
            }

            CollisionCheck_SetAC(play, &play->colChkCtx, &this->collider.base);
            CollisionCheck_SetOC(play, &play->colChkCtx, &this->collider.base);
        }

        Actor_SetFocus(&this->actor, this->actor.shape.yOffset * 0.015f);
    }
}

static s32 NvMmRat_OverrideLimbDraw(PlayState* play, s32 limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot,
                                    void* thisx) {
    NvMmRat* this = (NvMmRat*)thisx;

    if (limbIndex == REAL_BOMBCHU_LIMB_BODY) {
        pos->y -= this->revivePosY;
    }

    if (limbIndex == REAL_BOMBCHU_LIMB_TAIL_END) {
        *dList = NULL;
    }

    return false;
}

static void NvMmRat_LoadMtx(PlayState* play, Gfx** disp) {
    gSPMatrix((*disp)++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
}

/** Its tail's end: a bomb, its fuse sparking, flashing red faster as it's about to go off. */
static void NvMmRat_PostLimbDraw(PlayState* play, s32 limbIndex, Gfx** dList, Vec3s* rot, void* thisx) {
    NvMmRat* this = (NvMmRat*)thisx;
    MtxF* currentMatrixState;
    Vec3f* ptr;
    f32 redModifier;

    if (limbIndex == REAL_BOMBCHU_LIMB_TAIL_END) {
        OPEN_DISPS(play->state.gfxCtx);

        Matrix_ReplaceRotation(&play->billboardMtxF);
        Matrix_MultVec3f(&sZeroVec, &this->smokePos);
        this->smokePos.y += 15.0f;
        currentMatrixState = Matrix_GetCurrent();

        if (this->actionFunc == NvMmRat_ChasePlayer) {
            s32 i;

            gDPSetPrimColor(POLY_XLU_DISP++, 0, 0, 255, 255, 150, 255);
            gDPSetEnvColor(POLY_XLU_DISP++, 255, 0, 0, 0);
            Matrix_Scale(45.0f, 45.0f, 45.0f, MTXMODE_APPLY);

            for (i = 0; i < ARRAY_COUNT(this->sparkOffsets); i++) {
                ptr = &this->sparkOffsets[i];
                currentMatrixState->mf[3][0] = this->smokePos.x + ptr->x;
                currentMatrixState->mf[3][1] = this->smokePos.y + ptr->y;
                currentMatrixState->mf[3][2] = this->smokePos.z + ptr->z;
                NvMmRat_LoadMtx(play, &POLY_XLU_DISP);
                gSPSegment(POLY_XLU_DISP++, 0x08, sSparkTextures[(play->gameplayFrames + i) & 3]);
                gSPDisplayList(POLY_XLU_DISP++, (Gfx*)KEEP("gEffSparkDL"));
            }

            Matrix_Scale(1.0f / 45.0f, 1.0f / 45.0f, 1.0f / 45.0f, MTXMODE_APPLY);
            currentMatrixState->mf[3][0] = this->smokePos.x;
            currentMatrixState->mf[3][1] = this->smokePos.y - 15.0f;
            currentMatrixState->mf[3][2] = this->smokePos.z;
        }

        NvMmRat_LoadMtx(play, &POLY_OPA_DISP);
        gSPDisplayList(POLY_OPA_DISP++, (Gfx*)KEEP("gBombCapDL"));
        if (EN_RAT_GET_TYPE(&this->actor) == EN_RAT_TYPE_DUNGEON) {
            redModifier = fabsf(Math_CosF(this->timer * (M_PI / 30)));
        } else {
            if (this->timer >= 120) {
                redModifier = fabsf(Math_CosF((this->timer % 30) * (M_PI / 30)));
            } else if (this->timer >= 30) {
                redModifier = fabsf(Math_CosF((this->timer % 6) * (M_PI / 6)));
            } else {
                redModifier = fabsf(Math_CosF((this->timer % 3) * (M_PI / 3)));
            }
        }

        gDPSetEnvColor(POLY_OPA_DISP++, (s32)((1.0f - redModifier) * 255.0f), 0, 40, 255);
        gDPSetPrimColor(POLY_OPA_DISP++, 0, 0, (s32)((1.0f - redModifier) * 255.0f), 0, 40, 255);
        Matrix_RotateZYX(0x4000, 0, 0, MTXMODE_APPLY);
        NvMmRat_LoadMtx(play, &POLY_OPA_DISP);
        gSPDisplayList(POLY_OPA_DISP++, (Gfx*)KEEP("gBombBodyDL"));

        CLOSE_DISPS(play->state.gfxCtx);
    }
}

void NvMmRat_Draw(Actor* thisx, PlayState* play) {
    NvMmRat* this = (NvMmRat*)thisx;

    Gfx_SetupDL_25Opa(play->state.gfxCtx);
    Gfx_SetupDL_60NoCDXlu(play->state.gfxCtx);
    func_8002EBCC(&this->actor, play, 0); // MM's func_800B8050: its shine
    SkelAnime_DrawFlexOpa(play, this->skelAnime.skeleton, this->skelAnime.jointTable, this->skelAnime.dListCount,
                          NvMmRat_OverrideLimbDraw, NvMmRat_PostLimbDraw, this);
}
