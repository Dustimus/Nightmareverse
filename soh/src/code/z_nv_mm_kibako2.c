/*
 * Nightmareverse: MM's large crates (Obj_Kibako2, MM id 0x0E5), ported closely (mm/README.md "The grottos"):
 * MM's model and collision (object_kibako2), standing solid. An explosion within 100 units (a Powder Keg's
 * within 160), or a Goron's punch or pound, breaks it (or home.rot.z set: broken at once). Inside (params
 * bit 15): 0 a drop (& 0x3F, MM's drop table, its collectible flag (>> 8) & 0x7F), 1 a Gold Skulltula (MM's
 * En_Sw, its chest flag & 0x1F, ticking inside while it is there; spawned once En_Sw is ported).
 *
 * Adapted from MM: its hit's damage types are MM's, read from OoT's weapons (NvMmEnemy_MmDamageType),
 * the bumper's mask likewise; MM's drop table as the small crates' (NvMm_Drop, z_nv_mm_kibako.c), the
 * big-fairy drop not kept; OoT's func_80033480 for MM's func_800BBFB0 (the dust).
 */
#include "global.h"
#include "nv_mm_enemy.h"
#include "overlays/effects/ovl_Effect_Ss_Kakera/z_eff_ss_kakera.h"

s32 NvMmActor_Id(s32 mmId);
s32 NvMm_Drop(s32 index);

#define KIBAKO2(name) ("__OTR__mm/objects/object_kibako2/" name)

#define KIBAKO2_COLLECTIBLE_ID(thisx) ((thisx)->params & 0x3F)
#define KIBAKO2_COLLECTIBLE_FLAG(thisx) (((thisx)->params >> 0x8) & 0x7F)
#define KIBAKO2_SKULLTULA_SPAWN_PARAM(thisx) ((((thisx)->params & 0x1F) << 2) | 0xFF01)
#define KIBAKO2_CONTENTS(thisx) (((thisx)->params >> 0xF) & 1)
#define OBJKIBAKO2_CONTENTS_COLLECTIBLE 0
#define OBJKIBAKO2_CONTENTS_SKULLTULA 1

// MM's damage types
#define MM_DMG_EXPLOSIVES 3
#define MM_DMG_GORON_PUNCH 8
#define MM_DMG_GORON_POUND 10
#define MM_DMG_POWDER_KEG 31

struct NvMmKibako2;
typedef void (*NvMmKibako2Func)(struct NvMmKibako2*, PlayState*);

typedef struct NvMmKibako2 {
    DynaPolyActor dyna;
    ColliderCylinder collider;
    NvMmKibako2Func actionFunc;
    s8 bigFairy; // (MM's unk_1AC: never set here)
    s8 skulltulaNoiseTimer;
} NvMmKibako2;

const size_t gNvMmKibako2Size = sizeof(NvMmKibako2);

static void NvMmKibako2_Idle(NvMmKibako2* this, PlayState* play);
static void NvMmKibako2_Kill(NvMmKibako2* this, PlayState* play);

static ColliderCylinderInit sCylinderInit = {
    { COLTYPE_NONE, AT_NONE, AC_ON | AC_TYPE_PLAYER, OC1_NONE, OC2_TYPE_2, COLSHAPE_CYLINDER },
    { ELEMTYPE_UNK0, { 0x00000000, 0x00, 0x00 }, { 0x80000508, 0x00, 0x00 }, TOUCH_NONE | TOUCH_SFX_NORMAL, BUMP_ON,
      OCELEM_NONE },
    { 31, 48, 0, { 0, 0, 0 } },
};

static InitChainEntry sInitChain[] = {
    ICHAIN_VEC3F_DIV1000(scale, 100, ICHAIN_CONTINUE),
    ICHAIN_F32(uncullZoneForward, 2000, ICHAIN_CONTINUE),
    ICHAIN_F32(uncullZoneScale, 200, ICHAIN_CONTINUE),
    ICHAIN_F32(uncullZoneDownward, 200, ICHAIN_STOP),
};

static s32 NvMmKibako2_ContainsSkulltula(NvMmKibako2* this, PlayState* play) {
    s32 param = KIBAKO2_SKULLTULA_SPAWN_PARAM(&this->dyna.actor);
    s32 flag = -1;

    if ((u16)param & 3) {
        flag = ((param & 0x3FC) >> 2) & 0xFF;
    }
    return !((flag >= 0) && Flags_GetTreasure(play, flag));
}

static void NvMmKibako2_Break(NvMmKibako2* this, PlayState* play) {
    Vec3f* thisPos = &this->dyna.actor.world.pos;
    Vec3f pos, velocity;
    s16 angle;
    s32 i;

    for (i = 0, angle = 0; i < 0x10; i++, angle += 0x4E20) {
        f32 sin = Math_SinS(angle);
        f32 cos = Math_CosS(angle);
        f32 r = Rand_ZeroOne() * 30.0f;
        s32 arg5;

        pos.x = sin * r;
        pos.y = (Rand_ZeroOne() * 10.0f) + 2.0f;
        pos.z = cos * r;
        velocity.x = pos.x * 0.2f;
        velocity.y = (Rand_ZeroOne() * 10.0f) + 2.0f;
        velocity.z = pos.z * 0.2f;
        pos.x += thisPos->x;
        pos.y += thisPos->y;
        pos.z += thisPos->z;
        r = Rand_ZeroOne();
        arg5 = (r < 0.05f) ? 0x60 : ((r < 0.7f) ? 0x40 : 0x20);
        EffectSsKakera_Spawn(play, &pos, &velocity, &pos, -200, arg5, 28, 2, 0, (Rand_ZeroOne() * 30.0f) + 5.0f, 0, 0,
                             70, KAKERA_COLOR_NONE, OBJECT_GAMEPLAY_KEEP, (Gfx*)KIBAKO2("gLargeCrateFragment1DL"));
    }
    func_80033480(play, thisPos, 90.0f, 6, 100, 160, 1);
}

static void NvMmKibako2_SpawnCollectible(NvMmKibako2* this, PlayState* play) {
    s32 drop = NvMm_Drop(KIBAKO2_COLLECTIBLE_ID(&this->dyna.actor));

    if (drop != ITEM00_NONE) {
        Item_DropCollectible(play, &this->dyna.actor.world.pos,
                             drop | ((KIBAKO2_COLLECTIBLE_FLAG(&this->dyna.actor) & 0x3F) << 8));
    }
}

static void NvMmKibako2_SpawnSkulltula(NvMmKibako2* this, PlayState* play) {
    s32 swId = NvMmActor_Id(0x050);
    Actor* skulltula;
    s16 yaw;

    if ((swId >= 0) && NvMmKibako2_ContainsSkulltula(this, play)) {
        yaw = (Rand_Next() >> 0x11) + this->dyna.actor.yawTowardsPlayer + 0xC000;
        skulltula = Actor_Spawn(&play->actorCtx, play, swId, this->dyna.actor.world.pos.x,
                                this->dyna.actor.world.pos.y, this->dyna.actor.world.pos.z, 0, yaw, 0,
                                KIBAKO2_SKULLTULA_SPAWN_PARAM(&this->dyna.actor));
        if (skulltula != NULL) {
            skulltula->parent = &this->dyna.actor;
            skulltula->velocity.y = 13.0f;
            skulltula->speedXZ = 0.0f;
        }
    }
}

void NvMmKibako2_Init(Actor* thisx, PlayState* play) {
    NvMmKibako2* this = (NvMmKibako2*)thisx;
    s32 contents = KIBAKO2_CONTENTS(&this->dyna.actor);
    CollisionHeader* colHeader = NULL;
    ColliderCylinderInit init = sCylinderInit;

    DynaPolyActor_Init(&this->dyna, 0);
    Collider_InitCylinder(play, &this->collider);
    Actor_ProcessInitChain(&this->dyna.actor, sInitChain);
    CollisionHeader_GetVirtual((void*)KIBAKO2("gLargeCrateCol"), &colHeader);
    this->dyna.bgId = DynaPoly_SetBgActor(play, &play->colCtx.dyna, &this->dyna.actor, colHeader);
    init.info.bumper.dmgFlags = NvMmEnemy_OotDmgFlags(init.info.bumper.dmgFlags);
    Collider_SetCylinder(play, &this->collider, &this->dyna.actor, &init);
    Collider_UpdateCylinder(&this->dyna.actor, &this->collider);
    this->dyna.actor.home.rot.z = 0;
    this->dyna.actor.world.rot.z = 0;
    this->dyna.actor.shape.rot.z = 0;
    this->dyna.actor.world.rot.x = 0;
    this->dyna.actor.shape.rot.x = 0;

    if ((contents != OBJKIBAKO2_CONTENTS_SKULLTULA) || !NvMmKibako2_ContainsSkulltula(this, play)) {
        this->skulltulaNoiseTimer = -1;
    }
    this->actionFunc = NvMmKibako2_Idle;
}

void NvMmKibako2_Destroy(Actor* thisx, PlayState* play) {
    NvMmKibako2* this = (NvMmKibako2*)thisx;

    Collider_DestroyCylinder(play, &this->collider);
    DynaPoly_DeleteBgActor(play, &play->colCtx.dyna, this->dyna.bgId);
}

static s32 NvMmKibako2_ShouldBreak(NvMmKibako2* this) {
    s32 shouldBreak = false;

    if (this->collider.base.acFlags & AC_HIT) {
        Actor* ac = this->collider.base.ac;
        ColliderInfo* at = this->collider.info.acHitInfo;

        this->collider.base.acFlags &= ~AC_HIT;
        if ((ac != NULL) && (at != NULL)) {
            s32 type = NvMmEnemy_MmDamageType(at->toucher.dmgFlags);

            if (type == MM_DMG_POWDER_KEG) {
                shouldBreak = Math3D_Vec3fDistSq(&this->dyna.actor.world.pos, &ac->world.pos) < SQ(160.0f);
            } else if (type == MM_DMG_EXPLOSIVES) {
                shouldBreak = Math3D_Vec3fDistSq(&this->dyna.actor.world.pos, &ac->world.pos) < SQ(100.0f);
            } else if ((type == MM_DMG_GORON_PUNCH) || (type == MM_DMG_GORON_POUND)) {
                shouldBreak = true;
            }
        }
    } else if (this->dyna.actor.home.rot.z != 0) {
        shouldBreak = true;
    }
    return shouldBreak;
}

static void NvMmKibako2_Idle(NvMmKibako2* this, PlayState* play) {
    if (NvMmKibako2_ShouldBreak(this)) {
        NvMmKibako2_Break(this, play);
        SoundSource_PlaySfxAtFixedWorldPos(play, &this->dyna.actor.world.pos, 20, NA_SE_EV_WOODBOX_BREAK);
        this->dyna.actor.flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED;
        func_8003EBF8(play, &play->colCtx.dyna, this->dyna.bgId); // (MM's DynaPoly_DisableCollision)
        this->dyna.actor.draw = NULL;
        this->actionFunc = NvMmKibako2_Kill;
    } else if (this->dyna.actor.xzDistToPlayer < 600.0f) {
        CollisionCheck_SetAC(play, &play->colChkCtx, &this->collider.base);
    }
}

static void NvMmKibako2_Kill(NvMmKibako2* this, PlayState* play) {
    if (KIBAKO2_CONTENTS(&this->dyna.actor) == OBJKIBAKO2_CONTENTS_COLLECTIBLE) {
        NvMmKibako2_SpawnCollectible(this, play);
    } else {
        NvMmKibako2_SpawnSkulltula(this, play);
    }
    Actor_Kill(&this->dyna.actor);
}

void NvMmKibako2_Update(Actor* thisx, PlayState* play) {
    NvMmKibako2* this = (NvMmKibako2*)thisx;

    if (this->skulltulaNoiseTimer >= 0) {
        if (this->skulltulaNoiseTimer == 0) {
            Audio_PlayActorSound2(&this->dyna.actor, NA_SE_EN_STALGOLD_ROLL);
            this->skulltulaNoiseTimer = (Rand_ZeroOne() < 0.1f) ? Rand_S16Offset(40, 80) : 8;
        } else {
            this->skulltulaNoiseTimer--;
        }
    }
    this->actionFunc(this, play);
}

void NvMmKibako2_Draw(Actor* thisx, PlayState* play) {
    Gfx_DrawDListOpa(play, (Gfx*)KIBAKO2("gLargeCrateDL"));
}
