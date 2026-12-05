/*
 * Nightmareverse: MM's Skullwalltulas and Gold Skulltulas (En_Sw, MM id 0x050), ported closely (mm/README.md
 * "The grottos"). MM's model (object_st, the gold ones with its gold limbs), crawling on any wall or ceiling
 * (its own frame: the surface's normal, its forward and side, walked over the collision by line tests).
 *
 * Params as MM's: & 3 its type: 0 a Skullwalltula: rolls about its spot and, when Link climbs within reach,
 * laughs, turns and dashes at him, then back; 1 a Gold Skulltula hidden in a hive or crate (Obj_Comb,
 * Obj_Kibako2: it pops out, with its cutscene, when that breaks); 2, 3 a Gold Skulltula on a wall, on its path
 * ((params >> 8) & 0xFF) if it has one. (params & 0x3FC) >> 2 its chest flag (a gold one gone once set).
 * Hit (health 1), a Skullwalltula falls, bounces and goes up in flame; a gold one shrinks into its token
 * (MM's En_Si, not yet here: nothing appears).
 *
 * Adapted from MM:
 * - damage MM's way, from MM's tables (NvMmEnemy_TakeDamage); MM's draw effects and ice
 *   (NvMmEnemy_DrawDamageEffects, NvMmEnemy_SpawnIceEffects); the bumper's mask read from OoT's weapons;
 * - MM's SkinMatrix_SetRotateYRP and Lib_Vec3f_TranslateAndRotateY copied here (OoT hasn't them); OoT's
 *   matrix, line-test, colour-filter and dust calls for MM's (func_8002836C for MM's func_800B0EB0,
 *   func_8002EBCC for its glow);
 * - its path: MM's day-dependent paths (SubS_GetDayDependentPath) as the room's path itself;
 * - not yet (mm/BACKLOG.md): the token (En_Si), a Goron's pound hitting it (MM's playerImpact), the light
 *   arrow's rays (En_Clear_Tag), Tatl's hint.
 */
#include "global.h"
#include "nv_mm_sfx.h"
#include "nv_mm_enemy.h"
#include "z_nv_mm_csmgr.h"

s32 NvMmActor_Id(s32 mmId);
s32 NvMmCs_SpawningCsId(void);
void NvMmCs_ForgetActor(Actor* actor);

#define ST(name) ("__OTR__mm/objects/object_st/" name)

#define ENSW_GETS_3(params) ((params & 3) & 0xFF)
#define ENSW_GET_3(thisx) (ENSW_GETS_3((thisx)->params))
#define ENSW_GETS_3FC(params) (((params & 0x3FC) >> 2) & 0xFF)
#define ENSW_GET_3FC(thisx) (ENSW_GETS_3FC((thisx)->params))
#define ENSW_GET_PATH_INDEX(thisx) ((((thisx)->params & 0xFF00) >> 8) & 0xFF)
#define ENSW_PATH_INDEX_NONE 0xFF

#define ENSW_BODYPART_MAX 12
#define OBJECT_ST_LIMB_MAX 30

// MM's ACTOR_DRAW_DMGEFF_*
#define DMGEFF_FIRE NV_MM_DMGEFF_FIRE
#define DMGEFF_BLUE_FIRE NV_MM_DMGEFF_BLUE_FIRE
#define DMGEFF_FROZEN_NO_SFX NV_MM_DMGEFF_FROZEN_NO_SFX
#define DMGEFF_FROZEN_SFX NV_MM_DMGEFF_FROZEN_SFX
#define DMGEFF_LIGHT_ORBS NV_MM_DMGEFF_LIGHT_ORBS
#define DMGEFF_ELECTRIC_SPARKS_SMALL NV_MM_DMGEFF_ELECTRIC_SPARKS_SMALL

#define BGCHECKFLAG_GROUND 1

struct NvMmSw;
typedef void (*NvMmSwFunc)(struct NvMmSw*, PlayState*);

typedef struct NvMmSw {
    Actor actor;
    SkelAnime skelAnime;
    NvMmSwFunc actionFunc;
    ColliderJntSph collider; // MM's ColliderSphere: one sphere
    ColliderJntSphElement colliderElements[1];
    Path* path;
    Vec3s jointTable[OBJECT_ST_LIMB_MAX];
    Vec3s morphTable[OBJECT_ST_LIMB_MAX];
    Vec3f unk_350; // forward
    Vec3f unk_35C; // side
    Vec3f unk_368; // up (the surface's normal)
    Vec3f unk_374; // where it's going
    Vec3f bodyPartsPos[ENSW_BODYPART_MAX];
    u16 unk_410;
    u8 drawDmgEffType;
    f32 unk_414;
    f32 drawDmgEffFrozenSteamScales[ENSW_BODYPART_MAX];
    f32 unk_448;
    f32 unk_44C;
    f32 unk_450;
    s16 unk_454;
    s16 unk_456;
    s16 unk_458;
    s16 unk_45A;
    s16 unk_45C;
    s16 unk_45E;
    s16 unk_460;
    s16 unk_462;
    s16 unk_464[ENSW_BODYPART_MAX];
    s16 unk_47C[ENSW_BODYPART_MAX];
    s16 unk_494;
    s16 unk_496;
    s16 unk_498;
    s32 unk_49C;
    s32 unk_4A0;
    s16 csId;
} NvMmSw;

const size_t gNvMmSwSize = sizeof(NvMmSw);

static void func_808DA350(NvMmSw* this, PlayState* play);
static void func_808DA3F4(NvMmSw* this, PlayState* play);
static void func_808DA578(NvMmSw* this, PlayState* play);
static void func_808DA6FC(NvMmSw* this, PlayState* play);
static void func_808DA89C(NvMmSw* this, PlayState* play);
static void func_808DAA60(NvMmSw* this, PlayState* play);
static void func_808DACF4(NvMmSw* this, PlayState* play);
static void func_808DAEB4(NvMmSw* this, PlayState* play);
static void func_808DB100(NvMmSw* this, PlayState* play);
static void func_808DB25C(NvMmSw* this, PlayState* play);
static void func_808DB2E0(NvMmSw* this, PlayState* play);

static Vec3f sZeroVec = { 0.0f, 0.0f, 0.0f };

static ColliderJntSphElementInit sJntSphElementsInit[1] = {
    { { ELEMTYPE_UNK0, { 0xF7CFFFFF, 0x00, 0x00 }, { 0xF7CFFFFF, 0x00, 0x00 }, TOUCH_ON | TOUCH_SFX_NORMAL, BUMP_ON,
        OCELEM_ON },
      { 0, { { 0, 0, 0 }, 16 }, 100 } },
};

static ColliderJntSphInit sJntSphInit = {
    { COLTYPE_NONE, AT_ON | AT_TYPE_ENEMY, AC_ON | AC_TYPE_PLAYER, OC1_ON | OC1_TYPE_ALL, OC2_TYPE_1,
      COLSHAPE_JNTSPH },
    ARRAY_COUNT(sJntSphElementsInit),
    sJntSphElementsInit,
};

static const u8 sDamageTable[32] = {
    NV_MM_DMG_ENTRY(1, 0x0), NV_MM_DMG_ENTRY(1, 0x0), NV_MM_DMG_ENTRY(0, 0x0), NV_MM_DMG_ENTRY(1, 0x0),
    NV_MM_DMG_ENTRY(1, 0x0), NV_MM_DMG_ENTRY(1, 0x0), NV_MM_DMG_ENTRY(0, 0x0), NV_MM_DMG_ENTRY(1, 0x0),
    NV_MM_DMG_ENTRY(1, 0x0), NV_MM_DMG_ENTRY(1, 0x0), NV_MM_DMG_ENTRY(2, 0x0), NV_MM_DMG_ENTRY(2, 0x2),
    NV_MM_DMG_ENTRY(2, 0x3), NV_MM_DMG_ENTRY(2, 0x4), NV_MM_DMG_ENTRY(1, 0x0), NV_MM_DMG_ENTRY(1, 0x0),
    NV_MM_DMG_ENTRY(1, 0x0), NV_MM_DMG_ENTRY(2, 0x0), NV_MM_DMG_ENTRY(1, 0x0), NV_MM_DMG_ENTRY(1, 0x5),
    NV_MM_DMG_ENTRY(1, 0x0), NV_MM_DMG_ENTRY(1, 0x0), NV_MM_DMG_ENTRY(1, 0x0), NV_MM_DMG_ENTRY(1, 0x0),
    NV_MM_DMG_ENTRY(1, 0x0), NV_MM_DMG_ENTRY(0, 0x0), NV_MM_DMG_ENTRY(0, 0x0), NV_MM_DMG_ENTRY(0, 0x0),
    NV_MM_DMG_ENTRY(0, 0x0), NV_MM_DMG_ENTRY(0, 0x0), NV_MM_DMG_ENTRY(0, 0x0), NV_MM_DMG_ENTRY(1, 0x0),
};

// the gold ones': nuts and MM's 0x12 stun
static const u8 sDamageTable2[32] = {
    NV_MM_DMG_ENTRY(0, 0x1), NV_MM_DMG_ENTRY(1, 0x0), NV_MM_DMG_ENTRY(0, 0x0), NV_MM_DMG_ENTRY(1, 0x0),
    NV_MM_DMG_ENTRY(1, 0x0), NV_MM_DMG_ENTRY(1, 0x0), NV_MM_DMG_ENTRY(0, 0x0), NV_MM_DMG_ENTRY(1, 0x0),
    NV_MM_DMG_ENTRY(1, 0x0), NV_MM_DMG_ENTRY(1, 0x0), NV_MM_DMG_ENTRY(2, 0x0), NV_MM_DMG_ENTRY(2, 0x2),
    NV_MM_DMG_ENTRY(2, 0x3), NV_MM_DMG_ENTRY(2, 0x4), NV_MM_DMG_ENTRY(1, 0x0), NV_MM_DMG_ENTRY(1, 0x0),
    NV_MM_DMG_ENTRY(1, 0x0), NV_MM_DMG_ENTRY(2, 0x0), NV_MM_DMG_ENTRY(0, 0x1), NV_MM_DMG_ENTRY(1, 0x5),
    NV_MM_DMG_ENTRY(1, 0x0), NV_MM_DMG_ENTRY(1, 0x0), NV_MM_DMG_ENTRY(1, 0x0), NV_MM_DMG_ENTRY(1, 0x0),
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
} NvMmSwAnimInfo;

static const NvMmSwAnimInfo sAnimationInfo[4] = {
    { ST("object_st_Anim_000304"), 1.0f, 0, -1, ANIMMODE_ONCE_INTERP, 0 },
    { ST("object_st_Anim_000304"), 1.0f, 0, -1, ANIMMODE_ONCE_INTERP, -4 },
    { ST("object_st_Anim_0055A8"), 1.0f, 0, -1, ANIMMODE_LOOP_INTERP, -4 },
    { ST("object_st_Anim_005B98"), 1.0f, 0, -1, ANIMMODE_LOOP_INTERP, -4 },
};

/** MM's SubS_ChangeAnimationByInfoS. */
static void NvMmSw_ChangeAnim(SkelAnime* skelAnime, s32 index) {
    const NvMmSwAnimInfo* info = &sAnimationInfo[index];
    AnimationHeader* anim = (AnimationHeader*)info->anim;
    s16 endFrame = (info->endFrame < 0) ? Animation_GetLastFrame(anim) : info->endFrame;

    Animation_Change(skelAnime, anim, info->playSpeed, info->startFrame, endFrame, info->mode, info->morphFrames);
}

static ColliderJntSphElement* NvMmSw_Elem(NvMmSw* this) {
    return &this->collider.elements[0];
}

/** MM's Lib_Vec3f_TranslateAndRotateY. */
static void NvMmSw_TranslateAndRotateY(Vec3f* translation, s16 rotAngle, Vec3f* src, Vec3f* dst) {
    f32 cos = Math_CosS(rotAngle);
    f32 sin = Math_SinS(rotAngle);

    dst->x = translation->x + (src->x * cos + src->z * sin);
    dst->y = translation->y + src->y;
    dst->z = translation->z + (src->z * cos - src->x * sin);
}

/** MM's SkinMatrix_SetRotateYRP: (yaw) * (roll) * (pitch). */
static void NvMmSw_SetRotateYRP(MtxF* mf, s16 yaw, s16 roll, s16 pitch) {
    f32 cos2, sin, cos, zx, sin2, zy, xx, xy;

    sin = Math_SinS(roll);
    cos = Math_CosS(roll);
    mf->xx = cos;
    mf->zx = -sin;
    mf->wz = mf->wy = mf->wx = 0;
    mf->zw = mf->yw = mf->xw = 0;
    mf->ww = 1;
    if (yaw != 0) {
        sin2 = Math_SinS(yaw);
        cos2 = Math_CosS(yaw);
        mf->zz = cos * cos2;
        mf->zy = cos * sin2;
        mf->xz = sin * cos2;
        mf->xy = sin * sin2;
        mf->yz = -sin2;
        mf->yy = cos2;
    } else {
        mf->zz = cos;
        mf->xz = sin;
        mf->xy = mf->zy = mf->yz = 0;
        mf->yy = 1;
    }
    if (pitch != 0) {
        sin2 = Math_SinS(pitch);
        cos2 = Math_CosS(pitch);
        xx = mf->xx;
        xy = mf->xy;
        mf->xx = (xx * cos2) + (xy * sin2);
        mf->xy = xy * cos2 - (xx * sin2);
        zy = mf->zy;
        zx = mf->zx;
        mf->zx = (zx * cos2) + (zy * sin2);
        mf->zy = (zy * cos2) - (zx * sin2);
        mf->yx = mf->yy * sin2;
        mf->yy = mf->yy * cos2;
    } else {
        mf->yx = 0;
    }
}

/** MM's func_808D8940: dust where it lands. */
static void func_808D8940(NvMmSw* this, PlayState* play) {
    static Color_RGBA8 sPrimColor = { 170, 130, 90, 255 };
    static Color_RGBA8 sEnvColor = { 100, 60, 20, 0 };
    Vec3f spB8, spAC, spA0, sp94;
    s32 i;
    s32 scale;
    s16 angle = (Rand_ZeroOne() - 0.5f) * 0x10000;

    spA0.y = this->actor.floorHeight;
    for (i = 0; i < 8; i++, angle += 0x1FFE) {
        scale = (Rand_ZeroOne() * 4.0f) + 8.0f;
        sp94.x = 0.0f;
        sp94.y = (Rand_ZeroOne() * 0.2f) + 0.1f;
        sp94.z = Rand_ZeroOne() + 1.0f;
        NvMmSw_TranslateAndRotateY(&sZeroVec, angle, &sp94, &spAC);
        sp94.x = 0.0f;
        sp94.y = 0.7f;
        sp94.z = 2.0f;
        NvMmSw_TranslateAndRotateY(&sZeroVec, angle, &sp94, &spB8);
        spA0.x = this->actor.world.pos.x + (2.0f * spB8.x);
        spA0.z = this->actor.world.pos.z + (2.0f * spB8.z);
        func_8002836C(play, &spA0, &spB8, &spAC, &sPrimColor, &sEnvColor, 60, 30, scale);
    }
}

/** MM's func_808D8B58: its draw effect's parts round it. */
static s32 func_808D8B58(NvMmSw* this) {
    s16 angle = (s16)((s16)(Rand_ZeroOne() * 1000.0f) % ENSW_BODYPART_MAX) * 0x1555;
    s32 i;

    for (i = 0; i < ENSW_BODYPART_MAX; i++, angle += 0x1555) {
        if (this->drawDmgEffType != DMGEFF_FROZEN_NO_SFX) {
            this->unk_464[i] = (Rand_ZeroOne() * 16.0f) + 8.0f;
        } else {
            this->unk_464[i] = 80;
        }
        this->unk_47C[i] = this->unk_464[i];
        this->drawDmgEffFrozenSteamScales[i] = 0.45000002f;
        if ((this->drawDmgEffType == DMGEFF_FIRE) || (this->drawDmgEffType == DMGEFF_BLUE_FIRE) ||
            (this->drawDmgEffType == DMGEFF_FROZEN_NO_SFX)) {
            this->bodyPartsPos[i].y = (Rand_ZeroOne() - 0.5f) * 20.0f;
        } else {
            this->bodyPartsPos[i].y = ((Rand_ZeroOne() - 0.5f) * 20.0f) + 10.0f;
        }
        this->bodyPartsPos[i].x = Math_SinS(angle) * 10.0f;
        this->bodyPartsPos[i].z = Math_CosS(angle) * 10.0f;
    }
    this->unk_462 = 1;
    return 0;
}

static s32 func_808D8D60(NvMmSw* this, PlayState* play, s32 bodyPartIndex) {
    s32 ret = 0;
    u8 type;
    Vec3f pos[1];
    f32 alpha;

    if (bodyPartIndex < this->unk_462) {
        if (this->unk_464[bodyPartIndex] != 0) {
            alpha = (f32)this->unk_464[bodyPartIndex] / this->unk_47C[bodyPartIndex];
            type = this->drawDmgEffType;
            Math_ApproachF(&this->drawDmgEffFrozenSteamScales[bodyPartIndex], 0.3f, 0.3f, 0.5f);
            Math_Vec3f_Copy(&pos[0], &this->actor.world.pos);
            pos[0].x += this->bodyPartsPos[bodyPartIndex].x;
            pos[0].y += this->bodyPartsPos[bodyPartIndex].y;
            pos[0].z += this->bodyPartsPos[bodyPartIndex].z;
            if (type == DMGEFF_FROZEN_NO_SFX) {
                if ((this->unk_47C[bodyPartIndex] - this->unk_464[bodyPartIndex]) < 20) {
                    type = DMGEFF_FROZEN_SFX;
                }
                alpha = 1.0f;
            }
            NvMmEnemy_DrawDamageEffects(play, &this->actor, pos, ARRAY_COUNT(pos), 0.3f,
                                        this->drawDmgEffFrozenSteamScales[bodyPartIndex], alpha, type);
            ret = 1;
        }
    }
    return ret;
}

static void func_808D8ED0(NvMmSw* this, PlayState* play) {
    Vec3f pos;
    s32 i;

    for (i = 0; i < ENSW_BODYPART_MAX; i++) {
        Math_Vec3f_Copy(&pos, &this->actor.world.pos);
        pos.x += this->bodyPartsPos[i].x;
        pos.y += this->bodyPartsPos[i].y;
        pos.z += this->bodyPartsPos[i].z;
        Math_Vec3f_Copy(&this->bodyPartsPos[i], &pos);
    }
    NvMmEnemy_SpawnIceEffects(play, &this->actor, this->bodyPartsPos, ENSW_BODYPART_MAX, 3, 0.1f, 0.3f);
}

/** MM's func_808D8FC4: its sphere on it, and the checks. */
static void func_808D8FC4(NvMmSw* this, PlayState* play) {
    Sphere16* sph = &NvMmSw_Elem(this)->dim.worldSphere;

    sph->center.x = this->actor.world.pos.x;
    sph->center.y = this->actor.world.pos.y;
    sph->center.z = this->actor.world.pos.z;
    sph->radius = NvMmSw_Elem(this)->dim.modelSphere.radius * NvMmSw_Elem(this)->dim.scale;
    if (!(this->unk_410 & 0x10) && (this->actor.colChkInfo.health != 0) && (DECR(this->unk_458) <= 10)) {
        CollisionCheck_SetAC(play, &play->colChkCtx, &this->collider.base);
    }
    if (!(this->unk_410 & 0x10) && (this->actor.colChkInfo.health != 0)) {
        CollisionCheck_SetAT(play, &play->colChkCtx, &this->collider.base);
    }
    if (this->unk_410 & 4) {
        CollisionCheck_SetOC(play, &play->colChkCtx, &this->collider.base);
    }
}

static s32 func_808D90C4(NvMmSw* this) {
    if (this->actor.colChkInfo.damage < this->actor.colChkInfo.health) {
        this->actor.colChkInfo.health -= this->actor.colChkInfo.damage;
    } else {
        this->actor.colChkInfo.health = 0;
    }
    return this->actor.colChkInfo.health;
}

/** MM's func_808D90F0: turns about its up axis. */
static void func_808D90F0(NvMmSw* this, s32 arg1, s16 arg2) {
    Vec3f v;
    s16 prev;
    s16 delta;

    if (arg1 == 1) {
        prev = this->unk_494;
        Math_ApproachS(&this->unk_494, this->unk_496, 4, 0xE38);
        delta = this->unk_494 - prev;
    } else {
        delta = arg2;
    }
    Matrix_RotateAxis(BINANG_TO_RAD(delta), &this->unk_368, MTXMODE_NEW);
    Matrix_MultVec3f(&this->unk_350, &v);
    Math_Vec3f_Copy(&this->unk_350, &v);
    Math3D_Vec3f_Cross(&this->unk_368, &this->unk_350, &this->unk_35C);
}

/** MM's func_808D91C4: onto a new surface, its frame turned to the surface's normal. */
static s32 func_808D91C4(NvMmSw* this, CollisionPoly* floorPoly) {
    f32 angle, dot, mag;
    Vec3f normal, axis;

    this->actor.floorPoly = floorPoly;
    if (floorPoly == NULL) {
        return false;
    }
    normal.x = COLPOLY_GET_NORMAL(floorPoly->normal.x);
    normal.y = COLPOLY_GET_NORMAL(floorPoly->normal.y);
    normal.z = COLPOLY_GET_NORMAL(floorPoly->normal.z);

    dot = DOTXYZ(normal, this->unk_368);
    if (fabsf(dot) >= 0.999f) {
        return false;
    }
    angle = Math_FAcosF(dot);
    if (angle < 0.001f) {
        return false;
    }
    Math3D_Vec3f_Cross(&this->unk_368, &normal, &axis);
    mag = Math3D_Vec3fMagnitude(&axis);
    if (mag < 0.001f) {
        return false;
    }
    Math_Vec3f_Scale(&axis, 1.0f / mag);
    Matrix_RotateAxis(angle, &axis, MTXMODE_NEW);
    Matrix_MultVec3f(&this->unk_35C, &axis);
    Math_Vec3f_Copy(&this->unk_35C, &axis);
    Math3D_Vec3f_Cross(&this->unk_35C, &normal, &this->unk_350);
    mag = Math3D_Vec3fMagnitude(&this->unk_350);
    if (mag < 0.001f) {
        return false;
    }
    Math_Vec3f_Scale(&this->unk_350, 1.0f / mag);
    Math_Vec3f_Copy(&this->unk_368, &normal);
    return true;
}

/** MM's func_808D93BC: its world rotation from its frame. */
static void func_808D93BC(NvMmSw* this) {
    MtxF mf;

    mf.xx = this->unk_35C.x;
    mf.yx = this->unk_35C.y;
    mf.zx = this->unk_35C.z;
    mf.xy = this->unk_368.x;
    mf.yy = this->unk_368.y;
    mf.zy = this->unk_368.z;
    mf.xz = this->unk_350.x;
    mf.yz = this->unk_350.y;
    mf.zz = this->unk_350.z;
    Matrix_MtxFToYXZRotS(&mf, &this->actor.world.rot, false);
    this->actor.world.rot.x = -this->actor.world.rot.x;
}

/** MM's func_808D9440: a line test against walls, floors and ceilings it can crawl (not MM's wall types 5, 6). */
static s32 func_808D9440(PlayState* play, Vec3f* posA, Vec3f* posB, Vec3f* posResult, CollisionPoly** outPoly,
                         s32* bgId) {
    return BgCheck_EntityLineTest1(&play->colCtx, posA, posB, posResult, outPoly, true, true, true, true, bgId) &&
           !(SurfaceType_GetWallFlags(&play->colCtx, *outPoly, *bgId) & ((1 << 4) | (1 << 5)));
}

/** MM's func_808D94D0: a step over the surface (turning arg4, or towards unk_496 when arg3 is 1). */
static void func_808D94D0(NvMmSw* this, PlayState* play, s32 arg2, s32 arg3, s16 arg4) {
    CollisionPoly* spA4 = NULL;
    CollisionPoly* spA0 = NULL;
    Vec3f sp90, sp84, sp78, sp6C;
    s32 sp68 = BGCHECK_SCENE;
    s32 sp64 = BGCHECK_SCENE;
    f32 step;
    s32 i;

    func_808D90F0(this, arg3, arg4);
    this->actor.speedXZ = this->unk_44C;
    step = this->actor.speedXZ * 2.0f;

    sp90.x = this->actor.world.pos.x + (this->unk_368.x * 2.0f);
    sp90.y = this->actor.world.pos.y + (this->unk_368.y * 2.0f);
    sp90.z = this->actor.world.pos.z + (this->unk_368.z * 2.0f);
    sp84.x = this->actor.world.pos.x - (this->unk_368.x * 4.0f);
    sp84.y = this->actor.world.pos.y - (this->unk_368.y * 4.0f);
    sp84.z = this->actor.world.pos.z - (this->unk_368.z * 4.0f);

    if (func_808D9440(play, &sp90, &sp84, &sp6C, &spA0, &sp68)) {
        sp84.x = (this->unk_350.x * step) + sp90.x;
        sp84.y = (this->unk_350.y * step) + sp90.y;
        sp84.z = (this->unk_350.z * step) + sp90.z;
        if (func_808D9440(play, &sp90, &sp84, &sp78, &spA4, &sp64)) {
            func_808D91C4(this, spA4);
            Math_Vec3f_Copy(&this->actor.world.pos, &sp78);
            this->actor.floorBgId = sp64;
            this->actor.speedXZ = 0.0f;
        } else {
            if (spA0 != this->actor.floorPoly) {
                func_808D91C4(this, spA0);
            }
            Math_Vec3f_Copy(&this->actor.world.pos, &sp6C);
            this->actor.floorBgId = sp68;
        }
    } else {
        this->actor.speedXZ = 0.0f;
        step *= 3.0f;
        Math_Vec3f_Copy(&sp90, &sp84);
        for (i = 0; i < 3; i++) {
            if (i == 0) {
                sp84.x = sp90.x - (this->unk_350.x * step);
                sp84.y = sp90.y - (this->unk_350.y * step);
                sp84.z = sp90.z - (this->unk_350.z * step);
            } else if (i == 1) {
                sp84.x = sp90.x + (this->unk_35C.x * step);
                sp84.y = sp90.y + (this->unk_35C.y * step);
                sp84.z = sp90.z + (this->unk_35C.z * step);
            } else {
                sp84.x = sp90.x - (this->unk_35C.x * step);
                sp84.y = sp90.y - (this->unk_35C.y * step);
                sp84.z = sp90.z - (this->unk_35C.z * step);
            }
            if (func_808D9440(play, &sp90, &sp84, &sp78, &spA4, &sp64)) {
                func_808D91C4(this, spA4);
                Math_Vec3f_Copy(&this->actor.world.pos, &sp78);
                this->actor.floorBgId = sp64;
                break;
            }
        }
    }

    func_808D93BC(this);
    this->actor.shape.rot.x = -this->actor.world.rot.x;
    this->actor.shape.rot.y = this->actor.world.rot.y;
    this->actor.shape.rot.z = this->actor.world.rot.z;

    if (this->actor.speedXZ != 0.0f) {
        this->unk_44C = this->actor.speedXZ;
    }
    if (arg2 == 1) {
        Actor_MoveXYZ(&this->actor);
    }
}

/** MM's func_808D9894: a point into its own frame. */
static void func_808D9894(NvMmSw* this, Vec3f* vec) {
    Vec3f rel;
    MtxF mf;

    mf.xx = this->unk_35C.x;
    mf.xy = this->unk_35C.y;
    mf.xz = this->unk_35C.z;
    mf.xw = 0.0f;
    mf.yx = this->unk_368.x;
    mf.yy = this->unk_368.y;
    mf.yz = this->unk_368.z;
    mf.yw = 0.0f;
    mf.zx = this->unk_350.x;
    mf.zy = this->unk_350.y;
    mf.zz = this->unk_350.z;
    mf.zw = 0.0f;
    mf.wx = 0.0f;
    mf.wy = 0.0f;
    mf.wz = 0.0f;
    mf.ww = 0.0f;
    Matrix_Put(&mf);
    rel.x = vec->x - this->actor.world.pos.x;
    rel.y = vec->y - this->actor.world.pos.y;
    rel.z = vec->z - this->actor.world.pos.z;
    Matrix_MultVec3f(&rel, vec);
}

/** MM's func_808D9968: a gold one already taken. */
static s32 func_808D9968(NvMmSw* this, PlayState* play) {
    s32 param = ENSW_GET_3FC(&this->actor);

    return ENSW_GET_3(&this->actor) && (param != 0x3F) && Flags_GetTreasure(play, param);
}

/** MM's func_808D99C8: a Goron's pound nearby (MM's playerImpact; OoT has none: never, for now). */
static s32 func_808D99C8(NvMmSw* this, PlayState* play) {
    return false;
}

/** MM's func_808D9A70: rolling about where it is. */
static s32 func_808D9A70(NvMmSw* this, PlayState* play) {
    s16 turn = 0;
    f32 frame;

    if (DECR(this->unk_454) == 0) {
        if (!Animation_OnFrame(&this->skelAnime, this->skelAnime.endFrame)) {
            frame = this->skelAnime.endFrame - this->skelAnime.curFrame;
            turn = (80.0f * frame) * this->unk_450;
        } else {
            if (this->unk_456 != 0) {
                if (!ENSW_GET_3(&this->actor)) {
                    Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_STALWALL_ROLL);
                } else {
                    Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_STALGOLD_ROLL);
                }
                this->unk_456--;
                this->skelAnime.curFrame = 0.0f;
            } else {
                this->unk_454 = Rand_S16Offset(20, 20);
                this->unk_456 = (Rand_ZeroOne() * 10.0f) + 3.0f;
            }
            if (this->unk_456 % 2) {
                this->unk_450 = (Rand_ZeroOne() < 0.5f) ? -1.0f : 1.0f;
            }
        }
        func_808D94D0(this, play, 0, 0, turn);
    }
    return false;
}

/** MM's func_808D9C18: out of its hive or crate. */
static s32 func_808D9C18(NvMmSw* this) {
    Vec3f from, to;
    f32 v;
    s32 hiveOrCrate = (this->unk_498 == NvMmActor_Id(0x0E4)) || (this->unk_498 == NvMmActor_Id(0x0E5));

    // MM's: its parent a pot (0xF9, 0x82) or a hive or a crate (0xE4, 0xE5): straight out
    if (hiveOrCrate || (this->unk_498 == NvMmActor_Id(0x082)) || (this->unk_498 == NvMmActor_Id(0x0F9))) {
        this->actor.velocity.x = this->actor.speedXZ;
        this->actor.velocity.z = this->actor.speedXZ;
        this->actor.velocity.x *= Math_SinS(this->actor.world.rot.y);
        this->actor.velocity.z *= Math_CosS(this->actor.world.rot.y);
    } else {
        v = this->actor.speedXZ * this->unk_350.x;
        this->actor.velocity.x = v + (this->actor.speedXZ * this->unk_368.x);
        v = this->actor.speedXZ * this->unk_350.z;
        this->actor.velocity.z = v + this->actor.speedXZ * this->unk_368.z;
        this->actor.velocity.y = 14.0f;
        Math_Vec3f_Copy(&from, &this->actor.world.pos);
        Math_Vec3f_Copy(&to, &this->actor.world.pos);
        to.x += this->actor.velocity.x;
        to.y += this->actor.velocity.y;
        to.z += this->actor.velocity.z;
        this->actor.world.rot.x = 0;
        this->actor.world.rot.z = 0;
        this->actor.world.rot.y = Math_Vec3f_Yaw(&from, &to);
    }

    Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_STALTURA_APPEAR);

    if (ENSW_GET_3(&this->actor) == 1) {
        Actor_SetScale(&this->actor, 0.0f);
        this->actor.world.rot.x = 0;
        this->actor.world.rot.z = 0;
        this->actor.shape.rot = this->actor.world.rot;
        this->unk_410 |= 4;
    }
    this->actor.gravity = -1.4f;
    this->actor.parent = NULL;
    return false;
}

/** MM's func_808D9DA0: its frame from its rotation. */
static void func_808D9DA0(NvMmSw* this) {
    static Vec3f sUp = { 0.0f, 1.0f, 0.0f };
    MtxF mf;

    NvMmSw_SetRotateYRP(&mf, this->actor.shape.rot.x, this->actor.shape.rot.y, this->actor.shape.rot.z);
    SkinMatrix_Vec3fMtxFMultXYZ(&mf, &sUp, &this->unk_368);
    this->unk_350.x = Math_SinS(this->actor.shape.rot.y);
    this->unk_350.y = 0.0f;
    this->unk_350.z = Math_CosS(this->actor.shape.rot.y);
    this->unk_35C.x = Math_SinS((s16)(this->actor.shape.rot.y + 0x4000));
    this->unk_35C.y = 0.0f;
    this->unk_35C.z = Math_CosS((s16)(this->actor.shape.rot.y + 0x4000));
}

/** MM's func_808D9E44: off the wall, upside down, to fall. */
static void func_808D9E44(NvMmSw* this) {
    Vec3f pos;

    this->actor.shape.rot.z = -0x8000;
    this->actor.shape.rot.x = 0;
    this->actor.shape.rot.y = 0;
    this->actor.world.rot = this->actor.shape.rot;
    this->actor.gravity = -1.4f;
    this->actor.velocity.y = 0.0f;
    this->unk_456 = 2;
    Math_Vec3f_Copy(&pos, &this->actor.world.pos);
    pos.x += this->unk_368.x * 16.0f;
    pos.y += this->unk_368.y * 16.0f;
    pos.z += this->unk_368.z * 16.0f;
    Math_Vec3f_Copy(&this->actor.world.pos, &pos);
}

static void func_808D9F08(NvMmSw* this) {
    this->unk_454 = Rand_S16Offset(20, 20);
    this->unk_456 = (Rand_ZeroOne() * 10.0f) + 3.0f;
    this->unk_414 = 0.0f;
    this->unk_45E = this->unk_460;
}

/** MM's func_808D9F78: onto its surface. */
static void func_808D9F78(NvMmSw* this, PlayState* play, s32 arg2) {
    if (arg2) {
        Actor_ChangeCategory(play, &play->actorCtx, &this->actor, ACTORCAT_ENEMY);
    }
    Actor_SetScale(&this->actor, 0.02f);
    func_808D9DA0(this);
    this->actor.speedXZ = 10.0f;
    this->unk_44C = 10.0f;
    func_808D94D0(this, play, 0, 0, 0);
    this->actor.speedXZ = 0.0f;
    this->unk_44C = 0.0f;
    this->unk_450 = 1.0f;
    Math_Vec3f_Copy(&this->actor.home.pos, &this->actor.world.pos);
    this->unk_410 |= 4;
}

static void func_808DA024(NvMmSw* this, PlayState* play) {
    func_808D9DA0(this);
    this->actor.speedXZ = 10.0f;
    this->unk_44C = 10.0f;
    func_808D94D0(this, play, 0, 0, 0);
    this->actor.speedXZ = 0.0f;
    this->unk_44C = 0.0f;
    this->unk_450 = 1.0f;
}

/** MM's func_808DA08C: a hit; true when it's dead. */
static s32 func_808DA08C(NvMmSw* this, PlayState* play) {
    s32 ret = 0;
    s32 i;
    s32 hit = func_808D99C8(this, play);

    if (!hit && (this->collider.base.acFlags & AC_HIT)) {
        // MM's collision check lets through no hit its table refuses (no damage, no effect)
        hit = NvMmEnemy_TakeDamage(&this->actor, &NvMmSw_Elem(this)->info,
                                   ENSW_GET_3(&this->actor) ? sDamageTable2 : sDamageTable);
        if (!hit) {
            this->collider.base.acFlags &= ~AC_HIT;
        }
    }
    if (hit) {
        this->collider.base.acFlags &= ~AC_HIT;

        if (this->drawDmgEffType == DMGEFF_FROZEN_NO_SFX) {
            for (i = 0; i < ENSW_BODYPART_MAX; i++) {
                this->unk_464[i] = 0;
            }
            this->unk_45C = 0;
        } else if (!func_808D90C4(this)) {
            SoundSource_PlaySfxAtFixedWorldPos(play, &this->actor.world.pos, 40, NV_MM_SE_EN_STALTU_DEAD);
            Enemy_StartFinishingBlow(play, &this->actor);
            this->actor.flags &= ~ACTOR_FLAG_ATTENTION_ENABLED;
            if (!ENSW_GET_3(&this->actor)) {
                NvMmSw_ChangeAnim(&this->skelAnime, 3);
            }

            switch (this->actor.colChkInfo.damageEffect) {
                case 4:
                    this->drawDmgEffType = DMGEFF_LIGHT_ORBS;
                    this->unk_45C = 20;
                    func_808D8B58(this);
                    break;
                case 3:
                    this->drawDmgEffType = DMGEFF_FROZEN_NO_SFX;
                    this->unk_45C = 0;
                    func_808D8B58(this);
                    break;
                case 2:
                    this->drawDmgEffType = DMGEFF_FIRE;
                    this->unk_45C = 20;
                    func_808D8B58(this);
                    break;
                case 5:
                    this->drawDmgEffType = DMGEFF_ELECTRIC_SPARKS_SMALL;
                    this->unk_45C = 20;
                    func_808D8B58(this);
                    break;
                default:
                    this->drawDmgEffType = DMGEFF_BLUE_FIRE;
                    this->unk_45C = 0;
                    break;
            }

            if (!ENSW_GET_3(&this->actor) && (this->drawDmgEffType != DMGEFF_FROZEN_NO_SFX)) {
                func_808D9E44(this);
            }
            this->unk_458 = 20;
            this->unk_45A = 0;
            Actor_SetColorFilter(&this->actor, 0x4000, 200, 0, this->unk_458);
            ret = true;
        } else if (this->actor.colChkInfo.damageEffect == 1) {
            if (this->unk_45A == 0) {
                Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_COMMON_FREEZE);
                this->unk_45A = 40;
                Actor_SetColorFilter(&this->actor, 0, 200, 0, this->unk_45A);
            }
        } else {
            Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_STALTU_DAMAGE);
            this->unk_458 = 20;
            this->unk_45A = 0;
            Actor_SetColorFilter(&this->actor, 0x4000, 200, 0, this->unk_458);
        }
    }
    return ret;
}

/** MM's func_808DA350: waiting; Link climbing close, it laughs and goes for him. */
static void func_808DA350(NvMmSw* this, PlayState* play) {
    Player* player = GET_PLAYER(play);

    if ((player->stateFlags1 & PLAYER_STATE1_CLIMBING_LADDER) && (this->actor.xyzDistToPlayerSq < 8000.0f)) {
        Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_STALWALL_LAUGH);
        Math_Vec3f_Copy(&this->unk_374, &player->actor.world.pos);
        this->unk_410 &= ~0x20;
        this->unk_414 = 0.0f;
        this->actionFunc = func_808DA3F4;
    } else {
        func_808D9A70(this, play);
    }
}

/** MM's func_808DA3F4: turning to face where it goes. */
static void func_808DA3F4(NvMmSw* this, PlayState* play) {
    s16 yaw;
    s16 turn = 0;
    Vec3f target;
    f32 frames;

    if (!Animation_OnFrame(&this->skelAnime, this->skelAnime.endFrame)) {
        frames = this->skelAnime.endFrame - this->skelAnime.curFrame;
        turn = (s16)(80.0f * frames);
        Math_Vec3f_Copy(&target, &this->unk_374);
        func_808D9894(this, &target);
        yaw = Math_Atan2S(target.z, target.x);
        if (ABS(yaw) < turn) {
            this->skelAnime.curFrame = 0.0f;
            Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_STALWALL_DASH);
            this->unk_414 = 0.0f;
            this->actionFunc = (this->unk_410 & 0x20) ? func_808DA6FC : func_808DA578;
            turn = ABS(yaw);
        }
        turn *= (yaw < 0) ? -1 : 1;
    } else {
        Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_STALWALL_ROLL);
        this->skelAnime.curFrame = 0.0f;
    }
    func_808D94D0(this, play, 0, 0, turn);
}

/** MM's func_808DA578: the dash at Link (till it passes where he was), then back home. */
static void func_808DA578(NvMmSw* this, PlayState* play) {
    f32 dist;
    Vec3f target;

    if (!Animation_OnFrame(&this->skelAnime, this->skelAnime.endFrame)) {
        this->unk_44C = 0.3f * (this->skelAnime.endFrame - this->skelAnime.curFrame);
        func_808D94D0(this, play, 1, 0, 0);
        if ((this->actor.speedXZ == 0.0f) && (this->unk_44C != 0.0f)) {
            Math_Vec3f_Copy(&target, &this->unk_374);
            func_808D9894(this, &target);
            func_808D94D0(this, play, 0, 0, Math_Atan2S(target.z, target.x));
        }
    } else if (this->unk_410 & 0x20) {
        Math_Vec3f_Copy(&this->unk_374, &this->actor.home.pos);
        this->actionFunc = func_808DA3F4;
    } else {
        Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_STALWALL_DASH);
        this->skelAnime.curFrame = 0.0f;
    }

    dist = Math_Vec3f_DistXYZ(&this->actor.world.pos, &this->unk_374);
    if (!(this->unk_410 & 0x20) && ((s32)this->unk_414 != 0) && ((s32)this->unk_414 < (s32)dist)) {
        this->unk_410 |= 0x20;
    }
    this->unk_414 = dist;
}

/** MM's func_808DA6FC: back home. */
static void func_808DA6FC(NvMmSw* this, PlayState* play) {
    f32 dist;
    Vec3f target;

    if (!Animation_OnFrame(&this->skelAnime, this->skelAnime.endFrame)) {
        this->unk_44C = 0.14f * (this->skelAnime.endFrame - this->skelAnime.curFrame);
        func_808D94D0(this, play, 1, 0, 0);
        if ((this->actor.speedXZ == 0.0f) && (this->unk_44C != 0.0f)) {
            Math_Vec3f_Copy(&target, &this->unk_374);
            func_808D9894(this, &target);
            func_808D94D0(this, play, 0, 0, Math_Atan2S(target.z, target.x));
        }
    } else {
        Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_STALWALL_DASH);
        this->skelAnime.curFrame = 0.0f;
    }

    dist = Math_Vec3f_DistXYZ(&this->actor.world.pos, &this->unk_374);
    if (((s32)this->unk_414 != 0) && ((s32)this->unk_414 < (s32)dist)) {
        Math_Vec3f_Copy(&this->actor.world.pos, &this->unk_374);
        this->unk_454 = Rand_S16Offset(20, 20);
        this->unk_456 = (Rand_ZeroOne() * 10.0f) + 3.0f;
        this->actionFunc = func_808DA350;
        this->skelAnime.curFrame = 0.0f;
    }
    this->unk_414 = dist;
}

/** MM's func_808DA89C: dying (frozen: thawing first; a Skullwalltula falls and bounces). */
static void func_808DA89C(NvMmSw* this, PlayState* play) {
    if (this->drawDmgEffType == DMGEFF_FROZEN_NO_SFX) {
        s32 i, count;

        for (i = 0, count = 0; i < ENSW_BODYPART_MAX; i++) {
            if (this->unk_464[i] != 0) {
                this->unk_464[i]--;
            }
            if (this->unk_464[i] == 0) {
                count++;
            }
        }
        if (count == ENSW_BODYPART_MAX) {
            if (!ENSW_GET_3(&this->actor)) {
                func_808D9E44(this);
            }
            this->drawDmgEffType = DMGEFF_BLUE_FIRE;
            func_808D8ED0(this, play);
        }
    } else if (ENSW_GET_3(&this->actor)) {
        this->actionFunc = func_808DAEB4;
    } else {
        if (this->actor.bgCheckFlags & BGCHECKFLAG_GROUND) {
            f32 bounce;

            this->actor.shape.yOffset = 400.0f;
            bounce = fabsf(this->actor.velocity.y) * 0.6f;
            this->actor.velocity.y = bounce;
            this->unk_448 = bounce;
            this->actor.speedXZ = 0.0f;
            if ((s32)bounce != 0) {
                Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_STALTURA_BOUND);
            } else {
                this->actionFunc = func_808DAEB4;
                this->actor.velocity.y = 0.0f;
            }
            if ((s32)this->actor.velocity.y >= 2) {
                func_808D8940(this, play);
            }
        } else {
            Math_ApproachF(&this->actor.shape.yOffset, 400.0f, 0.3f, 1000.0f);
        }
        Actor_MoveXZGravity(&this->actor);
        Actor_UpdateBgCheckInfo(play, &this->actor, 30.0f, 12.0f, 0.0f, 4); // MM's UPDBGCHECKINFO_FLAG_4
    }
}

/** MM's func_808DAA60: a gold one on its path, waiting and rolling between points. */
static void func_808DAA60(NvMmSw* this, PlayState* play) {
    Vec3s* points = SEGMENTED_TO_VIRTUAL(this->path->points);
    s16 yaw;
    s16 turn = 0;
    Vec3f target;

    if (DECR(this->unk_454) == 0) {
        if (!Animation_OnFrame(&this->skelAnime, this->skelAnime.endFrame)) {
            turn = 80.0f * (this->skelAnime.endFrame - this->skelAnime.curFrame);
            if (this->unk_45E == 0) {
                target.x = points[this->unk_4A0].x;
                target.y = points[this->unk_4A0].y;
                target.z = points[this->unk_4A0].z;
                func_808D9894(this, &target);
                yaw = Math_Atan2S(target.z, target.x);
                if (ABS(yaw) < turn) {
                    this->skelAnime.curFrame = 0.0f;
                    Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_STALWALL_DASH);
                    this->unk_374.x = points[this->unk_4A0].x;
                    this->unk_374.y = points[this->unk_4A0].y;
                    this->unk_374.z = points[this->unk_4A0].z;
                    this->actionFunc = func_808DACF4;
                    this->unk_414 = 0.0f;
                    turn = ABS(yaw);
                }
                turn *= (yaw < 0) ? -1 : 1;
            }
        } else {
            if (this->unk_456 != 0) {
                Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_STALGOLD_ROLL);
                this->unk_456--;
                this->skelAnime.curFrame = 0.0f;
            } else {
                this->unk_454 = Rand_S16Offset(20, 20);
                this->unk_456 = (Rand_ZeroOne() * 10.0f) + 3.0f;
                if (this->unk_45E != 0) {
                    this->unk_45E--;
                }
            }
            if (this->unk_456 % 2) {
                this->unk_450 = (Rand_ZeroOne() < 0.5f) ? -1.0f : 1.0f;
            }
        }
    }
    func_808D94D0(this, play, 0, 0, turn);
}

/** MM's func_808DACF4: to its path's next point. */
static void func_808DACF4(NvMmSw* this, PlayState* play) {
    f32 dist;
    Vec3f target;

    if (!Animation_OnFrame(&this->skelAnime, this->skelAnime.endFrame)) {
        this->unk_44C = 0.1f * (this->skelAnime.endFrame - this->skelAnime.curFrame);
        func_808D94D0(this, play, 1, 0, 0);
        if ((this->actor.speedXZ == 0.0f) && (this->unk_44C != 0.0f)) {
            Math_Vec3f_Copy(&target, &this->unk_374);
            func_808D9894(this, &target);
            func_808D94D0(this, play, 0, 0, Math_Atan2S(target.z, target.x));
        }
    } else {
        Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_STALWALL_DASH);
        this->skelAnime.curFrame = 0.0f;
    }

    dist = Math_Vec3f_DistXYZ(&this->actor.world.pos, &this->unk_374);
    if (((s32)this->unk_414 != 0) && ((s32)this->unk_414 < (s32)dist)) {
        Math_Vec3f_Copy(&this->actor.world.pos, &this->unk_374);
        this->unk_4A0 += this->unk_49C;
        if ((this->unk_4A0 >= this->path->count) || (this->unk_4A0 < 0)) {
            this->unk_49C = -this->unk_49C;
            this->unk_4A0 += this->unk_49C * 2;
        }
        if (this->unk_410 & 8) {
            func_808D9F08(this);
            this->actionFunc = func_808DAA60;
        } else {
            this->actionFunc = func_808DB100;
        }
    }
    this->unk_414 = dist;
}

/** MM's func_808DAEB4: dead: burning away (a gold one shrinking into its token). */
static void func_808DAEB4(NvMmSw* this, PlayState* play) {
    s32 i, count;

    if (this->unk_410 & 2) {
        if (!ENSW_GET_3(&this->actor)) {
            if (this->unk_410 & 4) {
                if (DECR(this->unk_45C) == 0) {
                    this->unk_410 &= ~4;
                }
            }
            for (i = 0, count = 0; i < ENSW_BODYPART_MAX; i++) {
                if (this->unk_464[i] != 0) {
                    this->unk_464[i]--;
                }
                if (this->unk_464[i] == 0) {
                    count++;
                }
            }
            if (count == ENSW_BODYPART_MAX) {
                Actor_Kill(&this->actor);
            }
        } else {
            Math_ApproachF(&this->actor.scale.x, 0.0f, 0.08f, 1.0f);
            Actor_SetScale(&this->actor, this->actor.scale.x);
            if ((s32)(this->actor.scale.x * 100.0f) == 0) {
                // MM: its token (En_Si) here, (params as its own), with NV_MM_SE_SY_KINSTA_MARK_APPEAR. Not yet.
                Actor_Kill(&this->actor);
            }
            func_808D94D0(this, play, 0, 0, 0x1554);
        }
    } else if (DECR(this->unk_45C) == 0) {
        this->unk_410 |= 2;
        if (!ENSW_GET_3(&this->actor) && (this->drawDmgEffType == DMGEFF_BLUE_FIRE)) {
            func_808D8B58(this);
            this->unk_45C = 10;
        } else {
            this->unk_45C = 20;
        }
    }
}

/** MM's func_808DB100: a gold one waiting (in its hive or crate: till that breaks). */
static void func_808DB100(NvMmSw* this, PlayState* play) {
    if (this->actor.parent != NULL) {
        this->unk_498 = this->actor.parent->id;
        this->unk_456 = 0;
        this->unk_454 = 0;
        this->skelAnime.curFrame = 0.0f;
        Actor_ChangeCategory(play, &play->actorCtx, &this->actor, ACTORCAT_NPC);
        this->actionFunc = func_808DB25C;
        return;
    }
    if (!(this->unk_410 & 1)) {
        func_808D9A70(this, play);
        return;
    }
    if ((DECR(this->unk_454) == 0) && Animation_OnFrame(&this->skelAnime, this->skelAnime.endFrame)) {
        if (this->unk_456 != 0) {
            if (!ENSW_GET_3(&this->actor)) {
                Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_STALWALL_ROLL);
            } else {
                Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_STALGOLD_ROLL);
            }
            this->unk_456--;
            this->skelAnime.curFrame = 0.0f;
        } else {
            this->unk_454 = Rand_S16Offset(20, 20);
            this->unk_456 = (Rand_ZeroOne() * 10.0f) + 3.0f;
        }
    }
}

/** MM's func_808DB25C: its cutscene out. */
static void func_808DB25C(NvMmSw* this, PlayState* play) {
    if (NvMmCsMgr_GetCurrentCsId() == NV_MM_CS_ID_GLOBAL_TALK) {
        NvMmCsMgr_Stop(NV_MM_CS_ID_GLOBAL_TALK);
    } else if (NvMmCsMgr_IsNext(this->csId)) {
        NvMmCsMgr_StartWithPlayerCs(this->csId, &this->actor);
        func_808D9C18(this);
        this->actionFunc = func_808DB2E0;
    } else {
        NvMmCsMgr_Queue(this->csId);
    }
}

/** MM's func_808DB2E0: popping out, bouncing to rest. */
static void func_808DB2E0(NvMmSw* this, PlayState* play) {
    f32 bounce;

    if (this->actor.bgCheckFlags & BGCHECKFLAG_GROUND) {
        func_808D9F78(this, play, false);
        bounce = fabsf(this->actor.velocity.y) * 0.6f;
        this->actor.velocity.x *= 0.5f;
        this->actor.velocity.y = bounce;
        this->unk_448 = bounce;
        this->actor.velocity.z *= 0.5f;
        if ((s32)bounce != 0) {
            Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_STALTURA_BOUND);
        } else {
            Actor_ChangeCategory(play, &play->actorCtx, &this->actor, ACTORCAT_ENEMY);
            Math_Vec3f_Copy(&this->actor.velocity, &sZeroVec);
            this->unk_410 &= ~(0x10 | 0x1);
            this->actionFunc = func_808DB100;
        }
        if ((s32)this->actor.velocity.y >= 2) {
            func_808D8940(this, play);
        }
    }
    Math_ApproachF(&this->actor.scale.x, 0.02f, 0.4f, 1.0f);
    Actor_SetScale(&this->actor, this->actor.scale.x);
    this->actor.velocity.y += this->actor.gravity;
    Actor_UpdatePos(&this->actor);
    Actor_UpdateBgCheckInfo(play, &this->actor, 30.0f, 12.0f, 0.0f, 4);
}

void NvMmSw_Init(Actor* thisx, PlayState* play) {
    NvMmSw* this = (NvMmSw*)thisx;
    ColliderJntSphElementInit elem = sJntSphElementsInit[0];
    ColliderJntSphInit init = sJntSphInit;
    s32 pathIndex;

    this->csId = NvMmCs_SpawningCsId();
    if (func_808D9968(this, play)) {
        Actor_Kill(&this->actor);
        return;
    }
    ActorShape_Init(&this->actor.shape, 0.0f, NULL, 0.0f);
    SkelAnime_Init(play, &this->skelAnime, (SkeletonHeader*)ST("object_st_Skel_005298"), NULL, this->jointTable,
                   this->morphTable, OBJECT_ST_LIMB_MAX);
    NvMmSw_ChangeAnim(&this->skelAnime, 0);
    this->skelAnime.playSpeed = 4.0f;

    elem.info.bumper.dmgFlags = NvMmEnemy_OotDmgFlags(elem.info.bumper.dmgFlags);
    init.elements = &elem;
    Collider_InitJntSph(play, &this->collider);
    Collider_SetJntSph(play, &this->collider, &this->actor, &init, this->colliderElements);
    NvMmSw_Elem(this)->dim.worldSphere.radius = elem.dim.modelSphere.radius;
    this->actor.colChkInfo.damageTable = &gNvMmNoDamageTable;
    this->actor.colChkInfo.health = 1;
    this->actor.colChkInfo.mass = MASS_IMMOVABLE;
    NvMmSw_Elem(this)->info.toucher.damage = !ENSW_GET_3(&this->actor) ? 8 : 16;

    // MM's SubS_GetDayDependentPath: the room's path (its day-by-day alternatives not followed)
    pathIndex = ENSW_GET_PATH_INDEX(&this->actor);
    this->path = ((pathIndex != ENSW_PATH_INDEX_NONE) && (play->setupPathList != NULL))
                     ? &play->setupPathList[pathIndex]
                     : NULL;
    if (this->path != NULL) {
        this->unk_4A0 = 1;
    }

    switch (ENSW_GET_3(&this->actor)) {
        case 0:
            func_808D9F78(this, play, true);
            this->actionFunc = func_808DA350;
            break;

        case 1:
            this->actor.flags &= ~ACTOR_FLAG_ATTENTION_ENABLED;
            this->actor.flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED;
            this->unk_460 = ABS(thisx->world.rot.z);
            if (this->actor.world.rot.z >= 0) {
                this->unk_410 |= 8;
            }
            func_808DA024(this, play);
            this->unk_410 |= (0x10 | 0x1);
            this->unk_410 &= ~4;
            this->actionFunc = func_808DB100;
            break;

        case 2:
        case 3:
            this->actor.flags &= ~ACTOR_FLAG_ATTENTION_ENABLED;
            this->actor.flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED;
            this->unk_460 = ABS(thisx->world.rot.z);
            if (this->actor.world.rot.z >= 0) {
                this->unk_410 |= 8;
            }
            func_808D9F78(this, play, true);
            if (this->path != NULL) {
                this->unk_49C = 1;
                func_808D9F08(this);
                this->actionFunc = func_808DAA60;
            } else {
                this->actionFunc = func_808DB100;
            }
            break;
    }
}

void NvMmSw_Destroy(Actor* thisx, PlayState* play) {
    NvMmSw* this = (NvMmSw*)thisx;

    Collider_DestroyJntSph(play, &this->collider);
    NvMmCs_ForgetActor(thisx);
}

void NvMmSw_Update(Actor* thisx, PlayState* play) {
    NvMmSw* this = (NvMmSw*)thisx;

    if (func_808DA08C(this, play)) {
        this->actionFunc = func_808DA89C;
    } else if (DECR(this->unk_45A) == 0) {
        this->actionFunc(this, play);
    }
    if ((this->drawDmgEffType != DMGEFF_FROZEN_NO_SFX) || (this->unk_45A != 0)) {
        SkelAnime_Update(&this->skelAnime);
    }
    Actor_SetFocus(&this->actor, 0.0f);
    func_808D8FC4(this, play);
}

static s32 NvMmSw_OverrideLimbDraw(PlayState* play, s32 limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot, void* thisx) {
    NvMmSw* this = (NvMmSw*)thisx;

    if (ENSW_GET_3(&this->actor)) { // a gold one's limbs
        switch (limbIndex) {
            case 0x17: *dList = (Gfx*)ST("object_st_DL_004788"); break;
            case 0x08: *dList = (Gfx*)ST("object_st_DL_0046F0"); break;
            case 0x0E: *dList = (Gfx*)ST("object_st_DL_004658"); break;
            case 0x0B: *dList = (Gfx*)ST("object_st_DL_0045C0"); break;
            case 0x1A: *dList = (Gfx*)ST("object_st_DL_004820"); break;
            case 0x14: *dList = (Gfx*)ST("object_st_DL_0048B8"); break;
            case 0x11: *dList = (Gfx*)ST("object_st_DL_004950"); break;
            case 0x1D: *dList = (Gfx*)ST("object_st_DL_0049E8"); break;
            case 0x05: *dList = (Gfx*)ST("object_st_DL_003FB0"); break;
            case 0x04: *dList = (Gfx*)ST("object_st_DL_0043D8"); break;
            default: break;
        }
    }
    return false;
}

void NvMmSw_Draw(Actor* thisx, PlayState* play) {
    NvMmSw* this = (NvMmSw*)thisx;
    s32 i, count;

    if (this->unk_410 & 4) {
        if (ENSW_GET_3(&this->actor)) {
            func_8002EBCC(&this->actor, play, 0);
        }
        Gfx_SetupDL_25Opa(play->state.gfxCtx);
        Matrix_RotateX(BINANG_TO_RAD(-0x3C72), MTXMODE_APPLY);
        SkelAnime_DrawOpa(play, this->skelAnime.skeleton, this->skelAnime.jointTable, NvMmSw_OverrideLimbDraw, NULL,
                          &this->actor);
    }
    for (i = 0, count = 0; i < ENSW_BODYPART_MAX; i++) {
        count += func_808D8D60(this, play, i);
    }
    if (count != 0) {
        this->unk_462 += 3;
    }
}
