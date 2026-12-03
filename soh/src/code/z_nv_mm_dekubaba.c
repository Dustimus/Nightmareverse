/*
 * Nightmareverse: MM's Deku Babas (En_Dekubaba, MM id 0x033), ported closely (mm/README.md "MM's enemies"):
 * MM's model (object_dekubaba, the same as OoT's), hidden in its leaves until Link comes near, then up on
 * its stem, swaying its head, lunging at him; slashed while it stands up stiff, its head's cut off and it
 * drops a Deku Stick; otherwise it shrinks away and leaves Deku Nuts. MM's damage table worked out MM's
 * way, frozen by ice, stunned by nuts and the Zora's barrier. Params: 1 for the big one (2.5x).
 * Not yet (mm/BACKLOG.md): the light arrow's rays on one (MM's En_Clear_Tag), Tatl's hint.
 */
#include "global.h"
#include <stdio.h>
#include <stdlib.h>
#include "nv_mm_sfx.h"
#include "nv_mm_enemy.h"
#include "objects/gameplay_keep/gameplay_keep.h"
#include "overlays/effects/ovl_Effect_Ss_Hahen/z_eff_ss_hahen.h"

#define DB(name) ("__OTR__mm/objects/object_dekubaba/" name)
#define ANIM(name) ((AnimationHeader*)DB(name))
#define DL(name) ((Gfx*)DB(name))

#define DEKUBABA_NORMAL 0
#define DEKUBABA_BIG 1

#define DEKUBABA_LIMB_ROOT 1
#define DEKUBABA_LIMB_MAX 8

enum { DEKUBABA_BODYPART_0, DEKUBABA_BODYPART_1, DEKUBABA_BODYPART_2, DEKUBABA_BODYPART_3, DEKUBABA_BODYPART_MAX };

struct NvMmDekubaba;
typedef void (*NvMmDekubabaFunc)(struct NvMmDekubaba*, PlayState*);

typedef struct NvMmDekubaba {
    Actor actor;
    SkelAnime skelAnime;
    NvMmDekubabaFunc actionFunc;
    u8 drawDmgEffType;
    s16 timer;
    s16 targetSwayAngle;
    s16 stemSectionAngle[3];
    Vec3s jointTable[DEKUBABA_LIMB_MAX];
    Vec3s morphTable[DEKUBABA_LIMB_MAX];
    f32 size;
    f32 drawDmgEffAlpha;
    f32 drawDmgEffScale;
    f32 drawDmgEffFrozenSteamScale;
    Vec3f bodyPartsPos[DEKUBABA_BODYPART_MAX];
    CollisionPoly* boundFloor;
    ColliderJntSph collider;
    ColliderJntSphElement colliderElements[7];
} NvMmDekubaba;

const size_t gNvMmDekubabaSize = sizeof(NvMmDekubaba);

void NvMmDekubaba_Draw(Actor* thisx, PlayState* play);

static void NvMmDekubaba_SetupWait(NvMmDekubaba* this);
static void NvMmDekubaba_Wait(NvMmDekubaba* this, PlayState* play);
static void NvMmDekubaba_SetupGrow(NvMmDekubaba* this);
static void NvMmDekubaba_Grow(NvMmDekubaba* this, PlayState* play);
static void NvMmDekubaba_SetupRetract(NvMmDekubaba* this);
static void NvMmDekubaba_Retract(NvMmDekubaba* this, PlayState* play);
static void NvMmDekubaba_DecideLunge(NvMmDekubaba* this, PlayState* play);
static void NvMmDekubaba_SetupPrepareLunge(NvMmDekubaba* this);
static void NvMmDekubaba_PrepareLunge(NvMmDekubaba* this, PlayState* play);
static void NvMmDekubaba_SetupLunge(NvMmDekubaba* this);
static void NvMmDekubaba_Lunge(NvMmDekubaba* this, PlayState* play);
static void NvMmDekubaba_SetupPullBack(NvMmDekubaba* this);
static void NvMmDekubaba_PullBack(NvMmDekubaba* this, PlayState* play);
static void NvMmDekubaba_SetupRecover(NvMmDekubaba* this);
static void NvMmDekubaba_Recover(NvMmDekubaba* this, PlayState* play);
static void NvMmDekubaba_Hit(NvMmDekubaba* this, PlayState* play);
static void NvMmDekubaba_PrunedSomersaultDie(NvMmDekubaba* this, PlayState* play);
static void NvMmDekubaba_SetupShrinkDie(NvMmDekubaba* this);
static void NvMmDekubaba_ShrinkDie(NvMmDekubaba* this, PlayState* play);
static void NvMmDekubaba_SetupStunnedVertical(NvMmDekubaba* this);
static void NvMmDekubaba_StunnedVertical(NvMmDekubaba* this, PlayState* play);
static void NvMmDekubaba_Sway(NvMmDekubaba* this, PlayState* play);
static void NvMmDekubaba_Frozen(NvMmDekubaba* this, PlayState* play);
static void NvMmDekubaba_SetupDeadStickDrop(NvMmDekubaba* this, PlayState* play);
static void NvMmDekubaba_DeadStickDrop(NvMmDekubaba* this, PlayState* play);

static Vec3f sZeroVec = { 0.0f, 0.0f, 0.0f };

static void NvMmDekubaba_Log(NvMmDekubaba* this, const char* what) {
    if (getenv("NV_LOG") != NULL) {
        printf("NVMM deku baba: %s (%.0f %.0f %.0f) hp %d\n", what, this->actor.home.pos.x, this->actor.home.pos.y,
               this->actor.home.pos.z, this->actor.colChkInfo.health);
        fflush(stdout);
    }
}

// MM's func_800B1210 (brown dust) is OoT's func_800286CC
static void NvMmDekubaba_BrownDust(PlayState* play, Vec3f* pos, s16 scale, s16 scaleStep) {
    func_800286CC(play, pos, &sZeroVec, &sZeroVec, scale, scaleStep);
}

#define ELEM_STEM(limb, z, oc)                                                                       \
    {                                                                                                \
        { ELEMTYPE_UNK0, { 0x00000000, 0x00, 0x00 }, { 0xF7CFFFFF, 0x00, 0x00 }, TOUCH_NONE | TOUCH_SFX_NORMAL, \
          BUMP_NONE, oc },                                                                           \
        { limb, { { 0, 0, z }, 8 }, 100 },                                                           \
    }

static ColliderJntSphElementInit sJntSphElementsInit[7] = {
    {
        { ELEMTYPE_UNK0, { 0xF7CFFFFF, 0x00, 0x08 }, { 0xF7CFFFFF, 0x00, 0x00 }, TOUCH_ON | TOUCH_SFX_HARD,
          BUMP_ON | BUMP_HOOKABLE, OCELEM_ON },
        { 1, { { 0, 100, 1000 }, 15 }, 100 },
    },
    ELEM_STEM(51, 1500, OCELEM_ON),  ELEM_STEM(52, 500, OCELEM_NONE), ELEM_STEM(53, 1500, OCELEM_NONE),
    ELEM_STEM(54, 500, OCELEM_NONE), ELEM_STEM(55, 1500, OCELEM_NONE), ELEM_STEM(56, 500, OCELEM_NONE),
};

static ColliderJntSphInit sJntSphInit = {
    { COLTYPE_HIT6, AT_ON | AT_TYPE_ENEMY, AC_ON | AC_TYPE_PLAYER, OC1_ON | OC1_TYPE_ALL, OC2_TYPE_1,
      COLSHAPE_JNTSPH },
    ARRAY_COUNT(sJntSphElementsInit),
    sJntSphElementsInit,
};

static CollisionCheckInfoInit sColChkInfoInit = { 2, 25, 25, MASS_IMMOVABLE };

#define DEKUBABA_DMGEFF_NONE 0
#define DEKUBABA_DMGEFF_NUT 1
#define DEKUBABA_DMGEFF_FIRE 2
#define DEKUBABA_DMGEFF_ICE 3
#define DEKUBABA_DMGEFF_LIGHT 4
#define DEKUBABA_DMGEFF_ELECTRIC 5
#define DEKUBABA_DMGEFF_HOOKSHOT 0xD
#define DEKUBABA_DMGEFF_CUT 0xF

static const u8 sDamageTable[32] = {
    /* Deku Nut       */ NV_MM_DMG_ENTRY(0, DEKUBABA_DMGEFF_NUT),
    /* Deku Stick     */ NV_MM_DMG_ENTRY(3, DEKUBABA_DMGEFF_NONE),
    /* Horse trample  */ NV_MM_DMG_ENTRY(1, DEKUBABA_DMGEFF_NONE),
    /* Explosives     */ NV_MM_DMG_ENTRY(1, DEKUBABA_DMGEFF_NONE),
    /* Zora boomerang */ NV_MM_DMG_ENTRY(1, DEKUBABA_DMGEFF_CUT),
    /* Normal arrow   */ NV_MM_DMG_ENTRY(3, DEKUBABA_DMGEFF_NONE),
    /* UNK_DMG_0x06   */ NV_MM_DMG_ENTRY(0, DEKUBABA_DMGEFF_NONE),
    /* Hookshot       */ NV_MM_DMG_ENTRY(0, DEKUBABA_DMGEFF_HOOKSHOT),
    /* Goron punch    */ NV_MM_DMG_ENTRY(2, DEKUBABA_DMGEFF_NONE),
    /* Sword          */ NV_MM_DMG_ENTRY(1, DEKUBABA_DMGEFF_CUT),
    /* Goron pound    */ NV_MM_DMG_ENTRY(4, DEKUBABA_DMGEFF_NONE),
    /* Fire arrow     */ NV_MM_DMG_ENTRY(1, DEKUBABA_DMGEFF_FIRE),
    /* Ice arrow      */ NV_MM_DMG_ENTRY(3, DEKUBABA_DMGEFF_ICE),
    /* Light arrow    */ NV_MM_DMG_ENTRY(3, DEKUBABA_DMGEFF_LIGHT),
    /* Goron spikes   */ NV_MM_DMG_ENTRY(1, DEKUBABA_DMGEFF_NONE),
    /* Deku spin      */ NV_MM_DMG_ENTRY(1, DEKUBABA_DMGEFF_CUT),
    /* Deku bubble    */ NV_MM_DMG_ENTRY(3, DEKUBABA_DMGEFF_NONE),
    /* Deku launch    */ NV_MM_DMG_ENTRY(2, DEKUBABA_DMGEFF_NONE),
    /* UNK_DMG_0x12   */ NV_MM_DMG_ENTRY(0, DEKUBABA_DMGEFF_NUT),
    /* Zora barrier   */ NV_MM_DMG_ENTRY(0, DEKUBABA_DMGEFF_ELECTRIC),
    /* Normal shield  */ NV_MM_DMG_ENTRY(0, DEKUBABA_DMGEFF_NONE),
    /* Light ray      */ NV_MM_DMG_ENTRY(0, DEKUBABA_DMGEFF_NONE),
    /* Thrown object  */ NV_MM_DMG_ENTRY(1, DEKUBABA_DMGEFF_NONE),
    /* Zora punch     */ NV_MM_DMG_ENTRY(1, DEKUBABA_DMGEFF_NONE),
    /* Spin attack    */ NV_MM_DMG_ENTRY(1, DEKUBABA_DMGEFF_CUT),
    /* Sword beam     */ NV_MM_DMG_ENTRY(0, DEKUBABA_DMGEFF_NONE),
    /* Normal Roll    */ NV_MM_DMG_ENTRY(0, DEKUBABA_DMGEFF_NONE),
    /* UNK_DMG_0x1B   */ NV_MM_DMG_ENTRY(0, DEKUBABA_DMGEFF_NONE),
    /* UNK_DMG_0x1C   */ NV_MM_DMG_ENTRY(0, DEKUBABA_DMGEFF_NONE),
    /* Unblockable    */ NV_MM_DMG_ENTRY(0, DEKUBABA_DMGEFF_NONE),
    /* UNK_DMG_0x1E   */ NV_MM_DMG_ENTRY(0, DEKUBABA_DMGEFF_NONE),
    /* Powder Keg     */ NV_MM_DMG_ENTRY(1, DEKUBABA_DMGEFF_NONE),
};

static InitChainEntry sInitChain[] = {
    ICHAIN_F32(targetArrowOffset, 1500, ICHAIN_STOP),
};

void NvMmDekubaba_Init(Actor* thisx, PlayState* play) {
    NvMmDekubaba* this = (NvMmDekubaba*)thisx;
    s32 i;

    Actor_ProcessInitChain(&this->actor, sInitChain);
    ActorShape_Init(&this->actor.shape, 0.0f, ActorShadow_DrawCircle, 22.0f);
    SkelAnime_Init(play, &this->skelAnime, (SkeletonHeader*)DB("gDekuBabaSkel"), ANIM("gDekuBabaFastChompAnim"),
                   this->jointTable, this->morphTable, DEKUBABA_LIMB_MAX);
    Collider_InitJntSph(play, &this->collider);
    Collider_SetJntSph(play, &this->collider, &this->actor, &sJntSphInit, this->colliderElements);
    CollisionCheck_SetInfo(&this->actor.colChkInfo, &gNvMmNoDamageTable, &sColChkInfoInit);

    if (this->actor.params == DEKUBABA_BIG) {
        this->size = 2.5f;
        for (i = 0; i < sJntSphInit.count; i++) {
            this->collider.elements[i].dim.worldSphere.radius = this->collider.elements[i].dim.modelSphere.radius =
                (sJntSphElementsInit[i].dim.modelSphere.radius * 2.50f);
        }
        this->actor.colChkInfo.health = 4;
        this->actor.targetMode = 2;
    } else {
        this->size = 1.0f;
        for (i = 0; i < sJntSphInit.count; i++) {
            this->collider.elements[i].dim.worldSphere.radius = this->collider.elements[i].dim.modelSphere.radius;
        }
        this->actor.targetMode = 1;
    }

    NvMmDekubaba_SetupWait(this);
    this->timer = 0;
    this->boundFloor = NULL;
    this->actor.draw = NvMmDekubaba_Draw;
}

void NvMmDekubaba_Destroy(Actor* thisx, PlayState* play) {
    NvMmDekubaba* this = (NvMmDekubaba*)thisx;

    Collider_DestroyJntSph(play, &this->collider);
}

static void NvMmDekubaba_DisableHitboxes(NvMmDekubaba* this) {
    s32 i;

    for (i = 1; i < ARRAY_COUNT(this->colliderElements); i++) {
        this->collider.elements[i].info.bumperFlags &= ~BUMP_ON;
    }
}

static void NvMmDekubaba_UpdateHeadPosition(NvMmDekubaba* this) {
    f32 horizontalHeadShift = (Math_CosS(this->stemSectionAngle[0]) + Math_CosS(this->stemSectionAngle[1]) +
                               Math_CosS(this->stemSectionAngle[2])) *
                              20.0f;

    this->actor.world.pos.x =
        this->actor.home.pos.x + Math_SinS(this->actor.shape.rot.y) * (horizontalHeadShift * this->size);
    this->actor.world.pos.y =
        this->actor.home.pos.y - (Math_SinS(this->stemSectionAngle[0]) + Math_SinS(this->stemSectionAngle[1]) +
                                  Math_SinS(this->stemSectionAngle[2])) *
                                     20.0f * this->size;
    this->actor.world.pos.z =
        this->actor.home.pos.z + Math_CosS(this->actor.shape.rot.y) * (horizontalHeadShift * this->size);
}

static void NvMmDekubaba_SetFireLightEffects(NvMmDekubaba* this, PlayState* play, s32 index) {
    if (this->actor.colChkInfo.damageEffect == DEKUBABA_DMGEFF_FIRE) {
        this->drawDmgEffType = NV_MM_DMGEFF_FIRE;
        this->drawDmgEffScale = 0.75f;
        this->drawDmgEffAlpha = 4.0f;
    } else if (this->actor.colChkInfo.damageEffect == DEKUBABA_DMGEFF_LIGHT) {
        this->drawDmgEffType = NV_MM_DMGEFF_LIGHT_ORBS;
        this->drawDmgEffScale = 0.75f;
        this->drawDmgEffAlpha = 4.0f;
        // MM also spawns En_Clear_Tag's small light rays at the hit (mm/BACKLOG.md)
    }
}

static void NvMmDekubaba_SetFrozenEffects(NvMmDekubaba* this) {
    this->drawDmgEffScale = 0.75f;
    this->drawDmgEffFrozenSteamScale = 1.125f;
    this->drawDmgEffAlpha = 1.0f;
    this->drawDmgEffType = NV_MM_DMGEFF_FROZEN_NO_SFX;
    this->collider.base.colType = COLTYPE_HIT3;
    this->timer = 80;
    this->actor.flags &= ~ACTOR_FLAG_HOOKSHOT_PULLS_PLAYER;
    Actor_SetColorFilter(&this->actor, 0x4000, 255, 0, 80);
}

static void NvMmDekubaba_SpawnIceEffects(NvMmDekubaba* this, PlayState* play) {
    if (this->drawDmgEffType == NV_MM_DMGEFF_FROZEN_NO_SFX) {
        this->drawDmgEffType = NV_MM_DMGEFF_FIRE;
        this->collider.base.colType = COLTYPE_HIT6;
        this->drawDmgEffAlpha = 0.0f;
        NvMmEnemy_SpawnIceEffects(play, &this->actor, this->bodyPartsPos, DEKUBABA_BODYPART_MAX, 4, this->size * 0.3f,
                                  this->size * 0.2f);
        this->actor.flags |= ACTOR_FLAG_HOOKSHOT_PULLS_PLAYER;
    }
}

static void NvMmDekubaba_SetupWait(NvMmDekubaba* this) {
    s32 i;
    ColliderJntSphElement* jntSphElem;

    this->actor.shape.rot.x = -0x4000;
    this->stemSectionAngle[0] = this->stemSectionAngle[1] = this->stemSectionAngle[2] = this->actor.shape.rot.x;

    this->actor.world.pos.x = this->actor.home.pos.x;
    this->actor.world.pos.z = this->actor.home.pos.z;
    this->actor.world.pos.y = this->actor.home.pos.y + 14.0f * this->size;

    Actor_SetScale(&this->actor, this->size * 0.01f * 0.5f);

    this->collider.base.colType = COLTYPE_HARD;
    this->collider.base.acFlags |= AC_HARD;
    this->timer = 45;

    for (i = 1; i < ARRAY_COUNT(this->colliderElements); i++) {
        jntSphElem = &this->collider.elements[i];
        jntSphElem->dim.worldSphere.center.x = this->actor.world.pos.x;
        jntSphElem->dim.worldSphere.center.y = (s32)this->actor.world.pos.y - 7;
        jntSphElem->dim.worldSphere.center.z = this->actor.world.pos.z;
    }

    this->actionFunc = NvMmDekubaba_Wait;
}

static void NvMmDekubaba_Wait(NvMmDekubaba* this, PlayState* play) {
    if (this->timer != 0) {
        this->timer--;
    }

    this->actor.world.pos.x = this->actor.home.pos.x;
    this->actor.world.pos.z = this->actor.home.pos.z;
    this->actor.world.pos.y = this->actor.home.pos.y + 14.0f * this->size;

    if ((this->timer == 0) && (this->actor.xzDistToPlayer < (200.0f * this->size)) &&
        (fabsf(this->actor.yDistToPlayer) < (30.0f * this->size))) {
        NvMmDekubaba_SetupGrow(this);
    }
}

static void NvMmDekubaba_SetupGrow(NvMmDekubaba* this) {
    s32 i;
    AnimationHeader* anim = ANIM("gDekuBabaFastChompAnim");

    Animation_Change(&this->skelAnime, anim, Animation_GetLastFrame(anim) * (1.0f / 15), 0.0f,
                     Animation_GetLastFrame(anim), ANIMMODE_ONCE, 0.0f);

    this->timer = 15;

    for (i = 2; i < ARRAY_COUNT(this->colliderElements); i++) {
        this->collider.elements[i].info.ocElemFlags |= OCELEM_ON;
    }

    this->collider.base.colType = COLTYPE_HIT6;
    this->collider.base.acFlags &= ~AC_HARD;
    Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_DEKU_WAKEUP);
    NvMmDekubaba_Log(this, "up");
    this->actionFunc = NvMmDekubaba_Grow;
}

static void NvMmDekubaba_Grow(NvMmDekubaba* this, PlayState* play) {
    Player* player = GET_PLAYER(play);
    f32 headDistHorizontal;
    f32 headDistVertical;
    f32 headShiftX;
    f32 headShiftZ;

    if (this->timer != 0) {
        this->timer--;
    }

    SkelAnime_Update(&this->skelAnime);

    this->actor.scale.x = this->actor.scale.y = this->actor.scale.z =
        this->size * 0.01f * (0.5f + (15 - this->timer) * 0.5f / 15.0f);
    Math_ScaledStepToS(&this->actor.shape.rot.x, 0x1800, 0x800);

    headDistVertical = Math_SinF(CLAMP_MAX((15 - this->timer) * (1.0f / 15), 0.7f) * M_PI) * 32.0f + 14.0f;

    if (this->actor.shape.rot.x < -0x38E3) {
        headDistHorizontal = 0.0f;
    } else if (this->actor.shape.rot.x < -0x238E) {
        Math_ScaledStepToS(&this->stemSectionAngle[0], -0x5555, 0x38E);
        headDistHorizontal = Math_CosS(this->stemSectionAngle[0]) * 20.0f;
    } else if (this->actor.shape.rot.x < -0xE38) {
        Math_ScaledStepToS(&this->stemSectionAngle[0], -0xAAA, 0x38E);
        Math_ScaledStepToS(&this->stemSectionAngle[1], -0x5555, 0x38E);
        Math_ScaledStepToS(&this->stemSectionAngle[2], -0x5555, 0x222);

        headDistHorizontal = 20.0f * (Math_CosS(this->stemSectionAngle[0]) + Math_CosS(this->stemSectionAngle[1])) +
                             (headDistVertical -
                              20.0f * (-Math_SinS(this->stemSectionAngle[0]) - Math_SinS(this->stemSectionAngle[1]))) *
                                 Math_CosS(this->stemSectionAngle[2]) / -Math_SinS(this->stemSectionAngle[2]);
    } else {
        Math_ScaledStepToS(&this->stemSectionAngle[0], -0xAAA, 0x38E);
        Math_ScaledStepToS(&this->stemSectionAngle[1], -0x31C7, 0x222);
        Math_ScaledStepToS(&this->stemSectionAngle[2], -0x5555, 0x222);

        headDistHorizontal = 20.0f * (Math_CosS(this->stemSectionAngle[0]) + Math_CosS(this->stemSectionAngle[1])) +
                             (headDistVertical -
                              20.0f * (-Math_SinS(this->stemSectionAngle[0]) - Math_SinS(this->stemSectionAngle[1]))) *
                                 Math_CosS(this->stemSectionAngle[2]) / -Math_SinS(this->stemSectionAngle[2]);
    }

    if (this->timer < 10) {
        Math_ApproachS(&this->actor.shape.rot.y, Math_Vec3f_Yaw(&this->actor.home.pos, &player->actor.world.pos), 2,
                       0xE38);
    }

    this->actor.world.pos.y = this->actor.home.pos.y + (headDistVertical * this->size);
    headShiftX = headDistHorizontal * this->size * Math_SinS(this->actor.shape.rot.y);
    headShiftZ = headDistHorizontal * this->size * Math_CosS(this->actor.shape.rot.y);
    this->actor.world.pos.x = this->actor.home.pos.x + headShiftX;
    this->actor.world.pos.z = this->actor.home.pos.z + headShiftZ;

    EffectSsHahen_SpawnBurst(play, &this->actor.home.pos, this->size * 3.0f, 0, this->size * 12.0f, this->size * 5.0f,
                             1, HAHEN_OBJECT_DEFAULT, 10, NULL);

    if (this->timer == 0) {
        if (Math_Vec3f_DistXZ(&this->actor.home.pos, &player->actor.world.pos) < (240.0f * this->size)) {
            NvMmDekubaba_SetupPrepareLunge(this);
        } else {
            NvMmDekubaba_SetupRetract(this);
        }
    }
}

static void NvMmDekubaba_SetupRetract(NvMmDekubaba* this) {
    s32 i;
    AnimationHeader* anim = ANIM("gDekuBabaFastChompAnim");

    Animation_Change(&this->skelAnime, anim, -1.5f, Animation_GetLastFrame(anim), 0.0f, ANIMMODE_ONCE, -3.0f);

    this->timer = 15;

    for (i = 2; i < ARRAY_COUNT(this->colliderElements); i++) {
        this->collider.elements[i].info.ocElemFlags &= ~OCELEM_ON;
    }

    NvMmDekubaba_Log(this, "back down");
    this->actionFunc = NvMmDekubaba_Retract;
}

static void NvMmDekubaba_Retract(NvMmDekubaba* this, PlayState* play) {
    f32 headDistHorizontal;
    f32 headDistVertical;
    f32 xShift;
    f32 zShift;

    if (this->timer != 0) {
        this->timer--;
    }

    SkelAnime_Update(&this->skelAnime);

    this->actor.scale.x = this->actor.scale.y = this->actor.scale.z =
        this->size * 0.01f * (0.5f + this->timer * (1.0f / 30));
    Math_ScaledStepToS(&this->actor.shape.rot.x, -0x4000, 0x300);

    headDistVertical = (Math_SinF(CLAMP_MAX(this->timer * 0.033f, 0.7f) * M_PI) * 32.0f) + 14.0f;

    if (this->actor.shape.rot.x < -0x38E3) {
        headDistHorizontal = 0.0f;
    } else if (this->actor.shape.rot.x < -0x238E) {
        Math_ScaledStepToS(&this->stemSectionAngle[0], -0x4000, 0x555);
        headDistHorizontal = Math_CosS(this->stemSectionAngle[0]) * 20.0f;
    } else if (this->actor.shape.rot.x < -0xE38) {
        Math_ScaledStepToS(&this->stemSectionAngle[0], -0x5555, 0x555);
        Math_ScaledStepToS(&this->stemSectionAngle[1], -0x4000, 0x555);
        Math_ScaledStepToS(&this->stemSectionAngle[2], -0x4000, 0x333);

        headDistHorizontal = 20.0f * (Math_CosS(this->stemSectionAngle[0]) + Math_CosS(this->stemSectionAngle[1])) +
                             (headDistVertical -
                              20.0f * (-Math_SinS(this->stemSectionAngle[0]) - Math_SinS(this->stemSectionAngle[1]))) *
                                 Math_CosS(this->stemSectionAngle[2]) / -Math_SinS(this->stemSectionAngle[2]);
    } else {
        Math_ScaledStepToS(&this->stemSectionAngle[0], -0x5555, 0x555);
        Math_ScaledStepToS(&this->stemSectionAngle[1], -0x5555, 0x333);
        Math_ScaledStepToS(&this->stemSectionAngle[2], -0x4000, 0x333);

        headDistHorizontal = 20.0f * (Math_CosS(this->stemSectionAngle[0]) + Math_CosS(this->stemSectionAngle[1])) +
                             (headDistVertical -
                              20.0f * (-Math_SinS(this->stemSectionAngle[0]) - Math_SinS(this->stemSectionAngle[1]))) *
                                 Math_CosS(this->stemSectionAngle[2]) / -Math_SinS(this->stemSectionAngle[2]);
    }

    this->actor.world.pos.y = this->actor.home.pos.y + (headDistVertical * this->size);
    xShift = headDistHorizontal * this->size * Math_SinS(this->actor.shape.rot.y);
    zShift = headDistHorizontal * this->size * Math_CosS(this->actor.shape.rot.y);
    this->actor.world.pos.x = this->actor.home.pos.x + xShift;
    this->actor.world.pos.z = this->actor.home.pos.z + zShift;

    EffectSsHahen_SpawnBurst(play, &this->actor.home.pos, this->size * 3.0f, 0, this->size * 12.0f, this->size * 5.0f,
                             1, HAHEN_OBJECT_DEFAULT, 10, NULL);
    if (this->timer == 0) {
        NvMmDekubaba_SetupWait(this);
    }
}

static void NvMmDekubaba_SetupDecideLunge(NvMmDekubaba* this) {
    AnimationHeader* anim = ANIM("gDekuBabaFastChompAnim");

    this->timer = Animation_GetLastFrame(anim) * 2;
    Animation_MorphToLoop(&this->skelAnime, anim, -3.0f);
    this->actionFunc = NvMmDekubaba_DecideLunge;
}

static void NvMmDekubaba_MouthSfx(NvMmDekubaba* this) {
    if (this->actor.params == DEKUBABA_BIG) {
        Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_DEKU_MOUTH);
    } else {
        Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_MIZUBABA1_MOUTH);
    }
}

static void NvMmDekubaba_DecideLunge(NvMmDekubaba* this, PlayState* play) {
    Player* player = GET_PLAYER(play);

    SkelAnime_Update(&this->skelAnime);
    if (Animation_OnFrame(&this->skelAnime, 0.0f) || Animation_OnFrame(&this->skelAnime, 12.0f)) {
        NvMmDekubaba_MouthSfx(this);
    }

    if (this->timer != 0) {
        this->timer--;
    }

    Math_ApproachS(&this->actor.shape.rot.y, Math_Vec3f_Yaw(&this->actor.home.pos, &player->actor.world.pos), 2,
                   (this->timer % 5) * 0x222);

    if (this->timer < 10) {
        this->stemSectionAngle[0] += 0x16C;
        this->stemSectionAngle[1] += 0x16C;
        this->stemSectionAngle[2] += 0xB6;
        this->actor.shape.rot.x += 0x222;
    } else if (this->timer < 20) {
        this->stemSectionAngle[0] -= 0x16C;
        this->stemSectionAngle[1] += 0x111;
        this->actor.shape.rot.x += 0x16C;
    } else if (this->timer < 30) {
        this->stemSectionAngle[1] -= 0x111;
        this->actor.shape.rot.x -= 0xB6;
    } else {
        this->stemSectionAngle[1] -= 0xB6;
        this->stemSectionAngle[2] += 0xB6;
        this->actor.shape.rot.x -= 0x16C;
    }

    NvMmDekubaba_UpdateHeadPosition(this);

    if ((240.0f * this->size) < Math_Vec3f_DistXZ(&this->actor.home.pos, &player->actor.world.pos)) {
        NvMmDekubaba_SetupRetract(this);
    } else if ((this->timer == 0) || (this->actor.xzDistToPlayer < (80.0f * this->size))) {
        NvMmDekubaba_SetupPrepareLunge(this);
    }
}

static void NvMmDekubaba_SetupPrepareLunge(NvMmDekubaba* this) {
    this->timer = 8;
    this->skelAnime.playSpeed = 0.0f;
    this->actionFunc = NvMmDekubaba_PrepareLunge;
}

static void NvMmDekubaba_PrepareLunge(NvMmDekubaba* this, PlayState* play) {
    Player* player = GET_PLAYER(play);

    if (this->timer != 0) {
        this->timer--;
    }

    Math_SmoothStepToS(&this->actor.shape.rot.x, 0x1800, 2, 0xE38, 0x71C);
    Math_ApproachS(&this->actor.shape.rot.y, Math_Vec3f_Yaw(&this->actor.home.pos, &player->actor.world.pos), 2, 0xE38);
    Math_ScaledStepToS(this->stemSectionAngle, 0xAAA, 0x444);
    Math_ScaledStepToS(&this->stemSectionAngle[1], -0x4718, 0x888);
    Math_ScaledStepToS(&this->stemSectionAngle[2], -0x6AA4, 0x888);

    if (this->timer == 0) {
        NvMmDekubaba_SetupLunge(this);
    }

    NvMmDekubaba_UpdateHeadPosition(this);
}

static void NvMmDekubaba_SetupLunge(NvMmDekubaba* this) {
    Animation_PlayOnce(&this->skelAnime, ANIM("gDekuBabaPauseChompAnim"));
    this->timer = 0;
    NvMmDekubaba_Log(this, "lunges");
    this->actionFunc = NvMmDekubaba_Lunge;
}

static void NvMmDekubaba_Lunge(NvMmDekubaba* this, PlayState* play) {
    static Color_RGBA8 sDustPrimColor = { 105, 255, 105, 255 };
    static Color_RGBA8 sDustEnvColor = { 150, 250, 150, 0 };
    s32 allStepsDone;
    s16 curFrame10;
    Vec3f velocity;

    SkelAnime_Update(&this->skelAnime);

    if (this->timer == 0) {
        if (Animation_OnFrame(&this->skelAnime, 1.0f)) {
            if (this->actor.params == DEKUBABA_BIG) {
                Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_DEKU_ATTACK);
            } else {
                Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_MIZUBABA1_ATTACK);
            }
        }

        Math_ScaledStepToS(&this->actor.shape.rot.x, 0, 0x222);

        curFrame10 = (s32)(this->skelAnime.curFrame * 10.0f);

        allStepsDone = true;
        allStepsDone &= Math_ScaledStepToS(&this->stemSectionAngle[0], -0xE38, curFrame10 + 0x38E);
        allStepsDone &= Math_ScaledStepToS(&this->stemSectionAngle[1], -0xE38, curFrame10 + 0x71C);
        allStepsDone &= Math_ScaledStepToS(&this->stemSectionAngle[2], -0xE38, curFrame10 + 0xE38);
        if (allStepsDone) {
            Animation_PlayLoopSetSpeed(&this->skelAnime, ANIM("gDekuBabaFastChompAnim"), 4.0f);
            velocity.x = Math_SinS(this->actor.shape.rot.y) * 5.0f;
            velocity.y = 0.0f;
            velocity.z = Math_CosS(this->actor.shape.rot.y) * 5.0f;
            EffectSsDust_Spawn(play, 0, &this->actor.world.pos, &velocity, &sZeroVec, &sDustPrimColor, &sDustEnvColor,
                               1, (s32)(this->size * 100.0f), 10, 0);
            this->timer = 1;
        }
    } else if (this->timer > 10) {
        NvMmDekubaba_SetupPullBack(this);
    } else {
        this->timer++;

        if ((this->timer >= 4) && !Actor_IsFacingPlayer(&this->actor, 0x16C)) {
            Math_ApproachS(&this->actor.shape.rot.y, this->actor.yawTowardsPlayer, 0xF, 0x71C);
        }

        if (Animation_OnFrame(&this->skelAnime, 0.0f) || Animation_OnFrame(&this->skelAnime, 12.0f)) {
            NvMmDekubaba_MouthSfx(this);
        }
    }

    NvMmDekubaba_UpdateHeadPosition(this);
}

static void NvMmDekubaba_SetupPullBack(NvMmDekubaba* this) {
    AnimationHeader* anim = ANIM("gDekuBabaPauseChompAnim");

    Animation_Change(&this->skelAnime, anim, 1.0f, 15.0f, Animation_GetLastFrame(anim), ANIMMODE_ONCE, -3.0f);
    this->timer = 0;
    this->actionFunc = NvMmDekubaba_PullBack;
}

static void NvMmDekubaba_PullBack(NvMmDekubaba* this, PlayState* play) {
    Vec3f dustPos;
    f32 xIncr;
    f32 zIncr;
    s32 i;

    SkelAnime_Update(&this->skelAnime);

    if (this->timer == 0) {
        Math_ScaledStepToS(&this->actor.shape.rot.x, -0x93E, 0x38E);
        Math_ScaledStepToS(&this->stemSectionAngle[0], -0x888, 0x16C);
        Math_ScaledStepToS(&this->stemSectionAngle[1], -0x888, 0x16C);

        if (Math_ScaledStepToS(&this->stemSectionAngle[2], -0x888, 0x16C)) {
            xIncr = Math_SinS(this->actor.shape.rot.y) * 30.0f * this->size;
            zIncr = Math_CosS(this->actor.shape.rot.y) * 30.0f * this->size;
            dustPos = this->actor.home.pos;

            for (i = 0; i < 3; i++) {
                NvMmDekubaba_BrownDust(play, &dustPos, (s32)(this->size * 500.0f), (s32)(this->size * 50.0f));
                dustPos.x += xIncr;
                dustPos.z += zIncr;
            }

            this->timer = 1;
        }
    } else if (this->timer == 11) {
        Math_ScaledStepToS(&this->actor.shape.rot.x, -0x93E, 0x200);
        Math_ScaledStepToS(this->stemSectionAngle, -0xAAA, 0x200);
        Math_ScaledStepToS(&this->stemSectionAngle[2], -0x5C71, 0x200);

        if (Math_ScaledStepToS(&this->stemSectionAngle[1], 0x238C, 0x200)) {
            this->timer = 12;
        }
    } else if (this->timer == 18) {
        Math_ScaledStepToS(&this->actor.shape.rot.x, 0x2AA8, 0xAAA);

        if (Math_ScaledStepToS(&this->stemSectionAngle[0], 0x1554, 0x5B0)) {
            this->timer = 25;
        }

        Math_ScaledStepToS(&this->stemSectionAngle[1], -0x38E3, 0xAAA);
        Math_ScaledStepToS(&this->stemSectionAngle[2], -0x5C71, 0x2D8);
    } else if (this->timer == 25) {
        Math_ScaledStepToS(&this->actor.shape.rot.x, -0x5550, 0xAAA);

        if (Math_ScaledStepToS(&this->stemSectionAngle[0], -0x6388, 0x93E)) {
            this->timer = 26;
        }

        Math_ScaledStepToS(&this->stemSectionAngle[1], -0x3FFC, 0x4FA);
        Math_ScaledStepToS(&this->stemSectionAngle[2], -0x238C, 0x444);
    } else if (this->timer == 26) {
        Math_ScaledStepToS(&this->actor.shape.rot.x, 0x1800, 0x93E);

        if (Math_ScaledStepToS(&this->stemSectionAngle[0], -0x1555, 0x71C)) {
            this->timer = 27;
        }

        Math_ScaledStepToS(&this->stemSectionAngle[1], -0x38E3, 0x2D8);
        Math_ScaledStepToS(&this->stemSectionAngle[2], -0x5C71, 0x5B0);
    } else if (this->timer >= 27) {
        this->timer++;
        if (this->timer > 30) {
            if (this->actor.xzDistToPlayer < (80.0f * this->size)) {
                NvMmDekubaba_SetupPrepareLunge(this);
            } else {
                NvMmDekubaba_SetupDecideLunge(this);
            }
        }
    } else {
        this->timer++;
        if (this->timer == 10) {
            Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_DEKU_SCRAPE);
        }

        if (this->timer >= 12) {
            Math_ScaledStepToS(&this->stemSectionAngle[2], -0x5C71, 0x88);
        }
    }

    NvMmDekubaba_UpdateHeadPosition(this);
}

static void NvMmDekubaba_SetupRecover(NvMmDekubaba* this) {
    this->timer = 9;
    this->collider.base.acFlags |= AC_ON;
    this->skelAnime.playSpeed = -1.0f;
    this->actionFunc = NvMmDekubaba_Recover;
}

static void NvMmDekubaba_Recover(NvMmDekubaba* this, PlayState* play) {
    s32 anyStepsDone;

    SkelAnime_Update(&this->skelAnime);

    if (this->timer > 8) {
        anyStepsDone = Math_SmoothStepToS(&this->actor.shape.rot.x, 0x1800, 1, 0x11C6, 0x71C);
        anyStepsDone |= Math_SmoothStepToS(&this->stemSectionAngle[0], -0x1555, 1, 0xAAA, 0x71C);
        anyStepsDone |= Math_SmoothStepToS(&this->stemSectionAngle[1], -0x38E3, 1, 0xE38, 0x71C);
        anyStepsDone |= Math_SmoothStepToS(&this->stemSectionAngle[2], -0x5C71, 1, 0x11C6, 0x71C);
        if (!anyStepsDone) {
            this->timer = 8;
        }
    } else {
        if (this->timer != 0) {
            this->timer--;
        }

        if (this->timer == 0) {
            NvMmDekubaba_SetupDecideLunge(this);
        }
    }

    NvMmDekubaba_UpdateHeadPosition(this);
}

#define DEKUBABA_HIT_NO_STUN 0
#define DEKUBABA_HIT_STUN_OTHER 1
#define DEKUBABA_HIT_STUN_NUT 2
#define DEKUBABA_HIT_STUN_ELECTRIC 3

static void NvMmDekubaba_SetupHit(NvMmDekubaba* this, s32 hitType) {
    Animation_MorphToPlayOnce(&this->skelAnime, ANIM("gDekuBabaPauseChompAnim"), -5.0f);
    this->timer = hitType;
    this->collider.base.acFlags &= ~AC_ON;
    Actor_SetScale(&this->actor, this->size * 0.01f);

    if (hitType == DEKUBABA_HIT_STUN_NUT) {
        Actor_SetColorFilter(&this->actor, 0, 155, 0, 42);
    } else if (hitType == DEKUBABA_HIT_STUN_ELECTRIC) {
        Actor_SetColorFilter(&this->actor, 0, 155, 0, 42);
        this->drawDmgEffType = NV_MM_DMGEFF_ELECTRIC_SPARKS_LARGE;
        this->drawDmgEffScale = 0.75f;
        this->drawDmgEffAlpha = 2.0f;
    } else {
        Actor_SetColorFilter(&this->actor, 0x4000, 255, 0, 42);
    }
    this->actionFunc = NvMmDekubaba_Hit;
}

/** Hit by a weapon or hit something when lunging. */
static void NvMmDekubaba_Hit(NvMmDekubaba* this, PlayState* play) {
    s32 allStepsDone;

    SkelAnime_Update(&this->skelAnime);
    allStepsDone = true;
    allStepsDone &= Math_ScaledStepToS(&this->actor.shape.rot.x, -0x4000, 0xE38);
    allStepsDone &= Math_ScaledStepToS(this->stemSectionAngle, -0x4000, 0xE38);
    allStepsDone &= Math_ScaledStepToS(&this->stemSectionAngle[1], -0x4000, 0xE38);
    allStepsDone &= Math_ScaledStepToS(&this->stemSectionAngle[2], -0x4000, 0xE38);
    if (allStepsDone) {
        if (this->actor.colChkInfo.health == 0) {
            NvMmDekubaba_SetupShrinkDie(this);
        } else {
            this->collider.base.acFlags |= AC_ON;

            if (this->timer == DEKUBABA_HIT_NO_STUN) {
                if (this->actor.xzDistToPlayer < (80.0f * this->size)) {
                    NvMmDekubaba_SetupPrepareLunge(this);
                } else {
                    NvMmDekubaba_SetupRecover(this);
                }
            } else {
                NvMmDekubaba_SetupStunnedVertical(this);
            }
        }
    }

    NvMmDekubaba_UpdateHeadPosition(this);
}

static void NvMmDekubaba_SetupPrunedSomersaultDie(NvMmDekubaba* this) {
    this->timer = 0;
    this->skelAnime.playSpeed = 0.0f;
    this->actor.gravity = -0.8f;
    this->actor.velocity.y = 4.0f;
    this->actor.world.rot.y = this->actor.shape.rot.y + 0x8000;
    this->actor.speedXZ = this->size * 3.0f;
    this->collider.base.acFlags &= ~AC_ON;
    this->actor.flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED | ACTOR_FLAG_DRAW_CULLING_DISABLED;
    NvMmDekubaba_Log(this, "head cut off");
    this->actionFunc = NvMmDekubaba_PrunedSomersaultDie;
}

static void NvMmDekubaba_PrunedSomersaultDie(NvMmDekubaba* this, PlayState* play) {
    s32 i;
    Vec3f dustPos;
    f32 deltaX;
    f32 deltaY;
    f32 deltaZ;

    Math_StepToF(&this->actor.speedXZ, 0.0f, this->size * 0.1f);

    if (this->timer == 0) {
        Math_ScaledStepToS(&this->actor.shape.rot.x, 0x4800, 0x71C);
        Math_ScaledStepToS(this->stemSectionAngle, 0x4800, 0x71C);
        Math_ScaledStepToS(&this->stemSectionAngle[1], 0x4800, 0x71C);

        EffectSsHahen_SpawnBurst(play, &this->actor.world.pos, this->size * 3.0f, 0, (s32)(this->size * 12.0f),
                                 (s32)(this->size * 5.0f), 1, HAHEN_OBJECT_DEFAULT, 10, NULL);

        if ((this->actor.scale.x > 0.005f) &&
            ((this->actor.bgCheckFlags & BGCHECKFLAG_GROUND_TOUCH) || (this->actor.bgCheckFlags & BGCHECKFLAG_WALL))) {
            this->actor.scale.z = 0.0f;
            this->actor.scale.y = 0.0f;
            this->actor.scale.x = 0.0f;
            this->actor.speedXZ = 0.0f;
            this->actor.flags &= ~(ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_HOSTILE);
            EffectSsHahen_SpawnBurst(play, &this->actor.world.pos, this->size * 3.0f, 0, (s32)(this->size * 12.0f),
                                     (s32)(this->size * 5.0f), 15, HAHEN_OBJECT_DEFAULT, 10, NULL);
        }

        if (this->actor.bgCheckFlags & BGCHECKFLAG_GROUND_TOUCH) {
            Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_EYEGOLE_ATTACK);
            this->timer = 1;
        }
    } else if (this->timer == 1) {
        dustPos = this->actor.world.pos;

        deltaY = 20.0f * Math_SinS(this->actor.shape.rot.x);
        deltaX = -20.0f * Math_CosS(this->actor.shape.rot.x) * Math_SinS(this->actor.shape.rot.y);
        deltaZ = -20.0f * Math_CosS(this->actor.shape.rot.x) * Math_CosS(this->actor.shape.rot.y);

        for (i = 0; i < 4; i++) {
            NvMmDekubaba_BrownDust(play, &dustPos, 500, 50);
            dustPos.x += deltaX;
            dustPos.y += deltaY;
            dustPos.z += deltaZ;
        }

        NvMmDekubaba_BrownDust(play, &this->actor.home.pos, (s32)(this->size * 500.0f), (s32)(this->size * 100.0f));
        NvMmDekubaba_SetupDeadStickDrop(this, play);
    }
}

static void NvMmDekubaba_SetupShrinkDie(NvMmDekubaba* this) {
    AnimationHeader* anim = ANIM("gDekuBabaFastChompAnim");

    Animation_Change(&this->skelAnime, anim, -1.5f, Animation_GetLastFrame(anim), 0.0f, ANIMMODE_ONCE, -3.0f);
    this->collider.base.acFlags &= ~AC_ON;
    NvMmDekubaba_Log(this, "shrinks away");
    this->actionFunc = NvMmDekubaba_ShrinkDie;
}

/** Die and drop Deku Nuts (the Deku Stick drop is NvMmDekubaba_DeadStickDrop). */
static void NvMmDekubaba_ShrinkDie(NvMmDekubaba* this, PlayState* play) {
    Math_StepToF(&this->actor.world.pos.y, this->actor.home.pos.y, this->size * 5.0f);

    if (Math_StepToF(&this->actor.scale.x, this->size * 0.1f * 0.01f, this->size * 0.1f * 0.01f)) {
        NvMmDekubaba_BrownDust(play, &this->actor.home.pos, (s32)(this->size * 500.0f), (s32)(this->size * 100.0f));

        if (!this->actor.dropFlag) {
            Item_DropCollectible(play, &this->actor.world.pos, ITEM00_NUTS);
            if (this->actor.params == DEKUBABA_BIG) {
                Item_DropCollectible(play, &this->actor.world.pos, ITEM00_NUTS);
                Item_DropCollectible(play, &this->actor.world.pos, ITEM00_NUTS);
            }
        } else {
            Item_DropCollectibleRandom(play, &this->actor, &this->actor.world.pos, 0x30);
        }
        NvMmDekubaba_Log(this, "dead");
        Actor_Kill(&this->actor);
    }

    this->actor.scale.y = this->actor.scale.z = this->actor.scale.x;
    this->actor.shape.rot.z += 0x1C70;
    EffectSsHahen_SpawnBurst(play, &this->actor.home.pos, this->size * 3.0f, 0, (s32)(this->size * 12.0f),
                             (s32)(this->size * 5.0f), 1, HAHEN_OBJECT_DEFAULT, 10, NULL);
}

static void NvMmDekubaba_SetupStunnedVertical(NvMmDekubaba* this) {
    s32 i;
    AnimationHeader* anim = ANIM("gDekuBabaFastChompAnim");

    for (i = 1; i < ARRAY_COUNT(this->colliderElements); i++) {
        this->collider.elements[i].info.bumperFlags |= BUMP_ON;
    }

    if (this->timer == 1) {
        Animation_Change(&this->skelAnime, anim, 4.0f, 0.0f, Animation_GetLastFrame(anim), ANIMMODE_LOOP, -3.0f);
        this->timer = 40;
    } else {
        Animation_Change(&this->skelAnime, anim, 0.0f, 0.0f, Animation_GetLastFrame(anim), ANIMMODE_LOOP, -3.0f);
        this->timer = 40;
    }

    this->actor.world.pos.x = this->actor.home.pos.x;
    this->actor.world.pos.y = this->actor.home.pos.y + (60.0f * this->size);
    this->actor.world.pos.z = this->actor.home.pos.z;
    NvMmDekubaba_Log(this, "stunned");
    this->actionFunc = NvMmDekubaba_StunnedVertical;
}

static void NvMmDekubaba_StunnedVertical(NvMmDekubaba* this, PlayState* play) {
    SkelAnime_Update(&this->skelAnime);

    if (this->timer != 0) {
        this->timer--;
    }

    if (this->timer == 0) {
        NvMmDekubaba_DisableHitboxes(this);

        if (this->actor.xzDistToPlayer < (80.0f * this->size)) {
            NvMmDekubaba_SetupPrepareLunge(this);
        } else {
            NvMmDekubaba_SetupRecover(this);
        }
    }
}

static void NvMmDekubaba_SetupSway(NvMmDekubaba* this) {
    this->targetSwayAngle = -0x6000;
    this->stemSectionAngle[2] = -0x5000;
    this->stemSectionAngle[1] = -0x4800;
    NvMmDekubaba_DisableHitboxes(this);
    Actor_SetColorFilter(&this->actor, 0x4000, 255, 0, 35);
    this->collider.base.acFlags &= ~AC_ON;
    NvMmDekubaba_Log(this, "sways");
    this->actionFunc = NvMmDekubaba_Sway;
}

/** Sway back and forth with decaying amplitude until close enough to vertical. */
static void NvMmDekubaba_Sway(NvMmDekubaba* this, PlayState* play) {
    s16 angleToVertical;

    SkelAnime_Update(&this->skelAnime);
    Math_ScaledStepToS(&this->actor.shape.rot.x, this->stemSectionAngle[0], 0x71C);
    Math_ScaledStepToS(this->stemSectionAngle, this->stemSectionAngle[1], 0x71C);
    Math_ScaledStepToS(&this->stemSectionAngle[1], this->stemSectionAngle[2], 0x71C);
    if (Math_ScaledStepToS(&this->stemSectionAngle[2], this->targetSwayAngle, 0x71C)) {
        this->targetSwayAngle = -0x4000 - (s32)((this->targetSwayAngle + 0x4000) * 0.8f);
    }

    angleToVertical = this->targetSwayAngle + 0x4000;

    if (ABS(angleToVertical) < 0x100) {
        this->collider.base.acFlags |= AC_ON;
        if (this->actor.xzDistToPlayer < (80.0f * this->size)) {
            NvMmDekubaba_SetupPrepareLunge(this);
        } else {
            NvMmDekubaba_SetupRecover(this);
        }
    }
    NvMmDekubaba_UpdateHeadPosition(this);
}

static void NvMmDekubaba_SetupFrozen(NvMmDekubaba* this) {
    NvMmDekubaba_SetFrozenEffects(this);
    NvMmDekubaba_Log(this, "frozen");
    this->actionFunc = NvMmDekubaba_Frozen;
}

static void NvMmDekubaba_Frozen(NvMmDekubaba* this, PlayState* play) {
    if (this->timer != 0) {
        this->timer--;
    }
    if (this->timer == 0) {
        NvMmDekubaba_SpawnIceEffects(this, play);

        if (this->actor.colChkInfo.health == 0) {
            NvMmDekubaba_SetupShrinkDie(this);
        } else if (this->actor.xzDistToPlayer < (80.0f * this->size)) {
            NvMmDekubaba_SetupPrepareLunge(this);
        } else {
            NvMmDekubaba_SetupRecover(this);
        }
    }
}

static void NvMmDekubaba_SetupDeadStickDrop(NvMmDekubaba* this, PlayState* play) {
    Actor_SetScale(&this->actor, 0.03f);
    this->actor.shape.rot.x -= 0x4000;
    this->actor.shape.yOffset = 1000.0f;
    this->actor.gravity = 0.0f;
    this->actor.velocity.y = 0.0f;
    this->actor.shape.shadowScale = 3.0f;
    Actor_ChangeCategory(play, &play->actorCtx, &this->actor, ACTORCAT_MISC);
    this->actor.flags &= ~ACTOR_FLAG_DRAW_CULLING_DISABLED;
    this->timer = 200;
    this->drawDmgEffAlpha = 0.0f;
    NvMmDekubaba_Log(this, "deku stick");
    this->actionFunc = NvMmDekubaba_DeadStickDrop;
}

static void NvMmDekubaba_DeadStickDrop(NvMmDekubaba* this, PlayState* play) {
    if (this->timer != 0) {
        this->timer--;
    }

    if (Actor_HasParent(&this->actor, play) || (this->timer == 0)) {
        Actor_Kill(&this->actor);
        return;
    }

    Actor_OfferGetItemNearby(&this->actor, play, GI_STICKS_1);
}

static void NvMmDekubaba_UpdateDamage(NvMmDekubaba* this, PlayState* play) {
    s32 newHealth;
    s32 i;
    ColliderJntSphElement* jntSphElem;

    if (this->collider.base.acFlags & AC_HIT) {
        this->collider.base.acFlags &= ~AC_HIT;

        jntSphElem = &this->collider.elements[0];
        for (i = 0; i < ARRAY_COUNT(this->colliderElements); i++, jntSphElem++) {
            if (jntSphElem->info.bumperFlags & BUMP_HIT) {
                break;
            }
        }
        if ((i == ARRAY_COUNT(this->colliderElements)) ||
            !NvMmEnemy_TakeDamage(&this->actor, &jntSphElem->info, sDamageTable)) {
            return;
        }
        NvMmEnemy_SetDropFlag(&this->actor, &jntSphElem->info);

        if ((this->collider.base.colType != COLTYPE_HARD) &&
            (this->actor.colChkInfo.damageEffect != DEKUBABA_DMGEFF_HOOKSHOT)) {
            if ((this->drawDmgEffType != NV_MM_DMGEFF_FROZEN_NO_SFX) ||
                !((0xDB0B3 >> NvMmEnemy_MmDamageType(jntSphElem->info.acHitInfo->toucher.dmgFlags)) & 1)) {
                NvMmDekubaba_SpawnIceEffects(this, play);
                newHealth = this->actor.colChkInfo.health - this->actor.colChkInfo.damage;

                if (this->actionFunc != NvMmDekubaba_StunnedVertical) {
                    if (this->actor.colChkInfo.damageEffect == DEKUBABA_DMGEFF_ICE) {
                        NvMmDekubaba_SetupFrozen(this);
                    } else if (this->actor.colChkInfo.damageEffect == DEKUBABA_DMGEFF_ELECTRIC) {
                        NvMmDekubaba_SetupHit(this, DEKUBABA_HIT_STUN_ELECTRIC);
                    } else if (this->actor.colChkInfo.damageEffect == DEKUBABA_DMGEFF_NUT) {
                        NvMmDekubaba_SetupHit(this, DEKUBABA_HIT_STUN_NUT);
                    } else {
                        NvMmDekubaba_SetFireLightEffects(this, play, i);

                        if (this->actionFunc == NvMmDekubaba_PullBack) {
                            if (newHealth <= 0) {
                                newHealth = 1;
                            }
                            NvMmDekubaba_SetupHit(this, DEKUBABA_HIT_STUN_OTHER);
                        } else {
                            NvMmDekubaba_SetupHit(this, DEKUBABA_HIT_NO_STUN);
                        }
                    }
                } else {
                    if (this->actor.colChkInfo.damageEffect == DEKUBABA_DMGEFF_CUT) {
                        if (newHealth > 0) {
                            NvMmDekubaba_SetupSway(this);
                        } else {
                            NvMmDekubaba_SetupPrunedSomersaultDie(this);
                        }
                    } else if (this->actor.colChkInfo.damageEffect == DEKUBABA_DMGEFF_ELECTRIC) {
                        NvMmDekubaba_SetupHit(this, DEKUBABA_HIT_STUN_ELECTRIC);
                    } else if (this->actor.colChkInfo.damageEffect == DEKUBABA_DMGEFF_NUT) {
                        NvMmDekubaba_SetupHit(this, DEKUBABA_HIT_STUN_NUT);
                    } else if (this->actor.colChkInfo.damageEffect == DEKUBABA_DMGEFF_ICE) {
                        NvMmDekubaba_SetupFrozen(this);
                    } else {
                        NvMmDekubaba_SetFireLightEffects(this, play, i);
                        NvMmDekubaba_SetupHit(this, DEKUBABA_HIT_NO_STUN);
                    }
                }

                if (newHealth < 0) {
                    this->actor.colChkInfo.health = 0;
                } else {
                    this->actor.colChkInfo.health = newHealth;
                }
            } else {
                return;
            }
        } else {
            return;
        }
    } else if ((play->actorCtx.unk_02 != 0) && (this->actor.xyzDistToPlayerSq < SQ(200.0f)) &&
               (this->collider.base.colType != COLTYPE_HARD) &&
               (this->actionFunc != NvMmDekubaba_StunnedVertical) && (this->actionFunc != NvMmDekubaba_Hit) &&
               (this->actor.colChkInfo.health != 0)) {
        // a Goron's pound or a bomb's blast nearby (MM's actorCtx.unk2, OoT's unk_02)
        this->actor.colChkInfo.health--;
        this->actor.dropFlag = 0;
        NvMmDekubaba_SetupHit(this, DEKUBABA_HIT_STUN_OTHER);
    } else {
        return;
    }

    if (this->actor.colChkInfo.health != 0) {
        if ((this->timer == 2) || (this->timer == 3)) {
            Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_COMMON_FREEZE);
        } else {
            Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_DEKU_DAMAGE);
        }
    } else {
        Enemy_StartFinishingBlow(play, &this->actor);

        if (this->drawDmgEffType == NV_MM_DMGEFF_FROZEN_NO_SFX) {
            this->timer = 3;
            this->collider.base.acFlags &= ~AC_ON;
        } else if (this->drawDmgEffAlpha > 1.5f) {
            this->drawDmgEffAlpha = 1.5f;
        }

        if (this->actor.params == DEKUBABA_BIG) {
            Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_DEKU_DEAD);
        } else {
            Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_DEKU_JR_DEAD);
        }
    }
}

void NvMmDekubaba_Update(Actor* thisx, PlayState* play) {
    NvMmDekubaba* this = (NvMmDekubaba*)thisx;

    if (this->collider.base.atFlags & AT_HIT) {
        this->collider.base.atFlags &= ~AT_HIT;
        NvMmDekubaba_Log(this, "bites Link");
        NvMmDekubaba_SetupRecover(this);
    }

    NvMmDekubaba_UpdateDamage(this, play);
    this->actionFunc(this, play);

    if (this->actionFunc == NvMmDekubaba_PrunedSomersaultDie) {
        Actor_MoveXZGravity(&this->actor);
        Actor_UpdateBgCheckInfo(play, &this->actor, 10.0f, this->size * 15.0f, 10.0f, 1 | 4);
    } else if (this->actionFunc != NvMmDekubaba_DeadStickDrop) {
        Actor_UpdateBgCheckInfo(play, &this->actor, 0.0f, 0.0f, 0.0f, 4);
        if (this->boundFloor == NULL) {
            this->boundFloor = this->actor.floorPoly;
        }
    }

    if (this->actionFunc == NvMmDekubaba_Lunge) {
        CollisionCheck_SetAT(play, &play->colChkCtx, &this->collider.base);
        this->actor.flags |= ACTOR_FLAG_SFX_FOR_PLAYER_BODY_HIT;
    }

    if (this->collider.base.acFlags & AC_ON) {
        CollisionCheck_SetAC(play, &play->colChkCtx, &this->collider.base);
    }

    if (this->actionFunc != NvMmDekubaba_DeadStickDrop) {
        CollisionCheck_SetOC(play, &play->colChkCtx, &this->collider.base);
    }

    if (this->drawDmgEffAlpha > 0.0f) {
        if (this->drawDmgEffType != NV_MM_DMGEFF_FROZEN_NO_SFX) {
            Math_StepToF(&this->drawDmgEffAlpha, 0.0f, 0.05f);
            this->drawDmgEffScale = (this->drawDmgEffAlpha + 1.0f) * 0.375f;
            this->drawDmgEffScale = CLAMP_MAX(this->drawDmgEffScale, 0.75f);
        } else if (!Math_StepToF(&this->drawDmgEffFrozenSteamScale, 0.75f, 0.75f / 40)) {
            Actor_PlaySfx_Flagged(&this->actor, NV_MM_SE_EV_ICE_FREEZE - SFX_FLAG);
        }
    }
}

static void NvMmDekubaba_LoadMtx(PlayState* play, Gfx** disp) {
    gSPMatrix((*disp)++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
}

static void NvMmDekubaba_DrawStemRetracted(NvMmDekubaba* this, PlayState* play) {
    f32 horizontalScale;
    s32 i;

    OPEN_DISPS(play->state.gfxCtx);

    horizontalScale = this->size * 0.01f;

    Matrix_Translate(this->actor.home.pos.x, this->actor.home.pos.y + (-6.0f * this->size), this->actor.home.pos.z,
                     MTXMODE_NEW);
    Matrix_RotateZYX(this->stemSectionAngle[0], this->actor.shape.rot.y, 0, MTXMODE_APPLY);
    Matrix_Scale(horizontalScale, horizontalScale, horizontalScale, MTXMODE_APPLY);
    NvMmDekubaba_LoadMtx(play, &POLY_OPA_DISP);
    gSPDisplayList(POLY_OPA_DISP++, DL("gDekuBabaStemTopDL"));

    for (i = DEKUBABA_BODYPART_1; i < DEKUBABA_BODYPART_MAX; i++) {
        Matrix_MultVec3f(&sZeroVec, &this->bodyPartsPos[i]);
    }

    Actor_SetFocus(&this->actor, 0.0f);

    CLOSE_DISPS(play->state.gfxCtx);
}

static void NvMmDekubaba_DrawStemExtended(NvMmDekubaba* this, PlayState* play) {
    Gfx* stemDLists[] = { DL("gDekuBabaStemTopDL"), DL("gDekuBabaStemMiddleDL"), DL("gDekuBabaStemBaseDL") };
    MtxF mf;
    s32 i;
    f32 scale;
    f32 horizontalStepSize;
    s32 stemSections;

    OPEN_DISPS(play->state.gfxCtx);

    if (this->actionFunc == NvMmDekubaba_PrunedSomersaultDie) {
        stemSections = 2;
    } else {
        stemSections = 3;
    }

    scale = this->size * 0.01f;
    Matrix_Translate(this->actor.world.pos.x, this->actor.world.pos.y, this->actor.world.pos.z, MTXMODE_NEW);
    Matrix_Scale(scale, scale, scale, MTXMODE_APPLY);
    Matrix_Get(&mf);

    for (i = 0; i < stemSections; i++) {
        mf.yw += 20.0f * Math_SinS(this->stemSectionAngle[i]) * this->size;
        horizontalStepSize = Math_CosS(this->stemSectionAngle[i]) * 20.0f * this->size;
        mf.xw -= horizontalStepSize * Math_SinS(this->actor.shape.rot.y);
        mf.zw -= horizontalStepSize * Math_CosS(this->actor.shape.rot.y);

        Matrix_Put(&mf);
        Matrix_RotateZYX(this->stemSectionAngle[i], this->actor.shape.rot.y, 0, MTXMODE_APPLY);
        NvMmDekubaba_LoadMtx(play, &POLY_OPA_DISP);
        gSPDisplayList(POLY_OPA_DISP++, stemDLists[i]);

        Collider_UpdateSpheres(51 + 2 * i, &this->collider);
        Collider_UpdateSpheres(52 + 2 * i, &this->collider);

        if (i == 0) {
            if (this->actionFunc != NvMmDekubaba_Sway) {
                this->actor.focus.pos.x = mf.xw;
                this->actor.focus.pos.y = mf.yw;
                this->actor.focus.pos.z = mf.zw;
            } else {
                this->actor.focus.pos.x = this->actor.home.pos.x;
                this->actor.focus.pos.y = this->actor.home.pos.y + (40.0f * this->size);
                this->actor.focus.pos.z = this->actor.home.pos.z;
            }
        }

        Matrix_MultVec3f(&sZeroVec, &this->bodyPartsPos[DEKUBABA_BODYPART_1 + i]);
    }

    CLOSE_DISPS(play->state.gfxCtx);
}

static void NvMmDekubaba_DrawStemBasePruned(NvMmDekubaba* this, PlayState* play) {
    OPEN_DISPS(play->state.gfxCtx);

    Matrix_RotateZYX(this->stemSectionAngle[2], this->actor.shape.rot.y, 0, MTXMODE_APPLY);
    NvMmDekubaba_LoadMtx(play, &POLY_OPA_DISP);
    gSPDisplayList(POLY_OPA_DISP++, DL("gDekuBabaStemBaseDL"));

    Collider_UpdateSpheres(55, &this->collider);
    Collider_UpdateSpheres(56, &this->collider);

    Matrix_MultVec3f(&sZeroVec, &this->bodyPartsPos[DEKUBABA_BODYPART_3]);

    CLOSE_DISPS(play->state.gfxCtx);
}

static void NvMmDekubaba_DrawShadow(NvMmDekubaba* this, PlayState* play) {
    MtxF mf;
    f32 horizontalScale;

    OPEN_DISPS(play->state.gfxCtx);

    Gfx_SetupDL_44Xlu(play->state.gfxCtx);

    gDPSetPrimColor(POLY_XLU_DISP++, 0, 0, 0, 0, 0, 255);

    func_80038A28(this->boundFloor, this->actor.home.pos.x, this->actor.home.pos.y, this->actor.home.pos.z, &mf);
    Matrix_Mult(&mf, MTXMODE_NEW);
    horizontalScale = this->size * 0.15f;
    Matrix_Scale(horizontalScale, 1.0f, horizontalScale, MTXMODE_APPLY);
    NvMmDekubaba_LoadMtx(play, &POLY_XLU_DISP);
    gSPDisplayList(POLY_XLU_DISP++, gCircleShadowDL);

    CLOSE_DISPS(play->state.gfxCtx);
}

static void NvMmDekubaba_PostLimbDraw(PlayState* play, s32 limbIndex, Gfx** dList, Vec3s* rot, void* thisx) {
    NvMmDekubaba* this = (NvMmDekubaba*)thisx;

    if (limbIndex == DEKUBABA_LIMB_ROOT) {
        Collider_UpdateSpheres(limbIndex, &this->collider);
    }
}

void NvMmDekubaba_Draw(Actor* thisx, PlayState* play) {
    NvMmDekubaba* this = (NvMmDekubaba*)thisx;
    f32 scale;

    OPEN_DISPS(play->state.gfxCtx);

    Gfx_SetupDL_25Opa(play->state.gfxCtx);
    Math_Vec3f_Copy(&this->bodyPartsPos[DEKUBABA_BODYPART_0], &this->actor.world.pos);

    if (this->actionFunc != NvMmDekubaba_DeadStickDrop) {
        SkelAnime_DrawOpa(play, this->skelAnime.skeleton, this->skelAnime.jointTable, NULL, NvMmDekubaba_PostLimbDraw,
                          this);
        if (this->actionFunc == NvMmDekubaba_Wait) {
            NvMmDekubaba_DrawStemRetracted(this, play);
        } else {
            NvMmDekubaba_DrawStemExtended(this, play);
        }

        scale = this->size * 0.01f;
        Matrix_Translate(this->actor.home.pos.x, this->actor.home.pos.y, this->actor.home.pos.z, MTXMODE_NEW);
        Matrix_RotateY(BINANG_TO_RAD(this->actor.home.rot.y), MTXMODE_APPLY);
        Matrix_Scale(scale, scale, scale, MTXMODE_APPLY);
        NvMmDekubaba_LoadMtx(play, &POLY_OPA_DISP);
        gSPDisplayList(POLY_OPA_DISP++, DL("gDekuBabaBaseLeavesDL"));

        if (this->actionFunc == NvMmDekubaba_PrunedSomersaultDie) {
            NvMmDekubaba_DrawStemBasePruned(this, play);
        }
        if (this->boundFloor != NULL) {
            NvMmDekubaba_DrawShadow(this, play);
        }

        // Display solid until 40 frames left, then blink until killed.
    } else if ((this->timer > 40) || ((this->timer % 2) != 0)) {
        Matrix_Translate(0.0f, 0.0f, 200.0f, MTXMODE_APPLY);
        NvMmDekubaba_LoadMtx(play, &POLY_OPA_DISP);
        gSPDisplayList(POLY_OPA_DISP++, DL("gDekuBabaStickDropDL"));
    }

    CLOSE_DISPS(play->state.gfxCtx);
    NvMmEnemy_DrawDamageEffects(play, &this->actor, this->bodyPartsPos, DEKUBABA_BODYPART_MAX,
                                this->drawDmgEffScale * this->size, this->drawDmgEffFrozenSteamScale,
                                this->drawDmgEffAlpha, this->drawDmgEffType);
}
