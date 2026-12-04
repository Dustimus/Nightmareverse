/*
 * Nightmareverse: MM's big blocks of meltable ice (Obj_Ice_Poly, MM id 0x08E), ported closely (mm/README.md
 * "The field's scenery"). Its params are MM's own (the scale in hundredths, a switch flag), not OoT's
 * Obj_Ice_Poly's. Touching it freezes Link; a fire arrow (or MM's hot spring water, Obj_Aqua: not ported)
 * melts it with its cutscene, and in Termina Field every block melts together; its switch flag keeps it
 * gone. Drawn with OoT's gameplay_keep ice (the same model as MM's).
 * Not yet (mm/BACKLOG.md): the hot spring water (Obj_Aqua); the Mountain Smithy's block (gone once
 * Snowhead is cleared: the smithy isn't in).
 */
#include "global.h"
#include <stdio.h>
#include <stdlib.h>
#include "nv_mm_sfx.h"
#include "nv_mm_enemy.h"
#include "z_nv_mm_csmgr.h"
#include "objects/gameplay_keep/gameplay_keep.h"

s32 NvMmActor_Id(s32 mmId);

#define MM_OBJ_ICE_POLY 0x08E
#define MM_DMG_FIRE_ARROW 11 // (MM's damage type of 0x800, its fire arrow)

#define OBJICEPOLY_GET_SWITCH_FLAG(thisx) (((thisx)->params >> 8) & 0xFF)
#define OBJICEPOLY_GET_SCALE(thisx) (((thisx)->params) & 0xFF)
#define OBJICEPOLY_SWITCH_FLAG_NONE 0xFF

struct NvMmIcePoly;
typedef void (*NvMmIcePolyActionFunc)(struct NvMmIcePoly*, PlayState*);

typedef struct NvMmIcePoly {
    Actor actor;
    NvMmIcePolyActionFunc actionFunc;
    u8 unk_148; // alpha
    u8 switchFlag;
    s16 unk_14A; // timer
    s16 csId;
    ColliderCylinder colliders1[2];
    ColliderCylinder colliders2[2];
} NvMmIcePoly;

const size_t gNvMmIcePolySize = sizeof(NvMmIcePoly);

void NvMmIcePoly_Draw(Actor* thisx, PlayState* play);
static void NvMmIcePoly_Idle(NvMmIcePoly* this, PlayState* play);
static void NvMmIcePoly_StartMelt(NvMmIcePoly* this, PlayState* play);
static void NvMmIcePoly_Melt(NvMmIcePoly* this, PlayState* play);

static ColliderCylinderInit sCylinderInit1 = {
    { COLTYPE_HARD, AT_ON | AT_TYPE_ENEMY, AC_ON | AC_HARD | AC_TYPE_PLAYER, OC1_ON | OC1_TYPE_ALL, OC2_TYPE_2,
      COLSHAPE_CYLINDER },
    { ELEMTYPE_UNK0, { 0xF7CFFFFF, 0x02, 0x00 }, { 0xF7CFF7FF, 0x00, 0x00 }, TOUCH_ON | TOUCH_SFX_NONE, BUMP_ON,
      OCELEM_ON },
    { 50, 105, 0, { 0, 0, 0 } },
};

static ColliderCylinderInit sCylinderInit2 = {
    { COLTYPE_NONE, AT_NONE, AC_ON | AC_TYPE_PLAYER | AC_TYPE_OTHER, OC1_NONE, OC2_TYPE_2, COLSHAPE_CYLINDER },
    { ELEMTYPE_UNK5, { 0xF7CFFFFF, 0x00, 0x00 }, { 0x00000800, 0x00, 0x00 }, TOUCH_NONE | TOUCH_SFX_NORMAL, BUMP_ON,
      OCELEM_NONE },
    { 65, 105, 0, { 0, 0, 0 } },
};

static Vec3f sZeroVec = { 0.0f, 0.0f, 0.0f };
static Color_RGBA8 D_80932378 = { 250, 250, 250, 255 };
static Color_RGBA8 D_8093237C = { 180, 180, 180, 255 };

void NvMmIcePoly_Init(Actor* thisx, PlayState* play) {
    NvMmIcePoly* this = (NvMmIcePoly*)thisx;
    ColliderCylinderInit init1 = sCylinderInit1;
    ColliderCylinderInit init2 = sCylinderInit2;
    s32 i;

    // MM's masks as OoT's weapons (the touch's freezing is OoT's: it hits Link whatever its flags)
    init1.info.toucher.dmgFlags = 0xFFCFFFFF; // (OoT's own ice block's)
    init1.info.bumper.dmgFlags = NvMmEnemy_OotDmgFlags(init1.info.bumper.dmgFlags);
    init2.info.bumper.dmgFlags = NvMmEnemy_OotDmgFlags(init2.info.bumper.dmgFlags);

    this->csId = NvMmCs_SpawningCsId();
    this->switchFlag = OBJICEPOLY_GET_SWITCH_FLAG(thisx);
    thisx->params = OBJICEPOLY_GET_SCALE(thisx);
    thisx->uncullZoneForward = 5600.0f;

    Actor_SetScale(thisx, thisx->params * 0.01f);

    for (i = 0; i < ARRAY_COUNT(this->colliders1); i++) {
        Collider_InitCylinder(play, &this->colliders1[i]);
        Collider_SetCylinder(play, &this->colliders1[i], thisx, &init1);
        Collider_InitCylinder(play, &this->colliders2[i]);
        Collider_SetCylinder(play, &this->colliders2[i], thisx, &init2);
        Collider_UpdateCylinder(thisx, &this->colliders1[i]);
        Collider_UpdateCylinder(thisx, &this->colliders2[i]);
    }

    this->colliders1[0].dim.radius = thisx->scale.x * 48.0f;
    this->colliders1[0].dim.height = thisx->scale.y * 58.0f;
    this->colliders2[0].dim.height = this->colliders1[0].dim.height;
    this->colliders2[0].dim.radius = this->colliders1[0].dim.radius + 17;

    this->colliders1[1].dim.radius = thisx->scale.x * 23.0f;
    this->colliders1[1].dim.height = thisx->scale.y * 50.0f;
    this->colliders2[1].dim.radius = this->colliders1[1].dim.radius;
    this->colliders2[1].dim.height = this->colliders1[1].dim.height;

    this->colliders1[1].dim.yShift = this->colliders1[0].dim.height;
    this->colliders2[1].dim.yShift = this->colliders1[1].dim.yShift;

    thisx->colChkInfo.mass = MASS_IMMOVABLE;
    this->unk_148 = 255;

    Actor_SetFocus(thisx, thisx->scale.y * 30.0f);

    thisx->shape.rot.x = 0x500;
    thisx->shape.rot.z = -0x500;
    thisx->draw = NvMmIcePoly_Draw;

    // (MM: also gone in the Mountain Smithy once Snowhead is cleared; the smithy isn't in)
    if ((this->switchFlag != OBJICEPOLY_SWITCH_FLAG_NONE) && Flags_GetSwitch(play, this->switchFlag)) {
        Actor_Kill(thisx);
        return;
    }

    this->actionFunc = NvMmIcePoly_Idle;
}

void NvMmIcePoly_Destroy(Actor* thisx, PlayState* play) {
    NvMmIcePoly* this = (NvMmIcePoly*)thisx;
    s32 i;

    for (i = 0; i < ARRAY_COUNT(this->colliders1); i++) {
        Collider_DestroyCylinder(play, &this->colliders1[i]);
        Collider_DestroyCylinder(play, &this->colliders2[i]);
    }
}

/** MM's func_80931828: the block bursting into ice shards (melted by its switch flag, elsewhere). */
static void NvMmIcePoly_Shatter(NvMmIcePoly* this, PlayState* play) {
    static Color_RGBA8 D_80932380 = { 170, 255, 255, 255 };
    static Color_RGBA8 D_80932384 = { 0, 50, 100, 255 };
    static Vec3f D_80932388 = { 0.0f, -1.0f, 0.0f };
    f32 temp;
    Vec3f spA0;
    Vec3f sp94;
    f32 sp90;
    s32 i;
    CollisionPoly* sp88;

    spA0.x = this->actor.world.pos.x;
    spA0.y = (this->colliders1[0].dim.height * 2) + this->actor.world.pos.y;
    spA0.z = this->actor.world.pos.z;

    sp90 = BgCheck_EntityRaycastFloor1(&play->colCtx, &sp88, &spA0);
    if (sp90 < this->actor.world.pos.y) {
        sp90 = this->actor.world.pos.y;
    }
    temp = spA0.y - sp90;

    for (i = 0; i < 30; i++) {
        sp94.x = Rand_CenteredFloat(12.0f);
        sp94.y = Rand_ZeroFloat(15.0f);
        sp94.z = Rand_CenteredFloat(12.0f);

        spA0.x = (this->colliders1[0].dim.radius * (sp94.x * (1.0f / 12))) + this->actor.world.pos.x;
        spA0.z = (this->colliders1[0].dim.radius * (sp94.z * (1.0f / 12))) + this->actor.world.pos.z;
        spA0.y = Rand_ZeroFloat(temp) + sp90;
        EffectSsEnIce_Spawn(play, &spA0, (Rand_ZeroFloat(0.4f) + 0.3f) * this->actor.scale.x, &sp94, &D_80932388,
                            &D_80932380, &D_80932384, 40);
    }
}

/** MM's: whether a hit on a melt collider melts it (a fire arrow; MM's hot spring water, not ported). */
static s32 NvMmIcePoly_Melts(ColliderCylinder* collider) {
    if (!(collider->base.acFlags & AC_HIT)) {
        return false;
    }
    if (collider->base.ac == NULL) {
        return true;
    }
    return (collider->info.acHitInfo != NULL) &&
           (NvMmEnemy_MmDamageType(collider->info.acHitInfo->toucher.dmgFlags) == MM_DMG_FIRE_ARROW);
}

static void NvMmIcePoly_Idle(NvMmIcePoly* this, PlayState* play) {
    Player* player = GET_PLAYER(play);
    Vec3f sp6C;
    s32 i;
    s32 phi_v0;
    f32 sp58;

    if (!(player->stateFlags2 & PLAYER_STATE2_FROZEN) && (this->unk_14A != 0)) {
        this->unk_14A--;
    }

    if ((this->colliders1[0].base.atFlags & AT_HIT) || (this->colliders1[1].base.atFlags & AT_HIT)) {
        this->unk_14A = 40;
        this->colliders1[0].base.atFlags &= ~AT_HIT;
        this->colliders1[1].base.atFlags &= ~AT_HIT;
    }

    if (NvMmIcePoly_Melts(&this->colliders2[0]) || NvMmIcePoly_Melts(&this->colliders2[1])) {
        NvMmCsMgr_Queue(this->csId);
        this->unk_14A = 0;
        this->actionFunc = NvMmIcePoly_StartMelt;
        this->actor.focus.rot.y = this->actor.yawTowardsPlayer;
        if (getenv("NV_LOG") != NULL) {
            printf("NVMM ice block: melting\n");
            fflush(stdout);
        }

        if (play->sceneNum == SCENE_MM_Z2_00KEIKOKU) { // (MM: in Termina Field they all melt together)
            Actor* actor = play->actorCtx.actorLists[ACTORCAT_ITEMACTION].head;

            for (; actor != NULL; actor = actor->next) {
                if ((actor != &this->actor) && (actor->id == NvMmActor_Id(MM_OBJ_ICE_POLY))) {
                    ((NvMmIcePoly*)actor)->unk_14A = 0;
                    ((NvMmIcePoly*)actor)->actionFunc = NvMmIcePoly_StartMelt;
                }
            }
        }
    } else if ((this->switchFlag != OBJICEPOLY_SWITCH_FLAG_NONE) && Flags_GetSwitch(play, this->switchFlag)) {
        NvMmCsMgr_Queue(this->csId);
        this->unk_14A = 1;
        this->actionFunc = NvMmIcePoly_StartMelt;
    } else {
        if ((this->actor.parent != NULL) && (this->actor.parent->update != NULL)) {
            this->actor.parent->freezeTimer = 40;
        } else {
            this->actor.parent = NULL;
        }

        if (this->unk_14A == 0) {
            CollisionCheck_SetAT(play, &play->colChkCtx, &this->colliders1[0].base);
            CollisionCheck_SetAT(play, &play->colChkCtx, &this->colliders1[1].base);
        }

        for (i = 0; i < ARRAY_COUNT(this->colliders1); i++) {
            CollisionCheck_SetAC(play, &play->colChkCtx, &this->colliders1[i].base);
            CollisionCheck_SetOC(play, &play->colChkCtx, &this->colliders1[i].base);
            CollisionCheck_SetAC(play, &play->colChkCtx, &this->colliders2[i].base);
        }
    }

    if (Rand_ZeroOne() < 0.05f) {
        sp58 = Rand_ZeroOne();
        phi_v0 = (Rand_ZeroOne() < 0.5f) ? -1 : 1;
        sp6C.x = (phi_v0 * (15.0f + (sp58 * 15.0f)) * this->actor.scale.x) + this->actor.world.pos.x;
        sp6C.y = (((Rand_ZeroOne() * 90.0f) + 10.0f) * this->actor.scale.y) + this->actor.world.pos.y;

        sp58 = Rand_ZeroOne();
        phi_v0 = (Rand_ZeroOne() < 0.5f) ? -1 : 1;
        sp6C.z = (phi_v0 * (15.0f + (sp58 * 15.0f)) * this->actor.scale.z) + this->actor.world.pos.z;

        EffectSsKiraKira_SpawnDispersed(play, &sp6C, &sZeroVec, &sZeroVec, &D_80932378, &D_8093237C, 2000, 5);
    }
}

static void NvMmIcePoly_StartMelt(NvMmIcePoly* this, PlayState* play) {
    if (NvMmCsMgr_IsNext(this->csId)) {
        NvMmCsMgr_StartWithPlayerCs(this->csId, &this->actor);
        if (this->unk_14A == 1) {
            if (getenv("NV_LOG") != NULL) {
                printf("NVMM ice block: shattered (its switch flag)\n");
                fflush(stdout);
            }
            NvMmIcePoly_Shatter(this, play);
            Actor_Kill(&this->actor);
            return;
        }

        this->unk_14A = 40;
        Audio_PlayActorSound2(&this->actor, NV_MM_SE_EV_ICE_MELT);
        this->actionFunc = NvMmIcePoly_Melt;
    } else {
        NvMmCsMgr_Queue(this->csId);
    }
}

static void NvMmIcePoly_Melt(NvMmIcePoly* this, PlayState* play) {
    Vec3f spAC;
    Vec3f spA0;
    Vec3f sp94;
    f32 temp_f20;
    s32 i;
    s32 phi_v0;

    spAC.x = 0.0f;
    spAC.y = this->actor.scale.y;
    spAC.z = 0.0f;

    spA0.x = 0.0f;
    spA0.y = this->actor.scale.y;
    spA0.z = 0.0f;

    for (i = 0; i < 2; i++) {
        temp_f20 = Rand_ZeroOne();
        phi_v0 = (Rand_ZeroOne() < 0.5f) ? -1 : 1;
        sp94.x = (phi_v0 * (20.0f + (20.0f * temp_f20)) * this->actor.scale.x) + this->actor.world.pos.x;
        sp94.y = (Rand_ZeroOne() * this->actor.scale.y * 50.0f) + this->actor.world.pos.y;

        temp_f20 = Rand_ZeroOne();
        phi_v0 = (Rand_ZeroOne() < 0.5f) ? -1 : 1;
        sp94.z = (phi_v0 * (20.0f + (20.0f * temp_f20)) * this->actor.scale.x) + this->actor.world.pos.z;

        // (MM's func_800B0DE0: OoT's func_8002829C, the steam its own ice block gives off)
        func_8002829C(play, &sp94, &spA0, &spAC, &D_80932378, &D_8093237C,
                      ((Rand_ZeroOne() * 100.0f) + 350.0f) * this->actor.scale.x, this->actor.scale.x * 20.0f);
    }

    if (this->unk_14A != 0) {
        this->unk_14A--;
    }

    this->actor.scale.y = this->actor.params * 0.01f * (0.5f + (this->unk_14A * 0.0125f));
    this->unk_148 -= 6;

    if (this->unk_14A == 0) {
        NvMmCsMgr_Stop(this->csId);
        if (this->switchFlag != OBJICEPOLY_SWITCH_FLAG_NONE) {
            Flags_SetSwitch(play, this->switchFlag);
        }
        if (getenv("NV_LOG") != NULL) {
            printf("NVMM ice block: melted\n");
            fflush(stdout);
        }
        Actor_Kill(&this->actor);
    }
}

void NvMmIcePoly_Update(Actor* thisx, PlayState* play) {
    NvMmIcePoly* this = (NvMmIcePoly*)thisx;

    this->actionFunc(this, play);
}

void NvMmIcePoly_Draw(Actor* thisx, PlayState* play) {
    NvMmIcePoly* this = (NvMmIcePoly*)thisx;

    OPEN_DISPS(play->state.gfxCtx);

    Gfx_SetupDL_25Xlu(play->state.gfxCtx);
    func_8002ED80(&this->actor, play, 0); // (MM's func_800B8118)

    gSPMatrix(POLY_XLU_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    gSPSegment(POLY_XLU_DISP++, 0x08,
               Gfx_TwoTexScrollEx(play->state.gfxCtx, 0, 0, play->gameplayFrames % 256, 0x20, 0x10, 1, 0,
                                  (play->gameplayFrames * 2) % 256, 0x40, 0x20, 0, 1, 0, 2));
    gDPSetEnvColor(POLY_XLU_DISP++, 0, 50, 100, this->unk_148);
    gSPDisplayList(POLY_XLU_DISP++, gEffIceFragment3DL);

    CLOSE_DISPS(play->state.gfxCtx);
}

/** MM's Obj_Bigicicle's check (z_nv_mm_bigicicle.c): whether a falling icicle is inside this block. */
s32 NvMmIcePoly_Contains(Actor* thisx, Actor* other) {
    NvMmIcePoly* this = (NvMmIcePoly*)thisx;
    f32 dy = other->world.pos.y - this->actor.world.pos.y;

    return (thisx->id == NvMmActor_Id(MM_OBJ_ICE_POLY)) && (dy < this->colliders1[0].dim.height) && (dy > 0.0f) &&
           (Actor_WorldDistXZToActor(other, thisx) < this->colliders1[0].dim.radius);
}
