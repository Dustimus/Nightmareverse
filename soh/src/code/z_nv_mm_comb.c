/*
 * Nightmareverse: MM's beehives (Obj_Comb, MM id 0x0E4), ported closely (mm/README.md "The grottos"):
 * MM's model (object_comb), hanging from the ceiling and swinging when hit. A sword or the like
 * breaks it at once; a Deku Nut, a thrown thing, or the like shakes it, and twenty frames later it
 * falls (MM's cutscene when it has one), breaking where it lands (in water, sinking first).
 *
 * Params as MM's: (bit 15 >> 14) | bit 7: what's inside. 0: a drop (& 0x3F, MM's drop table; its
 * collectible flag (>> 8) & 0x7F); 1: bees, (& 0xF) of them (bit 4: the one at the Swamp Spider House
 * whose falling sets week event 83 & 2, and gone once it is set); 2: a Gold Skulltula (MM's En_Sw,
 * its chest flag (& 0x1F); it ticks inside while it is there).
 *
 * Adapted from MM:
 * - its damage masks are MM's damage types, read from OoT's weapons (NvMmEnemy_MmDamageType); the
 *   bumper's mask likewise (NvMmEnemy_OotDmgFlags);
 * - MM's drop table (NvMm_Drop, z_nv_mm_kibako.c) gives OoT's collectible of the same thing; a flag
 *   past 0x3F is cut to OoT's six bits. The big fairy (MM's Item_CanDropBigFairy, drop 0x11) isn't
 *   kept: nothing drops for it;
 * - OoT's calls for MM's (func_80033480 for MM's func_800BBFB0, the dust; OoT's movement and
 *   ground check); MM's sounds (nv_mm_sfx.h).
 */
#include "global.h"
#include "nv_mm_sfx.h"
#include "nv_mm_enemy.h"
#include "z_nv_mm_csmgr.h"
#include "overlays/effects/ovl_Effect_Ss_Kakera/z_eff_ss_kakera.h"

s32 NvMmActor_Id(s32 mmId);
s32 NvMmCs_SpawningCsId(void);
void NvMmCs_ForgetActor(Actor* actor);
s32 NvMm_Drop(s32 index);
s32 NvMm_CheckWeekEvent(s32 flag);
void NvMm_SetWeekEvent(s32 flag);

#define OBJCOMB_GET_F(thisx) ((thisx)->params & 0xF)
#define OBJCOMB_GET_10(thisx) (((thisx)->params >> 4) & 0x1)
#define OBJCOMB_GET_1F(thisx) ((thisx)->params & 0x1F)
#define OBJCOMB_GET_3F(thisx) ((thisx)->params & 0x3F)
#define OBJCOMB_GET_80(thisx) (((thisx)->params >> 7) & 0x1)
#define OBJCOMB_GET_7F00(thisx) (((thisx)->params >> 0x8) & 0x7F)
#define OBJCOMB_GET_8000(thisx) (((thisx)->params >> 0xE) & 2)
#define OBJCOMB_TYPE(thisx) (OBJCOMB_GET_8000(thisx) | OBJCOMB_GET_80(thisx))

#define WEEKEVENTREG_83_02 ((83 << 8) | 0x02)

#define COMB(name) ((Gfx*)("__OTR__mm/objects/object_comb/" name))

// MM's damage types (MM's dmgFlags bits): what breaks it at once, and what shakes it down
#define MM_DMG_BREAK 0x0182C29C
#define MM_DMG_SHAKE 0x13820

struct NvMmComb;
typedef void (*NvMmCombFunc)(struct NvMmComb*, PlayState*);

typedef struct NvMmComb {
    Actor actor;
    NvMmCombFunc actionFunc;
    ColliderJntSph collider;
    ColliderJntSphElement colliderElements[1];
    s16 swingAmp;     // unk_1A8
    s16 swingAngle;   // unk_1AA
    s16 swingSpeed;   // unk_1AC
    s16 fallSpinX;    // unk_1AE
    s16 fallSpinY;    // unk_1B0
    s8 fallTimer;     // unk_1B2
    s8 wasHit;        // unk_1B3
    s8 timer;         // unk_1B4
    s8 csState;       // unk_1B5
    s8 spawnedSome;   // unk_1B6
    s8 bigFairy;      // unk_1B7
    s8 tickTimer;     // unk_1B8
    s16 csId;
} NvMmComb;

const size_t gNvMmCombSize = sizeof(NvMmComb);

static void NvMmComb_SetupWait(NvMmComb* this);
static void NvMmComb_Wait(NvMmComb* this, PlayState* play);
static void NvMmComb_Fall(NvMmComb* this, PlayState* play);
static void NvMmComb_SetupDone(NvMmComb* this);
static void NvMmComb_Done(NvMmComb* this, PlayState* play);

static ColliderJntSphElementInit sJntSphElementsInit[1] = {
    { { ELEMTYPE_UNK0, { 0x00000000, 0x00, 0x00 }, { 0x05CBFFBE, 0x00, 0x00 }, TOUCH_NONE | TOUCH_SFX_NORMAL,
        BUMP_ON, OCELEM_ON },
      { 0, { { 0, 0, 0 }, 15 }, 100 } },
};

static ColliderJntSphInit sJntSphInit = {
    { COLTYPE_NONE, AT_NONE, AC_ON | AC_TYPE_PLAYER, OC1_ON | OC1_TYPE_PLAYER, OC2_TYPE_2, COLSHAPE_JNTSPH },
    ARRAY_COUNT(sJntSphElementsInit),
    sJntSphElementsInit,
};

static InitChainEntry sInitChain[] = {
    ICHAIN_VEC3F_DIV1000(scale, 100, ICHAIN_CONTINUE),
    ICHAIN_F32(uncullZoneForward, 1200, ICHAIN_CONTINUE),
    ICHAIN_F32(uncullZoneScale, 100, ICHAIN_CONTINUE),
    ICHAIN_F32(uncullZoneDownward, 100, ICHAIN_STOP),
};

/** MM's func_8098CE40: true if there's still a Skulltula in it (its chest flag unset). */
static s32 NvMmComb_HasSkulltula(NvMmComb* this, PlayState* play) {
    s32 flag = -1;
    s32 p = (OBJCOMB_GET_1F(&this->actor) << 2) | 0xFF01;

    if ((u8)p & 3) {
        flag = ((p & 0x3FC) >> 2) & 0xFF;
    }
    return (flag < 0) || !Flags_GetTreasure(play, flag);
}

static void NvMmComb_Fragments(NvMmComb* this, PlayState* play, s32 count, f32 yStep, s32 yOffsetI, f32 yVel,
                               f32 yVelRand, f32 dustY) {
    Vec3f offset, pos, velocity;
    s16 angle = 0;
    f32 r;
    s16 scale;
    s32 gravity, arg5, arg6, i;

    for (i = 0; i < count; i++) {
        angle += 0x4E20;
        r = Rand_ZeroOne() * 10.0f;
        offset.x = Math_SinS(angle) * r;
        offset.y = (i - yOffsetI) * yStep;
        offset.z = Math_CosS(angle) * r;
        Math_Vec3f_Sum(&offset, &this->actor.world.pos, &pos);

        velocity.x = (Rand_ZeroOne() - 0.5f) + (offset.x * 0.5f);
        velocity.y = (yVelRand >= 0.0f ? (Rand_ZeroOne() * yVelRand) : (Rand_ZeroOne() - 0.5f)) + (offset.y * yVel);
        velocity.z = (Rand_ZeroOne() - 0.5f) + (offset.z * 0.5f);

        scale = (Rand_ZeroOne() * 72.0f) + 25.0f;
        if (scale < 40) {
            gravity = -200;
            arg6 = 40;
        } else if (scale < 70) {
            gravity = -280;
            arg6 = 30;
        } else {
            gravity = -340;
            arg6 = 20;
        }
        r = Rand_ZeroOne();
        arg5 = (r < 0.1f) ? 0x60 : ((r < 0.8f) ? 0x40 : 0x20);
        EffectSsKakera_Spawn(play, &pos, &velocity, &pos, gravity, arg5, arg6, 4, 0, scale, 0, 0, 60,
                             KAKERA_COLOR_NONE, OBJECT_GAMEPLAY_KEEP, COMB("gBeehiveFragmentDL"));
    }
    pos.x = this->actor.world.pos.x;
    pos.y = this->actor.world.pos.y + dustY;
    pos.z = this->actor.world.pos.z;
    func_80033480(play, &pos, 40.0f, 6, 70, 60, 1);
}

/** MM's func_8098CEAC: broken where it hangs. */
static void NvMmComb_BreakHanging(NvMmComb* this, PlayState* play) {
    NvMmComb_Fragments(this, play, 31, 0.7f, 15, 0.6f, -1.0f, -10.0f);
}

/** MM's func_8098D19C: broken where it lands. */
static void NvMmComb_BreakLanded(NvMmComb* this, PlayState* play) {
    NvMmComb_Fragments(this, play, 31, 0.7f, 0, 0.5f, 0.5f, 20.0f);
}

/** MM's func_8098D47C: broken under water. */
static void NvMmComb_BreakInWater(NvMmComb* this, PlayState* play) {
    Vec3f offset, pos, velocity;
    s16 angle = 0;
    f32 r;
    s16 scale;
    s32 gravity, i;

    for (i = 0; i < 21; i++) {
        angle += 0x4E20;
        r = Rand_ZeroOne() * 10.0f;
        offset.x = Math_SinS(angle) * r;
        offset.y = i * 0.25f;
        offset.z = Math_CosS(angle) * r;
        Math_Vec3f_Sum(&offset, &this->actor.world.pos, &pos);

        velocity.x = (Rand_ZeroOne() - 0.5f) + (offset.x * 0.5f);
        velocity.y = Rand_ZeroOne() + (offset.y * 0.6f) + 6.0f;
        velocity.z = (Rand_ZeroOne() - 0.5f) + (offset.z * 0.5f);

        scale = (Rand_ZeroOne() * 72.0f) + 25.0f;
        gravity = (scale < 40) ? -100 : ((scale < 70) ? -180 : -240);
        EffectSsKakera_Spawn(play, &pos, &velocity, &pos, gravity, (Rand_ZeroOne() < 0.2f) ? 0x40 : 0x20, 40, 0, 0,
                             scale, 0, 0, 80, KAKERA_COLOR_NONE, OBJECT_GAMEPLAY_KEEP, COMB("gBeehiveFragmentDL"));
    }
}

/** MM's func_8098D6E0: splashes where it hits the water. */
static void NvMmComb_Splash(NvMmComb* this, PlayState* play) {
    Vec3f pos;
    f32 r, dist;
    s32 i, angle;

    pos.y = this->actor.world.pos.y + this->actor.yDistToWater;
    for (angle = 0, i = 0; i < 8; i++, angle += 0x2000) {
        r = Rand_ZeroOne();
        dist = ((1.0f - SQ(r)) * 14.0f) + 4.0f;
        pos.x = this->actor.world.pos.x + (Math_SinS((s32)(Rand_ZeroOne() * 8000.0f) + angle) * dist);
        pos.z = this->actor.world.pos.z + (Math_CosS((s32)(Rand_ZeroOne() * 8000.0f) + angle) * dist);
        EffectSsGSplash_Spawn(play, &pos, NULL, NULL, 0, 200);
    }
    pos.x = this->actor.world.pos.x;
    pos.z = this->actor.world.pos.z;
    EffectSsGSplash_Spawn(play, &pos, NULL, NULL, 0, 300);
}

/** MM's func_8098D870: its drop. */
static void NvMmComb_Drop(NvMmComb* this, PlayState* play) {
    s32 drop = NvMm_Drop(OBJCOMB_GET_3F(&this->actor));

    if (drop != ITEM00_NONE) {
        Item_DropCollectible(play, &this->actor.world.pos, ((OBJCOMB_GET_7F00(&this->actor) & 0x3F) << 8) | drop);
    }
}

/** MM's func_8098D8C8: its bees (angry if it fell, MM's En_Bee params 2; else 1). */
static void NvMmComb_Bees(NvMmComb* this, PlayState* play) {
    s32 count = OBJCOMB_GET_F(&this->actor);
    s32 beeParams = (this->actionFunc == NvMmComb_Wait) ? 2 : 1;
    s32 beeId = NvMmActor_Id(0x204);
    s32 i;

    this->spawnedSome = 0;
    if (beeId < 0) {
        return;
    }
    for (i = 0; i < count; i++) {
        if (Actor_Spawn(&play->actorCtx, play, beeId, this->actor.world.pos.x, this->actor.world.pos.y,
                        this->actor.world.pos.z, 0, 0, 0, beeParams)) {
            this->spawnedSome = 1;
        }
    }
}

/** MM's func_8098D99C: its Gold Skulltula (MM's En_Sw, once it's ported). */
static void NvMmComb_Skulltula(NvMmComb* this, PlayState* play) {
    s32 swId = NvMmActor_Id(0x050);
    Actor* sw;

    if ((swId >= 0) && NvMmComb_HasSkulltula(this, play)) {
        sw = Actor_Spawn(&play->actorCtx, play, swId, this->actor.world.pos.x, this->actor.world.pos.y,
                         this->actor.world.pos.z, 0, this->actor.home.rot.y, 0,
                         (OBJCOMB_GET_1F(&this->actor) << 2) | 0xFF01);
        if (sw != NULL) {
            sw->parent = &this->actor;
            sw->velocity.y = (this->actionFunc == NvMmComb_Wait) ? 8.0f : 10.0f;
            sw->speedXZ = 2.0f;
            this->spawnedSome = 1;
            Sfx_PlaySfxCentered(NA_SE_SY_TRE_BOX_APPEAR);
        }
    }
}

/** MM's func_8098DA74: what's inside comes out. */
static void NvMmComb_Release(NvMmComb* this, PlayState* play) {
    s32 type = OBJCOMB_TYPE(&this->actor);

    if (type == 0) {
        NvMmComb_Drop(this, play);
    } else if (type == 1) {
        NvMmComb_Bees(this, play);
    } else {
        NvMmComb_Skulltula(this, play);
    }
}

void NvMmComb_Init(Actor* thisx, PlayState* play) {
    NvMmComb* this = (NvMmComb*)thisx;
    s32 type = OBJCOMB_TYPE(&this->actor);
    ColliderJntSphElementInit elem = sJntSphElementsInit[0];
    ColliderJntSphInit init = sJntSphInit;

    this->csId = NvMmCs_SpawningCsId();
    Actor_ProcessInitChain(&this->actor, sInitChain);
    Collider_InitJntSph(play, &this->collider);

    if ((type == 1) && OBJCOMB_GET_10(&this->actor) && NvMm_CheckWeekEvent(WEEKEVENTREG_83_02)) {
        Actor_Kill(&this->actor);
        return;
    }

    elem.info.bumper.dmgFlags = NvMmEnemy_OotDmgFlags(elem.info.bumper.dmgFlags);
    init.elements = &elem;
    Collider_SetJntSph(play, &this->collider, &this->actor, &init, this->colliderElements);

    if ((type != 2) || !NvMmComb_HasSkulltula(this, play)) {
        this->tickTimer = -1;
    }
    NvMmComb_SetupWait(this);
}

void NvMmComb_Destroy(Actor* thisx, PlayState* play) {
    NvMmComb* this = (NvMmComb*)thisx;

    Collider_DestroyJntSph(play, &this->collider);
    NvMmCs_ForgetActor(thisx);
}

static void NvMmComb_SetupWait(NvMmComb* this) {
    this->swingSpeed = 0x2EE0;
    this->actionFunc = NvMmComb_Wait;
}

static void NvMmComb_SetupFall(NvMmComb* this) {
    this->actor.flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED;
    this->timer = 100;
    this->actor.minVelocityY = -20.0f;
    this->actor.gravity = -1.5f;
    this->actor.speedXZ = 0.0f;
    this->actionFunc = NvMmComb_Fall;
}

static void NvMmComb_Wait(NvMmComb* this, PlayState* play) {
    this->swingAngle += this->swingSpeed;
    if (this->wasHit) {
        this->collider.base.acFlags &= ~AC_HIT;
    }
    this->swingAmp -= 0x32;
    if (this->swingAmp < 0) {
        this->swingAmp = 0;
    }

    if (this->wasHit) {
        ColliderInfo* at = this->collider.elements[0].info.acHitInfo;
        s32 mmType = (at != NULL) ? NvMmEnemy_MmDamageType(at->toucher.dmgFlags) : 31;
        u32 mmDmg = 1u << mmType;

        if (mmDmg & MM_DMG_BREAK) {
            NvMmComb_BreakHanging(this, play);
            NvMmComb_Release(this, play);
            Actor_Kill(&this->actor);
        } else {
            if (mmDmg & MM_DMG_SHAKE) {
                this->swingAmp = 0xDAC;
                this->swingSpeed = 0x36B0;
            } else {
                this->swingAmp = 0x5DC;
                this->swingSpeed = 0x2EE0;
            }
            if ((this->fallTimer <= 0) && (mmDmg & MM_DMG_SHAKE)) {
                if (this->csState == 0) {
                    this->csState = 1;
                    this->actor.flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED;
                }
                this->fallTimer = 20;
            }
        }
    } else {
        if (this->tickTimer >= 0) {
            if (this->tickTimer == 0) {
                Audio_PlayActorSound2(&this->actor, NA_SE_EN_STALGOLD_ROLL);
                this->tickTimer = (Rand_ZeroOne() < 0.1f) ? Rand_S16Offset(40, 80) : 8;
            } else {
                this->tickTimer--;
            }
        }
        CollisionCheck_SetAC(play, &play->colChkCtx, &this->collider.base);
    }

    if (this->actor.update != NULL) {
        CollisionCheck_SetOC(play, &play->colChkCtx, &this->collider.base);
    }
    this->actor.shape.rot.x = (s32)(Math_SinS(this->swingAngle) * this->swingAmp) + this->actor.home.rot.x;
}

static void NvMmComb_Fall(NvMmComb* this, PlayState* play) {
    this->timer--;
    if ((this->actor.bgCheckFlags & 1) || (this->timer <= 0)) { // MM's BGCHECKFLAG_GROUND
        NvMmComb_Release(this, play);
        if ((this->actor.bgCheckFlags & 0x20) && (this->actor.yDistToWater > 30.0f)) { // in water
            NvMmComb_BreakInWater(this, play);
        } else {
            NvMmComb_BreakLanded(this, play);
        }
        SoundSource_PlaySfxAtFixedWorldPos(play, &this->actor.world.pos, 40, NV_MM_SE_EV_HONEYCOMB_BROKEN);
        NvMmComb_SetupDone(this);
    } else {
        if (this->actor.bgCheckFlags & 0x40) { // MM's BGCHECKFLAG_WATER_TOUCH
            NvMmComb_Splash(this, play);
        }
        if (this->actor.bgCheckFlags & 0x20) {
            this->actor.gravity = -0.5f;
            this->actor.velocity.y *= 0.8f;
            this->fallSpinX >>= 1;
            this->fallSpinY >>= 1;
        } else {
            this->actor.gravity = -1.5f;
            this->actor.velocity.y *= 0.96f;
            this->fallSpinX += 0x1F4;
            if (this->fallSpinX > 0x7D0) {
                this->fallSpinX = 0x7D0;
            }
            this->fallSpinY += 0xC8;
            if (this->fallSpinY > 0x258) {
                this->fallSpinY = 0x258;
            }
            Actor_PlaySfx_Flagged(&this->actor, NV_MM_SE_EV_HONEYCOMB_FALL - SFX_FLAG);
        }
        Actor_MoveXZGravity(&this->actor);
        this->actor.shape.rot.x += this->fallSpinX;
        this->actor.shape.rot.y += this->fallSpinY;
        Actor_UpdateBgCheckInfo(play, &this->actor, 20.0f, 12.0f, 0.0f, 1 | 4); // MM's FLAG_1 | FLAG_4
        CollisionCheck_SetOC(play, &play->colChkCtx, &this->collider.base);
    }
}

static void NvMmComb_SetupDone(NvMmComb* this) {
    this->actor.draw = NULL;
    this->timer = 20;
    this->actionFunc = NvMmComb_Done;
}

static void NvMmComb_Done(NvMmComb* this, PlayState* play) {
    this->timer--;
    if (this->timer <= 0) {
        Actor_Kill(&this->actor);
        return;
    }
    if ((this->timer == 10) && this->spawnedSome && (this->csState == 2) && (this->csId > NV_MM_CS_ID_NONE)) {
        if (NvMmCsMgr_GetCurrentCsId() == this->csId) {
            Player_SetCsActionWithHaltedActors(play, &this->actor, 4);
        }
    }
}

void NvMmComb_Update(Actor* thisx, PlayState* play) {
    NvMmComb* this = (NvMmComb*)thisx;

    this->wasHit = (this->collider.base.acFlags & AC_HIT) != 0;
    if (this->wasHit) {
        this->collider.base.acFlags &= ~AC_HIT;
    }
    if (this->fallTimer > 0) {
        this->fallTimer--;
        if (this->fallTimer == 0) {
            NvMmComb_SetupFall(this);
        }
    }

    this->actionFunc(this, play);

    if (this->actor.update == NULL) { // killed: its cutscene ends unless it's a scripted one
        if (this->csState == 2) {
            NvMmCsMgr_Stop(this->csId);
            this->csState = 0;
        }
    } else if (this->csState == 1) {
        Actor_SetFocus(&this->actor, 0.0f);
        if (this->csId <= NV_MM_CS_ID_NONE) {
            this->csState = 2;
            if ((OBJCOMB_TYPE(&this->actor) == 1) && OBJCOMB_GET_10(&this->actor)) {
                NvMm_SetWeekEvent(WEEKEVENTREG_83_02);
            }
        } else if (NvMmCsMgr_IsNext(this->csId)) {
            NvMmCsMgr_StartWithPlayerCs(this->csId, &this->actor);
            Player_SetCsActionWithHaltedActors(play, &this->actor, 1);
            if ((OBJCOMB_TYPE(&this->actor) == 1) && OBJCOMB_GET_10(&this->actor)) {
                NvMm_SetWeekEvent(WEEKEVENTREG_83_02);
            }
            this->csState = 2;
        } else {
            NvMmCsMgr_Queue(this->csId);
        }
    } else if (this->csState != 0) {
        Actor_SetFocus(&this->actor, 0.0f);
    }
}

void NvMmComb_Draw(Actor* thisx, PlayState* play) {
    NvMmComb* this = (NvMmComb*)thisx;

    OPEN_DISPS(play->state.gfxCtx);

    Gfx_SetupDL_25Opa(play->state.gfxCtx);
    Matrix_Translate(this->actor.world.pos.x, this->actor.world.pos.y + (118.0f * this->actor.scale.y),
                     this->actor.world.pos.z, MTXMODE_NEW);
    Matrix_RotateY(BINANG_TO_RAD(this->actor.shape.rot.y), MTXMODE_APPLY);
    Matrix_RotateX(BINANG_TO_RAD(this->actor.shape.rot.x), MTXMODE_APPLY);
    Matrix_RotateZ(BINANG_TO_RAD(this->actor.shape.rot.z), MTXMODE_APPLY);
    Matrix_Translate(0.0f, -(this->actor.scale.y * 118.0f), 0.0f, MTXMODE_APPLY);
    Matrix_Scale(this->actor.scale.x, this->actor.scale.y, this->actor.scale.z, MTXMODE_APPLY);
    gSPMatrix(POLY_OPA_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    gSPDisplayList(POLY_OPA_DISP++, COMB("gBeehiveDL"));

    Collider_UpdateSpheres(0, &this->collider);

    CLOSE_DISPS(play->state.gfxCtx);
}
