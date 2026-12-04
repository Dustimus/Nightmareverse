/*
 * Nightmareverse: MM's big icicles (Obj_Bigicicle, MM id 0x1C8), ported closely (mm/README.md "The field's
 * scenery"). Arrows (MM's normal, fire, ice and light: its 0x3820) crack it, with its cutscene; the
 * second hit (the first, when its rot x is 0) drops it, and landing in a block of ice (Obj_Ice_Poly,
 * z_nv_mm_icepoly.c) sets its switch flag, which shatters the block. The field's one hangs over the two
 * blocks on the way north.
 */
#include "global.h"
#include <stdio.h>
#include <stdlib.h>
#include "nv_mm_sfx.h"
#include "nv_mm_enemy.h"
#include "z_nv_mm_csmgr.h"

#define ICICLE(name) ((Gfx*)("__OTR__mm/objects/object_bigicicle/" name))

s32 NvMmIcePoly_Contains(Actor* icePoly, Actor* other);
void NvMmMatAnim_Draw(PlayState* play, const char* path);

#define OBJBIGICLE_GET_SWITCH_FLAG_MASK(thisx) ((thisx)->params & 0xFF)
#define OBJBIGICLE_GET_SWITCH_FLAG(thisx) ((thisx)->params)
#define OBJBIGICLE_GET_FF00(thisx) (((thisx)->params >> 8) & 0xFF)
#define MM_DMG_ARROWS 0x3820 // (MM's normal, fire, ice and light arrows)

struct NvMmBigicicle;
typedef void (*NvMmBigicicleActionFunc)(struct NvMmBigicicle*, PlayState*);

typedef struct NvMmBigicicle {
    Actor actor;
    NvMmBigicicleActionFunc actionFunc;
    u8 unk_148; // its rot x: nonzero takes two hits
    u8 unk_149; // hits so far
    s16 unk_14A;
    s16 csId;
    ColliderCylinder collider1;
    ColliderCylinder collider2;
} NvMmBigicicle;

const size_t gNvMmBigicicleSize = sizeof(NvMmBigicicle);

void NvMmBigicicle_Draw(Actor* thisx, PlayState* play);
static void NvMmBigicicle_Idle(NvMmBigicicle* this, PlayState* play);
static void NvMmBigicicle_StartCs(NvMmBigicicle* this, PlayState* play);
static void NvMmBigicicle_Wobble(NvMmBigicicle* this, PlayState* play);
static void NvMmBigicicle_Fall(NvMmBigicicle* this, PlayState* play);
static void NvMmBigicicle_Shatter(NvMmBigicicle* this, PlayState* play);

static ColliderCylinderInit sCylinderInit1 = {
    { COLTYPE_HARD, AT_NONE, AC_ON | AC_TYPE_PLAYER, OC1_ON | OC1_TYPE_ALL, OC2_TYPE_2, COLSHAPE_CYLINDER },
    { ELEMTYPE_UNK0, { 0x00000000, 0x00, 0x00 }, { 0x00003820, 0x00, 0x00 }, TOUCH_NONE | TOUCH_SFX_NORMAL, BUMP_ON,
      OCELEM_ON },
    { 23, 68, -40, { 0, 0, 0 } },
};

static ColliderCylinderInit sCylinderInit2 = {
    { COLTYPE_HARD, AT_NONE, AC_ON | AC_HARD | AC_TYPE_PLAYER, OC1_ON | OC1_TYPE_ALL, OC2_TYPE_2, COLSHAPE_CYLINDER },
    { ELEMTYPE_UNK0, { 0x00000000, 0x00, 0x00 }, { 0xF7CFFFFF, 0x00, 0x00 }, TOUCH_NONE | TOUCH_SFX_NORMAL, BUMP_ON,
      OCELEM_ON },
    { 31, 90, -150, { 0, 0, 0 } },
};

static Vec3f D_80AE987C = { 0.0f, -1.0f, 0.0f };
static Vec3f sZeroVec = { 0.0f, 0.0f, 0.0f };

static InitChainEntry sInitChain[] = {
    ICHAIN_F32(gravity, -2, ICHAIN_CONTINUE),
    ICHAIN_F32(uncullZoneForward, 5600, ICHAIN_STOP),
};

static Color_RGBA8 D_80AE9894 = { 250, 250, 250, 255 };
static Color_RGBA8 D_80AE9898 = { 180, 180, 180, 255 };

static Gfx* D_80AE989C[] = { ICICLE("object_bigicicle_DL_001D10"), ICICLE("object_bigicicle_DL_002530"),
                             ICICLE("object_bigicicle_DL_002C20") };
static Gfx* D_80AE98A8[] = { ICICLE("object_bigicicle_DL_000B20"), ICICLE("object_bigicicle_DL_000D60"),
                             ICICLE("object_bigicicle_DL_000F40") };

static void NvMmBigicicle_Log(const char* what) {
    if (getenv("NV_LOG") != NULL) {
        printf("NVMM big icicle: %s\n", what);
        fflush(stdout);
    }
}

void NvMmBigicicle_Init(Actor* thisx, PlayState* play) {
    NvMmBigicicle* this = (NvMmBigicicle*)thisx;
    ColliderCylinderInit init1 = sCylinderInit1;
    ColliderCylinderInit init2 = sCylinderInit2;
    f32 sp30;
    s32 sp28;

    Actor_ProcessInitChain(&this->actor, sInitChain);
    this->csId = NvMmCs_SpawningCsId();

    sp28 = OBJBIGICLE_GET_FF00(&this->actor);
    if ((sp28 == 0) || (sp28 == 0xFF)) {
        sp28 = 0x3C;
    }
    Actor_SetScale(&this->actor, sp28 * 0.001f);

    this->actor.params = OBJBIGICLE_GET_SWITCH_FLAG_MASK(&this->actor);
    this->actor.colChkInfo.mass = MASS_IMMOVABLE;
    sp30 = sp28 * (1.0f / 60.0f);

    init1.info.bumper.dmgFlags = NvMmEnemy_OotDmgFlags(init1.info.bumper.dmgFlags);
    init2.info.bumper.dmgFlags = NvMmEnemy_OotDmgFlags(init2.info.bumper.dmgFlags);

    Collider_InitCylinder(play, &this->collider1);
    Collider_SetCylinder(play, &this->collider1, &this->actor, &init1);
    this->collider1.dim.radius *= sp30;
    this->collider1.dim.height *= sp30;
    this->collider1.dim.yShift *= sp30;

    Collider_InitCylinder(play, &this->collider2);
    Collider_SetCylinder(play, &this->collider2, &this->actor, &init2);
    this->collider2.dim.radius *= sp30;
    this->collider2.dim.height *= sp30;
    this->collider2.dim.yShift *= sp30;

    if (Flags_GetSwitch(play, OBJBIGICLE_GET_SWITCH_FLAG(&this->actor))) {
        Actor_Kill(&this->actor);
        return;
    }

    this->unk_148 = this->actor.shape.rot.x;
    this->actor.shape.rot.x = 0x4000;

    Collider_UpdateCylinder(&this->actor, &this->collider1);
    Collider_UpdateCylinder(&this->actor, &this->collider2);

    this->unk_149 = 0;
    this->actor.draw = NvMmBigicicle_Draw;
    this->actionFunc = NvMmBigicicle_Idle;
}

void NvMmBigicicle_Destroy(Actor* thisx, PlayState* play) {
    NvMmBigicicle* this = (NvMmBigicicle*)thisx;

    Collider_DestroyCylinder(play, &this->collider1);
    Collider_DestroyCylinder(play, &this->collider2);
}

/** MM's func_80AE8DE4: shards off the cracking icicle. */
static void NvMmBigicicle_Crack(NvMmBigicicle* this, PlayState* play) {
    s32 i;
    Vec3f sp98;
    Vec3f sp8C;
    f32 temp_f20 = this->actor.scale.x * (50.0f / 3.0f);

    for (i = 0; i < 10; i++) {
        sp98.x = (Rand_CenteredFloat(4.0f) * temp_f20) + this->actor.world.pos.x;
        sp98.y = ((Rand_ZeroFloat(20.0f) - 35.0f) * temp_f20) + this->actor.world.pos.y;
        sp98.z = (Rand_CenteredFloat(4.0f) * temp_f20) + this->actor.world.pos.z;

        sp8C.x = Rand_CenteredFloat(13.0f);
        sp8C.y = Rand_ZeroFloat(2.0f);
        sp8C.z = Rand_CenteredFloat(13.0f);

        // (MM's HAHEN_XLU: OoT's shards are drawn opaque)
        EffectSsHahen_Spawn(play, &sp98, &sp8C, &D_80AE987C, 1, (Rand_ZeroFloat(20.0f) + 30.0f) * temp_f20,
                            OBJECT_GAMEPLAY_KEEP, 40, ICICLE("object_bigicicle_DL_0009B0"));
    }

    sp98.x = this->actor.world.pos.x;
    sp98.y = this->actor.world.pos.y - (25.0f * temp_f20);
    sp98.z = this->actor.world.pos.z;

    SoundSource_PlaySfxAtFixedWorldPos(play, &sp98, 40, NV_MM_SE_EV_ICE_PIECE);
}

static void NvMmBigicicle_Idle(NvMmBigicicle* this, PlayState* play) {
    if ((this->collider1.base.acFlags & AC_HIT) ||
        ((this->collider2.base.acFlags & AC_HIT) && (this->collider2.info.acHitInfo != NULL) &&
         ((MM_DMG_ARROWS >> NvMmEnemy_MmDamageType(this->collider2.info.acHitInfo->toucher.dmgFlags)) & 1))) {
        this->collider1.base.acFlags &= ~AC_HIT;
        this->collider2.base.acFlags &= ~AC_HIT;
        NvMmBigicicle_Log("hit");
        if ((this->unk_148 == 0) || (this->unk_149 == 1)) {
            NvMmCsMgr_Queue(this->csId);
            this->actionFunc = NvMmBigicicle_StartCs;
            return;
        }

        NvMmBigicicle_Crack(this, play);
        this->unk_149++;
        this->unk_14A = 50;
        this->actionFunc = NvMmBigicicle_Wobble;
    }
}

static void NvMmBigicicle_StartCs(NvMmBigicicle* this, PlayState* play) {
    if (NvMmCsMgr_IsNext(this->csId)) {
        NvMmCsMgr_StartWithPlayerCs(this->csId, &this->actor);
        this->unk_149++;
        NvMmBigicicle_Crack(this, play);
        if (this->unk_149 == 2) {
            f32 temp_f0 = this->actor.scale.y * 2100.0f;

            this->actor.flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED;
            this->actor.shape.yOffset = 2100.0f;
            this->actor.world.pos.y -= temp_f0;
            this->collider1.dim.yShift += (s16)temp_f0;
            this->collider2.dim.yShift += (s16)temp_f0;
            NvMmBigicicle_Log("falls");
            this->actionFunc = NvMmBigicicle_Fall;
        } else {
            this->unk_14A = 50;
            this->actionFunc = NvMmBigicicle_Wobble;
        }
    } else {
        NvMmCsMgr_Queue(this->csId);
    }
}

static void NvMmBigicicle_Wobble(NvMmBigicicle* this, PlayState* play) {
    this->unk_14A--;

    if (this->unk_14A > 0) {
        this->unk_14A--;
        this->actor.shape.rot.x = (s16)((s32)(Rand_CenteredFloat(0x580) * 0.02f * this->unk_14A) + 0x4000);
        this->actor.shape.rot.z = Rand_CenteredFloat(0x580) * 0.02f * this->unk_14A;
    } else {
        this->actor.shape.rot.x = 0x4000;
        this->actor.shape.rot.z = 0;
        NvMmCsMgr_Stop(this->csId);
        this->actionFunc = NvMmBigicicle_Idle;
    }
}

static void NvMmBigicicle_Fall(NvMmBigicicle* this, PlayState* play) {
    Actor* itemAction;

    Actor_MoveXZGravity(&this->actor);
    Actor_UpdateBgCheckInfo(play, &this->actor, 0.0f, 0.0f, 0.0f, 4);

    for (itemAction = play->actorCtx.actorLists[ACTORCAT_ITEMACTION].head; itemAction != NULL;
         itemAction = itemAction->next) {
        if (NvMmIcePoly_Contains(itemAction, &this->actor)) {
            Flags_SetSwitch(play, OBJBIGICLE_GET_SWITCH_FLAG(&this->actor));
            NvMmBigicicle_Log("lands in the ice");
            this->actionFunc = NvMmBigicicle_Shatter;
            return;
        }
    }

    if (this->actor.bgCheckFlags & BGCHECKFLAG_GROUND) {
        NvMmBigicicle_Log("lands");
        this->actionFunc = NvMmBigicicle_Shatter;
    } else {
        Collider_UpdateCylinder(&this->actor, &this->collider1);
        Collider_UpdateCylinder(&this->actor, &this->collider2);
    }
}

static void NvMmBigicicle_Shatter(NvMmBigicicle* this, PlayState* play) {
    s32 i;
    Vec3f sp98;
    Vec3f sp8C;
    f32 temp_f20 = this->actor.scale.x * (50.0f / 3.0f);

    for (i = 0; i < 20; i++) {
        sp8C.x = Rand_CenteredFloat(15.0f);
        sp8C.y = Rand_ZeroFloat(7.0f) + 3.0f;
        sp8C.z = Rand_CenteredFloat(15.0f);

        sp98.x = this->actor.world.pos.x + (sp8C.x * 5.0f * temp_f20);
        sp98.y = this->actor.world.pos.y + (sp8C.y * 7.0f * temp_f20);
        sp98.z = this->actor.world.pos.z + (sp8C.z * 5.0f * temp_f20);

        EffectSsHahen_Spawn(play, &sp98, &sp8C, &D_80AE987C, 1, (Rand_ZeroFloat(30.0f) + 40.0f) * temp_f20,
                            OBJECT_GAMEPLAY_KEEP, 30, ICICLE("object_bigicicle_DL_0009B0"));
    }

    SoundSource_PlaySfxAtFixedWorldPos(play, &this->actor.world.pos, 40, NV_MM_SE_EV_GLASSBROKEN_IMPACT);
    NvMmCsMgr_Stop(this->csId);
    Actor_Kill(&this->actor);
}

void NvMmBigicicle_Update(Actor* thisx, PlayState* play) {
    NvMmBigicicle* this = (NvMmBigicicle*)thisx;
    Vec3f sp44;

    this->actionFunc(this, play);
    if (this->actor.update == NULL) {
        return;
    }

    if (Rand_ZeroOne() < 0.05f) {
        sp44.x = (((215.0f + Rand_ZeroFloat(65.0f)) * ((Rand_ZeroOne() < 0.5f) ? -1 : 1)) * this->actor.scale.x) +
                 this->actor.world.pos.x;
        sp44.y = ((((Rand_ZeroFloat(1400.0f) + -150.0f) - 2100.0f) + this->actor.shape.yOffset) * this->actor.scale.y) +
                 this->actor.world.pos.y;
        sp44.z = (((215.0f + Rand_ZeroFloat(65.0f)) * ((Rand_ZeroOne() < 0.5f) ? -1 : 1)) * this->actor.scale.z) +
                 this->actor.world.pos.z;

        EffectSsKiraKira_SpawnDispersed(play, &sp44, &sZeroVec, &sZeroVec, &D_80AE9894, &D_80AE9898, 2000, 5);
    }

    CollisionCheck_SetAC(play, &play->colChkCtx, &this->collider1.base);
    CollisionCheck_SetAC(play, &play->colChkCtx, &this->collider2.base);
    CollisionCheck_SetOC(play, &play->colChkCtx, &this->collider1.base);
    CollisionCheck_SetOC(play, &play->colChkCtx, &this->collider2.base);
}

void NvMmBigicicle_Draw(Actor* thisx, PlayState* play) {
    NvMmBigicicle* this = (NvMmBigicicle*)thisx;

    Gfx_DrawDListXlu(play, D_80AE989C[this->unk_149]);
    Gfx_DrawDListXlu(play, D_80AE98A8[this->unk_149]);
    NvMmMatAnim_Draw(play, "mm/objects/object_bigicicle/object_bigicicle_Matanimheader_001678");
    Gfx_DrawDListXlu(play, ICICLE("object_bigicicle_DL_0014F0"));
}
