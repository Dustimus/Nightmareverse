/*
 * Nightmareverse: MM's Bad Bats (En_Bat, MM id 0x15B), ported closely (mm/README.md "MM's enemies"): MM's
 * model (object_bat: a body and nine wing frames drawn in turn, no skeleton), flying about its spot (within
 * 300 units, 100 up or down), then diving at Link once he is within 300 units (at most three at a time,
 * not with the Stone Mask or on Epona; params flag 2: only within 150 units up or down) for up to 300
 * frames, peeling off when it hits him, the ground, water or a wall facing him. Any hit kills it (it spins
 * down and puffs out where it lands; fire, ice and light arrows burn, freeze or light it up); nuts and
 * Zora's barrier stun it. Params: the low 5 bits how many to make (1F: one), then 3 flag bits (1: wider
 * bg check, 2: the height check, 4: perched), then a switch flag (used in the graveyard).
 * Not yet (mm/BACKLOG.md): the graveyard's second-day group (room -1, its switch flag once all are dead),
 * MM's light-ray effect on light arrows, Tatl's hint.
 */
#include "global.h"
#include <stdio.h>
#include <stdlib.h>
#include "nv_mm_sfx.h"
#include "nv_mm_enemy.h"

#define BAT(name) ("__OTR__mm/objects/object_bat/" name)

s32 NvMmActor_Id(s32 mmId);

#define BAD_BAT_GET_TYPE(thisx) (((thisx)->params >> 0) & 0x1F)
#define BAD_BAT_GET_PARAMFLAGS(thisx) (((thisx)->params >> 5) & 7)
#define BAD_BAT_GET_SWITCH_FLAG(thisx) (((thisx)->params >> 8) & 0xFF)
#define BAD_BAT_PARAMS(switchFlag, paramflags, type) ((type) | ((paramflags) << 5) | ((switchFlag) << 8))
#define BAD_BAT_PARAMFLAG_0 (1 << 0)
#define BAD_BAT_PARAMFLAG_CHECK_HEIGHTREL (1 << 1)
#define BAD_BAT_PARAMFLAG_PERCH (1 << 2)
#define BAD_BAT_GET_NUMBER_TO_SPAWN(thisx) ((thisx)->params)

#define BAD_BAT_BODYPART_MAX 3
#define BAD_BAT_FLAP_FRAME 5
#define BAD_BAT_MAX_NUMBER_ATTACKING 3

struct NvMmBat;
typedef void (*NvMmBatFunc)(struct NvMmBat*, PlayState*);

typedef struct NvMmBat {
    Actor actor;
    NvMmBatFunc actionFunc;
    u8 drawDmgEffType;
    u8 paramFlags;
    s16 switchFlag;
    s16 timer;
    s16 pitchTarget;
    s16 yawTarget;
    s16 animationFrame; // MM's manual animation using display lists
    f32 drawDmgEffScale;
    f32 drawDmgEffFrozenSteamScale;
    f32 drawDmgEffAlpha;
    Vec3f bodyPartsPos[BAD_BAT_BODYPART_MAX];
    ColliderJntSph collider; // MM's ColliderSphere: a joint-sphere collider with one sphere
    ColliderJntSphElement colliderElements[1];
} NvMmBat;

const size_t gNvMmBatSize = sizeof(NvMmBat);

void NvMmBat_Draw(Actor* thisx, PlayState* play);
static void NvMmBat_SetupPerch(NvMmBat* this);
static void NvMmBat_Perch(NvMmBat* this, PlayState* play);
static void NvMmBat_SetupFlyIdle(NvMmBat* this);
static void NvMmBat_FlyIdle(NvMmBat* this, PlayState* play);
static void NvMmBat_SetupDiveAttack(NvMmBat* this);
static void NvMmBat_DiveAttack(NvMmBat* this, PlayState* play);
static void NvMmBat_Die(NvMmBat* this, PlayState* play);
static void NvMmBat_Stunned(NvMmBat* this, PlayState* play);

static Vec3f sZeroVec = { 0.0f, 0.0f, 0.0f };

static void NvMmBat_Log(NvMmBat* this, const char* what) {
    if (getenv("NV_LOG") != NULL) {
        printf("NVMM bad bat: %s (%.0f %.0f %.0f)\n", what, this->actor.world.pos.x, this->actor.world.pos.y,
               this->actor.world.pos.z);
        fflush(stdout);
    }
}

static ColliderJntSphElementInit sJntSphElementsInit[1] = {
    { { ELEMTYPE_UNK0, { 0xF7CFFFFF, 0x00, 0x04 }, { 0xF7CFFFFF, 0x00, 0x00 }, TOUCH_ON | TOUCH_SFX_HARD, BUMP_ON,
        OCELEM_ON },
      { 1, { { 0, 0, 0 }, 15 }, 100 } },
};

static ColliderJntSphInit sJntSphInit = {
    { COLTYPE_HIT3, AT_NONE | AT_TYPE_ENEMY, AC_ON | AC_TYPE_PLAYER, OC1_ON | OC1_TYPE_ALL, OC2_TYPE_1,
      COLSHAPE_JNTSPH },
    ARRAY_COUNT(sJntSphElementsInit),
    sJntSphElementsInit,
};

#define BAD_BAT_DMGEFF_NONE 0
#define BAD_BAT_DMGEFF_STUN 1
#define BAD_BAT_DMGEFF_FIRE 2
#define BAD_BAT_DMGEFF_ICE 3
#define BAD_BAT_DMGEFF_LIGHT 4
#define BAD_BAT_DMGEFF_ELECTRIC 5

static const u8 sDamageTable[32] = {
    /* Deku Nut       */ NV_MM_DMG_ENTRY(0, BAD_BAT_DMGEFF_STUN),
    /* Deku Stick     */ NV_MM_DMG_ENTRY(1, BAD_BAT_DMGEFF_NONE),
    /* Horse trample  */ NV_MM_DMG_ENTRY(1, BAD_BAT_DMGEFF_NONE),
    /* Explosives     */ NV_MM_DMG_ENTRY(1, BAD_BAT_DMGEFF_NONE),
    /* Zora boomerang */ NV_MM_DMG_ENTRY(1, BAD_BAT_DMGEFF_NONE),
    /* Normal arrow   */ NV_MM_DMG_ENTRY(1, BAD_BAT_DMGEFF_NONE),
    /* UNK_DMG_0x06   */ NV_MM_DMG_ENTRY(0, BAD_BAT_DMGEFF_NONE),
    /* Hookshot       */ NV_MM_DMG_ENTRY(1, BAD_BAT_DMGEFF_NONE),
    /* Goron punch    */ NV_MM_DMG_ENTRY(1, BAD_BAT_DMGEFF_NONE),
    /* Sword          */ NV_MM_DMG_ENTRY(1, BAD_BAT_DMGEFF_NONE),
    /* Goron pound    */ NV_MM_DMG_ENTRY(1, BAD_BAT_DMGEFF_NONE),
    /* Fire arrow     */ NV_MM_DMG_ENTRY(2, BAD_BAT_DMGEFF_FIRE),
    /* Ice arrow      */ NV_MM_DMG_ENTRY(2, BAD_BAT_DMGEFF_ICE),
    /* Light arrow    */ NV_MM_DMG_ENTRY(2, BAD_BAT_DMGEFF_LIGHT),
    /* Goron spikes   */ NV_MM_DMG_ENTRY(1, BAD_BAT_DMGEFF_NONE),
    /* Deku spin      */ NV_MM_DMG_ENTRY(1, BAD_BAT_DMGEFF_NONE),
    /* Deku bubble    */ NV_MM_DMG_ENTRY(1, BAD_BAT_DMGEFF_NONE),
    /* Deku launch    */ NV_MM_DMG_ENTRY(2, BAD_BAT_DMGEFF_NONE),
    /* UNK_DMG_0x12   */ NV_MM_DMG_ENTRY(0, BAD_BAT_DMGEFF_STUN),
    /* Zora barrier   */ NV_MM_DMG_ENTRY(0, BAD_BAT_DMGEFF_ELECTRIC),
    /* Normal shield  */ NV_MM_DMG_ENTRY(0, BAD_BAT_DMGEFF_NONE),
    /* Light ray      */ NV_MM_DMG_ENTRY(0, BAD_BAT_DMGEFF_NONE),
    /* Thrown object  */ NV_MM_DMG_ENTRY(1, BAD_BAT_DMGEFF_NONE),
    /* Zora punch     */ NV_MM_DMG_ENTRY(1, BAD_BAT_DMGEFF_NONE),
    /* Spin attack    */ NV_MM_DMG_ENTRY(1, BAD_BAT_DMGEFF_NONE),
    /* Sword beam     */ NV_MM_DMG_ENTRY(0, BAD_BAT_DMGEFF_NONE),
    /* Normal Roll    */ NV_MM_DMG_ENTRY(0, BAD_BAT_DMGEFF_NONE),
    /* UNK_DMG_0x1B   */ NV_MM_DMG_ENTRY(0, BAD_BAT_DMGEFF_NONE),
    /* UNK_DMG_0x1C   */ NV_MM_DMG_ENTRY(0, BAD_BAT_DMGEFF_NONE),
    /* Unblockable    */ NV_MM_DMG_ENTRY(0, BAD_BAT_DMGEFF_NONE),
    /* UNK_DMG_0x1E   */ NV_MM_DMG_ENTRY(0, BAD_BAT_DMGEFF_NONE),
    /* Powder Keg     */ NV_MM_DMG_ENTRY(1, BAD_BAT_DMGEFF_NONE),
};

static CollisionCheckInfoInit sColChkInfoInit = { 1, 15, 30, 10 };

static InitChainEntry sInitChain[] = {
    ICHAIN_F32(uncullZoneForward, 3000, ICHAIN_CONTINUE),
    ICHAIN_F32_DIV1000(gravity, -500, ICHAIN_CONTINUE),
    ICHAIN_F32(targetArrowOffset, 2000, ICHAIN_STOP),
};

static const char* sWingsDLs[] = {
    BAT("gBadBatWingsFrame0DL"), BAT("gBadBatWingsFrame1DL"), BAT("gBadBatWingsFrame2DL"),
    BAT("gBadBatWingsFrame3DL"), BAT("gBadBatWingsFrame4DL"), BAT("gBadBatWingsFrame5DL"),
    BAT("gBadBatWingsFrame6DL"), BAT("gBadBatWingsFrame7DL"), BAT("gBadBatWingsFrame8DL"),
};

static s32 sNumberAttacking; //!< MM: at most BAD_BAT_MAX_NUMBER_ATTACKING dive at Link at once

static Sphere16* NvMmBat_Sphere(NvMmBat* this) {
    return &this->collider.elements[0].dim.worldSphere;
}

static void NvMmBat_SetSphereToFocus(NvMmBat* this) {
    Sphere16* sph = NvMmBat_Sphere(this);

    sph->center.x = this->actor.focus.pos.x;
    sph->center.y = this->actor.focus.pos.y;
    sph->center.z = this->actor.focus.pos.z;
}

void NvMmBat_Init(Actor* thisx, PlayState* play) {
    NvMmBat* this = (NvMmBat*)thisx;

    Actor_ProcessInitChain(thisx, sInitChain);
    Collider_InitJntSph(play, &this->collider);
    Collider_SetJntSph(play, &this->collider, thisx, &sJntSphInit, this->colliderElements);
    NvMmBat_Sphere(this)->radius = sJntSphElementsInit[0].dim.modelSphere.radius;
    CollisionCheck_SetInfo(&thisx->colChkInfo, &gNvMmNoDamageTable, &sColChkInfoInit);
    ActorShape_Init(&thisx->shape, 2000.0f, ActorShadow_DrawCircle, 25.0f);

    this->animationFrame = Rand_ZeroOne() * 9.0f;

    this->paramFlags = BAD_BAT_GET_PARAMFLAGS(thisx);
    this->switchFlag = BAD_BAT_GET_SWITCH_FLAG(thisx);
    thisx->params = BAD_BAT_GET_TYPE(thisx);

    thisx->yDistToWater = BGCHECK_Y_MIN;
    Actor_SetFocus(thisx, 20.0f);

    if (this->paramFlags & BAD_BAT_PARAMFLAG_PERCH) {
        thisx->params = 0;
        NvMmBat_SetupPerch(this);
    } else {
        if (thisx->params == 0x1F) {
            thisx->params = 0;
        }
        NvMmBat_SetupFlyIdle(this);
        while (BAD_BAT_GET_NUMBER_TO_SPAWN(thisx) > 1) {
            Actor_SpawnAsChild(&play->actorCtx, thisx, play, NvMmActor_Id(0x15B),
                               thisx->world.pos.x + Rand_CenteredFloat(200.0f),
                               thisx->world.pos.y + Rand_CenteredFloat(100.0f),
                               thisx->world.pos.z + Rand_CenteredFloat(200.0f), Rand_CenteredFloat(0x2000),
                               0xFFFF * Rand_ZeroOne(), 0, BAD_BAT_PARAMS(this->switchFlag, this->paramFlags, 0));
            BAD_BAT_GET_NUMBER_TO_SPAWN(thisx)--;
        }
    }
    this->actor.draw = NvMmBat_Draw;
}

void NvMmBat_Destroy(Actor* thisx, PlayState* play) {
    NvMmBat* this = (NvMmBat*)thisx;

    if (this->actionFunc == NvMmBat_DiveAttack) { // (MM's overlay resets its count; this one lives on)
        sNumberAttacking--;
    }
    Collider_DestroyJntSph(play, &this->collider);
}

static void NvMmBat_StepAnimation(NvMmBat* this, s32 frameStep) {
    s32 prevFrame = this->animationFrame;

    this->animationFrame += frameStep;
    if (this->animationFrame >= ARRAY_COUNT(sWingsDLs)) {
        this->animationFrame -= ARRAY_COUNT(sWingsDLs);
    }
    if ((prevFrame < BAD_BAT_FLAP_FRAME) && (this->animationFrame >= BAD_BAT_FLAP_FRAME)) {
        Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_FFLY_FLY);
    }
}

static void NvMmBat_SetupPerch(NvMmBat* this) {
    this->collider.base.acFlags |= AC_ON;
    this->collider.base.atFlags |= AT_ON;
    NvMmBat_SetSphereToFocus(this);
    this->actor.speedXZ = 0.0f;
    this->actionFunc = NvMmBat_Perch;
}

static void NvMmBat_Perch(NvMmBat* this, PlayState* play) {
    NvMmBat_StepAnimation(this, 1);
}

static void NvMmBat_SetupFlyIdle(NvMmBat* this) {
    this->timer = 100;
    this->collider.base.acFlags |= AC_ON;
    this->actor.speedXZ = 3.5f;
    this->actionFunc = NvMmBat_FlyIdle;
}

static void NvMmBat_FlyIdle(NvMmBat* this, PlayState* play) {
    s32 finishedRotStep;

    NvMmBat_StepAnimation(this, 1);

    finishedRotStep = Math_ScaledStepToS(&this->actor.shape.rot.y, this->yawTarget, 0x300);

    if (this->actor.bgCheckFlags & BGCHECKFLAG_WALL) {
        this->actor.bgCheckFlags &= ~BGCHECKFLAG_WALL;
        this->yawTarget = this->actor.wallYaw;
    } else if (Math3D_Dist2DSq(this->actor.world.pos.x, this->actor.world.pos.z, this->actor.home.pos.x,
                               this->actor.home.pos.z) > SQ(300.0f)) {
        this->yawTarget = Actor_WorldYawTowardPoint(&this->actor, &this->actor.home.pos);
    } else if (finishedRotStep && (Rand_ZeroOne() < 0.015f)) {
        this->yawTarget =
            this->actor.shape.rot.y + (((s32)(0x1000 * Rand_ZeroOne()) + 0x1000) * ((Rand_ZeroOne() < 0.5f) ? -1 : 1));
    }

    finishedRotStep = Math_ScaledStepToS(&this->actor.shape.rot.x, this->pitchTarget, 0x100);

    if ((this->actor.bgCheckFlags & BGCHECKFLAG_GROUND) || (this->actor.yDistToWater > -40.0f)) {
        this->pitchTarget = -0x1000;
    } else if (this->actor.world.pos.y < (this->actor.home.pos.y - 100.0f)) {
        this->pitchTarget = -((s32)(0x800 * Rand_ZeroOne()) + 0x800);
    } else if ((this->actor.home.pos.y + 100.0f) < this->actor.world.pos.y) {
        this->pitchTarget = (s32)(0x800 * Rand_ZeroOne()) + 0x800;
    } else if (finishedRotStep && (Rand_ZeroOne() < 0.015f)) {
        this->pitchTarget += (s16)(((s32)(0x400 * Rand_ZeroOne()) + 0x400) * ((Rand_ZeroOne() < 0.5f) ? -1 : 1));
        this->pitchTarget = CLAMP(this->pitchTarget, -0x1000, 0x1000);
    }

    if (this->timer != 0) {
        this->timer--;
    }
    if ((this->actor.xzDistToPlayer < 300.0f) && (this->timer == 0) && (NvMmMask_Worn() != MM_PLAYER_MASK_STONE) &&
        (sNumberAttacking < BAD_BAT_MAX_NUMBER_ATTACKING) &&
        (!(this->paramFlags & BAD_BAT_PARAMFLAG_CHECK_HEIGHTREL) || (fabsf(this->actor.yDistToPlayer) < 150.0f))) {
        NvMmBat_SetupDiveAttack(this);
    }
}

static void NvMmBat_SetupDiveAttack(NvMmBat* this) {
    this->collider.base.atFlags |= AT_ON;
    this->timer = 300;
    this->actor.speedXZ = 4.0f;
    sNumberAttacking++;
    this->actionFunc = NvMmBat_DiveAttack;
    NvMmBat_Log(this, "dives at Link");
}

static void NvMmBat_DiveAttack(NvMmBat* this, PlayState* play) {
    Player* player = GET_PLAYER(play);
    s32 isFacingPlayer;
    Vec3f preyPos;

    NvMmBat_StepAnimation(this, 2);
    isFacingPlayer = Actor_IsFacingPlayer(&this->actor, 0x2800);

    if (isFacingPlayer) {
        s16 pitchTarget;

        preyPos.x = player->actor.world.pos.x;
        preyPos.y = player->actor.world.pos.y + 20.0f;
        preyPos.z = player->actor.world.pos.z;

        pitchTarget = Actor_WorldPitchTowardPoint(&this->actor, &preyPos);
        pitchTarget = CLAMP(pitchTarget, -0x3000, 0x3000);
        Math_SmoothStepToS(&this->actor.shape.rot.x, pitchTarget, 2, 0x400, 0x40);
    } else {
        Math_SmoothStepToS(&this->actor.shape.rot.x, -0x800, 2, 0x100, 0x10);
    }
    if (isFacingPlayer || (this->actor.xzDistToPlayer > 80.0f)) {
        Math_SmoothStepToS(&this->actor.shape.rot.y, this->actor.yawTowardsPlayer, 4, 0xC00, 0xC0);
    }

    this->timer--;

    if ((this->timer == 0) || (this->collider.base.atFlags & AT_HIT) || (NvMmMask_Worn() == MM_PLAYER_MASK_STONE) ||
        (this->actor.bgCheckFlags & BGCHECKFLAG_GROUND) || (player->stateFlags1 & PLAYER_STATE1_ON_HORSE) ||
        (this->actor.yDistToWater > -40.0f)) {
        if (this->collider.base.atFlags & AT_HIT) {
            this->collider.base.atFlags &= ~AT_HIT;
            Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_FFLY_ATTACK);
            NvMmBat_Log(this, "bites Link");
        }
        this->collider.base.atFlags &= ~AT_ON;
        sNumberAttacking--;
        NvMmBat_SetupFlyIdle(this);
    } else if ((this->actor.bgCheckFlags & BGCHECKFLAG_WALL) &&
               (ABS((s16)(this->actor.wallYaw - this->actor.yawTowardsPlayer)) > 0x6800)) {
        sNumberAttacking--;
        this->collider.base.atFlags &= ~AT_ON;
        this->actor.bgCheckFlags &= ~BGCHECKFLAG_WALL;
        this->yawTarget = this->actor.wallYaw;
        NvMmBat_SetupFlyIdle(this);
    }
}

static void NvMmBat_SetupDie(NvMmBat* this, PlayState* play) {
    this->actor.flags &= ~ACTOR_FLAG_ATTENTION_ENABLED;
    Enemy_StartFinishingBlow(play, &this->actor);
    this->actor.speedXZ *= Math_CosS(this->actor.world.rot.x);
    this->actor.bgCheckFlags &= ~BGCHECKFLAG_GROUND;
    this->actor.velocity.y = 0.0f;
    Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_FFLY_DEAD);

    if (this->actor.colChkInfo.damageEffect == BAD_BAT_DMGEFF_ICE) {
        this->drawDmgEffType = NV_MM_DMGEFF_FROZEN_NO_SFX;
        this->drawDmgEffAlpha = 1.0f;
        this->drawDmgEffFrozenSteamScale = 60.0f * (0.45f / 40.0f);
        this->drawDmgEffScale = 0.45f;
    } else if (this->actor.colChkInfo.damageEffect == BAD_BAT_DMGEFF_LIGHT) {
        this->drawDmgEffType = NV_MM_DMGEFF_LIGHT_ORBS;
        this->drawDmgEffAlpha = 4.0f;
        this->drawDmgEffScale = 0.45f;
        // MM: En_Clear_Tag's small light rays at the hit (mm/BACKLOG.md)
    } else if (this->actor.colChkInfo.damageEffect == BAD_BAT_DMGEFF_FIRE) {
        this->drawDmgEffType = NV_MM_DMGEFF_FIRE;
        this->drawDmgEffAlpha = 4.0f;
        this->drawDmgEffScale = 0.45f;
    }

    Actor_SetColorFilter(&this->actor, 0x4000, 255, 0, 40);

    if (this->actor.flags & ACTOR_FLAG_ATTACHED_TO_ARROW) {
        this->actor.speedXZ = 0.0f;
    }

    this->collider.base.acFlags &= ~AC_ON;
    this->actor.flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED;
    this->actionFunc = NvMmBat_Die;
    NvMmBat_Log(this, "falls");
}

static void NvMmBat_Die(NvMmBat* this, PlayState* play) {
    Math_StepToF(&this->actor.speedXZ, 0.0f, 0.5f);
    this->actor.colorFilterTimer = 40;

    if (!(this->actor.flags & ACTOR_FLAG_ATTACHED_TO_ARROW)) {
        if (this->drawDmgEffType != NV_MM_DMGEFF_FROZEN_NO_SFX) {
            Math_ScaledStepToS(&this->actor.shape.rot.x, 0x4000, 0x200);
            this->actor.shape.rot.z += 0x1780;
        }

        if ((this->actor.bgCheckFlags & BGCHECKFLAG_GROUND) || (this->actor.floorHeight == BGCHECK_Y_MIN)) {
            if (this->drawDmgEffType == NV_MM_DMGEFF_FROZEN_NO_SFX) {
                NvMmEnemy_SpawnIceEffects(play, &this->actor, this->bodyPartsPos, BAD_BAT_BODYPART_MAX, 2, 0.2f,
                                          0.2f);
            }

            NvMmEnemy_SpawnDeathSmoke(play, &this->actor.world.pos, &sZeroVec, &sZeroVec, 100, 0, 0);
            SoundSource_PlaySfxAtFixedWorldPos(play, &this->actor.world.pos, 11, NV_MM_SE_EN_EXTINCT);
            NvMmBat_Log(this, "dead");
            Actor_Kill(&this->actor);
        }
    }
}

static void NvMmBat_SetupStunned(NvMmBat* this) {
    if (this->actionFunc != NvMmBat_Stunned) {
        this->actor.shape.yOffset = 700.0f;
        this->actor.velocity.y = 0.0f;
        this->actor.speedXZ = 0.0f;
        this->actor.world.pos.y += 13.0f;
    }

    Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_COMMON_FREEZE);
    Actor_SetColorFilter(&this->actor, 0, 255, 0, this->timer);
    this->actionFunc = NvMmBat_Stunned;
    NvMmBat_Log(this, "stunned");
}

static void NvMmBat_Stunned(NvMmBat* this, PlayState* play) {
    Math_ScaledStepToS(&this->actor.shape.rot.x, 0, 0x100);
    if ((this->actor.bgCheckFlags & BGCHECKFLAG_GROUND) || (this->actor.floorHeight == BGCHECK_Y_MIN)) {
        if (this->timer != 0) {
            this->timer--;
        }
        if (this->timer == 0) {
            NvMmBat_SetupFlyIdle(this);
        }
    } else {
        this->actor.colorFilterTimer = 40;
        if (this->drawDmgEffAlpha > 0.0f) {
            this->drawDmgEffAlpha = 2.0f;
        }
    }
}

static void NvMmBat_UpdateDamage(NvMmBat* this, PlayState* play) {
    if (this->collider.base.acFlags & AC_HIT) {
        this->collider.base.acFlags &= ~AC_HIT;
        if (!NvMmEnemy_TakeDamage(&this->actor, &this->collider.elements[0].info, sDamageTable)) {
            return; // MM leaves a hit its table ignores alone
        }

        NvMmEnemy_SetDropFlag(&this->actor, &this->collider.elements[0].info);
        this->collider.base.atFlags &= ~AT_ON;

        if (this->actionFunc == NvMmBat_DiveAttack) {
            sNumberAttacking--;
        }

        if (this->actor.colChkInfo.damageEffect == BAD_BAT_DMGEFF_ELECTRIC) {
            this->timer = 40;
            this->drawDmgEffType = NV_MM_DMGEFF_ELECTRIC_SPARKS_LARGE;
            this->drawDmgEffAlpha = 2.0f;
            this->drawDmgEffScale = 0.45f;
            NvMmBat_SetupStunned(this);
        } else if (this->actor.colChkInfo.damageEffect == BAD_BAT_DMGEFF_STUN) {
            this->timer = 40;
            NvMmBat_SetupStunned(this);
        } else {
            Actor_ApplyDamage(&this->actor);
            NvMmBat_SetupDie(this, play);
        }
    }
}

void NvMmBat_Update(Actor* thisx, PlayState* play) {
    NvMmBat* this = (NvMmBat*)thisx;

    NvMmBat_UpdateDamage(this, play);
    this->actionFunc(this, play);

    if (this->actionFunc != NvMmBat_Stunned) {
        Math_StepToF(&this->actor.shape.yOffset, 2000.0f, 200.0f);
    }

    if (this->actionFunc != NvMmBat_Perch) {
        Vec3f prevPos;

        this->actor.world.rot.y = this->actor.shape.rot.y;
        this->actor.world.rot.x = -this->actor.shape.rot.x;
        Math_Vec3f_Copy(&prevPos, &this->actor.prevPos);

        if ((this->actor.colChkInfo.health != 0) && (this->actionFunc != NvMmBat_Stunned)) {
            Actor_MoveXYZ(&this->actor);
        } else {
            Actor_MoveXZGravity(&this->actor);
        }

        if (this->actionFunc == NvMmBat_DiveAttack) {
            Actor_UpdateBgCheckInfo(play, &this->actor, 12.0f, 15.0f, 50.0f,
                                    1 | 4);
        } else if ((this->actionFunc != NvMmBat_FlyIdle) ||
                   ((this->actor.xzDistToPlayer < 400.0f) && (this->actor.projectedPos.z > 0.0f))) {
            if (this->paramFlags & BAD_BAT_PARAMFLAG_0) {
                Actor_UpdateBgCheckInfo(play, &this->actor, 12.0f, 15.0f, 50.0f,
                                        1 | 4);
            } else {
                Actor_UpdateBgCheckInfo(play, &this->actor, 12.0f, 15.0f, 50.0f, 4);
            }
        } else {
            Math_Vec3f_Copy(&this->actor.prevPos, &prevPos);
        }

        Actor_SetFocus(&this->actor, this->actor.shape.yOffset * 0.01f);
        NvMmBat_SetSphereToFocus(this);
    }

    if (this->collider.base.atFlags & AT_ON) {
        CollisionCheck_SetAT(play, &play->colChkCtx, &this->collider.base);
    }
    if (this->actionFunc == NvMmBat_DiveAttack) {
        CollisionCheck_SetOC(play, &play->colChkCtx, &this->collider.base);
    }
    if (this->collider.base.acFlags & AC_ON) {
        CollisionCheck_SetAC(play, &play->colChkCtx, &this->collider.base);
    }

    if (this->drawDmgEffAlpha > 0.0f) {
        if (this->drawDmgEffType != NV_MM_DMGEFF_FROZEN_NO_SFX) {
            Math_StepToF(&this->drawDmgEffAlpha, 0.0f, 0.05f);
            this->drawDmgEffScale = (this->drawDmgEffAlpha + 1.0f) * 0.225f;
            this->drawDmgEffScale = CLAMP_MAX(this->drawDmgEffScale, 0.45f);
        } else if (!Math_StepToF(&this->drawDmgEffFrozenSteamScale, 0.45f, 0.45f / 40.0f)) {
            Actor_PlaySfx_Flagged(&this->actor, NV_MM_SE_EV_ICE_FREEZE - SFX_FLAG);
        }
    }
}

void NvMmBat_Draw(Actor* thisx, PlayState* play) {
    NvMmBat* this = (NvMmBat*)thisx;

    // Draw body and wings
    if (this->actor.projectedPos.z > 0.0f) {
        OPEN_DISPS(play->state.gfxCtx);

        Gfx_SetupDL_25Opa(play->state.gfxCtx);
        gSPMatrix(POLY_OPA_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
        gSPDisplayList(POLY_OPA_DISP++, BAT("gBadBatSetupDL"));
        gSPDisplayList(POLY_OPA_DISP++, BAT("gBadBatBodyDL"));
        gSPDisplayList(POLY_OPA_DISP++, sWingsDLs[this->animationFrame]);

        CLOSE_DISPS(play->state.gfxCtx);
    }

    // Draw damage effects
    if (this->drawDmgEffAlpha > 0.0f) {
        s16 rollAngle;
        Vec3f wingTip = { 1700.0f, 0.0f, 0.0f };

        if (this->animationFrame < BAD_BAT_FLAP_FRAME - 1) {
            rollAngle = this->animationFrame * (15 * (0x10000 / 360));
        } else {
            rollAngle = (this->animationFrame >= BAD_BAT_FLAP_FRAME)
                            ? (this->animationFrame * (15 * (0x10000 / 360))) - (120 * (0x10000 / 360))
                            : 0;
        }
        Matrix_MultVec3f(&sZeroVec, &this->bodyPartsPos[0]);
        Matrix_RotateZ(BINANG_TO_RAD(rollAngle), MTXMODE_APPLY);
        Matrix_MultVec3f(&wingTip, &this->bodyPartsPos[1]);
        Matrix_RotateZ(BINANG_TO_RAD(-2 * rollAngle), MTXMODE_APPLY);
        wingTip.x = -1700.0f;
        Matrix_MultVec3f(&wingTip, &this->bodyPartsPos[2]);
        NvMmEnemy_DrawDamageEffects(play, &this->actor, this->bodyPartsPos, BAD_BAT_BODYPART_MAX,
                                    this->drawDmgEffScale, this->drawDmgEffFrozenSteamScale, this->drawDmgEffAlpha,
                                    this->drawDmgEffType);
    }
}
