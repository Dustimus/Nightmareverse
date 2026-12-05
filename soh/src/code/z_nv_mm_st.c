/*
 * Nightmareverse: MM's big Skulltulas (En_St, MM id 0x024), the large ones hanging on a thread, ported closely
 * (mm/README.md "The grottos"). MM's model (object_st, twice a Skullwalltula's size). It sways at its home,
 * turning to Link when he is near; standing under it, he brings it down to the floor (and it climbs back when
 * he rises or goes); close by, it spins, a spin attack's ring about it, and knocks him back. Its front is
 * armoured (MM's metal cylinder, hit only from in front): its belly, behind, takes a sword; bombs, arrows
 * and the rest hit it anywhere. Two hits; dead, it drops, rolls over and burns away, leaving a drop.
 * Params as MM's: & 0x3F a switch flag (set when it dies; once set, it's gone), (& 0x1C0) >> 6 == 1 an
 * invisible one (seen with the Lens of Truth).
 *
 * Adapted from MM:
 * - damage MM's way, from MM's table (NvMmEnemy_TakeDamage) on the cylinder hit; MM's draw effects and ice
 *   (NvMmEnemy_DrawDamageEffects, NvMmEnemy_SpawnIceEffects); the bumpers' masks read from OoT's weapons;
 * - MM's Lib_Vec3f_TranslateAndRotateY copied here; OoT's dust (func_8002836C for MM's func_800B0EB0),
 *   knockback (Actor_SetPlayerKnockbackLargeNoDamage for MM's func_800B8D98) and movement calls; its drop
 *   from MM's table (NvMmEnemy_DropRandom); the Stone Mask (NvMmMask_Worn);
 * - not yet (mm/BACKLOG.md): the light arrow's rays (En_Clear_Tag), Tatl's hint.
 */
#include "global.h"
#include "nv_mm_sfx.h"
#include "nv_mm_enemy.h"

#define ST(name) ("__OTR__mm/objects/object_st/" name)
#define KEEP(name) ("__OTR__mm/objects/gameplay_keep/" name)

#define ENST_GET_SWITCH_FLAG(thisx) (((thisx)->params & 0x3F) & 0xFF)
#define ENST_GET_1C0(thisx) ((((thisx)->params & 0x1C0) >> 6) & 0xFF)
#define ENST_1C0_1 1

#define ENST_BODYPART_MAX 12
#define OBJECT_ST_LIMB_MAX 30
#define OBJECT_ST_LIMB_04 4

#define BGCHECKFLAG_GROUND 1

struct NvMmSt;
typedef void (*NvMmStFunc)(struct NvMmSt*, PlayState*);

typedef struct NvMmSt {
    Actor actor;
    SkelAnime skelAnime;
    NvMmStFunc actionFunc;
    u16 unk_18C;
    u8 drawDmgEffType;
    ColliderCylinder collider1; // its body: hurts Link
    ColliderCylinder collider2; // hit from behind
    ColliderCylinder collider3; // its armoured front
    ColliderCylinder collider4; // what hits it anywhere
    f32 unk_2C4;
    f32 unk_2C8; // 1 up at its home, -1 down at the floor
    f32 unk_2CC;
    f32 unk_2D0;
    f32 unk_2D4;
    f32 unk_2D8;
    f32 drawDmgEffFrozenSteamScales[ENST_BODYPART_MAX];
    s16 unk_30C;
    s16 unk_30E;
    s16 unk_310;
    s16 unk_312;
    s16 unk_314;
    s16 unk_316;
    s16 unk_318;
    s16 unk_31A;
    s16 unk_31C[ENST_BODYPART_MAX];
    s16 unk_334[ENST_BODYPART_MAX];
    f32 unk_34C;
    Vec3f bodyPartsPos[ENST_BODYPART_MAX];
    Vec3s jointTable[OBJECT_ST_LIMB_MAX];
    Vec3s morphTable[OBJECT_ST_LIMB_MAX];
} NvMmSt;

const size_t gNvMmStSize = sizeof(NvMmSt);

static void func_808A6C04(NvMmSt* this, PlayState* play);
static void func_808A6D84(NvMmSt* this, PlayState* play);
static void func_808A6E24(NvMmSt* this, PlayState* play);
static void func_808A701C(NvMmSt* this, PlayState* play);

static Vec3f sZeroVec = { 0.0f, 0.0f, 0.0f };

static ColliderCylinderInit sCylinderInit1 = {
    { COLTYPE_HIT2, AT_ON | AT_TYPE_ENEMY, AC_NONE, OC1_ON | OC1_TYPE_ALL, OC2_TYPE_1, COLSHAPE_CYLINDER },
    { ELEMTYPE_UNK0, { 0xF7CFFFFF, 0x00, 0x00 }, { 0x800C3829, 0x00, 0x00 }, TOUCH_ON | TOUCH_SFX_NORMAL, BUMP_NONE,
      OCELEM_ON },
    { 18, 48, -20, { 0, 0, 0 } },
};

static ColliderCylinderInit sCylinderInit2 = {
    { COLTYPE_HIT2, AT_NONE, AC_ON | AC_TYPE_PLAYER, OC1_NONE, OC2_TYPE_1, COLSHAPE_CYLINDER },
    { ELEMTYPE_UNK0, { 0x00000000, 0x00, 0x00 }, { 0x77C3C7D6, 0x00, 0x00 }, TOUCH_NONE | TOUCH_SFX_NORMAL, BUMP_ON,
      OCELEM_NONE },
    { 18, 48, -20, { 0, 0, 0 } },
};

static ColliderCylinderInit sCylinderInit3 = {
    { COLTYPE_METAL, AT_NONE, AC_ON | AC_HARD | AC_TYPE_PLAYER, OC1_NONE, OC2_TYPE_1, COLSHAPE_CYLINDER },
    { ELEMTYPE_UNK2, { 0x00000000, 0x00, 0x00 }, { 0x77C3C7D6, 0x00, 0x00 }, TOUCH_NONE | TOUCH_SFX_NORMAL, BUMP_ON,
      OCELEM_NONE },
    { 18, 48, -20, { 0, 0, 0 } },
};

static ColliderCylinderInit sCylinderInit4 = {
    { COLTYPE_HIT2, AT_NONE, AC_ON | AC_TYPE_PLAYER, OC1_NONE, OC2_TYPE_1, COLSHAPE_CYLINDER },
    { ELEMTYPE_UNK0, { 0x00000000, 0x00, 0x00 }, { 0x800C3829, 0x00, 0x00 }, TOUCH_NONE | TOUCH_SFX_NORMAL, BUMP_ON,
      OCELEM_NONE },
    { 18, 48, -20, { 0, 0, 0 } },
};

static const u8 sDamageTable[32] = {
    NV_MM_DMG_ENTRY(0, 0x1), NV_MM_DMG_ENTRY(1, 0x0), NV_MM_DMG_ENTRY(0, 0x0), NV_MM_DMG_ENTRY(1, 0x0),
    NV_MM_DMG_ENTRY(1, 0x0), NV_MM_DMG_ENTRY(1, 0x0), NV_MM_DMG_ENTRY(0, 0x0), NV_MM_DMG_ENTRY(1, 0x0),
    NV_MM_DMG_ENTRY(1, 0x0), NV_MM_DMG_ENTRY(1, 0x0), NV_MM_DMG_ENTRY(0, 0x0), NV_MM_DMG_ENTRY(2, 0x2),
    NV_MM_DMG_ENTRY(2, 0x3), NV_MM_DMG_ENTRY(2, 0x4), NV_MM_DMG_ENTRY(1, 0x0), NV_MM_DMG_ENTRY(0, 0x0),
    NV_MM_DMG_ENTRY(1, 0x0), NV_MM_DMG_ENTRY(2, 0x0), NV_MM_DMG_ENTRY(0, 0x1), NV_MM_DMG_ENTRY(0, 0x5),
    NV_MM_DMG_ENTRY(1, 0x0), NV_MM_DMG_ENTRY(1, 0x0), NV_MM_DMG_ENTRY(0, 0x0), NV_MM_DMG_ENTRY(1, 0x0),
    NV_MM_DMG_ENTRY(1, 0x0), NV_MM_DMG_ENTRY(0, 0x0), NV_MM_DMG_ENTRY(0, 0x0), NV_MM_DMG_ENTRY(0, 0x0),
    NV_MM_DMG_ENTRY(0, 0x0), NV_MM_DMG_ENTRY(0, 0x0), NV_MM_DMG_ENTRY(0, 0x0), NV_MM_DMG_ENTRY(1, 0x0),
};

// MM's sAnimationInfo (AnimationInfoS): animation, speed, start, end (-1 its last), mode, morph
typedef struct {
    const char* anim;
    f32 playSpeed;
    s16 startFrame;
    s16 endFrame;
    u8 mode;
    s16 morphFrames;
} NvMmStAnimInfo;

enum { ENST_ANIM_0, ENST_ANIM_1, ENST_ANIM_2, ENST_ANIM_3, ENST_ANIM_4, ENST_ANIM_5, ENST_ANIM_6, ENST_ANIM_7 };

static const NvMmStAnimInfo sAnimationInfo[8] = {
    { ST("object_st_Anim_000304"), 1.0f, 0, -1, ANIMMODE_LOOP, 0 },  { ST("object_st_Anim_005B98"), 1.0f, 0, -1, ANIMMODE_ONCE, -4 },
    { ST("object_st_Anim_000304"), 4.0f, 0, -1, ANIMMODE_ONCE, -4 }, { ST("object_st_Anim_000304"), 1.0f, 0, -1, ANIMMODE_LOOP, -4 },
    { ST("object_st_Anim_0055A8"), 1.0f, 0, -1, ANIMMODE_ONCE, -4 }, { ST("object_st_Anim_000304"), 8.0f, 0, -1, ANIMMODE_LOOP, -4 },
    { ST("object_st_Anim_000304"), 6.0f, 0, -1, ANIMMODE_ONCE, -4 }, { ST("object_st_Anim_005B98"), 2.0f, 0, -1, ANIMMODE_LOOP, -4 },
};

/** MM's SubS_ChangeAnimationByInfoS. */
static void NvMmSt_ChangeAnim(SkelAnime* skelAnime, s32 index) {
    const NvMmStAnimInfo* info = &sAnimationInfo[index];
    AnimationHeader* anim = (AnimationHeader*)info->anim;
    s16 endFrame = (info->endFrame < 0) ? Animation_GetLastFrame(anim) : info->endFrame;

    Animation_Change(skelAnime, anim, info->playSpeed, info->startFrame, endFrame, info->mode, info->morphFrames);
}

/** MM's Lib_Vec3f_TranslateAndRotateY. */
static void NvMmSt_TranslateAndRotateY(Vec3f* translation, s16 rotAngle, Vec3f* src, Vec3f* dst) {
    f32 cos = Math_CosS(rotAngle);
    f32 sin = Math_SinS(rotAngle);

    dst->x = translation->x + (src->x * cos + src->z * sin);
    dst->y = translation->y + src->y;
    dst->z = translation->z + (src->z * cos - src->x * sin);
}

/** MM's func_808A5050: dust and a ring where it lands at the floor. */
static void func_808A5050(NvMmSt* this, PlayState* play) {
    static Color_RGBA8 sPrimColor = { 170, 130, 90, 255 };
    static Color_RGBA8 sEnvColor = { 100, 60, 20, 0 };
    s32 i;
    Vec3f velocity, accel, pos, sp94;
    s32 rand;
    s16 angle = (Rand_ZeroOne() - 0.5f) * 0x10000;

    pos.y = this->actor.floorHeight;
    for (i = 0; i < 16; i++, angle += 0xFFF) {
        rand = (Rand_ZeroOne() * 4.0f) + 8.0f;
        sp94.x = 0.0f;
        sp94.y = (Rand_ZeroOne() * 0.2f) + 0.1f;
        sp94.z = Rand_ZeroOne() + 1.0f;
        NvMmSt_TranslateAndRotateY(&sZeroVec, angle, &sp94, &accel);
        sp94.x = 0.0f;
        sp94.y = 1.0f;
        sp94.z = 5.0f;
        NvMmSt_TranslateAndRotateY(&sZeroVec, angle, &sp94, &velocity);
        pos.x = this->actor.world.pos.x + (2.0f * velocity.x);
        pos.z = this->actor.world.pos.z + (2.0f * velocity.z);
        func_8002836C(play, &pos, &velocity, &accel, &sPrimColor, &sEnvColor, 100, 40, rand);
    }
    pos.x = this->actor.world.pos.x;
    pos.z = this->actor.world.pos.z;
    pos.y = this->actor.floorHeight;
    EffectSsBlast_SpawnWhiteCustomScale(play, &pos, &sZeroVec, &sZeroVec, 100, 220, 8);
}

/** MM's func_808A52A8: dust as it bounces, dead. */
static void func_808A52A8(NvMmSt* this, PlayState* play) {
    static Color_RGBA8 sPrimColor = { 170, 130, 90, 255 };
    static Color_RGBA8 sEnvColor = { 100, 60, 20, 0 };
    Vec3f velocity, accel, pos, sp94;
    s32 i;
    s16 angle = (Rand_ZeroOne() - 0.5f) * 0x10000;
    s32 rand;

    pos.y = this->actor.floorHeight;
    for (i = 0; i < 8; i++, angle += 0x1FFE) {
        rand = (Rand_ZeroOne() * 4.0f) + 8.0f;
        sp94.x = 0.0f;
        sp94.y = (Rand_ZeroOne() * 0.2f) + 0.1f;
        sp94.z = Rand_ZeroOne() + 1.0f;
        NvMmSt_TranslateAndRotateY(&sZeroVec, angle, &sp94, &accel);
        sp94.x = 0.0f;
        sp94.y = 1.0f;
        sp94.z = 4.0f;
        NvMmSt_TranslateAndRotateY(&sZeroVec, angle, &sp94, &velocity);
        pos.x = this->actor.world.pos.x + (2.0f * velocity.x);
        pos.z = this->actor.world.pos.z + (2.0f * velocity.z);
        func_8002836C(play, &pos, &velocity, &accel, &sPrimColor, &sEnvColor, 100, 40, rand);
    }
}

/** MM's func_808A54B0: the spin attack's ring about it while it spins. */
static void func_808A54B0(NvMmSt* this, PlayState* play) {
    f32 alpha;

    if ((this->unk_18C & 1) && (this->actor.colChkInfo.health != 0)) {
        OPEN_DISPS(play->state.gfxCtx);
        Gfx_SetupDL_25Xlu(play->state.gfxCtx);
        Matrix_Translate(this->actor.world.pos.x, this->actor.world.pos.y, this->actor.world.pos.z, MTXMODE_NEW);
        Matrix_RotateY(BINANG_TO_RAD(this->actor.shape.rot.y), MTXMODE_APPLY);
        Matrix_Scale(0.06f, 0.12f, 0.06f, MTXMODE_APPLY);
        gSPMatrix(POLY_XLU_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
        gSPSegment(POLY_XLU_DISP++, 0x08,
                   Gfx_TwoTexScroll(play->state.gfxCtx, 0, 195, 0, 0x40, 0x20, 1, 215, 0, 8, 8));
        alpha = (f32)this->unk_310 / 8;
        if (alpha > 1.0f) {
            alpha = 1.0f;
        }
        gDPSetPrimColor(POLY_XLU_DISP++, 0, 0x80, 170, 255, 255, (u8)(255 * alpha));
        gSPDisplayList(POLY_XLU_DISP++, (Gfx*)KEEP("gSpinAttackDiskDL"));
        gSPDisplayList(POLY_XLU_DISP++, (Gfx*)KEEP("gSpinAttackCylinderDL"));
        CLOSE_DISPS(play->state.gfxCtx);
    }
}

static s32 func_808A576C(NvMmSt* this) {
    s32 i;
    s16 angle = (s16)((s16)(Rand_ZeroOne() * 1000.0f) % 12) * 0x1555;

    for (i = 0; i < ENST_BODYPART_MAX; i++, angle += 0x1555) {
        if (this->drawDmgEffType != NV_MM_DMGEFF_FROZEN_NO_SFX) {
            this->unk_31C[i] = (Rand_ZeroOne() * 16.0f) + 8.0f;
        } else {
            this->unk_31C[i] = 80;
        }
        this->unk_334[i] = this->unk_31C[i];
        this->drawDmgEffFrozenSteamScales[i] = 0.90000004f;
        if ((this->drawDmgEffType == NV_MM_DMGEFF_FIRE) || (this->drawDmgEffType == NV_MM_DMGEFF_BLUE_FIRE)) {
            this->bodyPartsPos[i].y = ((Rand_ZeroOne() - 0.5f) * 40.0f) - 10.0f;
        } else {
            this->bodyPartsPos[i].y = ((Rand_ZeroOne() - 0.5f) * 30.0f) + 10.0f;
        }
        this->bodyPartsPos[i].x = Math_SinS(angle) * 18.0f;
        this->bodyPartsPos[i].z = Math_CosS(angle) * 18.0f;
    }
    this->unk_31A = 1;
    return false;
}

static s32 func_808A5988(NvMmSt* this, PlayState* play, s32 bodyPartIndex) {
    s32 ret = 0;
    u8 type;
    Vec3f pos[1];
    f32 alpha;

    if (bodyPartIndex < this->unk_31A) {
        if (this->unk_31C[bodyPartIndex] != 0) {
            alpha = (f32)this->unk_31C[bodyPartIndex] / this->unk_334[bodyPartIndex];
            type = this->drawDmgEffType;
            Math_ApproachF(&this->drawDmgEffFrozenSteamScales[bodyPartIndex], 0.6f, 0.3f, 0.5f);
            Math_Vec3f_Copy(&pos[0], &this->actor.world.pos);
            pos[0].x += this->bodyPartsPos[bodyPartIndex].x;
            pos[0].y += this->bodyPartsPos[bodyPartIndex].y;
            pos[0].z += this->bodyPartsPos[bodyPartIndex].z;
            if (type == NV_MM_DMGEFF_FROZEN_NO_SFX) {
                if ((this->unk_334[bodyPartIndex] - this->unk_31C[bodyPartIndex]) < 20) {
                    type = NV_MM_DMGEFF_FROZEN_SFX;
                }
                alpha = 1.0f;
            }
            NvMmEnemy_DrawDamageEffects(play, &this->actor, pos, ARRAY_COUNT(pos), 0.6f,
                                        this->drawDmgEffFrozenSteamScales[bodyPartIndex], alpha, type);
            ret = 1;
        }
    }
    return ret;
}

static void func_808A5AF8(NvMmSt* this, PlayState* play) {
    Vec3f pos;
    s32 i;

    for (i = 0; i < ENST_BODYPART_MAX; i++) {
        Math_Vec3f_Copy(&pos, &this->actor.world.pos);
        pos.x += this->bodyPartsPos[i].x;
        pos.y += this->bodyPartsPos[i].y;
        pos.z += this->bodyPartsPos[i].z;
        Math_Vec3f_Copy(&this->bodyPartsPos[i], &pos);
    }
    NvMmEnemy_SpawnIceEffects(play, &this->actor, this->bodyPartsPos, ENST_BODYPART_MAX, 3, 0.1f, 0.3f);
}

/** MM's func_808A5BEC: where it turns: its home's way, or Link's (now and then turned about, near him). */
static s16 func_808A5BEC(NvMmSt* this) {
    s16 ret;

    if (!(this->unk_18C & 4) || (this->actor.xzDistToPlayer > 180.0f)) {
        ret = this->actor.home.rot.y;
    } else {
        ret = this->actor.yawTowardsPlayer;
        if (DECR(this->unk_30E) == 0) {
            Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_STALTU_ROLL);
            this->unk_18C ^= 2;
            this->unk_310 = 8;
            if (this->unk_18C & 1) {
                this->unk_310 *= 2;
            }
            this->unk_30E = 30;
        }
        if (this->unk_18C & 2) {
            ret = (s16)(ret + 0x8000);
        }
    }
    return ret;
}

static void func_808A5CCC(NvMmSt* this) {
    if (this->unk_310 != 0) {
        this->unk_310--;
    }
    if (this->unk_310 < 8) {
        Math_ApproachS(&this->actor.world.rot.y, func_808A5BEC(this), 3, 0x1FFE);
    } else {
        this->actor.world.rot.y += 0x2AA8;
    }
    this->actor.shape.rot.y = this->actor.world.rot.y;
    if (DECR(this->unk_310) == 0) {
        this->unk_18C &= ~1;
    }
}

static void func_808A5D7C(NvMmSt* this) {
    if (this->unk_2C8 > 0.0f) {
        this->actor.world.pos.y = this->actor.home.pos.y - 10.0f;
    } else {
        this->actor.world.pos.y = this->actor.floorHeight + 20.0f;
    }
}

/** MM's func_808A5DCC: its back's red pulse. */
static void func_808A5DCC(NvMmSt* this, Color_RGB8* colour) {
    if (this->unk_2D8 == 0.0f) {
        Math_SmoothStepToF(&this->unk_34C, 0.0f, 0.3f, 1000.0f, 0.0f);
    } else {
        this->unk_34C += this->unk_2D8;
        if (this->unk_34C >= 255.0f) {
            this->unk_34C = 255.0f;
            this->unk_2D8 *= -1.0f;
        }
        if (this->unk_34C <= 0.0f) {
            this->unk_34C = 0.0f;
            this->unk_2D8 *= -1.0f;
        }
    }
    colour->r = this->unk_34C;
    colour->g = 0;
    colour->b = 0;
}

/** MM's func_808A5F28: time to go down (Link under it) or back up (Link above it, or gone). */
static s32 func_808A5F28(NvMmSt* this, PlayState* play) {
    Player* player = GET_PLAYER(play);
    s32 ret = false;

    if (NvMmMask_Worn() == MM_PLAYER_MASK_STONE) {
        return this->unk_2C8 > 0.0f ? false : true;
    }
    if ((((this->unk_2C8 > 0.0f) && (this->actor.world.pos.y < player->actor.world.pos.y)) ||
         ((this->unk_2C8 > 0.0f) && (this->actor.xzDistToPlayer > 180.0f)) ||
         ((this->unk_2C8 < 0.0f) && (player->actor.world.pos.y <= this->actor.world.pos.y) &&
          (this->actor.floorHeight <= player->actor.world.pos.y) && (this->actor.xzDistToPlayer < 120.0f))) &&
        !(this->unk_18C & 8)) {
        ret = true;
    }
    return ret;
}

static s32 func_808A6064(NvMmSt* this) {
    s32 ret = false;

    if (this->unk_2C8 > 0.0f) {
        if ((this->actor.home.pos.y - 10.0f) < this->actor.world.pos.y) {
            ret = true;
        }
    } else if (this->actor.world.pos.y < (this->actor.floorHeight + 20.0f)) {
        ret = true;
    }
    return ret;
}

static void func_808A60E0(NvMmSt* this) {
    s32 animIndex = (this->unk_2C8 > 0.0f) ? ENST_ANIM_2 : ENST_ANIM_6;
    f32 speed = (this->unk_2C8 > 0.0f) ? 4.0f : 9.0f;
    f32 t;
    u16 sfxId = (this->unk_2C8 < 0.0f) ? NV_MM_SE_EN_STALTU_DOWN : NV_MM_SE_EN_STALTU_UP;

    t = this->skelAnime.curFrame / (this->skelAnime.animLength - 1.0f);
    if (t == 1.0f) {
        NvMmSt_ChangeAnim(&this->skelAnime, animIndex);
        Audio_PlayActorSound2(&this->actor, sfxId);
    }
    this->unk_2D4 = (1.0f - t) * speed * this->unk_2C8;
    if (this->unk_2C8 < 0.0f) {
        this->unk_2D4 = this->unk_2C8 * speed;
    }
}

static s32 func_808A61F4(NvMmSt* this) {
    if (this->actor.colChkInfo.damage < this->actor.colChkInfo.health) {
        this->actor.colChkInfo.health -= this->actor.colChkInfo.damage;
    } else {
        this->actor.colChkInfo.health = 0;
    }
    return this->actor.colChkInfo.health;
}

/** MM's func_808A6220: its cylinders (the armoured one in front, towards Link). */
static void func_808A6220(NvMmSt* this, PlayState* play) {
    if ((DECR(this->unk_314) == 0) && (this->actor.colChkInfo.health != 0)) {
        Collider_UpdateCylinder(&this->actor, &this->collider2);
        Collider_UpdateCylinder(&this->actor, &this->collider3);
        Collider_UpdateCylinder(&this->actor, &this->collider4);
        if ((s16)ABS((s16)(this->actor.yawTowardsPlayer - this->actor.shape.rot.y)) < 0x4E00) {
            CollisionCheck_SetAC(play, &play->colChkCtx, &this->collider3.base);
        } else {
            CollisionCheck_SetAC(play, &play->colChkCtx, &this->collider2.base);
        }
        CollisionCheck_SetAC(play, &play->colChkCtx, &this->collider4.base);
    }
    if (this->actor.colChkInfo.health != 0) {
        Collider_UpdateCylinder(&this->actor, &this->collider1);
        if (((this->unk_2C8 < 0.0f) && (this->unk_18C & 0x10)) || (this->unk_18C & 1)) {
            this->collider1.dim.yShift = -40;
            this->collider1.dim.radius = 56;
            this->collider1.dim.height = 80;
        } else {
            this->collider1.dim.yShift = -20;
            this->collider1.dim.radius = 18;
            this->collider1.dim.height = 48;
        }
        CollisionCheck_SetOC(play, &play->colChkCtx, &this->collider1.base);
        CollisionCheck_SetAT(play, &play->colChkCtx, &this->collider1.base);
    }
}

static void func_808A63E8(NvMmSt* this) {
    NvMmSt_ChangeAnim(&this->skelAnime, ENST_ANIM_3);
    this->unk_2C8 = 1.0f;
    func_808A5D7C(this);
    this->unk_30C = 0;
    this->unk_18C &= ~0x10;
    this->unk_2C8 = -1.0f;
    this->unk_2D4 = 0.0f;
    this->unk_2CC = 0.0f;
    this->unk_2C4 = 1.0f;
}

static void func_808A6468(NvMmSt* this, PlayState* play) {
    func_808A5050(this, play);
    NvMmSt_ChangeAnim(&this->skelAnime, ENST_ANIM_4);
    this->unk_18C |= (0x8 | 0x4);
    this->unk_18C &= ~(0x10 | 0x2);
    this->unk_2C8 = -1.0f;
    func_808A5D7C(this);
    this->unk_30E = 30;
    this->unk_30C = 0;
    this->unk_2C8 = 1.0f;
    this->unk_2D8 = 30.0f;
    this->unk_2D4 = 0.0f;
    this->unk_2CC = 0.0f;
    this->unk_2C4 = 6.0f;
}

static void func_808A650C(NvMmSt* this) {
    s32 animIndex = (this->unk_2C8 > 0.0f) ? ENST_ANIM_2 : ENST_ANIM_6;

    NvMmSt_ChangeAnim(&this->skelAnime, animIndex);
    this->unk_2CC = 0.0f;
    this->unk_2D4 = 0.0f;
    this->unk_2D8 = 0.0f;
    this->unk_18C &= ~4;
    this->unk_18C |= 0x10;
}

/** An AC hit on one of its cylinders, as MM's collision lets it through (MM's table refusing: none). */
static s32 NvMmSt_Hit(NvMmSt* this, ColliderCylinder* cyl) {
    if (!(cyl->base.acFlags & AC_HIT)) {
        return false;
    }
    if (!NvMmEnemy_TakeDamage(&this->actor, &cyl->info, sDamageTable)) {
        cyl->base.acFlags &= ~AC_HIT;
        return false;
    }
    return true;
}

/** MM's func_808A6580: hits on it and on Link; true when it's dead. */
static s32 func_808A6580(NvMmSt* this, PlayState* play) {
    Player* player = GET_PLAYER(play);
    s32 ret = false;
    s32 i;
    s32 hit3, hit;

    if (this->unk_316 != 0) {
        this->unk_316--;
    }

    hit3 = NvMmSt_Hit(this, &this->collider3);
    if (hit3) { // its armoured front: no harm (a thaw, if frozen)
        if (this->drawDmgEffType == NV_MM_DMGEFF_FROZEN_NO_SFX) {
            for (i = 0; i < ENST_BODYPART_MAX; i++) {
                this->unk_31C[i] = 0;
            }
            this->unk_318 = 0;
        }
        this->collider3.base.acFlags &= ~AC_HIT;
    }

    hit = NvMmSt_Hit(this, &this->collider2);
    hit = NvMmSt_Hit(this, &this->collider4) || hit;
    if (hit) {
        this->collider2.base.acFlags &= ~AC_HIT;
        this->collider4.base.acFlags &= ~AC_HIT;

        if (this->drawDmgEffType == NV_MM_DMGEFF_FROZEN_NO_SFX) {
            for (i = 0; i < ENST_BODYPART_MAX; i++) {
                this->unk_31C[i] = 0;
            }
            this->unk_318 = 0;
        } else if (func_808A61F4(this)) {
            switch (this->actor.colChkInfo.damageEffect) {
                case 1:
                    Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_COMMON_FREEZE);
                    this->unk_312 = 40;
                    Actor_SetColorFilter(&this->actor, 0, 200, 0, this->unk_312);
                    break;

                case 5:
                    this->drawDmgEffType = NV_MM_DMGEFF_ELECTRIC_SPARKS_SMALL;
                    this->unk_312 = 40;
                    func_808A576C(this);
                    Actor_SetColorFilter(&this->actor, 0, 200, 0, this->unk_312);
                    break;

                default:
                    Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_STALTU_DAMAGE);
                    this->unk_314 = 20;
                    this->unk_312 = 0;
                    Actor_SetColorFilter(&this->actor, 0x4000, 200, 0, this->unk_314);
                    NvMmSt_ChangeAnim(&this->skelAnime, ENST_ANIM_1);
                    this->unk_18C |= 8;
                    this->actionFunc = func_808A6D84;
                    this->unk_2C8 = -1.0f;
                    break;
            }
        } else {
            if (ENST_GET_SWITCH_FLAG(&this->actor) != 0x3F) {
                Flags_SetSwitch(play, ENST_GET_SWITCH_FLAG(&this->actor));
            }
            SoundSource_PlaySfxAtFixedWorldPos(play, &this->actor.world.pos, 40, NV_MM_SE_EN_STALTU_DEAD);
            Enemy_StartFinishingBlow(play, &this->actor);
            this->actor.flags &= ~ACTOR_FLAG_ATTENTION_ENABLED;

            switch (this->actor.colChkInfo.damageEffect) {
                case 4:
                    this->drawDmgEffType = NV_MM_DMGEFF_LIGHT_ORBS;
                    this->unk_318 = 20;
                    func_808A576C(this);
                    break;
                case 3:
                    this->drawDmgEffType = NV_MM_DMGEFF_FROZEN_NO_SFX;
                    this->unk_318 = 0;
                    func_808A576C(this);
                    break;
                case 2:
                    this->drawDmgEffType = NV_MM_DMGEFF_FIRE;
                    this->unk_318 = 20;
                    func_808A576C(this);
                    break;
                default:
                    this->drawDmgEffType = NV_MM_DMGEFF_BLUE_FIRE;
                    this->unk_318 = 0;
                    break;
            }
            if (this->drawDmgEffType != NV_MM_DMGEFF_FROZEN_NO_SFX) {
                NvMmSt_ChangeAnim(&this->skelAnime, ENST_ANIM_7);
                this->unk_2CC = 0.0f;
                this->unk_2D4 = 0.0f;
                this->actor.gravity = -1.0f;
            }
            this->unk_314 = 20;
            this->unk_312 = 0;
            Actor_SetColorFilter(&this->actor, 0x4000, 200, 0, this->unk_314);
            ret = true;
        }
        this->unk_310 = 0;
        this->unk_18C &= ~1;
    }

    if ((this->collider1.base.ocFlags2 & OC2_HIT_PLAYER) || (this->collider1.base.atFlags & AT_HIT)) {
        if ((this->unk_316 == 0) && (this->unk_314 == 0) && (this->unk_312 == 0) &&
            !(this->collider1.base.atFlags & AT_BOUNCED) && (this->actor.colChkInfo.health != 0)) {
            play->damagePlayer(play, -8);
            Audio_PlayActorSound2(&player->actor, NV_MM_SE_PL_BODY_HIT);
            Actor_SetPlayerKnockbackLargeNoDamage(play, &this->actor, 4.0f, this->actor.yawTowardsPlayer, 6.0f);
            this->unk_316 = 10;
            this->unk_18C |= 1;
            this->unk_30E = 0;
        }
        this->collider1.base.ocFlags1 &= ~OC1_HIT;
        this->collider1.base.atFlags &= ~AT_HIT;
    }
    return ret;
}

static s32 func_808A6A3C(NvMmSt* this) {
    return (ENST_GET_1C0(&this->actor) == ENST_1C0_1) && (this->actor.colChkInfo.health != 0);
}

/** MM's func_808A6C04: hanging, swaying, turning; going down or up when it should. */
static void func_808A6C04(NvMmSt* this, PlayState* play) {
    this->unk_2CC = Math_SinS(this->unk_30C) * this->unk_2C4;
    this->unk_30C += 0xE00;
    Math_ApproachF(&this->unk_2C4, 1.0f, 0.1f, 0.3f);
    this->actor.velocity.y = this->unk_2D4 + this->unk_2CC;
    Actor_MoveXZGravity(&this->actor);

    if ((this->unk_18C & 8) && Animation_OnFrame(&this->skelAnime, this->skelAnime.endFrame)) {
        NvMmSt_ChangeAnim(&this->skelAnime, ENST_ANIM_3);
        this->unk_18C &= ~8;
    } else if ((this->unk_310 == 0) && func_808A5F28(this, play) && !func_808A6064(this)) {
        func_808A650C(this);
        this->actionFunc = func_808A6D84;
    } else {
        if ((this->unk_316 == 0) && (this->unk_314 == 0) && (this->unk_312 == 0) && (this->unk_2C8 > 0.0f) &&
            (this->actor.xzDistToPlayer < 62.0f)) {
            this->unk_30E = 0;
            this->unk_18C |= 1;
        }
        func_808A5CCC(this);
    }
}

/** MM's func_808A6D84: going down to the floor, or up to its home. */
static void func_808A6D84(NvMmSt* this, PlayState* play) {
    func_808A60E0(this);
    this->actor.velocity.y = this->unk_2D4 + this->unk_2CC;
    Actor_MoveXZGravity(&this->actor);
    if (func_808A6064(this)) {
        if (this->unk_2C8 < 0.0f) {
            func_808A6468(this, play);
        } else {
            func_808A63E8(this);
        }
        this->actionFunc = func_808A6C04;
    }
    func_808A5CCC(this);
}

/** MM's func_808A6E24: dead: falling, rolling over, bouncing (frozen: thawing first). */
static void func_808A6E24(NvMmSt* this, PlayState* play) {
    s32 i;
    s32 count = 0;

    if (this->drawDmgEffType == NV_MM_DMGEFF_FROZEN_NO_SFX) {
        for (i = 0; i < ENST_BODYPART_MAX; i++) {
            if (DECR(this->unk_31C[i]) == 0) {
                count++;
            }
        }
        if (count == ENST_BODYPART_MAX) {
            NvMmSt_ChangeAnim(&this->skelAnime, ENST_ANIM_7);
            this->drawDmgEffType = NV_MM_DMGEFF_BLUE_FIRE;
            this->unk_2CC = 0.0f;
            this->unk_2D4 = 0.0f;
            this->actor.gravity = -1.0f;
            func_808A5AF8(this, play);
        }
    } else if (this->unk_18C & 0x80) { // dead on an arrow
        this->actionFunc = func_808A701C;
        this->actor.gravity = 0.0f;
        this->unk_2CC = 0.0f;
        this->unk_2D4 = 0.0f;
    } else {
        if (this->actor.bgCheckFlags & BGCHECKFLAG_GROUND) {
            this->actor.shape.yOffset = 400.0f;
            this->actor.world.rot.x = 0x4000;
            this->actor.shape.rot.x = this->actor.world.rot.x;
            this->unk_2D0 = this->actor.velocity.y = fabsf(this->actor.velocity.y) * 0.6f;
            this->actor.speedXZ = 0.0f;
            if ((s32)this->unk_2D0 != 0) {
                Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_EYEGOLE_ATTACK);
            } else {
                this->actor.velocity.y = 0.0f;
                this->actionFunc = func_808A701C;
            }
            if ((s32)this->actor.velocity.y >= 2) {
                func_808A52A8(this, play);
            }
        } else {
            Math_ApproachF(&this->actor.shape.yOffset, 400.0f, 0.3f, 1000.0f);
            this->actor.world.rot.x += 0x1000;
            if (this->actor.world.rot.x >= 0x4000) {
                this->actor.world.rot.x = 0x4000;
            }
            this->actor.shape.rot.x = this->actor.world.rot.x;
        }
        Actor_MoveXZGravity(&this->actor);
    }
}

/** MM's func_808A701C: burning away; then its drop. */
static void func_808A701C(NvMmSt* this, PlayState* play) {
    s32 i;
    s32 count = 0;

    if (this->unk_18C & 0x40) {
        if (DECR(this->unk_318) == 0) {
            this->unk_18C |= 0x20;
        }
        for (i = 0; i < ENST_BODYPART_MAX; i++) {
            if (DECR(this->unk_31C[i]) == 0) {
                count++;
            }
        }
        if (count == ENST_BODYPART_MAX) {
            NvMmEnemy_DropRandom(play, NULL, &this->actor.world.pos, 0);
            Actor_Kill(&this->actor);
        }
    } else if (DECR(this->unk_318) == 0) {
        this->unk_18C |= 0x40;
        if (this->drawDmgEffType == NV_MM_DMGEFF_BLUE_FIRE) {
            func_808A576C(this);
            this->unk_318 = 10;
        }
    }
}

static void NvMmSt_InitCylinder(PlayState* play, NvMmSt* this, ColliderCylinder* cyl, ColliderCylinderInit* src) {
    ColliderCylinderInit init = *src;

    init.info.bumper.dmgFlags = NvMmEnemy_OotDmgFlags(init.info.bumper.dmgFlags);
    Collider_InitCylinder(play, cyl);
    Collider_SetCylinder(play, cyl, &this->actor, &init);
}

void NvMmSt_Init(Actor* thisx, PlayState* play) {
    NvMmSt* this = (NvMmSt*)thisx;

    if ((ENST_GET_SWITCH_FLAG(&this->actor) != 0x3F) && Flags_GetSwitch(play, ENST_GET_SWITCH_FLAG(&this->actor))) {
        Actor_Kill(&this->actor);
        return;
    }
    // MM's func_808A6A78 (waiting on gameplay_keep's slot: always here)
    ActorShape_Init(&this->actor.shape, 0.0f, ActorShadow_DrawCircle, 8.0f);
    SkelAnime_Init(play, &this->skelAnime, (SkeletonHeader*)ST("object_st_Skel_005298"), NULL, this->jointTable,
                   this->morphTable, OBJECT_ST_LIMB_MAX);
    NvMmSt_ChangeAnim(&this->skelAnime, ENST_ANIM_0);
    NvMmSt_InitCylinder(play, this, &this->collider1, &sCylinderInit1);
    NvMmSt_InitCylinder(play, this, &this->collider2, &sCylinderInit2);
    NvMmSt_InitCylinder(play, this, &this->collider3, &sCylinderInit3);
    NvMmSt_InitCylinder(play, this, &this->collider4, &sCylinderInit4);
    this->actor.colChkInfo.damageTable = &gNvMmNoDamageTable;
    this->actor.colChkInfo.health = 2;
    this->actor.colChkInfo.mass = MASS_IMMOVABLE;
    if (ENST_GET_1C0(&this->actor) == ENST_1C0_1) {
        this->actor.flags |= ACTOR_FLAG_REACT_TO_LENS;
    }
    Actor_SetScale(&this->actor, 0.04f);
    this->actor.gravity = 0.0f;
    func_808A63E8(this);
    this->unk_18C = 0;
    this->unk_18C &= ~0x10;
    this->actionFunc = func_808A6C04;
}

void NvMmSt_Destroy(Actor* thisx, PlayState* play) {
    NvMmSt* this = (NvMmSt*)thisx;

    Collider_DestroyCylinder(play, &this->collider1);
    Collider_DestroyCylinder(play, &this->collider2);
    Collider_DestroyCylinder(play, &this->collider3);
    Collider_DestroyCylinder(play, &this->collider4);
}

void NvMmSt_Update(Actor* thisx, PlayState* play) {
    NvMmSt* this = (NvMmSt*)thisx;

    if (this->actor.flags & ACTOR_FLAG_ATTACHED_TO_ARROW) {
        SkelAnime_Update(&this->skelAnime);
        this->unk_18C |= 0x80;
        return;
    }
    if (!(this->actor.flags & ACTOR_FLAG_REACT_TO_LENS) && func_808A6A3C(this)) {
        this->actor.flags |= ACTOR_FLAG_REACT_TO_LENS;
    }

    if (func_808A6580(this, play)) {
        this->actionFunc = func_808A6E24;
    } else if (DECR(this->unk_312) == 0) {
        this->actionFunc(this, play);
        if (this->drawDmgEffType != NV_MM_DMGEFF_FROZEN_NO_SFX) {
            SkelAnime_Update(&this->skelAnime);
        }
        Actor_UpdateBgCheckInfo(play, &this->actor, 30.0f, 12.0f, 0.0f, 1 | 4);
    } else if (this->unk_312 < 20) {
        s16 yaw = (this->unk_312 % 2) ? -1 : 1;

        yaw *= 0x800;
        yaw += this->actor.world.rot.y;
        this->actor.shape.rot.y = yaw;
        if ((this->drawDmgEffType == NV_MM_DMGEFF_ELECTRIC_SPARKS_SMALL) && (this->unk_312 == 1)) {
            s32 i;

            for (i = 0; i < ENST_BODYPART_MAX; i++) {
                this->unk_31C[i] = 0;
            }
        }
    }
    Actor_SetFocus(&this->actor, 0.0f);
    func_808A6220(this, play);
}

static s32 NvMmSt_OverrideLimbDraw(PlayState* play, s32 limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot, void* thisx,
                                   Gfx** gfx) {
    NvMmSt* this = (NvMmSt*)thisx;
    Color_RGB8 colour;

    if (limbIndex == OBJECT_ST_LIMB_04) {
        func_808A5DCC(this, &colour);
        gDPPipeSync((*gfx)++);
        gDPSetEnvColor((*gfx)++, colour.r, colour.g, colour.b, 0);
    }
    return false;
}

void NvMmSt_Draw(Actor* thisx, PlayState* play) {
    NvMmSt* this = (NvMmSt*)thisx;
    s32 i, count;

    if (!(this->unk_18C & 0x20)) {
        OPEN_DISPS(play->state.gfxCtx);
        if (func_808A6A3C(this)) {
            Gfx_SetupDL_25Xlu(play->state.gfxCtx);
            POLY_XLU_DISP = SkelAnime_Draw(play, this->skelAnime.skeleton, this->skelAnime.jointTable,
                                           NvMmSt_OverrideLimbDraw, NULL, &this->actor, POLY_XLU_DISP);
        } else {
            Gfx_SetupDL_25Opa(play->state.gfxCtx);
            POLY_OPA_DISP = SkelAnime_Draw(play, this->skelAnime.skeleton, this->skelAnime.jointTable,
                                           NvMmSt_OverrideLimbDraw, NULL, &this->actor, POLY_OPA_DISP);
        }
        CLOSE_DISPS(play->state.gfxCtx);
    }
    for (i = 0, count = 0; i < ENST_BODYPART_MAX; i++) {
        count += func_808A5988(this, play, i);
    }
    if (count != 0) {
        this->unk_31A += 2;
    }
    func_808A54B0(this, play);
}
