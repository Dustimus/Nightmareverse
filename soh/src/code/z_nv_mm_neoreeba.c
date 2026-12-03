/*
 * Nightmareverse: MM's Leevers (En_Neo_Reeba, MM id 0x216), ported closely (mm/README.md "MM's
 * enemies"): MM's model (object_rb), MM's moves (under the sand until Link comes within 200 of its
 * spot, up, a dash at where he's going, back home, down again when he's gone or wears the Stone Mask),
 * MM's damage table worked out MM's way (z_nv_mm_enemy.c), MM's frozen, burning, light and electric
 * states with MM's effects drawn, MM's sounds. Params: 0x8000 a big one (3 hits, bigger).
 * Adapted: the drop is OoT's random drop table at MM's index (6, as the grass and rocks); Tatl's hint
 * (MM's hintId) isn't there yet.
 */
#include "global.h"
#include <stdio.h>
#include <stdlib.h>
#include "nv_mm_sfx.h"
#include "nv_mm_enemy.h"

#define RB(name) ("__OTR__mm/objects/object_rb/" name)

#define EN_NEO_REEBA_IS_LARGE(thisx) ((thisx)->params & 0x8000)

#define LEEVER_LIMB_MAX 18
#define OBJECT_RB_LIMB_03 3

enum { BODYPART_0, BODYPART_1, BODYPART_2, BODYPART_3, BODYPART_MAX };

struct NvMmNeoReeba;
typedef void (*NvMmNeoReebaFunc)(struct NvMmNeoReeba*, PlayState*);

typedef struct NvMmNeoReeba {
    Actor actor;
    SkelAnime skelAnime;
    ColliderCylinder collider;
    Vec3s jointTable[LEEVER_LIMB_MAX];
    Vec3s morphTable[LEEVER_LIMB_MAX];
    NvMmNeoReebaFunc actionFunc;
    Vec3f targetPos;
    Vec3f velToTarget;
    Vec3f bodyPartsPos[BODYPART_MAX];
    f32 sinkRiseRate;
    f32 rotationSpeed;
    f32 drawEffectAlpha;
    f32 drawEffectScale;
    s16 rotationAngle;
    s16 actionTimer;
    s16 sfxTimer;
    s16 stunTimer;
    u8 drawEffectType;
} NvMmNeoReeba;

const size_t gNvMmNeoReebaSize = sizeof(NvMmNeoReeba);

enum {
    DMGEFF_IMMUNE = 0x0,
    DMGEFF_STUN = 0x1,
    DMGEFF_FIRE = 0x2,
    DMGEFF_FREEZE = 0x3,
    DMGEFF_LIGHT = 0x4,
    DMGEFF_HOOKSHOT = 0xC,
    DMGEFF_ELECTRIC_STUN = 0xD,
    DMGEFF_NONE = 0xE,
    DMGEFF_SHATTER = 0xF,
};

// MM's, by MM's damage types
static const u8 sDamageTable[32] = {
    /* Deku Nut       */ NV_MM_DMG_ENTRY(0, DMGEFF_IMMUNE),
    /* Deku Stick     */ NV_MM_DMG_ENTRY(1, DMGEFF_NONE),
    /* Horse trample  */ NV_MM_DMG_ENTRY(1, DMGEFF_SHATTER),
    /* Explosives     */ NV_MM_DMG_ENTRY(1, DMGEFF_SHATTER),
    /* Zora boomerang */ NV_MM_DMG_ENTRY(1, DMGEFF_NONE),
    /* Normal arrow   */ NV_MM_DMG_ENTRY(1, DMGEFF_NONE),
    /* UNK_DMG_0x06   */ NV_MM_DMG_ENTRY(1, DMGEFF_SHATTER),
    /* Hookshot       */ NV_MM_DMG_ENTRY(0, DMGEFF_HOOKSHOT),
    /* Goron punch    */ NV_MM_DMG_ENTRY(1, DMGEFF_SHATTER),
    /* Sword          */ NV_MM_DMG_ENTRY(1, DMGEFF_SHATTER),
    /* Goron pound    */ NV_MM_DMG_ENTRY(1, DMGEFF_SHATTER),
    /* Fire arrow     */ NV_MM_DMG_ENTRY(2, DMGEFF_FIRE),
    /* Ice arrow      */ NV_MM_DMG_ENTRY(2, DMGEFF_FREEZE),
    /* Light arrow    */ NV_MM_DMG_ENTRY(2, DMGEFF_LIGHT),
    /* Goron spikes   */ NV_MM_DMG_ENTRY(1, DMGEFF_SHATTER),
    /* Deku spin      */ NV_MM_DMG_ENTRY(0, DMGEFF_STUN),
    /* Deku bubble    */ NV_MM_DMG_ENTRY(1, DMGEFF_NONE),
    /* Deku launch    */ NV_MM_DMG_ENTRY(2, DMGEFF_SHATTER),
    /* UNK_DMG_0x12   */ NV_MM_DMG_ENTRY(0, DMGEFF_IMMUNE),
    /* Zora barrier   */ NV_MM_DMG_ENTRY(0, DMGEFF_ELECTRIC_STUN),
    /* Normal shield  */ NV_MM_DMG_ENTRY(0, DMGEFF_IMMUNE),
    /* Light ray      */ NV_MM_DMG_ENTRY(0, DMGEFF_IMMUNE),
    /* Thrown object  */ NV_MM_DMG_ENTRY(1, DMGEFF_SHATTER),
    /* Zora punch     */ NV_MM_DMG_ENTRY(1, DMGEFF_SHATTER),
    /* Spin attack    */ NV_MM_DMG_ENTRY(1, DMGEFF_SHATTER),
    /* Sword beam     */ NV_MM_DMG_ENTRY(0, DMGEFF_IMMUNE),
    /* Normal Roll    */ NV_MM_DMG_ENTRY(0, DMGEFF_IMMUNE),
    /* UNK_DMG_0x1B   */ NV_MM_DMG_ENTRY(0, DMGEFF_IMMUNE),
    /* UNK_DMG_0x1C   */ NV_MM_DMG_ENTRY(0, DMGEFF_IMMUNE),
    /* Unblockable    */ NV_MM_DMG_ENTRY(0, DMGEFF_IMMUNE),
    /* UNK_DMG_0x1E   */ NV_MM_DMG_ENTRY(0, DMGEFF_IMMUNE),
    /* Powder Keg     */ NV_MM_DMG_ENTRY(1, DMGEFF_SHATTER),
};

// MM's (what of OoT's hits it: every weapon, its table decides)
static ColliderCylinderInit sCylinderInit = {
    { COLTYPE_HIT5, AT_ON | AT_TYPE_ENEMY, AC_ON | AC_TYPE_PLAYER, OC1_ON | OC1_TYPE_ALL, OC2_TYPE_1,
      COLSHAPE_CYLINDER },
    { ELEMTYPE_UNK0, { 0xF7CFFFFF, 0x08, 0x04 }, { 0xFFCFFFFF, 0x00, 0x00 }, TOUCH_ON | TOUCH_SFX_NORMAL,
      BUMP_ON | BUMP_HOOKABLE, OCELEM_ON },
    { 18, 30, 0, { 0, 0, 0 } },
};

static void NvMmNeoReeba_WaitUnderground(NvMmNeoReeba* this, PlayState* play);
static void NvMmNeoReeba_ChooseAction(NvMmNeoReeba* this, PlayState* play);
static void NvMmNeoReeba_Sink(NvMmNeoReeba* this, PlayState* play);
static void NvMmNeoReeba_RiseOutOfGround(NvMmNeoReeba* this, PlayState* play);
static void NvMmNeoReeba_Move(NvMmNeoReeba* this, PlayState* play);
static void NvMmNeoReeba_ReturnHome(NvMmNeoReeba* this, PlayState* play);
static void NvMmNeoReeba_Bounce(NvMmNeoReeba* this, PlayState* play);
static void NvMmNeoReeba_Stunned(NvMmNeoReeba* this, PlayState* play);
static void NvMmNeoReeba_Frozen(NvMmNeoReeba* this, PlayState* play);
static void NvMmNeoReeba_DamageAnim(NvMmNeoReeba* this, PlayState* play);
static void NvMmNeoReeba_PlayDeathEffects(NvMmNeoReeba* this, PlayState* play);
static void NvMmNeoReeba_SpawnIce(NvMmNeoReeba* this, PlayState* play);
static void NvMmNeoReeba_SetupDamageAnim(NvMmNeoReeba* this);
static void NvMmNeoReeba_SetupDeathEffects(NvMmNeoReeba* this);
void NvMmNeoReeba_Draw(Actor* thisx, PlayState* play);

/** MM's Math_Vec3f_StepToXZ: a step toward target in x and z, the distance left. */
static f32 NvMm_Vec3f_StepToXZ(Vec3f* start, Vec3f* target, f32 speed) {
    Vec3f diff;
    f32 dist;

    diff.x = target->x - start->x;
    diff.z = target->z - start->z;
    dist = sqrtf(SQ(diff.x) + SQ(diff.z));
    if (speed < dist) {
        f32 f = speed / dist;

        start->x += f * diff.x;
        start->z += f * diff.z;
        return dist - speed;
    }
    start->x = target->x;
    start->z = target->z;
    return 0.0f;
}

void NvMmNeoReeba_Init(Actor* thisx, PlayState* play) {
    NvMmNeoReeba* this = (NvMmNeoReeba*)thisx;

    ActorShape_Init(&thisx->shape, 0.0f, ActorShadow_DrawCircle, 0.0f);
    SkelAnime_Init(play, &this->skelAnime, (SkeletonHeader*)RB("gLeeverSkel"), (AnimationHeader*)RB("gLeeverSpinAnim"),
                   this->jointTable, this->morphTable, LEEVER_LIMB_MAX);
    if (!EN_NEO_REEBA_IS_LARGE(thisx)) {
        Actor_SetScale(thisx, 0.04f);
        thisx->colChkInfo.mass = 90;
        thisx->colChkInfo.health = 1;
    } else {
        Actor_SetScale(thisx, 0.05f);
        thisx->colChkInfo.mass = 180;
        thisx->colChkInfo.health = 3;
    }
    thisx->colChkInfo.damageTable = &gNvMmNoDamageTable;
    thisx->targetMode = 2;
    thisx->gravity = -0.5f;
    this->targetPos = this->velToTarget = (Vec3f){ 0.0f, 0.0f, 0.0f };
    this->rotationAngle = 0;
    this->sfxTimer = this->stunTimer = this->actionTimer = 0;
    this->sinkRiseRate = this->rotationSpeed = 0.0f;
    Collider_InitCylinder(play, &this->collider);
    Collider_SetCylinder(play, &this->collider, thisx, &sCylinderInit);
    // SetupWaitUnderground
    thisx->flags &= ~ACTOR_FLAG_ATTENTION_ENABLED;
    thisx->draw = NULL;
    this->actionTimer = 10;
    this->actionFunc = NvMmNeoReeba_WaitUnderground;
    thisx->shape.yOffset = -2000.0f;
}

void NvMmNeoReeba_Destroy(Actor* thisx, PlayState* play) {
    Collider_DestroyCylinder(play, &((NvMmNeoReeba*)thisx)->collider);
}

static void NvMmNeoReeba_SetupWaitUnderground(NvMmNeoReeba* this) {
    this->actor.flags &= ~ACTOR_FLAG_ATTENTION_ENABLED;
    this->actor.draw = NULL;
    this->actionTimer = 10;
    this->actionFunc = NvMmNeoReeba_WaitUnderground;
    this->actor.shape.yOffset = -2000.0f;
}

static void NvMmNeoReeba_SetupRise(NvMmNeoReeba* this) {
    this->actor.draw = NvMmNeoReeba_Draw;
    this->sinkRiseRate = 300.0f;
    this->skelAnime.playSpeed = 2.0f;
    Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_STALKID_APPEAR);
    this->actor.flags |= ACTOR_FLAG_ATTENTION_ENABLED;
    this->actionFunc = NvMmNeoReeba_RiseOutOfGround;
    if (getenv("NV_LOG") != NULL) {
        printf("NVMM leever: up at %.0f,%.0f\n", this->actor.home.pos.x, this->actor.home.pos.z);
        fflush(stdout);
    }
}

static void NvMmNeoReeba_WaitUnderground(NvMmNeoReeba* this, PlayState* play) {
    Player* player = GET_PLAYER(play);

    if ((Actor_WorldDistXZToPoint(&player->actor, &this->actor.home.pos) < 200.0f) &&
        (NvMmMask_Worn() != MM_PLAYER_MASK_STONE) && (fabsf(this->actor.yDistToPlayer) < 100.0f)) {
        NvMmNeoReeba_SetupRise(this);
    }
    if (this->actionTimer == 0) {
        this->actor.world.pos = this->actor.home.pos;
        this->actionTimer = -1;
    } else {
        this->actionTimer--;
    }
}

static void NvMmNeoReeba_SetupChooseAction(NvMmNeoReeba* this) {
    this->actor.shape.yOffset = 0.0f;
    this->actionTimer = (this->actionFunc == NvMmNeoReeba_Move) ? 20 : 10;
    this->actionFunc = NvMmNeoReeba_ChooseAction;
    this->skelAnime.playSpeed = 1.0f;
}

static void NvMmNeoReeba_SetupSink(NvMmNeoReeba* this) {
    this->sinkRiseRate = 0.0f;
    this->skelAnime.playSpeed = 2.0f;
    Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_AKINDONUTS_HIDE);
    this->actionFunc = NvMmNeoReeba_Sink;
}

static void NvMmNeoReeba_SetupMove(NvMmNeoReeba* this) {
    Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_RIVA_MOVE);
    this->sfxTimer = 10;
    this->actionTimer = 60;
    this->actionFunc = NvMmNeoReeba_Move;
    this->skelAnime.playSpeed = 2.0f;
    this->actor.speedXZ = 14.0f;
}

static void NvMmNeoReeba_SetupReturnHome(NvMmNeoReeba* this) {
    this->actionFunc = NvMmNeoReeba_ReturnHome;
    this->actor.speedXZ = 6.0f;
}

static void NvMmNeoReeba_ChooseAction(NvMmNeoReeba* this, PlayState* play) {
    Player* player = GET_PLAYER(play);
    f32 distToPlayer = Actor_WorldDistXZToPoint(&player->actor, &this->actor.home.pos);

    if ((distToPlayer > 200.0f) || (fabsf(this->actor.yDistToPlayer) > 100.0f)) {
        NvMmNeoReeba_SetupSink(this);
    } else if (this->actionTimer == 0) {
        if ((distToPlayer < 140.0f) && (fabsf(this->actor.yDistToPlayer) < 100.0f)) {
            this->targetPos = player->actor.world.pos;
            this->targetPos.x += 10.0f * player->actor.speedXZ * Math_SinS(player->actor.world.rot.y);
            this->targetPos.z += 10.0f * player->actor.speedXZ * Math_CosS(player->actor.world.rot.y);
            NvMmNeoReeba_SetupMove(this);
        } else {
            NvMmNeoReeba_SetupReturnHome(this);
        }
    }
    if (this->actionTimer != 0) {
        this->actionTimer--;
    }
}

static void NvMmNeoReeba_Sink(NvMmNeoReeba* this, PlayState* play) {
    if (Math_SmoothStepToF(&this->actor.shape.yOffset, -2000.0f, 0.5f, this->sinkRiseRate, 10.0f) == 0.0f) {
        NvMmNeoReeba_SetupWaitUnderground(this);
    } else if ((play->gameplayFrames % 4) == 0) {
        Actor_SpawnFloorDustRing(play, &this->actor, &this->actor.world.pos, this->actor.shape.shadowScale, 1, 8.0f,
                                 500, 10, true);
    }
    if (this->sinkRiseRate < 300.0f) {
        this->sinkRiseRate += 20.0f;
    }
    Math_ApproachF(&this->actor.shape.shadowScale, 0.0f, 1.0f, 1.0f);
}

static void NvMmNeoReeba_RiseOutOfGround(NvMmNeoReeba* this, PlayState* play) {
    if (Math_SmoothStepToF(&this->actor.shape.yOffset, 0.0f, 0.5f, this->sinkRiseRate, 10.0f) == 0.0f) {
        NvMmNeoReeba_SetupChooseAction(this);
    } else if ((play->gameplayFrames % 4) == 0) {
        Actor_SpawnFloorDustRing(play, &this->actor, &this->actor.world.pos, this->actor.shape.shadowScale, 1, 8.0f,
                                 500, 10, true);
    }
    if (this->sinkRiseRate > 20.0f) {
        this->sinkRiseRate -= 10.0f;
    }
    Math_ApproachF(&this->actor.shape.shadowScale, 12.0f, 1.0f, 1.0f);
}

static void NvMmNeoReeba_Move(NvMmNeoReeba* this, PlayState* play) {
    f32 remainingDist = NvMm_Vec3f_StepToXZ(&this->actor.world.pos, &this->targetPos, this->actor.speedXZ);

    Actor_SpawnFloorDustRing(play, &this->actor, &this->actor.world.pos, this->actor.shape.shadowScale, 1, 4.0f, 250,
                             10, true);
    if (remainingDist < 2.0f) {
        NvMmNeoReeba_SetupChooseAction(this);
    } else if ((remainingDist < 40.0f) && (this->actor.speedXZ > 3.0f)) {
        this->actor.speedXZ -= 2.0f;
    }
    if (this->sfxTimer == 0) {
        Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_RIVA_MOVE);
        this->sfxTimer = 10;
    } else {
        this->sfxTimer--;
    }
    if (this->actionTimer == 0) {
        NvMmNeoReeba_SetupChooseAction(this);
    } else {
        this->actionTimer--;
    }
}

static void NvMmNeoReeba_ReturnHome(NvMmNeoReeba* this, PlayState* play) {
    Player* player = GET_PLAYER(play);
    f32 remainingDist = NvMm_Vec3f_StepToXZ(&this->actor.world.pos, &this->actor.home.pos, this->actor.speedXZ);

    if (remainingDist < 2.0f) {
        NvMmNeoReeba_SetupChooseAction(this);
    } else if ((remainingDist < 40.0f) && (this->actor.speedXZ > 3.0f)) {
        this->actor.speedXZ -= 1.0f;
    }
    if ((Actor_WorldDistXZToPoint(&player->actor, &this->actor.home.pos) > 200.0f) ||
        (fabsf(this->actor.yDistToPlayer) > 100.0f)) {
        NvMmNeoReeba_SetupSink(this);
    }
}

static void NvMmNeoReeba_SetupBounce(NvMmNeoReeba* this) {
    this->actionTimer = 60;
    this->targetPos = this->actor.world.pos;
    this->targetPos.x -= 20.0f * Math_SinS(this->actor.yawTowardsPlayer);
    this->targetPos.z -= 20.0f * Math_CosS(this->actor.yawTowardsPlayer);
    this->actionFunc = NvMmNeoReeba_Bounce;
}

static void NvMmNeoReeba_Bounce(NvMmNeoReeba* this, PlayState* play) {
    if (NvMm_Vec3f_StepToXZ(&this->actor.world.pos, &this->targetPos, this->actor.speedXZ) < 2.0f) {
        NvMmNeoReeba_SetupChooseAction(this);
    }
    if (this->actionTimer == 0) {
        NvMmNeoReeba_SetupChooseAction(this);
    } else {
        this->actionTimer--;
    }
}

static void NvMmNeoReeba_SetupStun(NvMmNeoReeba* this) {
    Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_COMMON_FREEZE);
    this->actionFunc = NvMmNeoReeba_Stunned;
}

static void NvMmNeoReeba_Stunned(NvMmNeoReeba* this, PlayState* play) {
    if (this->stunTimer > 0) {
        this->stunTimer--;
    } else {
        this->drawEffectAlpha = 0.0f;
        this->drawEffectScale = 0.0f;
    }
    if (this->actor.colorFilterTimer == 0) {
        this->stunTimer = 0;
        NvMmNeoReeba_SetupChooseAction(this);
    }
}

static void NvMmNeoReeba_SetupFrozen(NvMmNeoReeba* this) {
    this->drawEffectType = NV_MM_DMGEFF_FROZEN_SFX;
    this->drawEffectScale = 0.5f;
    this->drawEffectAlpha = 1.0f;
    if (EN_NEO_REEBA_IS_LARGE(&this->actor)) {
        this->drawEffectScale *= 1.5f;
    }
    this->stunTimer = (this->actor.colChkInfo.health != 0) ? 80 : 12;
    Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_COMMON_FREEZE);
    this->actionFunc = NvMmNeoReeba_Frozen;
}

static void NvMmNeoReeba_Frozen(NvMmNeoReeba* this, PlayState* play) {
    if (this->stunTimer == 0) {
        this->drawEffectScale = 0.0f;
        this->drawEffectAlpha = 0.0f;
        if (this->actor.colChkInfo.health != 0) {
            NvMmNeoReeba_SetupDamageAnim(this);
        } else {
            NvMmNeoReeba_SetupDeathEffects(this);
        }
    } else if (this->stunTimer == 1) {
        this->stunTimer--;
        NvMmNeoReeba_SpawnIce(this, play);
    } else {
        this->stunTimer--;
    }
}

static f32 sDamageAnimXZScales[] = { 0.04f, 0.04f, 0.039f, 0.042f, 0.045f, 0.043f, 0.04f, 0.035f, 0.03f, 0.033f, 0.04f };
static f32 sDamageAnimYScales[] = { 0.04f, 0.04f, 0.041f, 0.038f, 0.035f, 0.037f, 0.04f, 0.045f, 0.05f, 0.047f, 0.04f };

static void NvMmNeoReeba_SetDamageScale(NvMmNeoReeba* this) {
    this->actor.scale.x = this->actor.scale.z = sDamageAnimXZScales[this->actionTimer];
    this->actor.scale.y = sDamageAnimYScales[this->actionTimer];
    if (EN_NEO_REEBA_IS_LARGE(&this->actor)) {
        this->actor.scale.x *= 1.5f;
        this->actor.scale.y *= 1.5f;
        this->actor.scale.z *= 1.5f;
    }
}

static void NvMmNeoReeba_SetupDamageAnim(NvMmNeoReeba* this) {
    this->actionTimer = 10;
    this->skelAnime.playSpeed = 1.0f;
    this->velToTarget.x = Math_SinS(this->actor.yawTowardsPlayer) * -12.0f;
    this->velToTarget.z = Math_CosS(this->actor.yawTowardsPlayer) * -12.0f;
    this->rotationSpeed = 4551.0f;
    Actor_SetColorFilter(&this->actor, 0x4000, 255, 0, 25); // red
    Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_RIVA_DAMAGE);
    this->actionFunc = NvMmNeoReeba_DamageAnim;
}

static void NvMmNeoReeba_DamageAnim(NvMmNeoReeba* this, PlayState* play) {
    if (this->actionTimer == 0) {
        this->rotationSpeed = 0.0f;
        NvMmNeoReeba_SetupChooseAction(this);
    } else {
        this->rotationAngle -= 0x1F40;
        Math_SmoothStepToF(&this->rotationSpeed, 0.0f, 0.5f, 182.0f, 18.0f);
        NvMmNeoReeba_SetDamageScale(this);
        Actor_SpawnFloorDustRing(play, &this->actor, &this->actor.world.pos, this->actor.shape.shadowScale, 1, 4.0f,
                                 250, 10, true);
        this->actionTimer--;
    }
}

static void NvMmNeoReeba_SetupDeathEffects(NvMmNeoReeba* this) {
    this->actionTimer = 10;
    this->velToTarget.x = Math_SinS(this->actor.yawTowardsPlayer) * -12.0f;
    this->velToTarget.z = Math_CosS(this->actor.yawTowardsPlayer) * -12.0f;
    this->rotationSpeed = 3640.0f;
    Actor_SetColorFilter(&this->actor, 0x4000, 255, 0, 25);
    this->actor.flags |= ACTOR_FLAG_LOCK_ON_DISABLED;
    this->actor.flags &= ~ACTOR_FLAG_ATTENTION_ENABLED;
    Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_RIVA_DEAD);
    this->actionFunc = NvMmNeoReeba_PlayDeathEffects;
}

static void NvMmNeoReeba_PlayDeathEffects(NvMmNeoReeba* this, PlayState* play) {
    static Vec3f sDeadDbVel = { 0.0f, 0.0f, 0.0f };
    static Vec3f sDeadDbAccel = { 0.0f, 4.0f, 0.0f };

    if (this->actionTimer == 0) {
        Math_ApproachZeroF(&this->actor.scale.x, 0.1f, 0.01f);
        Math_ApproachZeroF(&this->actor.scale.y, 0.1f, 0.01f);
        Math_ApproachZeroF(&this->actor.scale.z, 0.1f, 0.01f);
        Math_ApproachZeroF(&this->drawEffectAlpha, 0.1f, 0.1f);
        Math_ApproachZeroF(&this->drawEffectScale, 0.1f, 0.1f);
        if (this->actor.scale.x < 0.01f) {
            NvMmEnemy_SpawnDeathSmoke(play, &this->actor.world.pos, &sDeadDbAccel, &sDeadDbVel, 120, 0, 0);
            Item_DropCollectibleRandom(play, &this->actor, &this->actor.world.pos, 0x60);
            if (getenv("NV_LOG") != NULL) {
                printf("NVMM leever: dead\n");
                fflush(stdout);
            }
            Actor_Kill(&this->actor);
        }
    } else {
        if (this->actionTimer <= 10) {
            this->rotationAngle -= 0x1388;
            NvMmNeoReeba_SetDamageScale(this);
        }
        Math_SmoothStepToF(&this->drawEffectScale,
                           ((this->drawEffectType == NV_MM_DMGEFF_FIRE) ? 1.2f : 1.6f) *
                               (EN_NEO_REEBA_IS_LARGE(&this->actor) ? 1.5f : 1.0f),
                           0.5f, 0.3f, 0.0f);
        this->actionTimer--;
    }
}

static void NvMmNeoReeba_HandleHit(NvMmNeoReeba* this, PlayState* play) {
    Actor_SetFocus(&this->actor, 20.0f);

    if (this->collider.base.acFlags & AC_HIT) {
        this->collider.base.acFlags &= ~AC_HIT;
        if (!NvMmEnemy_TakeDamage(&this->actor, &this->collider.info, sDamageTable)) {
            goto colliders;
        }
        if (this->actionFunc == NvMmNeoReeba_Frozen) {
            switch (this->actor.colChkInfo.damageEffect) {
                case DMGEFF_STUN:
                case DMGEFF_FREEZE:
                case DMGEFF_LIGHT:
                case DMGEFF_ELECTRIC_STUN:
                case DMGEFF_NONE:
                    return;
                default:
                    if (this->stunTimer >= 2) {
                        NvMmNeoReeba_SpawnIce(this, play);
                    }
                    this->stunTimer = 0;
                    break;
            }
        }
        Actor_ApplyDamage(&this->actor);
        switch (this->actor.colChkInfo.damageEffect) {
            case DMGEFF_FREEZE:
                NvMmNeoReeba_SetupFrozen(this);
                break;
            case DMGEFF_FIRE:
            case DMGEFF_LIGHT:
                if (this->actor.colChkInfo.damageEffect == DMGEFF_FIRE) {
                    this->drawEffectType = NV_MM_DMGEFF_FIRE;
                    this->stunTimer = 80;
                } else {
                    this->drawEffectType = NV_MM_DMGEFF_LIGHT_ORBS;
                    this->stunTimer = 40;
                }
                this->drawEffectAlpha = 1.0f;
                this->drawEffectScale = 0.0f;
                // fallthrough
            case DMGEFF_NONE:
            case DMGEFF_SHATTER:
                if ((this->actor.colChkInfo.damageEffect == DMGEFF_SHATTER) ||
                    (this->actor.colChkInfo.damageEffect == DMGEFF_NONE)) {
                    this->stunTimer = 0;
                }
                if (this->actor.colChkInfo.health > 0) {
                    NvMmNeoReeba_SetupDamageAnim(this);
                } else {
                    Enemy_StartFinishingBlow(play, &this->actor);
                    NvMmNeoReeba_SetupDeathEffects(this);
                }
                break;
            case DMGEFF_ELECTRIC_STUN:
                this->drawEffectType = NV_MM_DMGEFF_ELECTRIC_SPARKS_SMALL;
                this->stunTimer = 40;
                this->drawEffectAlpha = 1.0f;
                this->drawEffectScale = 2.0f;
                Actor_SetColorFilter(&this->actor, 0, 120, 0, 40); // blue
                NvMmNeoReeba_SetupStun(this);
                break;
            case DMGEFF_STUN:
                Actor_SetColorFilter(&this->actor, 0, 120, 0, 40);
                NvMmNeoReeba_SetupStun(this);
                break;
            default:
                break;
        }
    } else if (((this->collider.base.ocFlags2 & OC2_HIT_PLAYER) || (this->collider.base.atFlags & AT_BOUNCED)) &&
               (this->actionFunc == NvMmNeoReeba_Move)) {
        NvMmNeoReeba_SetupBounce(this);
    }

colliders:
    if ((this->actionFunc != NvMmNeoReeba_WaitUnderground) && (this->actionFunc != NvMmNeoReeba_Sink) &&
        (this->actionFunc != NvMmNeoReeba_RiseOutOfGround) && (this->actionFunc != NvMmNeoReeba_DamageAnim) &&
        (this->actionFunc != NvMmNeoReeba_PlayDeathEffects)) {
        Collider_UpdateCylinder(&this->actor, &this->collider);
        CollisionCheck_SetOC(play, &play->colChkCtx, &this->collider.base);
        CollisionCheck_SetAC(play, &play->colChkCtx, &this->collider.base);
        if (this->actionFunc != NvMmNeoReeba_Stunned) {
            CollisionCheck_SetAT(play, &play->colChkCtx, &this->collider.base);
        }
    }
}

static void NvMmNeoReeba_UpdatePosition(NvMmNeoReeba* this, PlayState* play) {
    if ((this->actionFunc != NvMmNeoReeba_WaitUnderground) && (this->actionFunc != NvMmNeoReeba_Sink) &&
        (this->actionFunc != NvMmNeoReeba_RiseOutOfGround)) {
        this->actor.velocity.y += this->actor.gravity;
        this->actor.world.pos.y += this->actor.velocity.y;
        this->actor.world.pos.x += this->actor.colChkInfo.displacement.x;
        this->actor.world.pos.z += this->actor.colChkInfo.displacement.z;
        this->actor.world.pos.x += this->velToTarget.x;
        this->actor.world.pos.z += this->velToTarget.z;
        Math_ApproachZeroF(&this->velToTarget.x, 1.0f, 2.0f);
        Math_ApproachZeroF(&this->velToTarget.z, 1.0f, 2.0f);
        Actor_UpdateBgCheckInfo(play, &this->actor, 10.0f, 40.0f, 40.0f, 1 | 4);
    }
}

static void NvMmNeoReeba_SpawnIce(NvMmNeoReeba* this, PlayState* play) {
    static Color_RGBA8 sIcePrimColor = { 170, 255, 255, 255 };
    static Color_RGBA8 sIceEnvColor = { 200, 200, 255, 255 };
    static Vec3f sIceAccel = { 0.0f, -1.0f, 0.0f };
    Vec3f iceVelocity;
    f32 xVelocity, zVelocity;
    s16 yaw;
    s32 i, j;

    SoundSource_PlaySfxAtFixedWorldPos(play, &this->actor.world.pos, 30, NV_MM_SE_EV_ICE_BROKEN);
    for (i = 0; i < BODYPART_MAX; i++) {
        yaw = Math_Vec3f_Yaw(&this->actor.world.pos, &this->bodyPartsPos[i]);
        xVelocity = Math_SinS(yaw) * 3.0f;
        zVelocity = Math_CosS(yaw) * 3.0f;
        for (j = 0; j < 4; j++) {
            iceVelocity.x = (Rand_Centered() * 3.0f) + xVelocity;
            iceVelocity.z = (Rand_Centered() * 3.0f) + zVelocity;
            iceVelocity.y = (Rand_ZeroOne() * 6.0f) + 4.0f;
            EffectSsEnIce_Spawn(play, &this->bodyPartsPos[i], 0.7f, &iceVelocity, &sIceAccel, &sIcePrimColor,
                                &sIceEnvColor, 30);
        }
    }
}

void NvMmNeoReeba_Update(Actor* thisx, PlayState* play) {
    NvMmNeoReeba* this = (NvMmNeoReeba*)thisx;

    if (EN_NEO_REEBA_IS_LARGE(thisx)) {
        this->collider.dim.radius = 27;
        this->collider.dim.height = 45;
    }
    this->actionFunc(this, play);
    if ((this->actionFunc != NvMmNeoReeba_WaitUnderground) && (this->actionFunc != NvMmNeoReeba_Stunned) &&
        (this->actionFunc != NvMmNeoReeba_Frozen)) {
        SkelAnime_Update(&this->skelAnime);
    }
    NvMmNeoReeba_HandleHit(this, play);
    NvMmNeoReeba_UpdatePosition(this, play);
    // (MM's EnNeoReeba_SinkIfStoneMask)
    if (((this->actionFunc == NvMmNeoReeba_ChooseAction) || (this->actionFunc == NvMmNeoReeba_Move) ||
         (this->actionFunc == NvMmNeoReeba_ReturnHome)) &&
        (NvMmMask_Worn() == MM_PLAYER_MASK_STONE)) {
        NvMmNeoReeba_SetupSink(this);
    }
}

static s32 NvMmNeoReeba_OverrideLimbDraw(PlayState* play, s32 limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot,
                                         void* thisx) {
    NvMmNeoReeba* this = (NvMmNeoReeba*)thisx;

    if ((limbIndex == OBJECT_RB_LIMB_03) && (this->rotationSpeed != 0.0f)) {
        rot->y += (s16)(this->rotationSpeed * Math_SinS(this->rotationAngle));
        rot->z += (s16)(this->rotationSpeed * Math_CosS(this->rotationAngle));
    }
    return false;
}

static void NvMmNeoReeba_DrawFrozenEffects(NvMmNeoReeba* this, PlayState* play) {
    f32 partXZ = 10.0f, partY = 20.0f, scale = 0.8f;
    s32 i;

    if (EN_NEO_REEBA_IS_LARGE(&this->actor)) {
        partXZ *= 1.5f;
        partY *= 1.5f;
        scale *= 1.5f;
    }
    for (i = 0; i <= BODYPART_2; i++) {
        this->bodyPartsPos[i] = this->actor.world.pos;
        this->bodyPartsPos[i].x += partXZ * Math_SinS(this->actor.shape.rot.y + i * 0x5555);
        this->bodyPartsPos[i].z += partXZ * Math_CosS(this->actor.shape.rot.y + i * 0x5555);
        this->bodyPartsPos[i].y += 5.0f;
    }
    this->bodyPartsPos[BODYPART_3] = this->actor.world.pos;
    this->bodyPartsPos[BODYPART_3].y += partY;
    this->drawEffectScale = scale;
    NvMmEnemy_DrawDamageEffects(play, &this->actor, this->bodyPartsPos, BODYPART_MAX, scale, 0.5f,
                                this->drawEffectAlpha, this->drawEffectType);
}

static void NvMmNeoReeba_DrawEffects(NvMmNeoReeba* this, PlayState* play) {
    f32 scale = EN_NEO_REEBA_IS_LARGE(&this->actor) ? 22.5f : 15.0f;
    s32 i;

    if ((this->drawEffectType == NV_MM_DMGEFF_FIRE) || (this->drawEffectType == NV_MM_DMGEFF_LIGHT_ORBS) ||
        (this->drawEffectType == NV_MM_DMGEFF_ELECTRIC_SPARKS_SMALL)) {
        for (i = 0; i <= BODYPART_2; i++) {
            this->bodyPartsPos[i] = this->actor.world.pos;
            this->bodyPartsPos[i].x += scale * Math_SinS(this->actor.shape.rot.y + i * 0x5555);
            this->bodyPartsPos[i].z += scale * Math_CosS(this->actor.shape.rot.y + i * 0x5555);
            this->bodyPartsPos[i].y += -20.0f;
        }
        this->bodyPartsPos[BODYPART_3] = this->actor.world.pos;
        NvMmEnemy_DrawDamageEffects(play, NULL, this->bodyPartsPos, BODYPART_MAX, this->drawEffectScale, 0.5f,
                                    this->drawEffectAlpha, this->drawEffectType);
    }
}

void NvMmNeoReeba_Draw(Actor* thisx, PlayState* play) {
    NvMmNeoReeba* this = (NvMmNeoReeba*)thisx;

    Gfx_SetupDL_25Opa(play->state.gfxCtx);
    OPEN_DISPS(play->state.gfxCtx);
    gDPSetPrimColor(POLY_OPA_DISP++, 0, 0x01, 255, 255, 255, 255);
    SkelAnime_DrawOpa(play, this->skelAnime.skeleton, this->skelAnime.jointTable, NvMmNeoReeba_OverrideLimbDraw, NULL,
                      this);
    CLOSE_DISPS(play->state.gfxCtx);
    if (this->stunTimer > 0) {
        if (this->drawEffectType == NV_MM_DMGEFF_FROZEN_SFX) {
            NvMmNeoReeba_DrawFrozenEffects(this, play);
        } else {
            NvMmNeoReeba_DrawEffects(this, play);
        }
    }
}
