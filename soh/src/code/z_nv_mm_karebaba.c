/*
 * Nightmareverse: MM's Wilted Deku Babas and Mini Babas (En_Karebaba, MM id 0x066), ported closely
 * (mm/README.md "The grottos"). MM's model (object_dekubaba). Hidden in its leaves until Link is near (within
 * 200, about his height), it comes up chomping; params 1 (a Wilted Deku Baba, OoT's own sort) up on its stem,
 * spinning its head about every so often, cut down by any hit: it falls, and its stem lies as a Deku Stick to
 * pick up; params 2 (a Mini Baba) chomps low and shrinks away when hit, leaving Deku Nuts; params 0 grows
 * from nothing first and goes the same way. Link gone (past 240), it sinks back. Dead, it grows back after a
 * while.
 *
 * Adapted from MM: hits MM's way (its table: a hit that does nothing in MM's collision does nothing here,
 * NvMmEnemy_TakeDamage); MM's draw effects and ice (nv_mm_enemy.h); OoT's fog (func_80026400 /
 * func_80026608 for MM's func_800AE2A0 / func_800AE5A0, as OoT's own En_Karebaba), dust (func_800286CC for
 * MM's func_800B1210) and floor shadow (func_80038A28 for MM's func_800C0094); MM's Matrix_MultZero as a
 * zero vector through the matrix. Not yet (mm/BACKLOG.md): the light arrow's rays (En_Clear_Tag), Tatl's hint.
 */
#include "global.h"
#include "nv_mm_sfx.h"
#include "nv_mm_enemy.h"
#include "objects/gameplay_keep/gameplay_keep.h"
#include "overlays/effects/ovl_Effect_Ss_Hahen/z_eff_ss_hahen.h"

#define DB(name) ("__OTR__mm/objects/object_dekubaba/" name)
#define ANIM_FAST_CHOMP ((AnimationHeader*)DB("gDekuBabaFastChompAnim"))

#define ENKAREBABA_0 0
#define ENKAREBABA_1 1
#define KAREBABA_MINI 2

#define DEKUBABA_LIMB_MAX 8

enum { KAREBABA_BODYPART_0, KAREBABA_BODYPART_1, KAREBABA_BODYPART_2, KAREBABA_BODYPART_3, KAREBABA_BODYPART_MAX };

enum { KAREBABA_DMGEFF_NONE, KAREBABA_DMGEFF_FIRE = 2, KAREBABA_DMGEFF_ICE, KAREBABA_DMGEFF_LIGHT, KAREBABA_DMGEFF_ELECTRIC };

#define BGCHECKFLAG_GROUND_TOUCH 2
#define BGCHECKFLAG_WALL 8

struct NvMmKarebaba;
typedef void (*NvMmKarebabaFunc)(struct NvMmKarebaba*, PlayState*);

typedef struct NvMmKarebaba {
    Actor actor;
    SkelAnime skelAnime;
    NvMmKarebabaFunc actionFunc;
    Vec3s jointTable[DEKUBABA_LIMB_MAX];
    Vec3s morphTable[DEKUBABA_LIMB_MAX];
    u8 drawDmgEffType;
    s16 timer;
    f32 drawDmgEffAlpha;
    f32 drawDmgEffScale;
    f32 drawDmgEffFrozenSteamScale;
    Vec3f bodyPartsPos[KAREBABA_BODYPART_MAX];
    CollisionPoly* boundFloor;
    ColliderCylinder attackCollider;
    ColliderCylinder hurtCollider;
} NvMmKarebaba;

const size_t gNvMmKarebabaSize = sizeof(NvMmKarebaba);

static void NvMmKarebaba_Grow(NvMmKarebaba* this, PlayState* play);
static void NvMmKarebaba_SetupIdle(NvMmKarebaba* this);
static void NvMmKarebaba_Idle(NvMmKarebaba* this, PlayState* play);
static void NvMmKarebaba_SetupAwaken(NvMmKarebaba* this);
static void NvMmKarebaba_Awaken(NvMmKarebaba* this, PlayState* play);
static void NvMmKarebaba_SetupUpright(NvMmKarebaba* this);
static void NvMmKarebaba_Upright(NvMmKarebaba* this, PlayState* play);
static void NvMmKarebaba_SetupSpin(NvMmKarebaba* this);
static void NvMmKarebaba_Spin(NvMmKarebaba* this, PlayState* play);
static void NvMmKarebaba_SetupDying(NvMmKarebaba* this);
static void NvMmKarebaba_Dying(NvMmKarebaba* this, PlayState* play);
static void NvMmKarebaba_SetupShrinkDie(NvMmKarebaba* this);
static void NvMmKarebaba_ShrinkDie(NvMmKarebaba* this, PlayState* play);
static void NvMmKarebaba_SetupDeadItemDrop(NvMmKarebaba* this, PlayState* play);
static void NvMmKarebaba_DeadItemDrop(NvMmKarebaba* this, PlayState* play);
static void NvMmKarebaba_SetupRetract(NvMmKarebaba* this);
static void NvMmKarebaba_Retract(NvMmKarebaba* this, PlayState* play);
static void NvMmKarebaba_SetupDead(NvMmKarebaba* this);
static void NvMmKarebaba_Dead(NvMmKarebaba* this, PlayState* play);
static void NvMmKarebaba_Regrow(NvMmKarebaba* this, PlayState* play);

static Vec3f sZeroVec = { 0.0f, 0.0f, 0.0f };

static ColliderCylinderInit sHurtCylinderInit = {
    { COLTYPE_HARD, AT_NONE, AC_ON | AC_TYPE_PLAYER, OC1_NONE, OC2_TYPE_1, COLSHAPE_CYLINDER },
    { ELEMTYPE_UNK0, { 0x00000000, 0x00, 0x00 }, { 0xF7CFFFFF, 0x00, 0x00 }, TOUCH_NONE | TOUCH_SFX_NORMAL, BUMP_ON,
      OCELEM_NONE },
    { 7, 25, 0, { 0, 0, 0 } },
};

static ColliderCylinderInit sAttackCylinderInit = {
    { COLTYPE_HARD, AT_ON | AT_TYPE_ENEMY, AC_NONE, OC1_ON | OC1_TYPE_ALL, OC2_TYPE_1, COLSHAPE_CYLINDER },
    { ELEMTYPE_UNK0, { 0xF7CFFFFF, 0x00, 0x04 }, { 0x00000000, 0x00, 0x00 }, TOUCH_ON | TOUCH_SFX_WOOD, BUMP_NONE,
      OCELEM_ON },
    { 4, 25, 0, { 0, 0, 0 } },
};

static const u8 sDamageTable[32] = {
    NV_MM_DMG_ENTRY(0, 0), NV_MM_DMG_ENTRY(3, 0), NV_MM_DMG_ENTRY(1, 0), NV_MM_DMG_ENTRY(1, 0),
    NV_MM_DMG_ENTRY(1, 0), NV_MM_DMG_ENTRY(1, 0), NV_MM_DMG_ENTRY(0, 0), NV_MM_DMG_ENTRY(1, 0),
    NV_MM_DMG_ENTRY(2, 0), NV_MM_DMG_ENTRY(1, 0), NV_MM_DMG_ENTRY(1, 0), NV_MM_DMG_ENTRY(1, KAREBABA_DMGEFF_FIRE),
    NV_MM_DMG_ENTRY(2, KAREBABA_DMGEFF_ICE), NV_MM_DMG_ENTRY(2, KAREBABA_DMGEFF_LIGHT), NV_MM_DMG_ENTRY(1, 0),
    NV_MM_DMG_ENTRY(1, 0), NV_MM_DMG_ENTRY(1, 0), NV_MM_DMG_ENTRY(2, 0), NV_MM_DMG_ENTRY(0, 0),
    NV_MM_DMG_ENTRY(1, KAREBABA_DMGEFF_ELECTRIC), NV_MM_DMG_ENTRY(0, 0), NV_MM_DMG_ENTRY(0, 0), NV_MM_DMG_ENTRY(1, 0),
    NV_MM_DMG_ENTRY(1, 0), NV_MM_DMG_ENTRY(1, 0), NV_MM_DMG_ENTRY(0, 0), NV_MM_DMG_ENTRY(0, 0),
    NV_MM_DMG_ENTRY(0, 0), NV_MM_DMG_ENTRY(0, 0), NV_MM_DMG_ENTRY(0, 0), NV_MM_DMG_ENTRY(0, 0),
    NV_MM_DMG_ENTRY(1, 0),
};

static InitChainEntry sInitChain[] = {
    ICHAIN_F32(targetArrowOffset, 2500, ICHAIN_CONTINUE),
    ICHAIN_U8(targetMode, 1, ICHAIN_STOP),
};

static void NvMmKarebaba_LoadMtx(PlayState* play, Gfx** disp) {
    gSPMatrix((*disp)++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
}

/** An AC hit on it, as MM's collision lets one through (its table refusing: none). */
static s32 NvMmKarebaba_Hit(NvMmKarebaba* this) {
    if (!(this->hurtCollider.base.acFlags & AC_HIT)) {
        return false;
    }
    this->hurtCollider.base.acFlags &= ~AC_HIT;
    return NvMmEnemy_TakeDamage(&this->actor, &this->hurtCollider.info, sDamageTable);
}

static void NvMmKarebaba_SpawnIceEffects(NvMmKarebaba* this, PlayState* play) {
    if (this->drawDmgEffType == NV_MM_DMGEFF_FROZEN_NO_SFX) {
        this->drawDmgEffType = NV_MM_DMGEFF_FIRE;
        this->drawDmgEffAlpha = 0.0f;
        NvMmEnemy_SpawnIceEffects(play, &this->actor, this->bodyPartsPos,
                                  (this->actor.params == KAREBABA_MINI) ? 1 : KAREBABA_BODYPART_MAX, 4, 0.3f, 0.2f);
    }
}

static void NvMmKarebaba_SetDamageEffects(NvMmKarebaba* this, PlayState* play) {
    if (this->actor.colChkInfo.damageEffect == KAREBABA_DMGEFF_FIRE) {
        this->drawDmgEffType = NV_MM_DMGEFF_FIRE;
        this->drawDmgEffScale = 0.75f;
        this->drawDmgEffAlpha = 3.0f;
    } else if (this->actor.colChkInfo.damageEffect == KAREBABA_DMGEFF_LIGHT) {
        this->drawDmgEffScale = 0.75f;
        this->drawDmgEffType = NV_MM_DMGEFF_LIGHT_ORBS;
        this->drawDmgEffAlpha = 3.0f;
        // MM: the light arrow's small rays (En_Clear_Tag) at the hit. Not yet.
    } else if (this->actor.colChkInfo.damageEffect == KAREBABA_DMGEFF_ICE) {
        this->drawDmgEffType = NV_MM_DMGEFF_FROZEN_NO_SFX;
        this->drawDmgEffScale = 0.75f;
        this->drawDmgEffAlpha = 1.0f;
        this->drawDmgEffFrozenSteamScale = 1.125f;
    } else if (this->actor.colChkInfo.damageEffect == KAREBABA_DMGEFF_ELECTRIC) {
        this->drawDmgEffType = NV_MM_DMGEFF_ELECTRIC_SPARKS_MEDIUM;
        this->drawDmgEffScale = 0.75f;
        this->drawDmgEffAlpha = 3.0f;
    }
}

static void NvMmKarebaba_ResetColliders(NvMmKarebaba* this) {
    this->hurtCollider.dim.radius = 7;
    this->hurtCollider.dim.height = 25;
    this->hurtCollider.base.colType = COLTYPE_HARD;
    this->hurtCollider.base.acFlags |= AC_HARD;
    this->attackCollider.dim.height = 25;
}

static void NvMmKarebaba_SetupGrow(NvMmKarebaba* this) {
    Actor_SetScale(&this->actor, 0.0f);
    this->actor.shape.rot.x = -0x4000;
    this->timer = 0;
    this->actor.world.pos.y = this->actor.home.pos.y + 14.0f;
    this->actionFunc = NvMmKarebaba_Grow;
}

static void NvMmKarebaba_Grow(NvMmKarebaba* this, PlayState* play) {
    f32 scale;

    this->timer++;
    scale = this->timer * 0.05f;
    Actor_SetScale(&this->actor, 0.005f * scale);
    this->actor.world.pos.y = this->actor.home.pos.y + (14.0f * scale);
    if (this->timer == 20) {
        NvMmKarebaba_SetupIdle(this);
    }
}

static void NvMmKarebaba_SetupIdle(NvMmKarebaba* this) {
    Actor_SetScale(&this->actor, 0.005f);
    this->actor.shape.rot.x = -0x4000;
    this->actor.world.pos.y = this->actor.home.pos.y + 14.0f;
    this->actionFunc = NvMmKarebaba_Idle;
}

static void NvMmKarebaba_Idle(NvMmKarebaba* this, PlayState* play) {
    if ((this->actor.xzDistToPlayer < 200.0f) && (fabsf(this->actor.yDistToPlayer) < 30.0f)) {
        NvMmKarebaba_SetupAwaken(this);
    }
}

static void NvMmKarebaba_SetupAwaken(NvMmKarebaba* this) {
    Animation_Change(&this->skelAnime, ANIM_FAST_CHOMP, 4.0f, 0.0f, Animation_GetLastFrame(ANIM_FAST_CHOMP),
                     ANIMMODE_LOOP, -3.0f);
    Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_DEKU_WAKEUP);
    this->actionFunc = NvMmKarebaba_Awaken;
}

static void NvMmKarebaba_Awaken(NvMmKarebaba* this, PlayState* play) {
    SkelAnime_Update(&this->skelAnime);
    if (Math_StepToF(&this->actor.scale.x, 0.01f, 0.0005f) && (this->actor.params == KAREBABA_MINI)) {
        NvMmKarebaba_SetupUpright(this);
    }
    this->actor.scale.y = this->actor.scale.z = this->actor.scale.x;
    if ((this->actor.params == ENKAREBABA_1) &&
        Math_StepToF(&this->actor.world.pos.y, this->actor.home.pos.y + 60.0f, 5.0f)) {
        NvMmKarebaba_SetupUpright(this);
    }
    this->actor.shape.rot.y += 0x10000 / 10;
    EffectSsHahen_SpawnBurst(play, &this->actor.home.pos, 3.0f, 0, 12, 5, 1, HAHEN_OBJECT_DEFAULT, 10, NULL);
}

static void NvMmKarebaba_SetupUpright(NvMmKarebaba* this) {
    if (this->actionFunc != NvMmKarebaba_Spin) {
        Actor_SetScale(&this->actor, 0.01f);
        this->hurtCollider.base.colType = COLTYPE_HIT6;
        this->hurtCollider.base.acFlags &= ~AC_HARD;
        this->hurtCollider.dim.radius = 15;
        if (this->actor.params == ENKAREBABA_1) {
            this->hurtCollider.dim.height = 80;
            this->attackCollider.dim.height = 80;
        } else {
            this->hurtCollider.dim.height = 35;
            this->attackCollider.dim.height = 35;
        }
    }
    this->timer = 40;
    this->actionFunc = NvMmKarebaba_Upright;
}

static void NvMmKarebaba_Upright(NvMmKarebaba* this, PlayState* play) {
    Player* player = GET_PLAYER(play);

    SkelAnime_Update(&this->skelAnime);
    if (this->timer != 0) {
        this->timer--;
    }
    if (Animation_OnFrame(&this->skelAnime, 0.0f) || Animation_OnFrame(&this->skelAnime, 12.0f)) {
        Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_MIZUBABA1_MOUTH);
    }
    if (NvMmKarebaba_Hit(this)) {
        NvMmKarebaba_SetDamageEffects(this, play);
        if (this->actor.params == ENKAREBABA_1) {
            NvMmKarebaba_SetupDying(this);
        } else {
            NvMmKarebaba_SetupShrinkDie(this);
        }
        Enemy_StartFinishingBlow(play, &this->actor);
    } else if (Math_Vec3f_DistXZ(&this->actor.home.pos, &player->actor.world.pos) > 240.0f) {
        NvMmKarebaba_SetupRetract(this);
    } else if ((this->timer == 0) && (this->actor.params == ENKAREBABA_1)) {
        NvMmKarebaba_SetupSpin(this);
    }
}

static void NvMmKarebaba_SetupSpin(NvMmKarebaba* this) {
    this->timer = 40;
    this->actionFunc = NvMmKarebaba_Spin;
}

static void NvMmKarebaba_Spin(NvMmKarebaba* this, PlayState* play) {
    s32 temp;
    f32 headDistHorizontal;

    if (this->timer != 0) {
        this->timer--;
    }
    SkelAnime_Update(&this->skelAnime);
    if (Animation_OnFrame(&this->skelAnime, 0.0f) || Animation_OnFrame(&this->skelAnime, 12.0f)) {
        Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_MIZUBABA1_MOUTH);
    }
    temp = 20 - this->timer;
    temp = 20 - ABS(temp);
    if (temp > 10) {
        temp = 10;
    }
    this->attackCollider.dim.radius = sAttackCylinderInit.dim.radius + (temp * 2);
    this->actor.shape.rot.x = 0xC000 - temp * 0x100;
    this->actor.shape.rot.y += temp * 0x2C0;
    this->actor.world.pos.y = (Math_SinS(this->actor.shape.rot.x) * -60.0f) + this->actor.home.pos.y;
    headDistHorizontal = Math_CosS(this->actor.shape.rot.x) * 60.0f;
    this->actor.world.pos.x = (Math_SinS(this->actor.shape.rot.y) * headDistHorizontal) + this->actor.home.pos.x;
    this->actor.world.pos.z = (Math_CosS(this->actor.shape.rot.y) * headDistHorizontal) + this->actor.home.pos.z;

    if (NvMmKarebaba_Hit(this)) {
        NvMmKarebaba_SetDamageEffects(this, play);
        NvMmKarebaba_SetupDying(this);
        Enemy_StartFinishingBlow(play, &this->actor);
    } else if (this->timer == 0) {
        NvMmKarebaba_SetupUpright(this);
    }
}

static void NvMmKarebaba_SetupDying(NvMmKarebaba* this) {
    if (this->drawDmgEffType != NV_MM_DMGEFF_FROZEN_NO_SFX) {
        this->timer = 0;
        this->actor.gravity = -0.8f;
        this->actor.velocity.y = 4.0f;
        this->actor.world.rot.y = (s16)(this->actor.shape.rot.y + 0x8000);
        this->actor.speedXZ = 3.0f;
    } else {
        this->timer = 3;
    }
    Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_DEKU_JR_DEAD);
    this->actor.flags |= (ACTOR_FLAG_UPDATE_CULLING_DISABLED | ACTOR_FLAG_DRAW_CULLING_DISABLED);
    this->actionFunc = NvMmKarebaba_Dying;
}

static void NvMmKarebaba_Dying(NvMmKarebaba* this, PlayState* play) {
    s32 i;
    Vec3f dustPos;
    f32 xIncr, zIncr, yIncr;

    if (this->drawDmgEffType == NV_MM_DMGEFF_FROZEN_NO_SFX) {
        this->timer--;
        if (this->timer == 0) {
            this->actor.gravity = -0.8f;
            this->actor.speedXZ = 3.0f;
            this->actor.velocity.y = 4.0f;
            this->actor.world.rot.y = (s16)(this->actor.shape.rot.y + 0x8000);
            NvMmKarebaba_SpawnIceEffects(this, play);
        }
    } else {
        Math_StepToF(&this->actor.speedXZ, 0.0f, 0.1f);
        if (this->timer == 0) {
            Math_ScaledStepToS(&this->actor.shape.rot.x, 0x4800, 0x71C);
            EffectSsHahen_SpawnBurst(play, &this->actor.world.pos, 3.0f, 0, 12, 5, 1, HAHEN_OBJECT_DEFAULT, 10, NULL);
            if ((this->actor.scale.x > 0.005f) && ((this->actor.bgCheckFlags & BGCHECKFLAG_GROUND_TOUCH) ||
                                                   (this->actor.bgCheckFlags & BGCHECKFLAG_WALL))) {
                this->actor.scale.z = 0.0f;
                this->actor.scale.y = 0.0f;
                this->actor.scale.x = 0.0f;
                this->actor.speedXZ = 0.0f;
                this->actor.flags &= ~(ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_HOSTILE);
                EffectSsHahen_SpawnBurst(play, &this->actor.world.pos, 3.0f, 0, 12, 5, 15, HAHEN_OBJECT_DEFAULT, 10,
                                         NULL);
            }
            if (this->actor.bgCheckFlags & BGCHECKFLAG_GROUND_TOUCH) {
                Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_EYEGOLE_ATTACK);
                this->timer = 1;
            }
        } else if (this->timer == 1) {
            Math_Vec3f_Copy(&dustPos, &this->actor.world.pos);
            yIncr = Math_SinS(this->actor.shape.rot.x) * 20.0f;
            xIncr = -20.0f * Math_CosS(this->actor.shape.rot.x) * Math_SinS(this->actor.shape.rot.y);
            zIncr = -20.0f * Math_CosS(this->actor.shape.rot.x) * Math_CosS(this->actor.shape.rot.y);
            for (i = 0; i < 4; i++) {
                func_800286CC(play, &dustPos, &sZeroVec, &sZeroVec, 500, 50);
                dustPos.x += xIncr;
                dustPos.y += yIncr;
                dustPos.z += zIncr;
            }
            func_800286CC(play, &this->actor.home.pos, &sZeroVec, &sZeroVec, 500, 100);
            NvMmKarebaba_SetupDeadItemDrop(this, play);
        }
    }
}

static void NvMmKarebaba_SetupShrinkDie(NvMmKarebaba* this) {
    Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_DEKU_JR_DEAD);
    this->actor.flags |= (ACTOR_FLAG_UPDATE_CULLING_DISABLED | ACTOR_FLAG_DRAW_CULLING_DISABLED);
    this->actor.flags &= ~ACTOR_FLAG_ATTENTION_ENABLED;
    if (this->drawDmgEffType == NV_MM_DMGEFF_FROZEN_NO_SFX) {
        this->timer = 3;
    }
    this->actionFunc = NvMmKarebaba_ShrinkDie;
}

static void NvMmKarebaba_ShrinkDie(NvMmKarebaba* this, PlayState* play) {
    if (this->drawDmgEffType == NV_MM_DMGEFF_FROZEN_NO_SFX) {
        this->timer--;
        if (this->timer == 0) {
            NvMmKarebaba_SpawnIceEffects(this, play);
        }
    } else {
        if (Math_StepToF(&this->actor.scale.x, 0.0f, 0.0005f)) {
            Item_DropCollectible(play, &this->actor.world.pos, ITEM00_NUTS);
            NvMmKarebaba_SetupDead(this);
        } else {
            EffectSsHahen_SpawnBurst(play, &this->actor.world.pos, 3.0f, 0, 12, 5, 1, HAHEN_OBJECT_DEFAULT, 10, NULL);
            Math_StepToF(&this->actor.world.pos.y, this->actor.home.pos.y, 1.0f);
        }
        this->actor.scale.z = this->actor.scale.y = this->actor.scale.x;
    }
}

static void NvMmKarebaba_SetupDeadItemDrop(NvMmKarebaba* this, PlayState* play) {
    Actor_SetScale(&this->actor, 0.03f);
    this->actor.shape.rot.x -= 0x4000;
    this->actor.shape.yOffset = 1000.0f;
    this->actor.gravity = 0.0f;
    this->actor.velocity.y = 0.0f;
    this->actor.shape.shadowScale = 3.0f;
    Actor_ChangeCategory(play, &play->actorCtx, &this->actor, ACTORCAT_MISC);
    this->timer = 200;
    this->actor.flags &= ~ACTOR_FLAG_DRAW_CULLING_DISABLED;
    this->drawDmgEffAlpha = 0.0f;
    this->actionFunc = NvMmKarebaba_DeadItemDrop;
}

static void NvMmKarebaba_DeadItemDrop(NvMmKarebaba* this, PlayState* play) {
    if (this->timer != 0) {
        this->timer--;
    }
    if (Actor_HasParent(&this->actor, play) || (this->timer == 0)) {
        NvMmKarebaba_SetupDead(this);
    } else {
        Actor_OfferGetItemNearby(&this->actor, play, GI_STICKS_1);
    }
}

static void NvMmKarebaba_SetupRetract(NvMmKarebaba* this) {
    Animation_Change(&this->skelAnime, ANIM_FAST_CHOMP, -3.0f, Animation_GetLastFrame(ANIM_FAST_CHOMP), 0.0f,
                     ANIMMODE_ONCE, -3.0f);
    NvMmKarebaba_ResetColliders(this);
    this->actionFunc = NvMmKarebaba_Retract;
}

static void NvMmKarebaba_Retract(NvMmKarebaba* this, PlayState* play) {
    SkelAnime_Update(&this->skelAnime);
    if (Math_StepToF(&this->actor.scale.x, 0.005f, 0.0005f) && (this->actor.params == KAREBABA_MINI)) {
        NvMmKarebaba_SetupIdle(this);
    }
    this->actor.scale.y = this->actor.scale.z = this->actor.scale.x;
    if ((this->actor.params == ENKAREBABA_1) &&
        Math_StepToF(&this->actor.world.pos.y, this->actor.home.pos.y + 14.0f, 5.0f)) {
        NvMmKarebaba_SetupIdle(this);
    }
    this->actor.shape.rot.y += 0x10000 / 10;
    EffectSsHahen_SpawnBurst(play, &this->actor.home.pos, 3.0f, 0, 12, 5, 1, HAHEN_OBJECT_DEFAULT, 10, NULL);
}

static void NvMmKarebaba_SetupDead(NvMmKarebaba* this) {
    Animation_Change(&this->skelAnime, ANIM_FAST_CHOMP, 0.0f, 0.0f, 0.0f, ANIMMODE_ONCE, 0.0f);
    NvMmKarebaba_ResetColliders(this);
    this->actor.shape.rot.x = -0x4000;
    this->timer = 200;
    this->actor.parent = NULL;
    this->actor.shape.shadowScale = 0.0f;
    this->drawDmgEffAlpha = 0.0f;
    Math_Vec3f_Copy(&this->actor.world.pos, &this->actor.home.pos);
    this->actionFunc = NvMmKarebaba_Dead;
}

static void NvMmKarebaba_Regrow(NvMmKarebaba* this, PlayState* play) {
    f32 scale;

    this->timer++;
    scale = this->timer * 0.05f;
    Actor_SetScale(&this->actor, 0.005f * scale);
    this->actor.world.pos.y = this->actor.home.pos.y + (14.0f * scale);
    if (this->timer == 20) {
        this->actor.flags &= ~ACTOR_FLAG_UPDATE_CULLING_DISABLED;
        this->actor.flags |= (ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_HOSTILE);
        if (this->actor.params == ENKAREBABA_1) {
            Actor_ChangeCategory(play, &play->actorCtx, &this->actor, ACTORCAT_ENEMY);
        }
        NvMmKarebaba_SetupIdle(this);
    }
}

static void NvMmKarebaba_SetupRegrow(NvMmKarebaba* this) {
    this->actor.shape.yOffset = 0.0f;
    this->actor.shape.shadowScale = 22.0f;
    this->attackCollider.dim.radius = sAttackCylinderInit.dim.radius;
    Actor_SetScale(&this->actor, 0.0f);
    this->actionFunc = NvMmKarebaba_Regrow;
}

static void NvMmKarebaba_Dead(NvMmKarebaba* this, PlayState* play) {
    SkelAnime_Update(&this->skelAnime);
    if (this->timer != 0) {
        this->timer--;
    }
    if (this->timer == 0) {
        NvMmKarebaba_SetupRegrow(this);
    }
}

static void NvMmKarebaba_InitCylinder(PlayState* play, NvMmKarebaba* this, ColliderCylinder* cyl,
                                      ColliderCylinderInit* src) {
    ColliderCylinderInit init = *src;

    init.info.bumper.dmgFlags = NvMmEnemy_OotDmgFlags(init.info.bumper.dmgFlags);
    Collider_InitCylinder(play, cyl);
    Collider_SetCylinder(play, cyl, &this->actor, &init);
    Collider_UpdateCylinder(&this->actor, cyl);
}

void NvMmKarebaba_Init(Actor* thisx, PlayState* play) {
    NvMmKarebaba* this = (NvMmKarebaba*)thisx;

    Actor_ProcessInitChain(&this->actor, sInitChain);
    ActorShape_Init(&this->actor.shape, 0.0f, ActorShadow_DrawCircle, 22.0f);
    SkelAnime_Init(play, &this->skelAnime, (SkeletonHeader*)DB("gDekuBabaSkel"), ANIM_FAST_CHOMP, this->jointTable,
                   this->morphTable, DEKUBABA_LIMB_MAX);
    NvMmKarebaba_InitCylinder(play, this, &this->hurtCollider, &sHurtCylinderInit);
    NvMmKarebaba_InitCylinder(play, this, &this->attackCollider, &sAttackCylinderInit);
    // MM's sColChkInfoInit: health 1, cylinder 15 x 80, heavy
    this->actor.colChkInfo.damageTable = &gNvMmNoDamageTable;
    this->actor.colChkInfo.health = 1;
    this->actor.colChkInfo.cylRadius = 15;
    this->actor.colChkInfo.cylHeight = 80;
    this->actor.colChkInfo.mass = MASS_HEAVY;
    this->boundFloor = NULL;
    if (this->actor.params == ENKAREBABA_0) {
        NvMmKarebaba_SetupGrow(this);
    } else {
        NvMmKarebaba_SetupIdle(this);
    }
}

void NvMmKarebaba_Destroy(Actor* thisx, PlayState* play) {
    NvMmKarebaba* this = (NvMmKarebaba*)thisx;

    Collider_DestroyCylinder(play, &this->hurtCollider);
    Collider_DestroyCylinder(play, &this->attackCollider);
}

void NvMmKarebaba_Update(Actor* thisx, PlayState* play) {
    NvMmKarebaba* this = (NvMmKarebaba*)thisx;
    f32 max;

    this->actionFunc(this, play);

    if (this->drawDmgEffAlpha > 0.0f) {
        if (this->drawDmgEffType != NV_MM_DMGEFF_FROZEN_NO_SFX) {
            Math_StepToF(&this->drawDmgEffAlpha, 0.0f, 0.05f);
            this->drawDmgEffScale = (this->drawDmgEffAlpha + 1.0f) * 0.375f;
            this->drawDmgEffScale = CLAMP_MAX(this->drawDmgEffScale, 0.75f);
        } else if (!Math_StepToF(&this->drawDmgEffFrozenSteamScale, 0.75f, 0.75f / 40)) {
            Actor_PlaySfx_Flagged(&this->actor, NV_MM_SE_EV_ICE_FREEZE - SFX_FLAG);
        }
    }

    if (this->actionFunc != NvMmKarebaba_Dead) {
        if (this->actionFunc == NvMmKarebaba_Dying) {
            Actor_MoveXZGravity(&this->actor);
            Actor_UpdateBgCheckInfo(play, &this->actor, 10.0f, 15.0f, 10.0f, 1 | 4);
        } else {
            Actor_UpdateBgCheckInfo(play, &this->actor, 0.0f, 0.0f, 0.0f, 4);
            if (this->boundFloor == NULL) {
                this->boundFloor = this->actor.floorPoly;
            }
        }
        if ((this->actionFunc != NvMmKarebaba_Dying) && (this->actionFunc != NvMmKarebaba_ShrinkDie) &&
            (this->actionFunc != NvMmKarebaba_DeadItemDrop)) {
            if ((this->actionFunc != NvMmKarebaba_Regrow) && (this->actionFunc != NvMmKarebaba_Grow)) {
                CollisionCheck_SetAT(play, &play->colChkCtx, &this->attackCollider.base);
                CollisionCheck_SetAC(play, &play->colChkCtx, &this->hurtCollider.base);
            }
            CollisionCheck_SetOC(play, &play->colChkCtx, &this->attackCollider.base);
            Actor_SetFocus(&this->actor, (this->actor.scale.x * 10.0f) / 0.01f);
            max = this->actor.home.pos.y + 40.0f;
            this->actor.focus.pos.x = this->actor.home.pos.x;
            this->actor.focus.pos.y = CLAMP_MAX(this->actor.focus.pos.y, max);
            this->actor.focus.pos.z = this->actor.home.pos.z;
        }
    }
}

static void NvMmKarebaba_DrawShadow(NvMmKarebaba* this, PlayState* play) {
    MtxF mf;

    OPEN_DISPS(play->state.gfxCtx);
    Gfx_SetupDL_44Xlu(play->state.gfxCtx);
    gDPSetPrimColor(POLY_XLU_DISP++, 0, 0, 0, 0, 0, 255);
    func_80038A28(this->boundFloor, this->actor.home.pos.x, this->actor.home.pos.y, this->actor.home.pos.z, &mf);
    Matrix_Mult(&mf, MTXMODE_NEW);
    Matrix_Scale(0.15f, 1.0f, 0.15f, MTXMODE_APPLY);
    NvMmKarebaba_LoadMtx(play, &POLY_XLU_DISP);
    gSPDisplayList(POLY_XLU_DISP++, gCircleShadowDL);
    CLOSE_DISPS(play->state.gfxCtx);
}

void NvMmKarebaba_Draw(Actor* thisx, PlayState* play) {
    static Color_RGBA8 sFogColor = { 0, 0, 0, 0 };
    static const char* sStemDLists[] = { DB("gDekuBabaStemTopDL"), DB("gDekuBabaStemMiddleDL"),
                                         DB("gDekuBabaStemBaseDL") };
    NvMmKarebaba* this = (NvMmKarebaba*)thisx;
    s32 i;
    s32 stemSections;
    s16 bodyPartsCount;
    f32 scale = 0.01f;

    OPEN_DISPS(play->state.gfxCtx);
    Gfx_SetupDL_25Opa(play->state.gfxCtx);
    Math_Vec3f_Copy(this->bodyPartsPos, &this->actor.world.pos);

    if (this->actionFunc == NvMmKarebaba_DeadItemDrop) {
        if ((this->timer > 40) || (this->timer & 1)) {
            Matrix_Translate(0.0f, 0.0f, 200.0f, MTXMODE_APPLY);
            NvMmKarebaba_LoadMtx(play, &POLY_OPA_DISP);
            gSPDisplayList(POLY_OPA_DISP++, (Gfx*)DB("gDekuBabaStickDropDL"));
        }
    } else if (this->actionFunc != NvMmKarebaba_Dead) {
        func_80026400(play, &sFogColor, 1, 2);
        SkelAnime_DrawOpa(play, this->skelAnime.skeleton, this->skelAnime.jointTable, NULL, NULL, NULL);
        Matrix_Translate(this->actor.world.pos.x, this->actor.world.pos.y, this->actor.world.pos.z, MTXMODE_NEW);
        if ((this->actionFunc == NvMmKarebaba_Regrow) || (this->actionFunc == NvMmKarebaba_ShrinkDie) ||
            (this->actionFunc == NvMmKarebaba_Grow)) {
            scale = this->timer * 0.0005f;
        }
        Matrix_Scale(scale, scale, scale, MTXMODE_APPLY);
        Matrix_RotateZYX(this->actor.shape.rot.x, this->actor.shape.rot.y, 0, MTXMODE_APPLY);
        if (this->actor.params == KAREBABA_MINI) {
            stemSections = 1;
        } else if (this->actionFunc == NvMmKarebaba_Dying) {
            stemSections = 2;
        } else {
            stemSections = 3;
        }
        for (i = 0; i < stemSections; i++) {
            Matrix_Translate(0.0f, 0.0f, -2000.0f, MTXMODE_APPLY);
            NvMmKarebaba_LoadMtx(play, &POLY_OPA_DISP);
            gSPDisplayList(POLY_OPA_DISP++, (Gfx*)sStemDLists[i]);
            Matrix_MultVec3f(&sZeroVec, &this->bodyPartsPos[KAREBABA_BODYPART_1 + i]);
            if ((i == 0) && (this->actionFunc == NvMmKarebaba_Dying)) {
                Matrix_MultVec3f(&sZeroVec, &this->actor.focus.pos);
            }
        }
        func_80026608(play);
    }

    func_80026400(play, &sFogColor, 1, 2);
    Matrix_Translate(this->actor.home.pos.x, this->actor.home.pos.y, this->actor.home.pos.z, MTXMODE_NEW);
    if (this->actionFunc != NvMmKarebaba_Grow) {
        scale = 0.01f;
    }
    Matrix_Scale(scale, scale, scale, MTXMODE_APPLY);
    Matrix_RotateY(BINANG_TO_RAD(this->actor.home.rot.y), MTXMODE_APPLY);
    NvMmKarebaba_LoadMtx(play, &POLY_OPA_DISP);
    gSPDisplayList(POLY_OPA_DISP++, (Gfx*)DB("gDekuBabaBaseLeavesDL"));
    if (this->actionFunc == NvMmKarebaba_Dying) {
        Matrix_RotateZYX(-0x4000, this->actor.shape.rot.y - this->actor.home.rot.y, 0, MTXMODE_APPLY);
        NvMmKarebaba_LoadMtx(play, &POLY_OPA_DISP);
        gSPDisplayList(POLY_OPA_DISP++, (Gfx*)DB("gDekuBabaStemBaseDL"));
        Matrix_MultVec3f(&sZeroVec, &this->bodyPartsPos[KAREBABA_BODYPART_3]);
    }
    func_80026608(play);
    CLOSE_DISPS(play->state.gfxCtx);

    bodyPartsCount = (this->actor.params == KAREBABA_MINI) ? 1 : KAREBABA_BODYPART_MAX;
    NvMmEnemy_DrawDamageEffects(play, &this->actor, this->bodyPartsPos, bodyPartsCount, this->drawDmgEffScale,
                                this->drawDmgEffFrozenSteamScale, this->drawDmgEffAlpha, this->drawDmgEffType);
    if (this->boundFloor != NULL) {
        NvMmKarebaba_DrawShadow(this, play);
    }
}
