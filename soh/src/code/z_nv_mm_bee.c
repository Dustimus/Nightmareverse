/*
 * Nightmareverse: MM's Giant Bees (En_Bee, MM id 0x204), ported closely (mm/README.md "The grottos"):
 * the bees a beehive lets out (z_nv_mm_comb.c). MM's model (object_bee). Each flies loops about two
 * points near where it came out; one that is angry (params 1, from a fallen hive; MM's
 * BEE_BEHAVIOR_ATTACK) swarms Link after 20 to 50 frames, keeping about him, and stings (half a
 * heart). Any hit kills it. Bees made during a cutscene wait it out (MM moves them out of the enemy
 * category until it ends).
 *
 * Adapted from MM: the bumper's damage mask is MM's, read from OoT's weapons (NvMmEnemy_OotDmgFlags);
 * OoT's movement and ground-check calls; MM's sounds (nv_mm_sfx.h). Tatl's hint isn't kept.
 */
#include "global.h"
#include "nv_mm_sfx.h"
#include "nv_mm_enemy.h"
#include "z_nv_mm_csmgr.h"

#define BEE(name) ("__OTR__mm/objects/object_bee/" name)
#define ANIM_FLYING ((AnimationHeader*)BEE("gBeeFlyingAnim"))

#define BEE_LIMB_MAX 10
#define BEE_BEHAVIOR_IDLE 0

struct NvMmBee;
typedef void (*NvMmBeeFunc)(struct NvMmBee*, PlayState*);

typedef struct NvMmBee {
    Actor actor;
    SkelAnime skelAnime;
    Vec3s jointTable[BEE_LIMB_MAX];
    Vec3s morphTable[BEE_LIMB_MAX];
    NvMmBeeFunc actionFunc;
    s16 attackDelayTimer;
    s16 sfxHitTimer;
    s16 isHostile; // set and not used (as in MM)
    s32 targetYaw;
    s32 flightHoverOffset;
    s32 posIndex;
    s32 instanceId;
    Vec3f targetPos[2];
    ColliderCylinder collider;
} NvMmBee;

const size_t gNvMmBeeSize = sizeof(NvMmBee);

static s32 sNumLoadedBees = 0;
static Vec3f sZeroVec = { 0.0f, 0.0f, 0.0f };

static void NvMmBee_SetupFlyIdle(NvMmBee* this);
static void NvMmBee_FlyIdle(NvMmBee* this, PlayState* play);
static void NvMmBee_SetupAttack(NvMmBee* this);
static void NvMmBee_Attack(NvMmBee* this, PlayState* play);

static ColliderCylinderInit sCylinderInit = {
    { COLTYPE_NONE, AT_ON | AT_TYPE_ENEMY, AC_ON | AC_HARD | AC_TYPE_PLAYER, OC1_ON, OC2_TYPE_1, COLSHAPE_CYLINDER },
    { ELEMTYPE_UNK0, { 0xF7CFFFFF, 0x08, 0x02 }, { 0xF7CFFFFF, 0x00, 0x00 }, TOUCH_ON | TOUCH_SFX_NORMAL, BUMP_ON,
      OCELEM_ON },
    { 6, 13, -4, { 0, 0, 0 } },
};

void NvMmBee_Init(Actor* thisx, PlayState* play) {
    NvMmBee* this = (NvMmBee*)thisx;
    ColliderCylinderInit init = sCylinderInit;

    this->actor.colChkInfo.mass = 10;
    ActorShape_Init(&this->actor.shape, 0.0f, ActorShadow_DrawCircle, 19.0f);
    SkelAnime_Init(play, &this->skelAnime, (SkeletonHeader*)BEE("gBeeSkel"), ANIM_FLYING, this->jointTable,
                   this->morphTable, BEE_LIMB_MAX);
    this->actor.colChkInfo.health = 1;
    this->actor.colChkInfo.damageTable = &gNvMmNoDamageTable;
    this->actor.targetMode = 6;
    init.info.bumper.dmgFlags = NvMmEnemy_OotDmgFlags(init.info.bumper.dmgFlags);
    Collider_InitCylinder(play, &this->collider);
    Collider_SetCylinder(play, &this->collider, &this->actor, &init);
    this->instanceId = sNumLoadedBees;
    sNumLoadedBees++;
    this->actor.shape.shadowScale = 12.0f;

    if (NvMmCsMgr_GetCurrentCsId() != NV_MM_CS_ID_NONE) {
        Actor_ChangeCategory(play, &play->actorCtx, &this->actor, ACTORCAT_ITEMACTION);
    }
    NvMmBee_SetupFlyIdle(this);
}

void NvMmBee_Destroy(Actor* thisx, PlayState* play) {
    NvMmBee* this = (NvMmBee*)thisx;

    Collider_DestroyCylinder(play, &this->collider);
}

static void NvMmBee_SetupFlyIdle(NvMmBee* this) {
    Vec3f pos;
    s16 yawOffset;

    Animation_Change(&this->skelAnime, ANIM_FLYING, 1.0f, 0.0f, Animation_GetLastFrame(ANIM_FLYING), ANIMMODE_LOOP,
                     -10.0f);
    Math_Vec3f_Copy(&pos, &this->actor.home.pos);
    yawOffset = (this->instanceId * 0x700) + 0x2000;
    pos.x += Math_SinS(yawOffset) * 50.0f;
    pos.y = Rand_ZeroFloat(50.0f) + (this->actor.floorHeight + 30.0f);
    pos.z += Math_CosS(yawOffset) * 50.0f;
    Math_Vec3f_Copy(&this->targetPos[0], &pos);

    Math_Vec3f_Copy(&pos, &this->actor.home.pos);
    pos.x += Math_SinS(yawOffset - 0x4000) * 50.0f;
    pos.y = Rand_ZeroFloat(50.0f) + (this->actor.floorHeight + 30.0f);
    pos.z += Math_CosS(yawOffset - 0x4000) * 50.0f;
    Math_Vec3f_Copy(&this->targetPos[1], &pos);

    this->attackDelayTimer = Rand_S16Offset(20, 30);
    this->isHostile = false;
    this->actionFunc = NvMmBee_FlyIdle;
}

static void NvMmBee_FlyIdle(NvMmBee* this, PlayState* play) {
    Vec3f nextPos;

    if ((this->actor.category != ACTORCAT_ENEMY) && (NvMmCsMgr_GetCurrentCsId() == NV_MM_CS_ID_NONE)) {
        Actor_ChangeCategory(play, &play->actorCtx, &this->actor, ACTORCAT_ENEMY);
    }

    Math_Vec3f_Copy(&nextPos, &this->targetPos[this->posIndex]);
    nextPos.x += Math_SinS(this->targetYaw) * 30.0f;
    nextPos.z += Math_CosS(this->targetYaw) * 30.0f;

    if ((this->instanceId % 2) == 0) {
        this->targetYaw += (s16)((s32)Rand_CenteredFloat(1000.0f) + 4000);
    } else {
        this->targetYaw -= (s16)((s32)Rand_CenteredFloat(1000.0f) + 4000);
    }

    this->flightHoverOffset += 1000;
    this->actor.velocity.y = Math_SinS(this->flightHoverOffset);

    if (this->targetYaw > 0x10000) {
        this->targetYaw = 0;
        this->posIndex++;
        this->posIndex &= 1;
    }

    Math_SmoothStepToS(&this->actor.world.rot.y, Math_Vec3f_Yaw(&this->actor.world.pos, &nextPos), 1, 0x7D0, 0);
    Math_ApproachF(&this->actor.speedXZ, 3.0f, 0.3f, 1.0f);

    if ((this->attackDelayTimer == 0) && (this->actor.params != BEE_BEHAVIOR_IDLE)) {
        NvMmBee_SetupAttack(this);
    }
}

static void NvMmBee_SetupAttack(NvMmBee* this) {
    Animation_Change(&this->skelAnime, ANIM_FLYING, 1.0f, 0.0f, Animation_GetLastFrame(ANIM_FLYING), ANIMMODE_LOOP,
                     -10.0f);
    this->isHostile = true;
    this->actionFunc = NvMmBee_Attack;
}

static void NvMmBee_Attack(NvMmBee* this, PlayState* play) {
    Player* player = GET_PLAYER(play);
    Vec3f nextPos;
    f32 rand;
    f32 yawOffset;
    s32 i;

    Math_Vec3f_Copy(&nextPos, &player->actor.world.pos);
    yawOffset = (this->instanceId * 0x700) + 0x2000;

    for (i = 0; i < 2; i++) {
        rand = Rand_CenteredFloat(20.0f);
        nextPos.x += Math_SinS((f32)this->actor.yawTowardsPlayer + this->targetYaw + yawOffset) * (rand + 30.0f);
        nextPos.y = (Math_SinS(this->flightHoverOffset) * 10.0f) + (player->actor.floorHeight + 40.0f);
        rand = Rand_CenteredFloat(20.0f);
        nextPos.z += Math_CosS((f32)this->actor.yawTowardsPlayer + this->targetYaw + yawOffset) * (rand + 30.0f);
        Math_Vec3f_Copy(&this->targetPos[i], &nextPos);
        yawOffset -= 0x4000;
    }

    Math_Vec3f_Copy(&nextPos, &this->targetPos[this->posIndex]);

    if ((this->instanceId % 2) == 0) {
        this->targetYaw += (this->instanceId * 0x700) + (s32)Rand_CenteredFloat((this->instanceId * 0x700) * 0.5f);
    } else {
        this->targetYaw -= (this->instanceId * 0x700) + (s32)Rand_CenteredFloat((this->instanceId * 0x700) * 0.5f);
    }

    this->flightHoverOffset += (s32)Rand_CenteredFloat(500.0f) + 1000;

    if (this->targetYaw > 0x10000) {
        this->targetYaw = 0;
        this->posIndex++;
        this->posIndex &= 1;
    }

    Math_SmoothStepToS(&this->actor.world.rot.y, Math_Vec3f_Yaw(&this->actor.world.pos, &nextPos), 1, 0x1388, 0);
    Math_ApproachF(&this->actor.world.pos.y, nextPos.y, 0.3f, 3.0f);
    Math_ApproachF(&this->actor.speedXZ, 5.0f, 0.3f, 1.0f);
}

static void NvMmBee_UpdateDamage(NvMmBee* this, PlayState* play) {
    if ((this->sfxHitTimer == 0) && (this->collider.base.atFlags & AT_HIT)) {
        Audio_StopSfxByPosAndId(&this->actor.projectedPos, NV_MM_SE_EN_BEE_FLY - SFX_FLAG);
        this->sfxHitTimer = 5;
    }

    if (this->collider.base.acFlags & AC_HIT) {
        Enemy_StartFinishingBlow(play, &this->actor);
        this->actor.speedXZ = 0.0f;
        SoundSource_PlaySfxAtFixedWorldPos(play, &this->actor.world.pos, 10, NV_MM_SE_EN_CUTBODY);
        this->actor.colChkInfo.health = 0;
        SoundSource_PlaySfxAtFixedWorldPos(play, &this->actor.world.pos, 50, NV_MM_SE_EN_EXTINCT);
        NvMmEnemy_SpawnDeathSmoke(play, &this->actor.world.pos, &sZeroVec, &sZeroVec, 100, 0, 2);
        Actor_Kill(&this->actor);
    }
}

void NvMmBee_Update(Actor* thisx, PlayState* play) {
    NvMmBee* this = (NvMmBee*)thisx;

    SkelAnime_Update(&this->skelAnime);

    if (this->actor.category == ACTORCAT_ENEMY) {
        if (this->attackDelayTimer != 0) {
            this->attackDelayTimer--;
        }
        if (this->sfxHitTimer != 0) {
            this->sfxHitTimer--;
        }
    }

    Actor_PlaySfx_Flagged(&this->actor, NV_MM_SE_EN_BEE_FLY - SFX_FLAG);
    NvMmBee_UpdateDamage(this, play);
    if (this->actor.update == NULL) {
        return;
    }
    this->actor.shape.rot = this->actor.world.rot;
    Actor_SetFocus(&this->actor, 0.0f);
    Actor_SetScale(&this->actor, 0.01f);

    this->actionFunc(this, play);

    Actor_MoveXZGravity(&this->actor);
    Actor_UpdateBgCheckInfo(play, &this->actor, 10.0f, 40.0f, 40.0f, 1 | 4 | 8 | 0x10);

    Collider_UpdateCylinder(&this->actor, &this->collider);
    CollisionCheck_SetOC(play, &play->colChkCtx, &this->collider.base);
    CollisionCheck_SetAC(play, &play->colChkCtx, &this->collider.base);
    CollisionCheck_SetAT(play, &play->colChkCtx, &this->collider.base);
}

void NvMmBee_Draw(Actor* thisx, PlayState* play) {
    NvMmBee* this = (NvMmBee*)thisx;

    Gfx_SetupDL_25Opa(play->state.gfxCtx);
    Gfx_SetupDL_25Xlu(play->state.gfxCtx);
    SkelAnime_DrawOpa(play, this->skelAnime.skeleton, this->skelAnime.jointTable, NULL, NULL, &this->actor);
}
