/*
 * Nightmareverse: MM's Boes, black and white (En_Mkk, MM id 0x164), ported closely (mm/README.md "The
 * grottos"). MM's model (object_mkk: billboarded puffs; a black one trails two more). Faded in, a Boe hops
 * towards Link in short runs (away from him when he's caught), and jumps at him when it faces him close by;
 * any hit pops it: it flies off, bounces and goes up in smoke (a drop from MM's table by its rot.z). Params as
 * MM's: & 1 white; & 2 fades in fast; & 4 comes back after dying; (>> 8) & 0xFF, if not 0 or 0xFF, the
 * distance (x4) within which it appears, its rot.x the frames it waits first.
 *
 * Adapted from MM: MM's ColliderSphere as a one-sphere JntSph; damage MM's way (NvMmEnemy_TakeDamage: a hit
 * MM's table ignores is ignored); OoT's dust (func_8002829C for MM's func_800B0DE0) and smoke
 * (EffectSsDeadDb_Spawn); MM's knockback yaw (NvMmEnemy_KnockbackYawFrom for func_800BE568); OoT's setup
 * display lists for MM's gSetupDLs. MM's Deku-in-a-flower state is OoT's nothing; MM's "grabbed" is OoT's
 * PLAYER_STATE2 bit 7. Not yet (mm/BACKLOG.md): Tatl's hint.
 */
#include "global.h"
#include "nv_mm_sfx.h"
#include "nv_mm_enemy.h"

MtxF* Matrix_GetCurrent(void);

#define MKK(name) ((Gfx*)("__OTR__mm/objects/object_mkk/" name))

#define ENMKK_GET_2(thisx) ((thisx)->params & 2)
#define ENMKK_GET_4(thisx) ((thisx)->params & 4)
#define ENMKK_GET_FF00(thisx) (((thisx)->params >> 8) & 0xFF)

#define BGCHECKFLAG_GROUND 1

struct NvMmMkk;
typedef void (*NvMmMkkFunc)(struct NvMmMkk*, PlayState*);

typedef struct NvMmMkk {
    Actor actor;
    NvMmMkkFunc actionFunc;
    u8 primColorSelect;
    u8 unk_149;
    u8 alpha;
    u8 unk_14B;
    u8 unk_14C;
    s16 unk_14E;
    s16 unk_150;
    s16 unk_152;
    Vec3f unk_154;
    Vec3f unk_160;
    Vec3f unk_16C;
    f32 unk_178;
    ColliderJntSph collider; // MM's ColliderSphere
    ColliderJntSphElement colliderElements[1];
} NvMmMkk;

const size_t gNvMmMkkSize = sizeof(NvMmMkk);

void NvMmMkk_Update(Actor* thisx, PlayState* play);
void NvMmMkk_Draw(Actor* thisx, PlayState* play);
static void func_80A4E100(NvMmMkk* this, PlayState* play);
static void func_80A4E1F0(NvMmMkk* this, PlayState* play);
static void func_80A4E2E8(NvMmMkk* this, PlayState* play);
static void func_80A4E60C(NvMmMkk* this, PlayState* play);
static void func_80A4E72C(NvMmMkk* this, PlayState* play);
static void func_80A4EE48(NvMmMkk* this, PlayState* play);
static void func_80A4EF74(NvMmMkk* this, PlayState* play);
static void func_80A4E0CC(NvMmMkk* this);
static void func_80A4E190(NvMmMkk* this);
static void func_80A4E2B8(NvMmMkk* this);
static void func_80A4E58C(NvMmMkk* this);
static void func_80A4EDF0(NvMmMkk* this);
static void func_80A4EEF4(NvMmMkk* this);
static void func_80A4F16C(Actor* thisx, PlayState* play);
static void func_80A4F4C8(Actor* thisx, PlayState* play);

static Vec3f sZeroVec = { 0.0f, 0.0f, 0.0f };

static ColliderJntSphElementInit sJntSphElementsInit[1] = {
    { { ELEMTYPE_UNK0, { 0xF7CFFFFF, 0x00, 0x04 }, { 0xF7CFFFFF, 0x00, 0x00 }, TOUCH_ON | TOUCH_SFX_HARD, BUMP_ON,
        OCELEM_ON },
      { 1, { { 0, 0, 0 }, 15 }, 100 } },
};

static ColliderJntSphInit sJntSphInit = {
    { COLTYPE_HIT3, AT_NONE | AT_TYPE_ENEMY, AC_NONE | AC_TYPE_PLAYER, OC1_ON | OC1_TYPE_ALL, OC2_TYPE_1,
      COLSHAPE_JNTSPH },
    ARRAY_COUNT(sJntSphElementsInit),
    sJntSphElementsInit,
};

static const u8 sDamageTable[32] = {
    NV_MM_DMG_ENTRY(1, 0), NV_MM_DMG_ENTRY(1, 0), NV_MM_DMG_ENTRY(1, 0), NV_MM_DMG_ENTRY(1, 0),
    NV_MM_DMG_ENTRY(1, 0), NV_MM_DMG_ENTRY(1, 0), NV_MM_DMG_ENTRY(0, 0), NV_MM_DMG_ENTRY(1, 0),
    NV_MM_DMG_ENTRY(1, 0), NV_MM_DMG_ENTRY(1, 0), NV_MM_DMG_ENTRY(1, 0), NV_MM_DMG_ENTRY(2, 0),
    NV_MM_DMG_ENTRY(2, 0), NV_MM_DMG_ENTRY(2, 0), NV_MM_DMG_ENTRY(1, 0), NV_MM_DMG_ENTRY(1, 0),
    NV_MM_DMG_ENTRY(1, 0), NV_MM_DMG_ENTRY(2, 0), NV_MM_DMG_ENTRY(1, 0), NV_MM_DMG_ENTRY(1, 0),
    NV_MM_DMG_ENTRY(0, 0), NV_MM_DMG_ENTRY(0, 0), NV_MM_DMG_ENTRY(1, 0), NV_MM_DMG_ENTRY(1, 0),
    NV_MM_DMG_ENTRY(1, 0), NV_MM_DMG_ENTRY(0, 0), NV_MM_DMG_ENTRY(0, 0), NV_MM_DMG_ENTRY(0, 0),
    NV_MM_DMG_ENTRY(0, 0), NV_MM_DMG_ENTRY(0, 0), NV_MM_DMG_ENTRY(0, 0), NV_MM_DMG_ENTRY(1, 0),
};

static InitChainEntry sInitChain[] = {
    ICHAIN_F32_DIV1000(gravity, -500, ICHAIN_CONTINUE),
    ICHAIN_F32(minVelocityY, -5, ICHAIN_CONTINUE),
    ICHAIN_F32(targetArrowOffset, 3000, ICHAIN_STOP),
};

static Color_RGBA8 D_80A4F780 = { 250, 250, 250, 255 };
static Color_RGBA8 D_80A4F784 = { 180, 180, 180, 255 };
static Vec3f D_80A4F788 = { 0.0f, 0.45f, 0.0f };
static Color_RGBA8 sEffPrimColors[] = { { 50, 50, 50, 255 }, { 255, 255, 255, 255 } };
static Color_RGBA8 sEffEnvColors[] = { { 200, 200, 200, 255 }, { 255, 255, 255, 255 } };

typedef struct {
    Gfx* materialDL;
    Gfx* modelDL;
    Gfx* endDL;
    Gfx* eyesDL;
} NvMmMkkModelInfo;

static NvMmMkkModelInfo sBoeModelInfo[] = {
    { MKK("gBlackBoeBodyMaterialDL"), MKK("gBlackBoeBodyModelDL"), MKK("gBlackBoeEndDL"), MKK("gBlackBoeEyesDL") },
    { MKK("gWhiteBoeBodyMaterialDL"), MKK("gWhiteBoeBodyModelDL"), MKK("gWhiteBoeEndDL"), MKK("gWhiteBoeEyesDL") },
};

static Color_RGBA8 D_80A4F7C4[] = {
    { 255, 255, 255, 255 }, { 128, 128, 128, 255 }, { 0, 0, 0, 255 },
    { 0, 0, 0, 255 },       { 128, 128, 128, 255 }, { 255, 255, 255, 255 },
};

// MM's gActorSetupOpaDL
static Gfx sActorSetupOpaDL[] = {
    gsDPSetRenderMode(G_RM_FOG_SHADE_A, G_RM_AA_ZB_OPA_SURF2),
    gsSPEndDisplayList(),
};

static ColliderJntSphElement* NvMmMkk_Elem(NvMmMkk* this) {
    return &this->collider.elements[0];
}

void NvMmMkk_Init(Actor* thisx, PlayState* play) {
    NvMmMkk* this = (NvMmMkk*)thisx;
    ColliderJntSphElementInit elem = sJntSphElementsInit[0];
    ColliderJntSphInit init = sJntSphInit;
    s32 paramsFF00;
    s32 params2;

    Actor_ProcessInitChain(&this->actor, sInitChain);
    elem.info.bumper.dmgFlags = NvMmEnemy_OotDmgFlags(elem.info.bumper.dmgFlags);
    init.elements = &elem;
    Collider_InitJntSph(play, &this->collider);
    Collider_SetJntSph(play, &this->collider, &this->actor, &init, this->colliderElements);
    NvMmMkk_Elem(this)->dim.worldSphere.radius = elem.dim.modelSphere.radius;
    // MM's sColChkInfoInit: health 1, cylinder 15 x 30, mass 10
    this->actor.colChkInfo.damageTable = &gNvMmNoDamageTable;
    this->actor.colChkInfo.health = 1;
    this->actor.colChkInfo.cylRadius = 15;
    this->actor.colChkInfo.cylHeight = 30;
    this->actor.colChkInfo.mass = 10;
    ActorShape_Init(&this->actor.shape, 1000.0f, NULL, 0.0f);

    this->primColorSelect = 0;
    this->unk_149 = 0;
    this->unk_152 = (this->actor.shape.rot.x >= 0) ? this->actor.shape.rot.x : this->actor.shape.rot.x * -0x50;
    this->unk_14C = CLAMP(this->actor.shape.rot.z, 0, 16);
    this->actor.shape.rot.z = 0;
    this->actor.world.rot.z = 0;
    this->actor.shape.rot.x = 0;
    this->actor.world.rot.x = 0;
    Math_Vec3f_Copy(&this->unk_154, &this->actor.world.pos);
    Math_Vec3f_Copy(&this->unk_160, &this->actor.world.pos);
    this->unk_14B = ENMKK_GET_4(thisx) ? 8 : 0;

    paramsFF00 = ENMKK_GET_FF00(&this->actor);
    params2 = ENMKK_GET_2(&this->actor);
    this->actor.params &= 1;

    if ((paramsFF00 == 0) || (paramsFF00 == 255)) {
        func_80A4E0CC(this);
        this->unk_178 = 30000.0f;
        if (params2 > 0) {
            this->unk_14B |= 4;
        }
    } else {
        this->unk_178 = paramsFF00 * 40.0f * 0.1f;
        func_80A4EDF0(this);
        this->unk_14E = 0;
    }
}

void NvMmMkk_Destroy(Actor* thisx, PlayState* play) {
    NvMmMkk* this = (NvMmMkk*)thisx;

    Collider_DestroyJntSph(play, &this->collider);
}

/** MM's func_80A4E0CC: fading in. */
static void func_80A4E0CC(NvMmMkk* this) {
    this->alpha = 0;
    this->unk_14B |= 3;
    this->actor.flags &= ~ACTOR_FLAG_ATTENTION_ENABLED;
    this->actionFunc = func_80A4E100;
}

static void func_80A4E100(NvMmMkk* this, PlayState* play) {
    s32 newAlpha = this->alpha + ((this->unk_14B & 4) ? 15 : 5);

    if (newAlpha >= 255) {
        this->primColorSelect = 3;
        this->collider.base.acFlags |= AC_ON;
        this->alpha = 255;
        this->actor.flags |= ACTOR_FLAG_ATTENTION_ENABLED;
        this->actor.shape.rot.y = this->actor.yawTowardsPlayer;
        this->unk_14B &= ~4;
        func_80A4E190(this);
    } else {
        this->alpha = newAlpha;
    }
}

static void func_80A4E190(NvMmMkk* this) {
    this->unk_14E = (s32)(Rand_ZeroOne() * 20.0f) + 10;
    if (this->unk_149 != 0) {
        this->unk_149--;
    }
    this->actionFunc = func_80A4E1F0;
}

static void func_80A4E1F0(NvMmMkk* this, PlayState* play) {
    this->unk_14E--;
    if (this->unk_14E == 0) {
        func_80A4E2B8(this);
    }
}

/** MM's func_80A4E22C: a white one's dust as it runs. */
static void func_80A4E22C(NvMmMkk* this, PlayState* play) {
    Vec3f pos;

    pos.x = this->actor.world.pos.x;
    pos.y = this->actor.world.pos.y + 15.0f;
    pos.z = this->actor.world.pos.z;
    func_8002829C(play, &pos, &sZeroVec, &D_80A4F788, &D_80A4F780, &D_80A4F784, 350, 20);
}

static void func_80A4E2B8(NvMmMkk* this) {
    this->unk_14E = 30;
    this->unk_150 = this->actor.shape.rot.y;
    this->unk_14B &= ~1;
    this->actionFunc = func_80A4E2E8;
}

/** MM's func_80A4E2E8: a run (towards Link; home with the Stone Mask; away while he's caught). */
static void func_80A4E2E8(NvMmMkk* this, PlayState* play) {
    Player* player = GET_PLAYER(play);
    s32 stopped;
    s32 stoneMask = (NvMmMask_Worn() == MM_PLAYER_MASK_STONE);

    this->unk_14E--;
    if ((this->actor.params == 1) && (this->actor.bgCheckFlags & BGCHECKFLAG_GROUND) && (this->actor.speedXZ > 2.5f) &&
        ((play->gameplayFrames % 3) == 0)) {
        func_80A4E22C(this, play);
    }
    if (this->unk_14E > 0) {
        Math_StepToF(&this->actor.speedXZ, 5.0f, 0.7f);
        stopped = false;
    } else {
        stopped = Math_StepToF(&this->actor.speedXZ, 0.0f, 0.7f);
    }
    if (stoneMask) { // (MM: or a Deku in his flower)
        Math_ScaledStepToS(&this->unk_150, Actor_WorldYawTowardPoint(&this->actor, &this->actor.home.pos), 0x400);
    } else if ((player->stateFlags2 & (1 << 7)) || (player->actor.freezeTimer > 0)) {
        Math_ScaledStepToS(&this->unk_150, this->actor.yawTowardsPlayer + 0x8000, 0x400);
    } else {
        Math_ScaledStepToS(&this->unk_150, this->actor.yawTowardsPlayer, 0x400);
    }
    this->actor.shape.rot.y =
        (s32)(Math_SinF(this->unk_14E * ((2 * M_PI) / 15)) * (614.4f * this->actor.speedXZ)) + this->unk_150;
    Actor_PlaySfx_Flagged(&this->actor, NV_MM_SE_EN_KUROSUKE_MOVE - SFX_FLAG);
    if (stopped) {
        this->unk_14B &= ~2;
        func_80A4E190(this);
    } else if ((this->unk_149 == 0) && !stoneMask && (this->actor.bgCheckFlags & BGCHECKFLAG_GROUND) &&
               Actor_IsFacingPlayer(&this->actor, 0x1800) && (this->actor.xzDistToPlayer < 120.0f) &&
               (fabsf(this->actor.yDistToPlayer) < 100.0f)) {
        func_80A4E58C(this);
    }
}

/** MM's func_80A4E58C: a jump at Link. */
static void func_80A4E58C(NvMmMkk* this) {
    this->unk_14B |= 1;
    this->actor.speedXZ = 3.0f;
    this->actor.velocity.y = 5.0f;
    Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_KUROSUKE_ATTACK);
    this->collider.base.atFlags |= AT_ON;
    Math_ScaledStepToS(&this->actor.shape.rot.y, this->actor.yawTowardsPlayer, 0x800);
    this->actionFunc = func_80A4E60C;
}

static void func_80A4E60C(NvMmMkk* this, PlayState* play) {
    if (this->collider.base.atFlags & AT_HIT) {
        this->collider.base.atFlags &= ~(AT_ON | AT_HIT);
    }
    if ((this->actor.velocity.y < 0.0f) && (this->actor.bgCheckFlags & BGCHECKFLAG_GROUND)) {
        this->unk_149 = 2;
        this->collider.base.atFlags &= ~AT_ON;
        func_80A4E2B8(this);
    }
}

/** MM's func_80A4E67C: hit: off it flies. */
static void func_80A4E67C(NvMmMkk* this) {
    this->unk_14B |= 1;
    this->actor.flags &= ~ACTOR_FLAG_ATTENTION_ENABLED;
    this->collider.base.acFlags &= ~AC_ON;
    this->actor.flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED;
    Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_PO_DEAD);
    this->alpha = 254;
    NvMmEnemy_KnockbackYawFrom(&this->actor, this->collider.base.ac, &NvMmMkk_Elem(this)->info);
    this->actor.speedXZ = 7.0f;
    this->actor.shape.rot.y = this->actor.world.rot.y;
    this->actor.velocity.y = 5.0f;
    this->actor.gravity = -1.3f;
    this->actor.bgCheckFlags &= ~BGCHECKFLAG_GROUND;
    this->actionFunc = func_80A4E72C;
}

static void func_80A4E72C(NvMmMkk* this, PlayState* play) {
    Vec3f pos;
    Color_RGBA8* prim;
    Color_RGBA8* env;

    if (this->actor.bgCheckFlags & BGCHECKFLAG_GROUND) {
        if (this->actor.velocity.y > -1.0f) {
            pos.x = this->actor.world.pos.x;
            pos.y = this->actor.world.pos.y + 15.0f;
            pos.z = this->actor.world.pos.z;
            prim = &sEffPrimColors[this->actor.params];
            env = &sEffEnvColors[this->actor.params];
            EffectSsDeadDb_Spawn(play, &pos, &sZeroVec, &sZeroVec, 0x46, 4, prim->r, prim->g, prim->b, prim->a,
                                 env->r, env->g, env->b, 1, 0xC, false);
            Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_EXTINCT);
            if (this->unk_14C != 0) {
                NvMmEnemy_DropRandom(play, &this->actor, &this->actor.world.pos, this->unk_14C * 0x10);
            }
            func_80A4EEF4(this);
        } else {
            this->actor.velocity.y *= -0.8f;
            this->actor.bgCheckFlags &= ~BGCHECKFLAG_GROUND;
        }
    }
}

/** MM's func_80A4E84C: a black one's two trailing puffs. */
static void func_80A4E84C(NvMmMkk* this) {
    if (this->unk_14B & 3) {
        Vec3f prev;
        f32 d = Math_Vec3f_DistXYZ(&this->actor.world.pos, &this->actor.prevPos);

        Math_Vec3f_Copy(&prev, &this->unk_154);
        if (d < 0.001f) {
            Math_Vec3f_Copy(&this->unk_154, &this->actor.prevPos);
        } else {
            d = 1.0f / d;
            this->unk_154.x = ((this->actor.prevPos.x - this->actor.world.pos.x) * d * 10.0f) + this->actor.world.pos.x;
            this->unk_154.y = ((this->actor.prevPos.y - this->actor.world.pos.y) * d * 10.0f) + this->actor.world.pos.y;
            this->unk_154.z = ((this->actor.prevPos.z - this->actor.world.pos.z) * d * 10.0f) + this->actor.world.pos.z;
        }
        d = Math_Vec3f_DistXYZ(&this->unk_154, &prev);
        if (d < 0.001f) {
            Math_Vec3f_Copy(&this->unk_160, &prev);
        } else {
            d = 1.0f / d;
            this->unk_160.x = ((prev.x - this->unk_154.x) * d * 12.0f) + this->unk_154.x;
            this->unk_160.y = ((prev.y - this->unk_154.y) * d * 12.0f) + this->unk_154.y;
            this->unk_160.z = ((prev.z - this->unk_154.z) * d * 12.0f) + this->unk_154.z;
        }
    } else {
        s32 wiggle = (s32)(1228.8f * this->actor.speedXZ * Math_SinF(this->unk_14E * (M_PI / 5)));

        this->unk_160.y = this->unk_154.y;
        this->unk_154.y = this->actor.world.pos.y;
        this->unk_154.x = this->actor.world.pos.x - 10.0f * Math_SinS(this->actor.shape.rot.y + wiggle);
        this->unk_154.z = this->actor.world.pos.z - 10.0f * Math_CosS(this->actor.shape.rot.y + wiggle);
        this->unk_160.x = this->unk_154.x - 12.0f * Math_SinS(this->actor.shape.rot.y - wiggle);
        this->unk_160.z = this->unk_154.z - 12.0f * Math_CosS(this->actor.shape.rot.y - wiggle);
    }
}

static void func_80A4EBBC(NvMmMkk* this, PlayState* play) {
    if (this->collider.base.acFlags & AC_HIT) {
        this->collider.base.acFlags &= ~AC_HIT;
        // MM's collision lets through no hit its table refuses (no damage, no effect)
        if (!NvMmEnemy_TakeDamage(&this->actor, &NvMmMkk_Elem(this)->info, sDamageTable)) {
            return;
        }
        NvMmEnemy_SetDropFlag(&this->actor, &NvMmMkk_Elem(this)->info);
        Enemy_StartFinishingBlow(play, &this->actor);
        func_80A4E67C(this);
    }
}

void NvMmMkk_Update(Actor* thisx, PlayState* play) {
    NvMmMkk* this = (NvMmMkk*)thisx;
    Player* player;
    Sphere16* sph;

    if (this->primColorSelect > 0) {
        this->primColorSelect--;
    } else if ((Rand_ZeroOne() < 0.075f) && (this->actor.params != 1)) {
        this->primColorSelect = 6;
    }
    func_80A4EBBC(this, play);
    this->actionFunc(this, play);
    this->actor.world.rot.y = this->actor.shape.rot.y;
    Actor_MoveXZGravity(&this->actor);
    Actor_UpdateBgCheckInfo(play, &this->actor, 20.0f, 20.0f, 20.0f, 1 | 4 | 8 | 0x10);
    if (this->actor.params == 0) {
        func_80A4E84C(this);
    }
    if (Actor_IsFacingPlayer(&this->actor, 0x3000)) {
        player = GET_PLAYER(play);
        this->actor.shape.rot.x = Actor_WorldPitchTowardPoint(&this->actor, &player->actor.focus.pos);
        this->actor.shape.rot.x = CLAMP(this->actor.shape.rot.x, -0x1800, 0x1800);
    }
    Actor_SetFocus(&this->actor, 10.0f);
    sph = &NvMmMkk_Elem(this)->dim.worldSphere;
    sph->center.x = this->actor.focus.pos.x;
    sph->center.y = this->actor.focus.pos.y;
    sph->center.z = this->actor.focus.pos.z;
    if (this->collider.base.atFlags & AT_ON) {
        CollisionCheck_SetAT(play, &play->colChkCtx, &this->collider.base);
    }
    if (this->collider.base.acFlags & AC_ON) {
        CollisionCheck_SetAC(play, &play->colChkCtx, &this->collider.base);
    }
    CollisionCheck_SetOC(play, &play->colChkCtx, &this->collider.base);
}

/** MM's func_80A4EDF0: unseen, waiting for Link to come within its distance. */
static void func_80A4EDF0(NvMmMkk* this) {
    this->alpha = 0;
    this->unk_14B |= 3;
    this->actor.flags &= ~ACTOR_FLAG_ATTENTION_ENABLED;
    this->actor.draw = NULL;
    this->actor.update = func_80A4F16C;
    this->actor.gravity = -0.5f;
    this->unk_14E = this->unk_152;
    this->actionFunc = func_80A4EE48;
}

static void func_80A4EE48(NvMmMkk* this, PlayState* play) {
    if (this->unk_14E > 0) {
        this->unk_14E--;
        if (this->unk_14E == 0) {
            this->actor.flags &= ~ACTOR_FLAG_UPDATE_CULLING_DISABLED;
        }
    } else if ((this->actor.xzDistToPlayer < this->unk_178) && (NvMmMask_Worn() != MM_PLAYER_MASK_STONE)) {
        this->actor.update = NvMmMkk_Update;
        this->actor.draw = NvMmMkk_Draw;
        this->actor.flags &= ~ACTOR_FLAG_UPDATE_CULLING_DISABLED;
        func_80A4E0CC(this);
    }
}

/** MM's func_80A4EEF4: going up in smoke. */
static void func_80A4EEF4(NvMmMkk* this) {
    Math_Vec3f_Copy(&this->unk_16C, &this->actor.world.pos);
    Math_Vec3f_Copy(&this->unk_154, &this->actor.world.pos);
    Math_Vec3f_Copy(&this->unk_160, &this->actor.world.pos);
    Actor_SetScale(&this->actor, 0.005f);
    this->actor.update = func_80A4F16C;
    this->actor.draw = func_80A4F4C8;
    this->actionFunc = func_80A4EF74;
}

static void func_80A4EF74(NvMmMkk* this, PlayState* play) {
    s32 newAlpha = this->alpha - 20;

    if (newAlpha <= 0) {
        if (this->unk_14B & 8) { // one that comes back: home, to wait again
            Actor_SetScale(&this->actor, 0.01f);
            this->primColorSelect = 0;
            this->unk_149 = 0;
            Math_Vec3f_Copy(&this->actor.world.pos, &this->actor.home.pos);
            Math_Vec3f_Copy(&this->unk_154, &this->actor.world.pos);
            Math_Vec3f_Copy(&this->unk_160, &this->actor.world.pos);
            this->actor.speedXZ = 0.0f;
            this->actor.velocity.y = 0.0f;
            func_80A4EDF0(this);
        } else {
            Actor_Kill(&this->actor);
        }
    } else {
        this->alpha = newAlpha;
        this->actor.world.pos.x += 0.3f + (3.0f * Rand_ZeroOne());
        this->actor.world.pos.y += 0.5f + (3.5f * Rand_ZeroOne());
        this->unk_16C.x -= 0.3f + (3.0f * Rand_ZeroOne());
        this->unk_16C.y += 0.5f + (3.5f * Rand_ZeroOne());
        this->unk_154.z += 0.3f + (3.0f * Rand_ZeroOne());
        this->unk_154.y += 0.5f + (3.5f * Rand_ZeroOne());
        this->unk_160.z -= 0.3f + (3.0f * Rand_ZeroOne());
        this->unk_160.y += 0.5f + (3.5f * Rand_ZeroOne());
    }
}

static void func_80A4F16C(Actor* thisx, PlayState* play) {
    NvMmMkk* this = (NvMmMkk*)thisx;

    this->actionFunc(this, play);
}

static void NvMmMkk_LoadMtx(PlayState* play, Gfx** disp) {
    gSPMatrix((*disp)++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
}

void NvMmMkk_Draw(Actor* thisx, PlayState* play) {
    NvMmMkk* this = (NvMmMkk*)thisx;
    NvMmMkkModelInfo* modelInfo = &sBoeModelInfo[thisx->params];
    Color_RGBA8* primColors;
    MtxF* matrix;

    if (this->actor.projectedPos.z > 0.0f) {
        OPEN_DISPS(play->state.gfxCtx);
        if (this->alpha == 255) {
            primColors = &D_80A4F7C4[this->primColorSelect];
            Gfx_SetupDL_25Opa(play->state.gfxCtx);
            gDPSetPrimColor(POLY_OPA_DISP++, 0, 0xFF, primColors->r, primColors->g, primColors->b, primColors->a);
            gSPSegment(POLY_OPA_DISP++, 0x08, sActorSetupOpaDL);
            NvMmMkk_LoadMtx(play, &POLY_OPA_DISP);
            gSPDisplayList(POLY_OPA_DISP++, modelInfo->eyesDL);
        }
        Gfx_SetupDL_25Xlu(play->state.gfxCtx);
        gDPSetEnvColor(POLY_XLU_DISP++, 255, 255, 255, this->alpha);
        gSPDisplayList(POLY_XLU_DISP++, modelInfo->materialDL);
        Matrix_ReplaceRotation(&play->billboardMtxF);
        NvMmMkk_LoadMtx(play, &POLY_XLU_DISP);
        gSPDisplayList(POLY_XLU_DISP++, modelInfo->modelDL);
        if (thisx->params == 0) {
            matrix = Matrix_GetCurrent();
            matrix->mf[3][0] = this->unk_154.x;
            matrix->mf[3][1] = this->unk_154.y + 8.5f;
            matrix->mf[3][2] = this->unk_154.z;
            Matrix_Scale(0.85f, 0.85f, 0.85f, MTXMODE_APPLY);
            NvMmMkk_LoadMtx(play, &POLY_XLU_DISP);
            gSPDisplayList(POLY_XLU_DISP++, modelInfo->modelDL);
            matrix->mf[3][0] = this->unk_160.x;
            matrix->mf[3][1] = this->unk_160.y + 7225.0f * 0.001f;
            matrix->mf[3][2] = this->unk_160.z;
            Matrix_Scale(0.85f, 0.85f, 0.85f, MTXMODE_APPLY);
            NvMmMkk_LoadMtx(play, &POLY_XLU_DISP);
            gSPDisplayList(POLY_XLU_DISP++, modelInfo->modelDL);
        }
        gSPDisplayList(POLY_XLU_DISP++, modelInfo->endDL);
        CLOSE_DISPS(play->state.gfxCtx);
    }
}

/** MM's func_80A4F4C8: its smoke, three puffs rising apart. */
static void func_80A4F4C8(Actor* thisx, PlayState* play) {
    NvMmMkk* this = (NvMmMkk*)thisx;
    NvMmMkkModelInfo* modelInfo = &sBoeModelInfo[thisx->params];
    MtxF* matrix;

    OPEN_DISPS(play->state.gfxCtx);
    Gfx_SetupDL_25Xlu(play->state.gfxCtx);
    gDPSetEnvColor(POLY_XLU_DISP++, 255, 255, 255, this->alpha);
    gSPDisplayList(POLY_XLU_DISP++, modelInfo->materialDL);
    Matrix_ReplaceRotation(&play->billboardMtxF);
    NvMmMkk_LoadMtx(play, &POLY_XLU_DISP);
    gSPDisplayList(POLY_XLU_DISP++, modelInfo->modelDL);
    matrix = Matrix_GetCurrent();
    matrix->mf[3][0] = this->unk_154.x;
    matrix->mf[3][1] = this->unk_154.y + 5.0f;
    matrix->mf[3][2] = this->unk_154.z;
    NvMmMkk_LoadMtx(play, &POLY_XLU_DISP);
    gSPDisplayList(POLY_XLU_DISP++, modelInfo->modelDL);
    matrix->mf[3][0] = this->unk_160.x;
    matrix->mf[3][1] = this->unk_160.y + 5.0f;
    matrix->mf[3][2] = this->unk_160.z;
    NvMmMkk_LoadMtx(play, &POLY_XLU_DISP);
    gSPDisplayList(POLY_XLU_DISP++, modelInfo->modelDL);
    matrix->mf[3][0] = this->unk_16C.x;
    matrix->mf[3][1] = this->unk_16C.y + 5.0f;
    matrix->mf[3][2] = this->unk_16C.z;
    NvMmMkk_LoadMtx(play, &POLY_XLU_DISP);
    gSPDisplayList(POLY_XLU_DISP++, modelInfo->modelDL);
    gSPDisplayList(POLY_XLU_DISP++, modelInfo->endDL);
    CLOSE_DISPS(play->state.gfxCtx);
}
