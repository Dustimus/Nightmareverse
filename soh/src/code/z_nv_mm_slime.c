/*
 * Nightmareverse: MM's Chuchus (En_Slime, MM id 0x14A), ported closely (mm/README.md "MM's enemies"):
 * MM's model (object_slime: the body with its slime flowing, MM's texture animation, the eyes that
 * blink, the puddle it comes back up from), MM's oozing about, turning to Link and jumping at him,
 * bounced back by blunt hits, MM's damage table worked out MM's way, its drop shown inside it (green:
 * magic, red: a heart, yellow: arrows; MM's gameplay_keep icons) and dropped, then back up from its spot
 * after 10 seconds (plus the params' high byte in seconds). Params: the colour (0 blue, 1 green, 2
 * yellow, 3 red), the revive time; rot.x its leash (x40 units).
 * Not yet (mm/BACKLOG.md): a blue one's ice block (MM's Obj_Iceblock: it goes back to oozing, MM's own
 * path when the block can't be made; the field has none), the light arrows' rays (MM's En_Clear_Tag),
 * Tatl's hint.
 */
#include "global.h"
#include <stdio.h>
#include <stdlib.h>
#include "nv_mm_sfx.h"
#include "nv_mm_enemy.h"

#define SLIME(name) ("__OTR__mm/objects/object_slime/" name)
#define KEEP(name) ("__OTR__mm/objects/gameplay_keep/" name)

#define EN_SLIME_GET_REVIVE_TIME(thisx) ((((thisx)->params) >> 8) & 0xFF)

enum { EN_SLIME_TYPE_BLUE, EN_SLIME_TYPE_GREEN, EN_SLIME_TYPE_YELLOW, EN_SLIME_TYPE_RED, EN_SLIME_TYPE_MAX };
enum { EYETEX_OPEN, EYETEX_HALF, EYETEX_CLOSED, EYETEX_HALF2, EYETEX_MAX };
#define BODYPART_MAX 5

#define ICE_BLOCK_TIMER_MAX 254
#define ICE_BLOCK_UNUSED (ICE_BLOCK_TIMER_MAX + 1)

enum {
    DMGEFF_NORMAL = 0x0,
    DMGEFF_STUN = 0x1,
    DMGEFF_FREEZE = 0x3,
    DMGEFF_LIGHT = 0x4,
    DMGEFF_ELECTRIC = 0x5,
    DMGEFF_HOOKSHOT = 0xE,
    DMGEFF_BLUNT = 0xF,
};

struct NvMmSlime;
typedef void (*NvMmSlimeFunc)(struct NvMmSlime*, PlayState*);

typedef struct NvMmSlime {
    Actor actor;
    NvMmSlimeFunc actionFunc;
    u8 iceBlockTimer;
    u8 eyeTexIndex;
    u8 drawDmgEffType;
    s16 timer;
    s16 idleRotY;
    s16 reviveRotY;
    s16 reviveTime;
    union {
        Vec3f iceBlockSnapPos;
        Vec3f wobbleRot;
    };
    const char* itemDropTex;
    f32 drawDmgEffAlpha;
    f32 drawDmgEffScale;
    f32 drawDmgEffFrozenSteamScale;
    f32 distLimit;
    Vec3f reviveScale;
    Vec3f bodyPartsPos[BODYPART_MAX];
    ColliderCylinder collider;
} NvMmSlime;

const size_t gNvMmSlimeSize = sizeof(NvMmSlime);

// MM's (what of OoT's hits it: every weapon, its table decides)
static ColliderCylinderInit sCylinderInit = {
    { COLTYPE_NONE, AT_ON | AT_TYPE_ENEMY, AC_ON | AC_TYPE_PLAYER, OC1_ON | OC1_TYPE_ALL, OC2_TYPE_1,
      COLSHAPE_CYLINDER },
    { ELEMTYPE_UNK0, { 0xF7CFFFFF, 0x00, 0x04 }, { 0xFFCFFFFF, 0x00, 0x00 }, TOUCH_ON | TOUCH_SFX_HARD,
      BUMP_ON | BUMP_HOOKABLE, OCELEM_ON },
    { 22, 35, 0, { 0, 0, 0 } },
};

static const u8 sDamageTable[32] = {
    /* Deku Nut       */ NV_MM_DMG_ENTRY(0, DMGEFF_STUN),
    /* Deku Stick     */ NV_MM_DMG_ENTRY(3, DMGEFF_NORMAL),
    /* Horse trample  */ NV_MM_DMG_ENTRY(1, DMGEFF_NORMAL),
    /* Explosives     */ NV_MM_DMG_ENTRY(1, DMGEFF_NORMAL),
    /* Zora boomerang */ NV_MM_DMG_ENTRY(1, DMGEFF_NORMAL),
    /* Normal arrow   */ NV_MM_DMG_ENTRY(1, DMGEFF_NORMAL),
    /* UNK_DMG_0x06   */ NV_MM_DMG_ENTRY(0, DMGEFF_NORMAL),
    /* Hookshot       */ NV_MM_DMG_ENTRY(0, DMGEFF_HOOKSHOT),
    /* Goron punch    */ NV_MM_DMG_ENTRY(0, DMGEFF_BLUNT),
    /* Sword          */ NV_MM_DMG_ENTRY(1, DMGEFF_NORMAL),
    /* Goron pound    */ NV_MM_DMG_ENTRY(0, DMGEFF_BLUNT),
    /* Fire arrow     */ NV_MM_DMG_ENTRY(2, DMGEFF_NORMAL),
    /* Ice arrow      */ NV_MM_DMG_ENTRY(2, DMGEFF_FREEZE),
    /* Light arrow    */ NV_MM_DMG_ENTRY(2, DMGEFF_LIGHT),
    /* Goron spikes   */ NV_MM_DMG_ENTRY(1, DMGEFF_NORMAL),
    /* Deku spin      */ NV_MM_DMG_ENTRY(1, DMGEFF_NORMAL),
    /* Deku bubble    */ NV_MM_DMG_ENTRY(0, DMGEFF_BLUNT),
    /* Deku launch    */ NV_MM_DMG_ENTRY(2, DMGEFF_NORMAL),
    /* UNK_DMG_0x12   */ NV_MM_DMG_ENTRY(0, DMGEFF_STUN),
    /* Zora barrier   */ NV_MM_DMG_ENTRY(1, DMGEFF_ELECTRIC),
    /* Normal shield  */ NV_MM_DMG_ENTRY(0, DMGEFF_NORMAL),
    /* Light ray      */ NV_MM_DMG_ENTRY(0, DMGEFF_NORMAL),
    /* Thrown object  */ NV_MM_DMG_ENTRY(0, DMGEFF_BLUNT),
    /* Zora punch     */ NV_MM_DMG_ENTRY(1, DMGEFF_NORMAL),
    /* Spin attack    */ NV_MM_DMG_ENTRY(1, DMGEFF_NORMAL),
    /* Sword beam     */ NV_MM_DMG_ENTRY(0, DMGEFF_NORMAL),
    /* Normal Roll    */ NV_MM_DMG_ENTRY(0, DMGEFF_NORMAL),
    /* UNK_DMG_0x1B   */ NV_MM_DMG_ENTRY(0, DMGEFF_NORMAL),
    /* UNK_DMG_0x1C   */ NV_MM_DMG_ENTRY(0, DMGEFF_NORMAL),
    /* Unblockable    */ NV_MM_DMG_ENTRY(0, DMGEFF_NORMAL),
    /* UNK_DMG_0x1E   */ NV_MM_DMG_ENTRY(0, DMGEFF_NORMAL),
    /* Powder Keg     */ NV_MM_DMG_ENTRY(1, DMGEFF_NORMAL),
};

static CollisionCheckInfoInit sColChkInfoInit = { 1, 22, 35, 60 };

static const char* sEyeTextures[] = {
    SLIME("gChuchuEyeOpenTex"),
    SLIME("gChuchuEyeHalfTex"),
    SLIME("gChuchuEyeClosedTex"),
    SLIME("gChuchuEyeHalfTex"),
};

static Color_RGBA8 sBubblePrimColor = { 255, 255, 255, 255 };
static Color_RGBA8 sBubbleEnvColor = { 150, 150, 150, 0 };
static Vec3f sBubbleAccel = { 0.0f, -0.8f, 0.0f };

// MM's gActorSetupOpaDL (segment 0x0A while in its ice block)
static Gfx sActorSetupOpaDL[] = {
    gsDPSetRenderMode(G_RM_FOG_SHADE_A, G_RM_AA_ZB_OPA_SURF2),
    gsSPEndDisplayList(),
};

static void NvMmSlime_Idle(NvMmSlime* this, PlayState* play);
static void NvMmSlime_InitializeIdle(NvMmSlime* this, PlayState* play);
static void NvMmSlime_MoveInDirection(NvMmSlime* this, PlayState* play);
static void NvMmSlime_MoveToHome(NvMmSlime* this, PlayState* play);
static void NvMmSlime_TurnToPlayer(NvMmSlime* this, PlayState* play);
static void NvMmSlime_Jump(NvMmSlime* this, PlayState* play);
static void NvMmSlime_Land(NvMmSlime* this, PlayState* play);
static void NvMmSlime_ReactToBluntHit(NvMmSlime* this, PlayState* play);
static void NvMmSlime_Damaged(NvMmSlime* this, PlayState* play);
static void NvMmSlime_Dead(NvMmSlime* this, PlayState* play);
static void NvMmSlime_Stun(NvMmSlime* this, PlayState* play);
static void NvMmSlime_WaitForRevive(NvMmSlime* this, PlayState* play);
static void NvMmSlime_Revive(NvMmSlime* this, PlayState* play);
void NvMmSlime_Draw(Actor* thisx, PlayState* play);

static s32 NvMmSlime_StoneMask(void) {
    return NvMmMask_Worn() == MM_PLAYER_MASK_STONE;
}

/** MM's func_800BE504: knocked back along an arrow's (or bubble's) flight, else away from the hitter. */
static void NvMmSlime_KnockbackYaw(NvMmSlime* this) {
    Actor* ac = this->collider.base.ac;
    s32 mmType;

    if ((ac == NULL) || (this->collider.info.acHitInfo == NULL)) {
        this->actor.world.rot.y = this->actor.yawTowardsPlayer + 0x8000;
        return;
    }
    mmType = NvMmEnemy_MmDamageType(this->collider.info.acHitInfo->toucher.dmgFlags);
    if ((mmType == 5) || (mmType == 11) || (mmType == 12) || (mmType == 13) || (mmType == 16)) {
        this->actor.world.rot.y = ac->shape.rot.y;
    } else {
        this->actor.world.rot.y = Actor_WorldYawTowardActor(ac, &this->actor);
    }
}

void NvMmSlime_Init(Actor* thisx, PlayState* play) {
    NvMmSlime* this = (NvMmSlime*)thisx;
    s32 reviveTimeSeconds;

    thisx->gravity = -2.0f;
    thisx->targetArrowOffset = 6000.0f;
    Collider_InitCylinder(play, &this->collider);
    Collider_SetCylinder(play, &this->collider, thisx, &sCylinderInit);
    CollisionCheck_SetInfo(&thisx->colChkInfo, &gNvMmNoDamageTable, &sColChkInfoInit);
    ActorShape_Init(&thisx->shape, 0.0f, ActorShadow_DrawCircle, 38.0f);
    this->iceBlockTimer = ICE_BLOCK_UNUSED;
    this->eyeTexIndex = EYETEX_OPEN;
    this->wobbleRot.y = 0.0f;
    // its leash from home
    this->distLimit = (thisx->shape.rot.x <= 0) ? 30000.0f : thisx->shape.rot.x * 40.0f;
    thisx->shape.rot.x = 0;
    reviveTimeSeconds = EN_SLIME_GET_REVIVE_TIME(thisx);
    thisx->shape.rot.z = 0;
    thisx->params &= 0xFF;
    if (reviveTimeSeconds == 0xFF) {
        reviveTimeSeconds = 0;
    }
    this->reviveTime = (reviveTimeSeconds * 20) + 200;
    if (thisx->params >= EN_SLIME_TYPE_MAX) {
        thisx->params = EN_SLIME_TYPE_BLUE;
    }
    if (thisx->params == EN_SLIME_TYPE_YELLOW) {
        this->itemDropTex = KEEP("gDropArrows1Tex");
    } else if (thisx->params == EN_SLIME_TYPE_GREEN) {
        this->itemDropTex = KEEP("gDropMagicSmallTex");
    } else if (thisx->params == EN_SLIME_TYPE_RED) {
        this->itemDropTex = KEEP("gDropRecoveryHeartTex");
    }
    thisx->scale.x = thisx->scale.z = 0.008f;
    thisx->scale.y = 0.011f;
    this->actionFunc = NvMmSlime_InitializeIdle;
    thisx->draw = NvMmSlime_Draw;
}

void NvMmSlime_Destroy(Actor* thisx, PlayState* play) {
    Collider_DestroyCylinder(play, &((NvMmSlime*)thisx)->collider);
}

static void NvMmSlime_Freeze(NvMmSlime* this) {
    this->drawDmgEffType = NV_MM_DMGEFF_FROZEN_NO_SFX;
    this->drawDmgEffScale = 0.4f;
    this->collider.base.colType = COLTYPE_HIT3;
    this->drawDmgEffFrozenSteamScale = 0.6f;
    this->drawDmgEffAlpha = 1.0f;
    this->timer = 80;
    this->actor.flags &= ~ACTOR_FLAG_HOOKSHOT_PULLS_ACTOR;
    Actor_SetColorFilter(&this->actor, 0x4000, 255, 0x2000, 80);
}

static void NvMmSlime_Thaw(NvMmSlime* this, PlayState* play) {
    if (this->drawDmgEffType == NV_MM_DMGEFF_FROZEN_NO_SFX) {
        this->drawDmgEffType = 0;
        this->collider.base.colType = COLTYPE_NONE;
        this->drawDmgEffAlpha = 0.0f;
        NvMmEnemy_SpawnIceEffects(play, &this->actor, this->bodyPartsPos, BODYPART_MAX, 2, 0.2f, 0.2f);
        this->actor.flags |= ACTOR_FLAG_HOOKSHOT_PULLS_ACTOR;
    }
}

static void NvMmSlime_Blink(NvMmSlime* this) {
    if (this->eyeTexIndex != EYETEX_OPEN) {
        this->eyeTexIndex++;
        if (this->eyeTexIndex == EYETEX_MAX) {
            this->eyeTexIndex = EYETEX_OPEN;
        }
    } else if (Rand_ZeroOne() < 0.05f) {
        this->eyeTexIndex = EYETEX_HALF;
    }
}

static void NvMmSlime_SetupIdle(NvMmSlime* this) {
    this->timer = 25;
    this->actor.speedXZ = 0.0f;
    this->actionFunc = NvMmSlime_Idle;
}

static void NvMmSlime_InitializeIdle(NvMmSlime* this, PlayState* play) {
    if (this->actor.bgCheckFlags & BGCHECKFLAG_GROUND) {
        this->actor.flags &= ~ACTOR_FLAG_UPDATE_CULLING_DISABLED;
        NvMmSlime_SetupIdle(this);
    }
}

static void NvMmSlime_SetupMoveInDirection(NvMmSlime* this) {
    this->timer = 120;
    if (Actor_WorldDistXZToPoint(&this->actor, &this->actor.home.pos) > 120.0f) {
        this->idleRotY = Actor_WorldYawTowardPoint(&this->actor, &this->actor.home.pos);
    } else if (Rand_ZeroOne() < 0.7f) {
        this->idleRotY = (s32)Rand_CenteredFloat(0x4000) + this->actor.shape.rot.y;
    }
    this->actor.world.rot.y = this->actor.shape.rot.y;
    this->actionFunc = NvMmSlime_MoveInDirection;
}

static void NvMmSlime_SetupTurnToPlayer(NvMmSlime* this) {
    this->actor.shape.rot.x = 0;
    this->actor.shape.rot.z = 0;
    this->timer = 8;
    this->actionFunc = NvMmSlime_TurnToPlayer;
    this->actor.speedXZ = 0.0f;
}

static void NvMmSlime_SetupMoveToHome(NvMmSlime* this) {
    this->timer = 24;
    this->idleRotY = Actor_WorldYawTowardPoint(&this->actor, &this->actor.home.pos);
    this->actor.world.rot.y = this->actor.shape.rot.y;
    this->actionFunc = NvMmSlime_MoveToHome;
}

static void NvMmSlime_Idle(NvMmSlime* this, PlayState* play) {
    f32 timerFactor, scale;

    this->timer--;
    timerFactor = sqrtf(this->timer) * 0.2f;
    NvMmSlime_Blink(this);
    scale = ((Math_SinF(this->timer * (2 * M_PI / 5)) * (0.13f * timerFactor)) + 1.0f) * 0.01f;
    this->actor.scale.x = scale;
    this->actor.scale.z = scale;
    if (this->timer < 24) {
        this->actor.scale.y = ((Math_CosF(this->timer * (2 * M_PI / 5)) * (0.05f * timerFactor)) + 1.0f) * 0.01f;
    }
    this->actor.shape.rot.x = Rand_CenteredFloat(0x200) * timerFactor;
    this->actor.shape.rot.z = Rand_CenteredFloat(0x200) * timerFactor;
    if (!NvMmSlime_StoneMask() && (this->actor.xzDistToPlayer < 280.0f) &&
        Actor_IsFacingPlayer(&this->actor, 0x5000)) {
        NvMmSlime_SetupTurnToPlayer(this);
    } else if (this->timer == 0) {
        NvMmSlime_SetupMoveInDirection(this);
    }
}

static void NvMmSlime_Ooze(NvMmSlime* this, f32 sinFactor) {
    Math_StepToF(&this->actor.scale.z, ((0.15f * sinFactor) + 1.0f) * 0.01f, 0.0002f);
    Math_StepToF(&this->actor.scale.x, (1.0f - (0.2f * sinFactor)) * 0.01f, 0.0002f);
    Math_StepToF(&this->actor.scale.y, (1.0f - (0.1f * sinFactor)) * 0.01f, 0.0002f);
    this->actor.speedXZ = (0.8f * sinFactor) + 0.2f;
    this->actor.shape.rot.x = 0x800 * sinFactor;
    this->actor.world.rot.y = this->actor.shape.rot.y;
}

static void NvMmSlime_MoveInDirection(NvMmSlime* this, PlayState* play) {
    NvMmSlime_Blink(this);
    this->timer--;
    Math_ApproachS(&this->actor.shape.rot.y, this->idleRotY, 4, 0x100);
    if (this->actor.bgCheckFlags & BGCHECKFLAG_WALL) {
        this->idleRotY = this->actor.wallYaw;
    } else if (Actor_WorldDistXZToPoint(&this->actor, &this->actor.home.pos) > 120.0f) {
        this->idleRotY = Actor_WorldYawTowardPoint(&this->actor, &this->actor.home.pos);
    }
    NvMmSlime_Ooze(this, fabsf(Math_SinF(this->timer * (M_PI / 24))));
    if (Actor_WorldDistXZToPoint(&this->actor, &this->actor.home.pos) > this->distLimit) {
        NvMmSlime_SetupMoveToHome(this);
    } else if (!NvMmSlime_StoneMask() && (this->actor.xzDistToPlayer < 280.0f) &&
               Actor_IsFacingPlayer(&this->actor, 0x5000)) {
        NvMmSlime_SetupTurnToPlayer(this);
    } else if (this->timer == 0) {
        NvMmSlime_SetupIdle(this);
    }
}

static void NvMmSlime_MoveToHome(NvMmSlime* this, PlayState* play) {
    NvMmSlime_Blink(this);
    this->timer--;
    Math_ApproachS(&this->actor.shape.rot.y, this->idleRotY, 4, 0x400);
    if (this->actor.bgCheckFlags & BGCHECKFLAG_WALL) {
        this->idleRotY = this->actor.wallYaw;
    } else {
        this->idleRotY = Actor_WorldYawTowardPoint(&this->actor, &this->actor.home.pos);
    }
    NvMmSlime_Ooze(this, fabsf(Math_SinF(this->timer * (M_PI / 24))));
    if (this->timer == 0) {
        this->timer = 24;
    }
    if (Actor_WorldDistXZToPoint(&this->actor, &this->actor.home.pos) < (this->distLimit * 0.8f)) {
        NvMmSlime_SetupIdle(this);
    }
}

static void NvMmSlime_SetupJump(NvMmSlime* this) {
    if (this->actor.xzDistToPlayer > 120.0f) {
        this->actor.velocity.y = 11.0f;
        this->actor.speedXZ = 5.0f;
        this->actor.gravity = -2.0f;
    } else {
        this->actor.velocity.y = 18.0f;
        this->actor.speedXZ = 7.0f;
        this->actor.gravity = -3.5f;
    }
    this->actor.world.rot.y = this->actor.shape.rot.y;
    this->timer = 12;
    this->eyeTexIndex = EYETEX_OPEN;
    Math_StepToF(&this->actor.scale.x, 0.008f, 0.0025f);
    Math_StepToF(&this->actor.scale.y, 0.011f, 0.0025f);
    this->actor.scale.z = this->actor.scale.x;
    Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_SLIME_JUMP);
    this->actionFunc = NvMmSlime_Jump;
}

static void NvMmSlime_TurnToPlayer(NvMmSlime* this, PlayState* play) {
    this->timer--;
    NvMmSlime_Blink(this);
    Math_ApproachS(&this->actor.shape.rot.y, this->actor.yawTowardsPlayer, 4, 0x1000);
    if (this->timer >= 0) {
        f32 factorY = 8 - this->timer;
        f32 scaleXZ = ((factorY * 0.04f) + 1.0f) * 0.01f;

        this->actor.scale.x = scaleXZ;
        this->actor.scale.y = (1.0f - (factorY * 0.05f)) * 0.01f;
        this->actor.scale.z = scaleXZ;
    }
    if (this->timer < -2) {
        NvMmSlime_SetupJump(this);
    }
}

static void NvMmSlime_SetupLand(NvMmSlime* this) {
    this->timer = 15;
    this->actor.scale.x = 0.0132f;
    this->actor.scale.y = 0.0074399994f;
    this->actor.scale.z = 0.0132f;
    this->actor.speedXZ = 0.0f;
    this->actionFunc = NvMmSlime_Land;
}

static void NvMmSlime_Jump(NvMmSlime* this, PlayState* play) {
    this->timer--;
    if ((this->collider.base.atFlags & AT_HIT) && (this->actor.speedXZ > 0.0f)) {
        this->actor.speedXZ *= -1.2f;
        this->collider.base.atFlags &= ~AT_HIT;
    }
    Math_StepToF(&this->actor.scale.x, 0.008f, 0.0025f);
    Math_StepToF(&this->actor.scale.y, 0.011f, 0.0025f);
    this->actor.scale.z = this->actor.scale.x;
    if ((this->actor.velocity.y < 0.0f) && (this->actor.bgCheckFlags & BGCHECKFLAG_GROUND)) {
        NvMmSlime_SetupLand(this);
    }
}

static void NvMmSlime_Land(NvMmSlime* this, PlayState* play) {
    f32 scaleY, rotXZ, scaleXZ;

    NvMmSlime_Blink(this);
    this->timer--;
    scaleY = ((this->timer / 5) + 1) * 1.6f;
    rotXZ = sqrtf(this->timer) * 0.2f;
    scaleXZ = ((Math_CosF(this->timer * (2 * M_PI / 5)) * (0.05f * scaleY)) + 1.0f) * 0.01f;
    this->actor.scale.x = scaleXZ;
    this->actor.scale.z = scaleXZ;
    if (this->timer < 15) {
        this->actor.scale.y = (1.0f - (Math_SinF(this->timer * (2 * M_PI / 5)) * (0.04f * scaleY))) * 0.01f;
    }
    this->actor.shape.rot.x = Rand_CenteredFloat(0x200) * rotXZ;
    this->actor.shape.rot.z = Rand_CenteredFloat(0x200) * rotXZ;
    if (Actor_WorldDistXZToPoint(&this->actor, &this->actor.home.pos) > this->distLimit) {
        NvMmSlime_SetupMoveToHome(this);
    } else if (!NvMmSlime_StoneMask() && (this->actor.xzDistToPlayer < 280.0f) && (this->timer < 12)) {
        NvMmSlime_SetupTurnToPlayer(this);
    } else if (this->timer == 0) {
        NvMmSlime_SetupIdle(this);
    }
}

static void NvMmSlime_SetupReactToBluntHit(NvMmSlime* this) {
    this->actor.speedXZ = 10.0f;
    if (this->actor.velocity.y > 0.0f) {
        this->actor.velocity.y = 0.0f;
    }
    this->collider.base.acFlags &= ~AC_ON;
    this->timer = 30;
    Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_SLIME_DEFENCE);
    if (this->collider.base.ac != NULL) {
        this->actor.world.rot.y = Actor_WorldYawTowardActor(&this->actor, this->collider.base.ac) + 0x8000;
    } else {
        this->actor.world.rot.y = this->actor.yawTowardsPlayer + 0x8000;
    }
    this->actionFunc = NvMmSlime_ReactToBluntHit;
}

static void NvMmSlime_ReactToBluntHit(NvMmSlime* this, PlayState* play) {
    f32 timerFactor, scale;

    NvMmSlime_Blink(this);
    this->timer--;
    Math_StepToF(&this->actor.speedXZ, 0.0f, 1.0f);
    timerFactor = sqrtf(this->timer);
    if (this->timer < 30) {
        scale = ((Math_CosF(this->timer * (2 * M_PI / 5)) * (0.08f * timerFactor)) + 1.0f) * 0.01f;
        this->actor.scale.x = scale;
        this->actor.scale.z = scale;
    }
    if (this->timer == 15) {
        this->collider.base.acFlags |= AC_ON;
    }
    this->actor.scale.y = ((Math_SinF((f32)this->timer * (2 * M_PI / 5)) * (0.07f * timerFactor)) + 1.0f) * 0.01f;
    this->actor.shape.rot.x = Rand_CenteredFloat(0x200) * timerFactor;
    this->actor.shape.rot.z = Rand_CenteredFloat(0x200) * timerFactor;
    if (this->timer == 0) {
        if (Actor_WorldDistXZToPoint(&this->actor, &this->actor.home.pos) > this->distLimit) {
            NvMmSlime_SetupMoveToHome(this);
        } else if ((this->actor.xzDistToPlayer < 280.0f) && !NvMmSlime_StoneMask()) {
            NvMmSlime_SetupTurnToPlayer(this);
        } else {
            NvMmSlime_SetupIdle(this);
        }
    }
}

static void NvMmSlime_SetupDamaged(NvMmSlime* this, PlayState* play, s32 knockback) {
    Vec3f effectVelocity, effectPos;
    f32 ySin, yCos;
    s32 i;

    this->collider.base.acFlags &= ~AC_ON;
    if (this->actor.velocity.y > 0.0f) {
        this->actor.velocity.y = 0.0f;
    }
    Actor_SetColorFilter(&this->actor, 0x4000, 255, 0x2000, 20);
    this->timer = 20;
    this->actor.speedXZ = 10.0f;
    if (knockback == true) {
        NvMmSlime_KnockbackYaw(this);
    }
    this->eyeTexIndex = EYETEX_OPEN;
    Actor_SetScale(&this->actor, 0.01f);
    this->wobbleRot.x = Rand_ZeroOne() * (M_PI * 2);
    this->wobbleRot.z = Rand_ZeroOne() * (M_PI * 2);
    ySin = Math_SinS(this->actor.world.rot.y) * 10.0f;
    yCos = Math_CosS(this->actor.world.rot.y) * 10.0f;
    effectPos.x = this->actor.world.pos.x + ySin;
    effectPos.y = this->actor.world.pos.y + 20.0f;
    effectPos.z = this->actor.world.pos.z + yCos;
    EffectSsGSplash_Spawn(play, &effectPos, NULL, NULL, 1, 550);
    for (i = 0; i < 10; i++) {
        effectPos.x = Rand_CenteredFloat(40.0f) + this->actor.world.pos.x + ySin;
        effectPos.y = Rand_CenteredFloat(10.0f) + this->actor.world.pos.y + 40.0f;
        effectPos.z = Rand_CenteredFloat(40.0f) + this->actor.world.pos.z + yCos;
        effectVelocity.x = ((Rand_ZeroOne() * 3.5f) + 1.0f) * -Math_SinS(this->actor.world.rot.y);
        effectVelocity.z = ((Rand_ZeroOne() * 3.5f) + 1.0f) * -Math_CosS(this->actor.world.rot.y);
        effectVelocity.y = (Rand_ZeroOne() * 6.0f) + 2.0f;
        EffectSsDtBubble_SpawnCustomColor(play, &effectPos, &effectVelocity, &sBubbleAccel, &sBubblePrimColor,
                                          &sBubbleEnvColor, Rand_S16Offset(40, 20), 20, 0);
    }
    Audio_PlayActorSound2(&this->actor,
                          (this->actor.colChkInfo.health == 0) ? NV_MM_SE_EN_SLIME_DEAD : NV_MM_SE_EN_SLIME_DAMAGE);
    this->actionFunc = NvMmSlime_Damaged;
}

static void NvMmSlime_SetupDead(NvMmSlime* this) {
    this->collider.base.acFlags &= ~AC_ON;
    if (this->actor.velocity.y > 0.0f) {
        this->actor.velocity.y = 0.0f;
    }
    Actor_SetScale(&this->actor, 0.01f);
    this->actor.speedXZ = 0.0f;
    this->actionFunc = NvMmSlime_Dead;
}

static void NvMmSlime_Damaged(NvMmSlime* this, PlayState* play) {
    this->timer--;
    Math_StepToF(&this->actor.speedXZ, 0.0f, 1.0f);
    if ((this->timer % 5) == 0) {
        this->wobbleRot.x = Rand_ZeroOne() * (M_PI * 2);
        this->wobbleRot.z = Rand_ZeroOne() * (M_PI * 2);
    }
    if (this->timer == 0) {
        if (this->actor.colChkInfo.health != 0) {
            this->collider.base.acFlags |= AC_ON;
            if ((this->actor.xzDistToPlayer < 280.0f) && !NvMmSlime_StoneMask()) {
                NvMmSlime_SetupTurnToPlayer(this);
            } else {
                NvMmSlime_SetupIdle(this);
            }
        } else {
            SoundSource_PlaySfxAtFixedWorldPos(play, &this->actor.world.pos, 40, NV_MM_SE_EN_SLIME_BREAK);
            NvMmSlime_SetupDead(this);
        }
    }
}

static void NvMmSlime_SetupWaitForRevive(NvMmSlime* this) {
    this->actor.draw = NULL;
    this->actor.flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED;
    this->drawDmgEffAlpha = 0.0f;
    this->actor.gravity = 0.0f;
    this->actor.velocity.y = 0.0f;
    this->actor.speedXZ = 0.0f;
    this->collider.base.ocFlags1 &= ~OC1_ON;
    this->timer = this->reviveTime;
    this->actionFunc = NvMmSlime_WaitForRevive;
}

static void NvMmSlime_Dead(NvMmSlime* this, PlayState* play) {
    Vec3f velocity, effectPos;
    f32 randFloat;
    s32 randSign, i;

    if (Math_StepToF(&this->actor.scale.x, 0.0f, 0.002f)) {
        effectPos.x = this->actor.world.pos.x;
        effectPos.y = this->actor.world.pos.y + 20.0f;
        effectPos.z = this->actor.world.pos.z;
        EffectSsGSplash_Spawn(play, &effectPos, NULL, NULL, 1, 800);
        for (i = 0; i < 15; i++) {
            randFloat = Rand_ZeroOne();
            randSign = (Rand_ZeroOne() < 0.5f) ? -1 : 1;
            velocity.x = randSign * ((randFloat * 2.5f) + 2.0f);
            randFloat = Rand_ZeroOne();
            randSign = (Rand_ZeroOne() < 0.5f) ? -1 : 1;
            velocity.z = randSign * ((randFloat * 2.5f) + 2.0f);
            velocity.y = (Rand_ZeroOne() * 6.0f) + 2.0f;
            EffectSsDtBubble_SpawnCustomColor(play, &effectPos, &velocity, &sBubbleAccel, &sBubblePrimColor,
                                              &sBubbleEnvColor, Rand_S16Offset(40, 20), 20, 0);
        }
        // MM's ITEM00_ARROWS_10, MAGIC_JAR_SMALL, RECOVERY_HEART: OoT's same numbers
        if (this->actor.params == EN_SLIME_TYPE_YELLOW) {
            Item_DropCollectible(play, &this->actor.world.pos, ITEM00_ARROWS_SINGLE);
        } else if (this->actor.params == EN_SLIME_TYPE_GREEN) {
            Item_DropCollectible(play, &this->actor.world.pos, ITEM00_MAGIC_SMALL);
        } else if (this->actor.params == EN_SLIME_TYPE_RED) {
            Item_DropCollectible(play, &this->actor.world.pos, ITEM00_HEART);
        }
        if (getenv("NV_LOG") != NULL) {
            printf("NVMM chuchu: gone (type %d), back in %d frames\n", this->actor.params, this->reviveTime);
            fflush(stdout);
        }
        NvMmSlime_SetupWaitForRevive(this);
    }
    this->actor.scale.y = this->actor.scale.x;
    this->actor.scale.z = this->actor.scale.x;
}

static void NvMmSlime_SetupStun(NvMmSlime* this) {
    this->actor.speedXZ = 0.0f;
    NvMmSlime_KnockbackYaw(this);
    if (this->actor.velocity.y > 0.0f) {
        this->actor.velocity.y = 0.0f;
    }
    this->actionFunc = NvMmSlime_Stun;
}

static void NvMmSlime_Stun(NvMmSlime* this, PlayState* play) {
    this->timer--;
    if (this->timer == 0) {
        NvMmSlime_Thaw(this, play);
        if (this->actor.colChkInfo.health == 0) {
            NvMmSlime_SetupDamaged(this, play, false);
        } else {
            this->actor.world.rot.y = this->actor.shape.rot.y;
            NvMmSlime_SetupMoveInDirection(this);
        }
    }
}

static void NvMmSlime_SetupRevive(NvMmSlime* this) {
    this->actor.draw = NvMmSlime_Draw;
    this->actor.colChkInfo.health = sColChkInfoInit.health;
    this->iceBlockTimer = ICE_BLOCK_UNUSED;
    Math_Vec3f_Copy(&this->actor.world.pos, &this->actor.home.pos);
    this->timer = 0;
    this->actor.colorFilterTimer = 0;
    this->actor.home.rot.y = this->actor.yawTowardsPlayer;
    Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_SLIME_SURFACE);
    this->actor.gravity = -2.0f;
    this->actionFunc = NvMmSlime_Revive;
}

static void NvMmSlime_WaitForRevive(NvMmSlime* this, PlayState* play) {
    if (this->timer == 0) {
        NvMmSlime_SetupRevive(this);
    } else {
        this->timer--;
    }
}

static void NvMmSlime_Revive(NvMmSlime* this, PlayState* play) {
    f32 f1, f2;

    this->timer++;
    if (this->timer == 28) {
        this->actor.flags &= ~ACTOR_FLAG_UPDATE_CULLING_DISABLED;
        this->actor.flags |= ACTOR_FLAG_ATTENTION_ENABLED;
        this->collider.base.acFlags |= AC_ON;
        this->actor.shape.rot.y = this->actor.home.rot.y;
        NvMmSlime_SetupMoveInDirection(this);
    } else {
        if (this->timer < 12) {
            f1 = this->timer * (0.01f / 12.0f);
            this->reviveScale.x = f1;
            this->reviveScale.z = f1;
            this->reviveScale.y = 2.0f * f1;
            this->reviveRotY = this->timer * (0x4000 / 10.0f);
        } else if (this->timer < 20) {
            f1 = (this->timer - 12) * (0.01f / 16.0f);
            f2 = 0.01f + f1;
            this->reviveScale.x = f2;
            this->reviveScale.z = f2;
            this->reviveScale.y = 2.0f * (0.01f - f1);
            this->reviveRotY = this->timer * (0x4000 / 10.0f);
        } else if (this->timer < 24) {
            f1 = (this->timer - 20) * (0.01f / 3.0f);
            f2 = 0.015f - f1;
            this->reviveScale.x = f2;
            this->reviveScale.z = f2;
            this->reviveScale.y = (2.0f * f1) + 0.01f;
            Actor_SetScale(&this->actor, 1.5f * f1);
            this->reviveRotY = ((23 - this->timer) * 7281.778f) + 10922.667f;
            this->actor.shape.rot.y = (28 - this->timer) * (f32)0x1000;
        } else {
            Actor_SetScale(&this->actor, (((28 - this->timer) * 0.1f) + 1.0f) * 0.01f);
            this->reviveScale = (Vec3f){ 0.0f, 0.0f, 0.0f };
            this->actor.shape.rot.y = (28 - this->timer) * (f32)0x1000;
        }
        if (this->timer == 21) {
            this->collider.base.ocFlags1 |= OC1_ON;
        }
        this->reviveRotY += this->actor.home.rot.y;
        this->actor.shape.rot.y += this->actor.home.rot.y;
    }
}

/** MM's Actor_SetDropFlag (OoT's arrows are MM's: the same bits). */
static void NvMmSlime_SetDropFlag(NvMmSlime* this) {
    ColliderInfo* hit = this->collider.info.acHitInfo;
    s32 mmType = (hit != NULL) ? NvMmEnemy_MmDamageType(hit->toucher.dmgFlags) : -1;

    this->actor.dropFlag = (mmType == 11) ? 1 : (mmType == 12) ? 2 : (mmType == 13) ? 0x20 : 0;
}

static void NvMmSlime_UpdateDamage(NvMmSlime* this, PlayState* play) {
    if (!(this->collider.base.acFlags & AC_HIT)) {
        return;
    }
    this->collider.base.acFlags &= ~AC_HIT;
    if (!NvMmEnemy_TakeDamage(&this->actor, &this->collider.info, sDamageTable)) {
        return;
    }
    // frozen: what MM's 0xDB0B3 lets through (not its swords, sticks, nuts, arrows...)
    if (this->drawDmgEffType == NV_MM_DMGEFF_FROZEN_NO_SFX) {
        s32 mmType = NvMmEnemy_MmDamageType(this->collider.info.acHitInfo->toucher.dmgFlags);

        if ((0xDB0B3 >> mmType) & 1) {
            return;
        }
    }
    NvMmSlime_Thaw(this, play);
    if ((this->actor.params == EN_SLIME_TYPE_BLUE) && (this->actor.colChkInfo.damageEffect == DMGEFF_FREEZE)) {
        this->actor.colChkInfo.damage = 0; // (a blue one takes nothing from ice)
    }
    if (Actor_ApplyDamage(&this->actor) == 0) {
        NvMmSlime_SetDropFlag(this);
        Enemy_StartFinishingBlow(play, &this->actor);
        this->actor.flags &= ~ACTOR_FLAG_ATTENTION_ENABLED;
    }
    if (this->actor.colChkInfo.damageEffect == DMGEFF_BLUNT) {
        NvMmSlime_SetupReactToBluntHit(this);
    } else if (this->actor.colChkInfo.damageEffect == DMGEFF_STUN) {
        this->timer = 40;
        Actor_SetColorFilter(&this->actor, 0, 255, 0x2000, 40);
        Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_COMMON_FREEZE);
        NvMmSlime_SetupStun(this);
    } else if (this->actor.colChkInfo.damageEffect != DMGEFF_HOOKSHOT) {
        if (this->actor.colChkInfo.damageEffect == DMGEFF_FREEZE) {
            if (this->actor.params == EN_SLIME_TYPE_BLUE) {
                // MM's ice block (Obj_Iceblock) isn't here: MM's own path when it can't be made
                NvMmSlime_SetupIdle(this);
            } else {
                NvMmSlime_Freeze(this);
                if (this->actor.colChkInfo.health == 0) {
                    this->timer = 3;
                    this->collider.base.acFlags &= ~AC_ON;
                }
                NvMmSlime_SetupStun(this);
            }
        } else {
            if (this->actor.colChkInfo.damageEffect == DMGEFF_LIGHT) {
                this->drawDmgEffAlpha = 4.0f;
                this->drawDmgEffScale = 0.4f;
                this->drawDmgEffType = NV_MM_DMGEFF_LIGHT_ORBS;
            } else if (this->actor.colChkInfo.damageEffect == DMGEFF_ELECTRIC) {
                this->drawDmgEffType = NV_MM_DMGEFF_ELECTRIC_SPARKS_LARGE;
                this->drawDmgEffAlpha = 4.0f;
                this->drawDmgEffScale = 0.4f;
            }
            NvMmSlime_SetupDamaged(this, play, true);
        }
    }
}

void NvMmSlime_Update(Actor* thisx, PlayState* play) {
    NvMmSlime* this = (NvMmSlime*)thisx;

    NvMmSlime_UpdateDamage(this, play);
    this->actionFunc(this, play);
    thisx->shape.shadowAlpha = this->iceBlockTimer;
    if (this->iceBlockTimer == ICE_BLOCK_UNUSED) {
        if (thisx->scale.y > 0.0001f) {
            thisx->targetArrowOffset = 60.0f / thisx->scale.y;
        }
        if (this->collider.base.ocFlags1 & OC1_ON) {
            Actor_MoveXZGravity(thisx);
            Actor_UpdateBgCheckInfo(play, thisx, 20.0f, 35.0f, 40.0f, 1 | 4 | 8 | 0x10);
        }
        Collider_UpdateCylinder(thisx, &this->collider);
        this->collider.dim.radius = sCylinderInit.dim.radius * (100.0f * thisx->scale.z);
        this->collider.dim.height = sCylinderInit.dim.height * (100.0f * thisx->scale.y);
        if (this->actionFunc == NvMmSlime_Jump) {
            CollisionCheck_SetAT(play, &play->colChkCtx, &this->collider.base);
        }
        if (this->collider.base.acFlags & AC_ON) {
            CollisionCheck_SetAC(play, &play->colChkCtx, &this->collider.base);
        }
        // (MM leaves the player out while PLAYER_STATE3_100: none of OoT's moves is it)
        this->collider.base.ocFlags1 |= OC1_TYPE_PLAYER;
        if (this->collider.base.ocFlags1 & OC1_ON) {
            CollisionCheck_SetOC(play, &play->colChkCtx, &this->collider.base);
        }
        Actor_SetFocus(thisx, 15.0f);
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

static Color_RGBA8 sPrimColors[EN_SLIME_TYPE_MAX] = {
    { 255, 255, 255, 255 },
    { 255, 255, 0, 255 },
    { 255, 255, 200, 255 },
    { 225, 200, 255, 255 },
};

static Color_RGBA8 sEnvColors[EN_SLIME_TYPE_MAX] = {
    { 140, 255, 195, 255 },
    { 50, 255, 0, 255 },
    { 255, 180, 0, 255 },
    { 255, 50, 155, 255 },
};

static Vec3f sBodyPartPosOffsets[BODYPART_MAX] = {
    { 2000.0f, 2000.0f, 0.0f }, { -1500.0f, 2500.0f, -500.0f }, { -500.0f, 1000.0f, 2500.0f },
    { 0.0f, 4000.0f, 0.0f },    { 0.0f, 2000.0f, -2000.0f },
};

// MM's Scene_SetRenderModeXlu render modes (segment 0x0C of the eyes)
static Gfx sRenderModeSetNoneDL[] = {
    gsSPEndDisplayList(),
};
static Gfx sRenderModeSetXluSingleCycleDL[] = {
    gsDPSetRenderMode(AA_EN | Z_CMP | IM_RD | CLR_ON_CVG | CVG_DST_WRAP | ZMODE_XLU | FORCE_BL |
                          GBL_c1(G_BL_CLR_IN, G_BL_0, G_BL_CLR_IN, G_BL_1),
                      G_RM_AA_ZB_XLU_SURF2),
    gsSPEndDisplayList(),
};

/** MM's AnimatedMat_Draw of gChuchuSlimeFlowTexAnim: a two-texture scroll on segment 0x0A (from the ROM:
 *  tile 0 still, 64x64; tile 1 one texel a frame, 32x32), on both lists as MM's. */
static void NvMmSlime_SlimeFlow(PlayState* play) {
    u32 frames = play->gameplayFrames;
    Gfx* scroll;

    OPEN_DISPS(play->state.gfxCtx);
    scroll = Gfx_TwoTexScroll(play->state.gfxCtx, 0, 0, 0, 64, 64, 1, 0, -(s32)(1 * frames), 32, 32);
    gSPSegment(POLY_OPA_DISP++, 0x0A, scroll);
    gSPSegment(POLY_XLU_DISP++, 0x0A, scroll);
    CLOSE_DISPS(play->state.gfxCtx);
}

void NvMmSlime_Draw(Actor* thisx, PlayState* play) {
    NvMmSlime* this = (NvMmSlime*)thisx;
    Vec3f wobbleScale;
    Color_RGBA8* primColor;
    Color_RGBA8* envColor;
    s32 i;

    OPEN_DISPS(play->state.gfxCtx);
    Gfx_SetupDL_25Opa(play->state.gfxCtx);
    Gfx_SetupDL_25Xlu(play->state.gfxCtx);
    func_8002ED80(thisx, play, 0); // MM's func_800B8118
    if (this->iceBlockTimer != ICE_BLOCK_UNUSED) {
        gSPSegment(POLY_XLU_DISP++, 0x0A, sActorSetupOpaDL);
        gDPSetPrimColor(POLY_XLU_DISP++, 0, 170, 255, 255, 255, 255);
        gDPSetEnvColor(POLY_XLU_DISP++, 150, 255, 255, this->iceBlockTimer);
    } else {
        primColor = &sPrimColors[thisx->params];
        envColor = &sEnvColors[thisx->params];
        NvMmSlime_SlimeFlow(play);
        gDPSetPrimColor(POLY_XLU_DISP++, 0, 100, primColor->r, primColor->g, primColor->b, primColor->a);
        gDPSetEnvColor(POLY_XLU_DISP++, envColor->r, envColor->g, envColor->b, 255);
    }
    if (this->actionFunc == NvMmSlime_Damaged) {
        wobbleScale.x = 1.0f - (Math_SinF((f32)this->timer * (M_PI / 2)) * 0.3f);
        wobbleScale.y = (Math_SinF((f32)this->timer * (M_PI / 2)) * 0.3f) + 1.0f;
        wobbleScale.z = 1.0f - (Math_CosF((f32)this->timer * (M_PI / 2)) * 0.3f);
        Matrix_RotateX(this->wobbleRot.x, MTXMODE_APPLY);
        Matrix_RotateZ(this->wobbleRot.z, MTXMODE_APPLY);
        Matrix_Scale(wobbleScale.x, wobbleScale.y, wobbleScale.z, MTXMODE_APPLY);
        Matrix_RotateZ(-this->wobbleRot.z, MTXMODE_APPLY);
        Matrix_RotateX(-this->wobbleRot.x, MTXMODE_APPLY);
    }
    gSPMatrix(POLY_XLU_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    gSPDisplayList(POLY_XLU_DISP++, (Gfx*)SLIME("gChuchuBodyDL"));
    if (this->iceBlockTimer == ICE_BLOCK_UNUSED) {
        gSPSegment(POLY_OPA_DISP++, 0x0C, sRenderModeSetNoneDL); // (MM's Scene_SetRenderModeXlu(play, 0, 1))
        gSPSegment(POLY_OPA_DISP++, 0x09, SEGMENTED_TO_VIRTUAL(sEyeTextures[this->eyeTexIndex]));
        gDPSetEnvColor(POLY_OPA_DISP++, 0, 30, 70, 255);
        gSPMatrix(POLY_OPA_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
        gSPDisplayList(POLY_OPA_DISP++, (Gfx*)SLIME("gChuchuEyesDL"));
    } else {
        gSPSegment(POLY_XLU_DISP++, 0x0C, sRenderModeSetXluSingleCycleDL); // (Scene_SetRenderModeXlu(play, 1, 2))
        gSPSegment(POLY_XLU_DISP++, 0x09, SEGMENTED_TO_VIRTUAL(sEyeTextures[this->eyeTexIndex]));
        gSPMatrix(POLY_XLU_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
        gSPDisplayList(POLY_XLU_DISP++, (Gfx*)SLIME("gChuchuEyesDL"));
    }
    for (i = 0; i < BODYPART_MAX; i++) {
        Matrix_MultVec3f(&sBodyPartPosOffsets[i], &this->bodyPartsPos[i]);
    }
    if (this->actionFunc == NvMmSlime_Revive) {
        Matrix_Translate(thisx->world.pos.x, thisx->world.pos.y, thisx->world.pos.z, MTXMODE_NEW);
        Matrix_RotateY(BINANG_TO_RAD(this->reviveRotY), MTXMODE_APPLY);
        Matrix_Scale(this->reviveScale.x, this->reviveScale.y, this->reviveScale.z, MTXMODE_APPLY);
        gSPMatrix(POLY_XLU_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
        gSPDisplayList(POLY_XLU_DISP++, (Gfx*)SLIME("gChuchuPuddleDL"));
    }
    if ((thisx->params != EN_SLIME_TYPE_BLUE) && (thisx->scale.x > 0.0f)) {
        POLY_OPA_DISP = Play_SetFog(play, POLY_OPA_DISP);
        POLY_OPA_DISP = Gfx_SetupDL_66(POLY_OPA_DISP);
        Matrix_Translate(thisx->world.pos.x, thisx->world.pos.y + (2000.0f * thisx->scale.y), thisx->world.pos.z,
                         MTXMODE_NEW);
        Matrix_Scale(0.03f, 0.03f, 0.03f, MTXMODE_APPLY);
        gSPSegment(POLY_OPA_DISP++, 0x08, SEGMENTED_TO_VIRTUAL(this->itemDropTex));
        gSPMatrix(POLY_OPA_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
        gSPDisplayList(POLY_OPA_DISP++, (Gfx*)KEEP("gItemDropDL"));
    }
    NvMmEnemy_DrawDamageEffects(play, thisx, this->bodyPartsPos, BODYPART_MAX, this->drawDmgEffScale,
                                this->drawDmgEffFrozenSteamScale, this->drawDmgEffAlpha, this->drawDmgEffType);
    CLOSE_DISPS(play->state.gfxCtx);
}
