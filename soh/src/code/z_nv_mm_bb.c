/*
 * Nightmareverse: MM's Blue Bubbles (En_Bb, MM id 0x03E), ported closely (mm/README.md "MM's enemies"):
 * MM's model and animations (object_bb: the skull with its wings) in MM's blue flame (gameplay_keep's
 * fire, scrolled), circling its spot, flying at Link when he comes within its range (not with the Stone
 * Mask), biting him; bounced off his shield it drops, flame out, hopping on the ground for a while before
 * it lights up again; MM's damage table worked out MM's way; dead, its bones fly apart and go up in
 * smoke, and it comes back 10 seconds later at its spot. Params: the attack range (high byte, x4 units;
 * 0xFF: 200).
 * Not yet (mm/BACKLOG.md): its curse (MM's jinx: a lit bite leaves Link without his sword for a minute),
 * the light arrow's rays on one (MM's En_Clear_Tag), Tatl's hint.
 */
#include "global.h"
#include <stdio.h>
#include <stdlib.h>
#include "nv_mm_sfx.h"
#include "nv_mm_enemy.h"

#define BB(name) ("__OTR__mm/objects/object_bb/" name)
#define KEEP(name) ("__OTR__mm/objects/gameplay_keep/" name)
#define ANIM(name) ((AnimationHeader*)BB(name))

MtxF* Matrix_GetCurrent(void); // (sys_matrix.c: not in a header)

#define EN_BB_ATTACK_RANGE(thisx) (((thisx)->params >> 8) & 0xFF)

// MM's BubbleLimb
enum {
    BUBBLE_LIMB_NONE,
    BUBBLE_LIMB_ROOT,
    BUBBLE_LIMB_CRANIUM_ROOT,
    BUBBLE_LIMB_JAW_ROOT,
    BUBBLE_LIMB_JAW,
    BUBBLE_LIMB_LEFT_WING_ROOT,
    BUBBLE_LIMB_LEFT_WING_WRAPPER,
    BUBBLE_LIMB_LEFT_WING_WEBBING_ROOT,
    BUBBLE_LIMB_LEFT_WING_WEBBING,
    BUBBLE_LIMB_LEFT_WING_BONE,
    BUBBLE_LIMB_RIGHT_WING_ROOT,
    BUBBLE_LIMB_RIGHT_WING_WRAPPER,
    BUBBLE_LIMB_RIGHT_WING_WEBBING_ROOT,
    BUBBLE_LIMB_RIGHT_WING_WEBBING,
    BUBBLE_LIMB_RIGHT_WING_BONE,
    BUBBLE_LIMB_CRANIUM,
    BUBBLE_LIMB_MAX
};

enum {
    BUBBLE_BODYPART_JAW,
    BUBBLE_BODYPART_LEFT_WING_WEBBING,
    BUBBLE_BODYPART_RIGHT_WING_WEBBING,
    BUBBLE_BODYPART_CRANIUM,
    BUBBLE_BODYPART_EFFECTS,
    BUBBLE_BODYPART_MAX
};
#define BODYPART_NONE -1

enum {
    BB_BODY_PART_DRAW_STATUS_BROKEN = -1,
    BB_BODY_PART_DRAW_STATUS_ALIVE,
    BB_BODY_PART_DRAW_STATUS_DEAD
};

struct NvMmBb;
typedef void (*NvMmBbFunc)(struct NvMmBb*, PlayState*);

typedef struct NvMmBb {
    Actor actor;
    SkelAnime skelAnime;
    Vec3s jointTable[BUBBLE_LIMB_MAX];
    Vec3s morphTable[BUBBLE_LIMB_MAX];
    NvMmBbFunc actionFunc;
    s8 bodyPartDrawStatus;
    u8 drawDmgEffType;
    s16 timer;
    s16 attackWaitTimer; // can't start an attack while non-zero
    s16 targetYRotation;
    s16 bobPhase;
    f32 maxSpeed;
    f32 flyHeightMod;
    f32 attackRange;
    f32 flameScaleX;
    f32 flameScaleY;
    f32 drawDmgEffAlpha;
    f32 drawDmgEffScale;
    f32 drawDmgEffFrozenSteamScale;
    Vec3f bodyPartsPos[BUBBLE_BODYPART_MAX];
    Vec3f bodyPartsVelocity[BUBBLE_BODYPART_MAX];
    Gfx* limbDList;
    ColliderJntSph collider; // (MM's ColliderSphere: OoT's joint spheres, one)
    ColliderJntSphElement colliderElements[1];
} NvMmBb;

const size_t gNvMmBbSize = sizeof(NvMmBb);

static ColliderJntSphElementInit sJntSphElementsInit[1] = {
    { { ELEMTYPE_UNK0, { 0xF7CFFFFF, 0x00, 0x08 }, { 0xF7CFFFFF, 0x00, 0x00 }, TOUCH_ON | TOUCH_SFX_NORMAL,
        BUMP_ON | BUMP_HOOKABLE, OCELEM_ON },
      { 0, { { 0, 0, 0 }, 20 }, 100 } },
};

static ColliderJntSphInit sJntSphInit = {
    { COLTYPE_HIT3, AT_NONE | AT_TYPE_ENEMY, AC_ON | AC_TYPE_PLAYER, OC1_ON | OC1_TYPE_ALL, OC2_TYPE_1,
      COLSHAPE_JNTSPH },
    1,
    sJntSphElementsInit,
};

enum {
    EN_BB_DMGEFF_NONE = 0x0,
    EN_BB_DMGEFF_STUN = 0x1,
    EN_BB_DMGEFF_ICE_ARROW = 0x3,
    EN_BB_DMGEFF_LIGHT_ARROW = 0x4,
    EN_BB_DMGEFF_ZORA_MAGIC = 0x5,
    EN_BB_DMGEFF_HOOKSHOT = 0xE,
};

static const u8 sDamageTable[32] = {
    /* Deku Nut       */ NV_MM_DMG_ENTRY(0, EN_BB_DMGEFF_STUN),
    /* Deku Stick     */ NV_MM_DMG_ENTRY(1, EN_BB_DMGEFF_NONE),
    /* Horse trample  */ NV_MM_DMG_ENTRY(1, EN_BB_DMGEFF_NONE),
    /* Explosives     */ NV_MM_DMG_ENTRY(1, EN_BB_DMGEFF_NONE),
    /* Zora boomerang */ NV_MM_DMG_ENTRY(1, EN_BB_DMGEFF_NONE),
    /* Normal arrow   */ NV_MM_DMG_ENTRY(1, EN_BB_DMGEFF_NONE),
    /* UNK_DMG_0x06   */ NV_MM_DMG_ENTRY(0, EN_BB_DMGEFF_NONE),
    /* Hookshot       */ NV_MM_DMG_ENTRY(0, EN_BB_DMGEFF_HOOKSHOT),
    /* Goron punch    */ NV_MM_DMG_ENTRY(1, EN_BB_DMGEFF_NONE),
    /* Sword          */ NV_MM_DMG_ENTRY(1, EN_BB_DMGEFF_NONE),
    /* Goron pound    */ NV_MM_DMG_ENTRY(1, EN_BB_DMGEFF_NONE),
    /* Fire arrow     */ NV_MM_DMG_ENTRY(1, EN_BB_DMGEFF_NONE),
    /* Ice arrow      */ NV_MM_DMG_ENTRY(2, EN_BB_DMGEFF_ICE_ARROW),
    /* Light arrow    */ NV_MM_DMG_ENTRY(2, EN_BB_DMGEFF_LIGHT_ARROW),
    /* Goron spikes   */ NV_MM_DMG_ENTRY(1, EN_BB_DMGEFF_NONE),
    /* Deku spin      */ NV_MM_DMG_ENTRY(1, EN_BB_DMGEFF_NONE),
    /* Deku bubble    */ NV_MM_DMG_ENTRY(1, EN_BB_DMGEFF_NONE),
    /* Deku launch    */ NV_MM_DMG_ENTRY(2, EN_BB_DMGEFF_NONE),
    /* UNK_DMG_0x12   */ NV_MM_DMG_ENTRY(0, EN_BB_DMGEFF_STUN),
    /* Zora barrier   */ NV_MM_DMG_ENTRY(0, EN_BB_DMGEFF_ZORA_MAGIC),
    /* Normal shield  */ NV_MM_DMG_ENTRY(0, EN_BB_DMGEFF_NONE),
    /* Light ray      */ NV_MM_DMG_ENTRY(0, EN_BB_DMGEFF_NONE),
    /* Thrown object  */ NV_MM_DMG_ENTRY(1, EN_BB_DMGEFF_NONE),
    /* Zora punch     */ NV_MM_DMG_ENTRY(1, EN_BB_DMGEFF_NONE),
    /* Spin attack    */ NV_MM_DMG_ENTRY(1, EN_BB_DMGEFF_NONE),
    /* Sword beam     */ NV_MM_DMG_ENTRY(0, EN_BB_DMGEFF_NONE),
    /* Normal Roll    */ NV_MM_DMG_ENTRY(0, EN_BB_DMGEFF_NONE),
    /* UNK_DMG_0x1B   */ NV_MM_DMG_ENTRY(0, EN_BB_DMGEFF_NONE),
    /* UNK_DMG_0x1C   */ NV_MM_DMG_ENTRY(0, EN_BB_DMGEFF_NONE),
    /* Unblockable    */ NV_MM_DMG_ENTRY(0, EN_BB_DMGEFF_NONE),
    /* UNK_DMG_0x1E   */ NV_MM_DMG_ENTRY(0, EN_BB_DMGEFF_NONE),
    /* Powder Keg     */ NV_MM_DMG_ENTRY(1, EN_BB_DMGEFF_NONE),
};

static CollisionCheckInfoInit sColChkInfoInit = { 2, 20, 40, 50 };
static Vec3f sZeroVec = { 0.0f, 0.0f, 0.0f };

static void NvMmBb_SetupFlyIdle(struct NvMmBb* this);
static void NvMmBb_FlyIdle(NvMmBb* this, PlayState* play);
static void NvMmBb_SetupAttack(NvMmBb* this);
static void NvMmBb_Attack(NvMmBb* this, PlayState* play);
static void NvMmBb_Down(NvMmBb* this, PlayState* play);
static void NvMmBb_Dead(NvMmBb* this, PlayState* play);
static void NvMmBb_Damage(NvMmBb* this, PlayState* play);
static void NvMmBb_Frozen(NvMmBb* this, PlayState* play);
static void NvMmBb_SetupWaitForRevive(NvMmBb* this);
static void NvMmBb_WaitForRevive(NvMmBb* this, PlayState* play);
static void NvMmBb_SetupRevive(NvMmBb* this);
static void NvMmBb_Revive(NvMmBb* this, PlayState* play);
void NvMmBb_Draw(Actor* thisx, PlayState* play);

static void NvMmBb_Log(NvMmBb* this, const char* what) {
    if (getenv("NV_LOG") != NULL) {
        printf("NVMM bubble: %s (at %.0f,%.0f,%.0f)\n", what, this->actor.world.pos.x, this->actor.world.pos.y,
               this->actor.world.pos.z);
        fflush(stdout);
    }
}

static s32 NvMmBb_StoneMask(void) {
    return NvMmMask_Worn() == MM_PLAYER_MASK_STONE;
}

void NvMmBb_Init(Actor* thisx, PlayState* play) {
    NvMmBb* this = (NvMmBb*)thisx;

    thisx->targetArrowOffset = 10.0f;
    SkelAnime_Init(play, &this->skelAnime, (SkeletonHeader*)BB("gBubbleSkel"), ANIM("gBubbleFlyingAnim"),
                   this->jointTable, this->morphTable, BUBBLE_LIMB_MAX);
    Collider_InitJntSph(play, &this->collider);
    Collider_SetJntSph(play, &this->collider, thisx, &sJntSphInit, this->colliderElements);
    ActorShape_Init(&thisx->shape, 1500.0f, ActorShadow_DrawCircle, 35.0f);
    CollisionCheck_SetInfo(&thisx->colChkInfo, &gNvMmNoDamageTable, &sColChkInfoInit);
    this->flameScaleY = 0.8f;
    this->flameScaleX = 1.0f;
    thisx->world.pos.y += 50.0f;
    if (EN_BB_ATTACK_RANGE(thisx) == 0xFF) {
        this->attackRange = 200.0f;
    } else {
        this->attackRange = EN_BB_ATTACK_RANGE(thisx) * 4.0f;
    }
    thisx->draw = NvMmBb_Draw;
    NvMmBb_SetupFlyIdle(this);
}

void NvMmBb_Destroy(Actor* thisx, PlayState* play) {
    Collider_DestroyJntSph(play, &((NvMmBb*)thisx)->collider);
}

/** Flying into a wall: turned away from it. */
static void NvMmBb_CheckForWall(NvMmBb* this) {
    s16 yawDiff;

    if (this->actor.bgCheckFlags & BGCHECKFLAG_WALL) {
        yawDiff = this->actor.shape.rot.y - this->actor.wallYaw;
        if (ABS(yawDiff) > 0x4000) {
            this->actor.shape.rot.y = ((this->actor.wallYaw * 2) - this->actor.shape.rot.y) - 0x8000;
        }
        this->targetYRotation = this->actor.shape.rot.y;
        this->actor.bgCheckFlags &= ~BGCHECKFLAG_WALL;
    }
}

static void NvMmBb_Freeze(NvMmBb* this) {
    this->drawDmgEffType = NV_MM_DMGEFF_FROZEN_NO_SFX;
    this->drawDmgEffScale = 0.4f;
    this->drawDmgEffFrozenSteamScale = 0.6f;
    this->timer = 80;
    this->drawDmgEffAlpha = 1.0f;
    this->actor.flags &= ~ACTOR_FLAG_HOOKSHOT_PULLS_ACTOR;
    Actor_SetColorFilter(&this->actor, 0x4000, 255, 0, 80);
}

static void NvMmBb_Thaw(NvMmBb* this, PlayState* play) {
    if (this->drawDmgEffType == NV_MM_DMGEFF_FROZEN_NO_SFX) {
        this->drawDmgEffType = NV_MM_DMGEFF_FIRE;
        this->drawDmgEffAlpha = 0.0f;
        NvMmEnemy_SpawnIceEffects(play, &this->actor, this->bodyPartsPos, BUBBLE_BODYPART_MAX, 2, 0.2f, 0.15f);
        this->actor.flags |= ACTOR_FLAG_HOOKSHOT_PULLS_ACTOR;
    }
}

/** Flying: its height over the ground, its bob, its flame, its turning. */
static void NvMmBb_UpdateStateForFlying(NvMmBb* this) {
    SkelAnime_Update(&this->skelAnime);
    if (this->actor.floorHeight > BGCHECK_Y_MIN) {
        Math_StepToF(&this->actor.world.pos.y, this->actor.floorHeight + this->flyHeightMod, 0.5f);
    }
    this->actor.world.pos.y += Math_CosS(this->bobPhase);
    this->bobPhase += 0x826;
    Math_StepToF(&this->flameScaleY, 0.8f, 0.1f);
    Math_StepToF(&this->flameScaleX, 1.0f, 0.1f);
    NvMmBb_CheckForWall(this);
    Math_StepToF(&this->actor.speedXZ, this->maxSpeed, 0.5f);
    Math_ApproachS(&this->actor.shape.rot.y, this->targetYRotation, 5, 0x3E8);
    this->actor.world.rot.y = this->actor.shape.rot.y;
}

static void NvMmBb_SetupFlyIdle(NvMmBb* this) {
    if (this->actionFunc != NvMmBb_FlyIdle) {
        Animation_PlayLoop(&this->skelAnime, ANIM("gBubbleFlyingAnim"));
    }
    if (this->actionFunc == NvMmBb_Attack) {
        this->attackWaitTimer = 40;
    } else {
        this->attackWaitTimer = 0;
    }
    this->timer = (s32)Rand_ZeroFloat(20.0f) + 40;
    this->actor.gravity = 0.0f;
    this->actor.velocity.y = 0.0f;
    this->flyHeightMod = (Math_CosS(this->bobPhase) * 10.0f) + 30.0f;
    this->targetYRotation = Actor_WorldYawTowardPoint(&this->actor, &this->actor.home.pos);
    if ((this->actor.xzDistToPlayer < (this->attackRange + 120.0f)) ||
        (Actor_WorldDistXZToPoint(&this->actor, &this->actor.home.pos) < 300.0f)) {
        this->targetYRotation += (s16)((s32)Rand_Next() >> 0x11);
    }
    this->collider.base.atFlags |= AT_ON;
    this->maxSpeed = Rand_ZeroFloat(1.5f) + 1.0f;
    this->actionFunc = NvMmBb_FlyIdle;
}

/** Circling about its spot. */
static void NvMmBb_FlyIdle(NvMmBb* this, PlayState* play) {
    NvMmBb_UpdateStateForFlying(this);
    if (Animation_OnFrame(&this->skelAnime, 5.0f)) {
        Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_BUBLE_WING);
    } else if (Animation_OnFrame(&this->skelAnime, 0.0f) && (Rand_ZeroOne() < 0.1f)) {
        Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_BUBLE_LAUGH);
    }
    DECR(this->attackWaitTimer);
    this->timer--;
    if ((this->attackWaitTimer == 0) && (this->actor.xzDistToPlayer < this->attackRange) && !NvMmBb_StoneMask()) {
        NvMmBb_SetupAttack(this);
    } else if (this->timer == 0) {
        NvMmBb_SetupFlyIdle(this);
    }
}

static void NvMmBb_SetupAttack(NvMmBb* this) {
    Animation_PlayLoop(&this->skelAnime, ANIM("gBubbleAttackAnim"));
    this->timer = (s32)Rand_ZeroFloat(20.0f) + 60;
    this->flyHeightMod = (Math_CosS(this->bobPhase) * 10.0f) + 30.0f;
    this->targetYRotation = this->actor.yawTowardsPlayer;
    this->maxSpeed = Rand_ZeroFloat(1.5f) + 4.0f;
    NvMmBb_Log(this, "attacks");
    this->actionFunc = NvMmBb_Attack;
}

/** Flying at Link. */
static void NvMmBb_Attack(NvMmBb* this, PlayState* play) {
    this->targetYRotation = this->actor.yawTowardsPlayer;
    NvMmBb_UpdateStateForFlying(this);
    if (Animation_OnFrame(&this->skelAnime, 0.0f) || Animation_OnFrame(&this->skelAnime, 5.0f)) {
        Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_BUBLE_MOUTH);
    } else if (Animation_OnFrame(&this->skelAnime, 2.0f) || Animation_OnFrame(&this->skelAnime, 7.0f)) {
        Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_BUBLE_WING);
    } else if (Animation_OnFrame(&this->skelAnime, 0.0f) && (Rand_ZeroOne() < 0.1f)) {
        Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_BUBLE_LAUGH);
    }
    this->timer--;
    if (((this->attackRange + 120.0f) < this->actor.xzDistToPlayer) || (this->timer == 0) || NvMmBb_StoneMask() ||
        (Actor_WorldDistXZToPoint(&this->actor, &this->actor.home.pos) > 400.0f)) {
        NvMmBb_SetupFlyIdle(this);
    }
}

static void NvMmBb_SetupDown(NvMmBb* this) {
    Animation_PlayLoop(&this->skelAnime, ANIM("gBubbleFlyingAnim"));
    this->collider.base.atFlags |= AT_ON;
    this->timer = 140;
    this->collider.base.acFlags |= AC_ON;
    this->actor.speedXZ = 2.0f;
    this->flameScaleY = 0.0f;
    this->flameScaleX = 0.0f;
    this->actor.gravity = -2.0f;
    Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_BUBLE_DOWN);
    this->actor.world.rot.y = this->actor.shape.rot.y;
    NvMmBb_Log(this, "down");
    this->actionFunc = NvMmBb_Down;
}

/** Flame out, hopping along the ground. */
static void NvMmBb_Down(NvMmBb* this, PlayState* play) {
    SkelAnime_Update(&this->skelAnime);
    NvMmBb_CheckForWall(this);
    if (this->actor.bgCheckFlags & BGCHECKFLAG_GROUND) {
        Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_EYEGOLE_ATTACK);
        if (this->timer == 0) {
            Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_BUBLE_UP);
            NvMmBb_SetupFlyIdle(this);
            return;
        }
        if (this->actor.velocity.y < -14.0f) {
            this->actor.velocity.y *= -0.7f;
        } else {
            this->actor.velocity.y = 10.0f;
        }
        this->actor.bgCheckFlags &= ~BGCHECKFLAG_GROUND;
        Actor_SpawnFloorDustRing(play, &this->actor, &this->actor.world.pos, 7.0f, 2, 2.0f, 0, 0, false);
        Math_ScaledStepToS(&this->actor.shape.rot.y, (s16)(this->actor.yawTowardsPlayer + 0x8000), 0xBB8);
    }
    this->actor.world.rot.y = this->actor.shape.rot.y;
    if (Animation_OnFrame(&this->skelAnime, 5.0f)) {
        Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_BUBLE_WING);
    }
    if (this->timer > 0) {
        this->timer--;
    }
}

static void NvMmBb_SetupDead(NvMmBb* this, PlayState* play) {
    Vec3f* bodyPartVelocity;
    Vec3f posDiff;
    f32 magnitude;
    s32 i;

    NvMmEnemy_KnockbackYawFrom(&this->actor, this->collider.base.ac, &this->collider.elements[0].info);
    this->timer = 15;
    this->actor.shape.rot.x += 0x4E20;
    this->actor.speedXZ = 0.0f;
    SoundSource_PlaySfxAtFixedWorldPos(play, &this->actor.world.pos, 40, NV_MM_SE_EN_BUBLE_DEAD);
    Item_DropCollectibleRandom(play, &this->actor, &this->actor.world.pos, 0x70);
    this->actor.velocity.y = 0.0f;
    this->actor.speedXZ = 0.0f;
    this->bodyPartDrawStatus = BB_BODY_PART_DRAW_STATUS_DEAD;
    this->actor.gravity = -1.5f;
    bodyPartVelocity = &this->bodyPartsVelocity[0];
    for (i = 0; i < BUBBLE_BODYPART_MAX; i++, bodyPartVelocity++) {
        Math_Vec3f_Diff(&this->bodyPartsPos[i], &this->actor.world.pos, &posDiff);
        magnitude = Math3D_Vec3fMagnitude(&posDiff);
        if (magnitude > 1.0f) {
            magnitude = 2.5f / magnitude;
        }
        bodyPartVelocity->x = posDiff.x * magnitude;
        bodyPartVelocity->z = posDiff.z * magnitude;
        bodyPartVelocity->y = Rand_ZeroFloat(3.5f) + 10.0f;
    }
    this->actor.flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED;
    this->actor.flags &= ~ACTOR_FLAG_ATTENTION_ENABLED;
    NvMmBb_Log(this, "dead");
    this->actionFunc = NvMmBb_Dead;
}

/** Its bones flying apart, then gone in smoke. */
static void NvMmBb_Dead(NvMmBb* this, PlayState* play) {
    s32 i;

    this->timer--;
    Math_SmoothStepToS(&this->actor.world.rot.z, 0x4000, 4, 0x1000, 0x400);
    if (this->timer == 0) {
        for (i = 0; i < BUBBLE_BODYPART_MAX; i++) {
            NvMmEnemy_SpawnDeathSmoke(play, &this->bodyPartsPos[i], &sZeroVec, &sZeroVec, 40, 7, 2);
            SoundSource_PlaySfxAtFixedWorldPos(play, &this->bodyPartsPos[i], 11, NV_MM_SE_EN_EXTINCT);
        }
        NvMmBb_SetupWaitForRevive(this);
    } else {
        for (i = 0; i < BUBBLE_BODYPART_MAX; i++) {
            Math_Vec3f_Sum(&this->bodyPartsPos[i], &this->bodyPartsVelocity[i], &this->bodyPartsPos[i]);
            this->bodyPartsVelocity[i].y += this->actor.gravity;
        }
    }
}

static void NvMmBb_SetupDamage(NvMmBb* this) {
    this->collider.base.acFlags &= ~AC_ON;
    Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_BUBLE_DAMAGE);
    NvMmEnemy_KnockbackYawFrom(&this->actor, this->collider.base.ac, &this->collider.elements[0].info);
    if (this->actor.colChkInfo.damageEffect == EN_BB_DMGEFF_ZORA_MAGIC) {
        Actor_SetColorFilter(&this->actor, 0, 255, 0, 40);
        this->drawDmgEffType = NV_MM_DMGEFF_ELECTRIC_SPARKS_LARGE;
        this->drawDmgEffAlpha = 2.0f;
        this->drawDmgEffScale = 0.4f;
    } else if (this->actor.colChkInfo.damageEffect == EN_BB_DMGEFF_STUN) {
        Actor_SetColorFilter(&this->actor, 0, 255, 0, 20);
        this->actor.speedXZ = 0.0f;
    } else if (this->actor.colChkInfo.damageEffect == EN_BB_DMGEFF_HOOKSHOT) {
        this->actor.speedXZ = 0.0f;
    } else {
        Actor_SetColorFilter(&this->actor, 0x4000, 255, 0, 20);
        this->actor.speedXZ = 7.0f;
    }
    this->actor.gravity = -1.0f;
    this->actionFunc = NvMmBb_Damage;
}

static void NvMmBb_Damage(NvMmBb* this, PlayState* play) {
    Math_SmoothStepToF(&this->actor.speedXZ, 0.0f, 1.0f, 0.5f, 0.0f);
    if ((this->actor.bgCheckFlags & BGCHECKFLAG_GROUND) && (this->actor.speedXZ < 0.1f)) {
        NvMmBb_SetupDown(this);
    }
}

static void NvMmBb_SetupFrozen(NvMmBb* this) {
    this->actor.speedXZ = 0.0f;
    if (this->actor.velocity.y > 0.0f) {
        this->actor.velocity.y = 0.0f;
    }
    this->actor.gravity = -2.0f;
    this->actionFunc = NvMmBb_Frozen;
}

static void NvMmBb_Frozen(NvMmBb* this, PlayState* play) {
    DECR(this->timer);
    if (this->timer == 0) {
        NvMmBb_Thaw(this, play);
        if (this->actor.colChkInfo.health == 0) {
            NvMmBb_SetupDead(this, play);
        } else {
            NvMmBb_SetupDown(this);
        }
    }
}

static void NvMmBb_SetupWaitForRevive(NvMmBb* this) {
    this->actor.draw = NULL;
    this->bodyPartDrawStatus = BB_BODY_PART_DRAW_STATUS_ALIVE;
    this->drawDmgEffAlpha = 0.0f;
    Math_Vec3f_Copy(&this->actor.world.pos, &this->actor.home.pos);
    this->actor.shape.rot.x = 0;
    this->actor.world.pos.y += 50.0f;
    this->timer = 200;
    this->actor.speedXZ = 0.0f;
    this->actor.velocity.y = 0.0f;
    this->actor.gravity = 0.0f;
    this->actionFunc = NvMmBb_WaitForRevive;
}

static void NvMmBb_WaitForRevive(NvMmBb* this, PlayState* play) {
    this->timer--;
    if (this->timer == 0) {
        NvMmBb_SetupRevive(this);
    }
}

static void NvMmBb_SetupRevive(NvMmBb* this) {
    Animation_PlayLoop(&this->skelAnime, ANIM("gBubbleAttackAnim"));
    this->actor.draw = NvMmBb_Draw;
    this->actor.scale.x = 0.0f;
    this->actor.scale.y = 0.015f;
    this->actor.scale.z = 0.0f;
    this->flameScaleX = 1.0f;
    this->flameScaleY = 0.8f;
    this->actor.colChkInfo.health = sColChkInfoInit.health;
    NvMmBb_Log(this, "back");
    this->actionFunc = NvMmBb_Revive;
}

/** Back at its spot, spinning out of nothing. */
static void NvMmBb_Revive(NvMmBb* this, PlayState* play) {
    SkelAnime_Update(&this->skelAnime);
    this->actor.shape.rot.y += 0x1F00;
    if (Math_StepToF(&this->actor.scale.x, 0.01f, 0.0005f)) {
        this->actor.flags &= ~ACTOR_FLAG_UPDATE_CULLING_DISABLED;
        this->actor.flags |= ACTOR_FLAG_ATTENTION_ENABLED;
        this->collider.base.acFlags |= AC_ON;
        this->collider.base.atFlags |= AT_ON;
        this->actor.world.rot.y = this->actor.shape.rot.y;
        NvMmBb_SetupFlyIdle(this);
    }
    this->actor.scale.z = this->actor.scale.x;
    this->actor.scale.y = ((0.01f - this->actor.scale.x) * 0.5f) + 0.01f;
}

static void NvMmBb_UpdateDamage(NvMmBb* this, PlayState* play) {
    if (this->collider.base.acFlags & AC_HIT) {
        this->collider.base.acFlags &= ~AC_HIT;
        this->collider.base.atFlags &= ~(AT_HIT | AT_BOUNCED);
        this->collider.base.atFlags &= ~AT_ON;
        if (!NvMmEnemy_TakeDamage(&this->actor, &this->collider.elements[0].info, sDamageTable)) {
            return;
        }
        // frozen: what MM's 0xDB0B3 lets through (not its swords, sticks, nuts, arrows...)
        if ((this->drawDmgEffType != NV_MM_DMGEFF_FROZEN_NO_SFX) ||
            !((0xDB0B3 >> NvMmEnemy_MmDamageType(this->collider.elements[0].info.acHitInfo->toucher.dmgFlags)) & 1)) {
            NvMmEnemy_SetDropFlag(&this->actor, &this->collider.elements[0].info);
            this->flameScaleY = 0.0f;
            this->flameScaleX = 0.0f;
            NvMmBb_Thaw(this, play);
            if (Actor_ApplyDamage(&this->actor) == 0) {
                Enemy_StartFinishingBlow(play, &this->actor);
            }
            if (this->actor.colChkInfo.damageEffect == EN_BB_DMGEFF_ICE_ARROW) {
                NvMmBb_Freeze(this);
                if (this->actor.colChkInfo.health == 0) {
                    this->timer = 3;
                    this->collider.base.acFlags &= ~AC_ON;
                }
                NvMmBb_SetupFrozen(this);
            } else if (this->actor.colChkInfo.health == 0) {
                NvMmBb_SetupDead(this, play);
            } else {
                NvMmBb_SetupDamage(this);
            }
            if (this->actor.colChkInfo.damageEffect == EN_BB_DMGEFF_LIGHT_ARROW) {
                // (MM's En_Clear_Tag light rays aren't here yet)
                this->drawDmgEffAlpha = 4.0f;
                this->drawDmgEffScale = 0.4f;
                this->drawDmgEffType = NV_MM_DMGEFF_LIGHT_ORBS;
            }
        }
    } else if (this->collider.base.atFlags & AT_BOUNCED) {
        // off Link's shield: down
        this->collider.base.atFlags &= ~(AT_HIT | AT_BOUNCED);
        if (this->actionFunc != NvMmBb_Down) {
            this->actor.world.rot.y = this->actor.yawTowardsPlayer + 0x8000;
            this->actor.shape.rot.y = this->actor.world.rot.y;
            NvMmBb_SetupDown(this);
        }
    } else if (this->collider.base.atFlags & AT_HIT) {
        this->collider.base.atFlags &= ~AT_HIT;
        this->actor.world.rot.y = this->actor.yawTowardsPlayer + 0x8000;
        this->actor.shape.rot.y = this->actor.world.rot.y;
        Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_BUBLE_BITE);
        // (MM: a lit bite jinxes Link, gSaveContext.jinxTimer = 1200: not here yet)
        NvMmBb_Log(this, "bites Link");
        if (this->actionFunc == NvMmBb_Attack) {
            NvMmBb_SetupFlyIdle(this);
        }
    }
}

void NvMmBb_Update(Actor* thisx, PlayState* play) {
    NvMmBb* this = (NvMmBb*)thisx;

    NvMmBb_UpdateDamage(this, play);
    this->actionFunc(this, play);
    if ((this->actionFunc != NvMmBb_Dead) && (this->actionFunc != NvMmBb_WaitForRevive)) {
        Actor_MoveXZGravity(thisx);
        Actor_UpdateBgCheckInfo(play, thisx, 30.0f, 25.0f, 40.0f, 1 | 2 | 4);
        this->collider.elements[0].dim.worldSphere.center.x = thisx->world.pos.x;
        this->collider.elements[0].dim.worldSphere.center.y = thisx->world.pos.y + 15.0f;
        this->collider.elements[0].dim.worldSphere.center.z = thisx->world.pos.z;
        this->collider.elements[0].dim.worldSphere.radius = this->flameScaleX * 30.0f;
        this->collider.elements[0].dim.worldSphere.radius = CLAMP_MIN(this->collider.elements[0].dim.worldSphere.radius, 20);
        thisx->focus.pos.x = this->collider.elements[0].dim.worldSphere.center.x;
        thisx->focus.pos.y = this->collider.elements[0].dim.worldSphere.center.y;
        thisx->focus.pos.z = this->collider.elements[0].dim.worldSphere.center.z;
        if (this->collider.base.atFlags & AT_ON) {
            thisx->flags |= ACTOR_FLAG_SFX_FOR_PLAYER_BODY_HIT;
            CollisionCheck_SetAT(play, &play->colChkCtx, &this->collider.base);
        }
        if (this->collider.base.acFlags & AC_ON) {
            CollisionCheck_SetAC(play, &play->colChkCtx, &this->collider.base);
        }
        if (this->collider.base.ocFlags1 & OC1_ON) {
            CollisionCheck_SetOC(play, &play->colChkCtx, &this->collider.base);
        }
        if (this->drawDmgEffAlpha > 0.0f) {
            if (this->drawDmgEffType != NV_MM_DMGEFF_FROZEN_NO_SFX) {
                Math_StepToF(&this->drawDmgEffAlpha, 0.0f, 0.05f);
                this->drawDmgEffScale = (this->drawDmgEffAlpha + 1.0f) * 0.2f;
                this->drawDmgEffScale = CLAMP_MAX(this->drawDmgEffScale, 0.4f);
            } else if (!Math_StepToF(&this->drawDmgEffFrozenSteamScale, 0.4f, 0.01f)) {
                Actor_PlaySfx_Flagged(thisx, NV_MM_SE_EV_ICE_FREEZE - SFX_FLAG);
            }
        }
    }
}

static s32 NvMmBb_OverrideLimbDraw(PlayState* play, s32 limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot,
                                   void* thisx) {
    NvMmBb* this = (NvMmBb*)thisx;

    if (this->bodyPartDrawStatus == BB_BODY_PART_DRAW_STATUS_BROKEN) {
        this->limbDList = *dList;
        *dList = NULL;
    }
    return false;
}

static s8 sLimbToBodyParts[BUBBLE_LIMB_MAX] = {
    BODYPART_NONE,                      // BUBBLE_LIMB_NONE
    BODYPART_NONE,                      // BUBBLE_LIMB_ROOT
    BODYPART_NONE,                      // BUBBLE_LIMB_CRANIUM_ROOT
    BODYPART_NONE,                      // BUBBLE_LIMB_JAW_ROOT
    BUBBLE_BODYPART_JAW,                // BUBBLE_LIMB_JAW
    BODYPART_NONE,                      // BUBBLE_LIMB_LEFT_WING_ROOT
    BODYPART_NONE,                      // BUBBLE_LIMB_LEFT_WING_WRAPPER
    BODYPART_NONE,                      // BUBBLE_LIMB_LEFT_WING_WEBBING_ROOT
    BUBBLE_BODYPART_LEFT_WING_WEBBING,  // BUBBLE_LIMB_LEFT_WING_WEBBING
    BODYPART_NONE,                      // BUBBLE_LIMB_LEFT_WING_BONE
    BODYPART_NONE,                      // BUBBLE_LIMB_RIGHT_WING_ROOT
    BODYPART_NONE,                      // BUBBLE_LIMB_RIGHT_WING_WRAPPER
    BODYPART_NONE,                      // BUBBLE_LIMB_RIGHT_WING_WEBBING_ROOT
    BUBBLE_BODYPART_RIGHT_WING_WEBBING, // BUBBLE_LIMB_RIGHT_WING_WEBBING
    BODYPART_NONE,                      // BUBBLE_LIMB_RIGHT_WING_BONE
    BUBBLE_BODYPART_CRANIUM,            // BUBBLE_LIMB_CRANIUM
};

// the effects' body part: off the cranium
static Vec3f sEffectsBodyPartOffset = { 1000.0f, -700.0f, 0.0f };

static void NvMmBb_PostLimbDraw(PlayState* play, s32 limbIndex, Gfx** dList, Vec3s* rot, void* thisx) {
    NvMmBb* this = (NvMmBb*)thisx;
    MtxF* currentMatrixState;
    Vec3f v;

    if (this->bodyPartDrawStatus == BB_BODY_PART_DRAW_STATUS_ALIVE) {
        if (sLimbToBodyParts[limbIndex] != BODYPART_NONE) {
            if (sLimbToBodyParts[limbIndex] == BUBBLE_BODYPART_JAW) {
                v = (Vec3f){ 1000.0f, 0.0f, 0.0f };
                Matrix_MultVec3f(&v, &this->bodyPartsPos[BUBBLE_BODYPART_JAW]);
            } else if (sLimbToBodyParts[limbIndex] == BUBBLE_BODYPART_CRANIUM) {
                v = (Vec3f){ -1000.0f, 0.0f, 0.0f };
                Matrix_MultVec3f(&v, &this->bodyPartsPos[BUBBLE_BODYPART_CRANIUM]);
                Matrix_MultVec3f(&sEffectsBodyPartOffset, &this->bodyPartsPos[BUBBLE_BODYPART_EFFECTS]);
            } else {
                Matrix_MultVec3f(&sZeroVec, &this->bodyPartsPos[sLimbToBodyParts[limbIndex]]);
            }
        }
    } else if (this->bodyPartDrawStatus > BB_BODY_PART_DRAW_STATUS_ALIVE) {
        if (sLimbToBodyParts[limbIndex] != BODYPART_NONE) {
            Matrix_MultVec3f(&sZeroVec, &this->bodyPartsPos[sLimbToBodyParts[limbIndex]]);
        }
        if (limbIndex == BUBBLE_LIMB_CRANIUM) {
            this->bodyPartDrawStatus = BB_BODY_PART_DRAW_STATUS_BROKEN;
        }
    } else {
        // broken apart: each piece drawn where it flew
        if ((sLimbToBodyParts[limbIndex] != BODYPART_NONE) && (this->limbDList != NULL)) {
            OPEN_DISPS(play->state.gfxCtx);
            currentMatrixState = Matrix_GetCurrent();
            currentMatrixState->mf[3][0] = this->bodyPartsPos[sLimbToBodyParts[limbIndex]].x;
            currentMatrixState->mf[3][1] = this->bodyPartsPos[sLimbToBodyParts[limbIndex]].y;
            currentMatrixState->mf[3][2] = this->bodyPartsPos[sLimbToBodyParts[limbIndex]].z;
            Matrix_RotateZ(BINANG_TO_RAD(this->actor.world.rot.z), MTXMODE_APPLY);
            gSPMatrix(POLY_OPA_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
            gSPDisplayList(POLY_OPA_DISP++, this->limbDList);
            CLOSE_DISPS(play->state.gfxCtx);
        }
    }
}

void NvMmBb_Draw(Actor* thisx, PlayState* play) {
    NvMmBb* this = (NvMmBb*)thisx;
    MtxF* currentMatrixState;

    OPEN_DISPS(play->state.gfxCtx);
    Gfx_SetupDL_25Opa(play->state.gfxCtx);
    SkelAnime_DrawOpa(play, this->skelAnime.skeleton, this->skelAnime.jointTable, NvMmBb_OverrideLimbDraw,
                      NvMmBb_PostLimbDraw, &this->actor);
    if (this->flameScaleX > 0.0f) {
        // MM's blue flame: gameplay_keep's fire facing the camera, its texture scrolled on segment 8
        currentMatrixState = Matrix_GetCurrent();
        Gfx_SetupDL_25Xlu(play->state.gfxCtx);
        Matrix_RotateY(
            BINANG_TO_RAD((s16)((Camera_GetCamDirYaw(GET_ACTIVE_CAM(play)) - this->actor.shape.rot.y) + 0x8000)),
            MTXMODE_APPLY);
        Matrix_Scale(this->flameScaleX, this->flameScaleY, 1.0f, MTXMODE_APPLY);
        gDPSetPrimColor(POLY_XLU_DISP++, 0x80, 0x80, 255, 255, 255, 255);
        gDPSetEnvColor(POLY_XLU_DISP++, 0, 0, 255, 0);
        gSPSegment(POLY_XLU_DISP++, 0x08,
                   Gfx_TwoTexScroll(play->state.gfxCtx, 0, 0, 0, 32, 64, 1, 0, (play->gameplayFrames * -20) & 0x1FF,
                                    32, 128));
        currentMatrixState->mf[3][1] -= 47.0f * this->flameScaleY;
        gSPMatrix(POLY_XLU_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
        gSPDisplayList(POLY_XLU_DISP++, (Gfx*)KEEP("gEffFire1DL"));
    }
    NvMmEnemy_DrawDamageEffects(play, thisx, this->bodyPartsPos, BUBBLE_BODYPART_MAX, this->drawDmgEffScale,
                                this->drawDmgEffFrozenSteamScale, this->drawDmgEffAlpha, this->drawDmgEffType);
    CLOSE_DISPS(play->state.gfxCtx);
}
