/*
 * Nightmareverse: MM's soft soil and bean lifts (Obj_Bean, MM id 0x091), ported closely (mm/README.md "The
 * field's scenery"). Params' top bits pick what it is:
 *  - 1 (and 2, drawn see-through): a patch of soft soil. Planting a magic bean in it (OoT's bean exchange:
 *    OoT's player plays the planting and takes the bean) sprouts a little plant; watered by rain (or MM's
 *    spring water, Obj_Aqua, not yet in), the sprout goes and its bean lift (below) grows.
 *  - 0: the bean lift, a leaf that rides its path round once Link stands on it. Hidden until its sprout is
 *    watered (or always there, params bit 7). It ducks into the ground while a horse is near.
 * Not yet (mm/BACKLOG.md): watering by Obj_Aqua (its bottled spring water isn't in); the soil's prize
 * handshake (unk_1E4: from 1 on, a cutscene that sets the soil's switch flag, which Obj_Swprize turns into
 * rupees) is kept as MM has it, but nothing in MM's code was found that starts it.
 */
#include "global.h"
#include "nv_mm_sfx.h"
#include "z_nv_mm_csmgr.h"

#define MAMENOKI(name) ((Gfx*)("__OTR__mm/objects/object_mamenoki/" name))
#define KEEP(name) ((Gfx*)("__OTR__mm/objects/gameplay_keep/" name))
#define NV_MM_TEXT(id) (0xB000 + (id))

s32 NvMmActor_Id(s32 mmId);
s32 NvMmWeather_IsRaining(PlayState* play);

#define MM_OBJ_BEAN 0x091

#define OBJBEAN_GET_SWITCH_FLAG_1(thisx, offset) (((thisx)->params + (offset)) & 0x7F)
#define OBJBEAN_GET_80(thisx) (((thisx)->params >> 7) & 1)
#define OBJBEAN_GET_PATH_INDEX(thisx) (((thisx)->params >> 8) & 0x3F)
#define OBJBEAN_GET_SWITCH_FLAG_2(thisx, offset) ((((thisx)->params >> 7) + (offset)) & 0x7F)
#define OBJBEAN_GET_C000(thisx) (((thisx)->params >> 0xE) & 3)
#define OBJBEAN_GET_3(thisx) ((thisx)->home.rot.z & 3)

typedef enum {
    ENOBJBEAN_GET_C000_0, // the bean lift
    ENOBJBEAN_GET_C000_1, // soft soil
    ENOBJBEAN_GET_C000_2  // soft soil, see-through
} ObjBeanParam;

struct NvMmBean;
typedef void (*NvMmBeanActionFunc)(struct NvMmBean*, PlayState*);
typedef void (*NvMmBeanUnkFunc)(struct NvMmBean*);

typedef struct NvMmBean {
    DynaPolyActor dyna;
    NvMmBeanActionFunc actionFunc;
    ColliderCylinder collider;
    s16 unk_1AC;
    s16 unk_1AE;
    s16 unk_1B0;
    s16 unk_1B2;
    s8 unk_1B4;
    f32 unk_1B8;
    Vec3f unk_1BC;
    f32 unk_1C8;
    f32 unk_1CC;
    f32 unk_1D0;
    Vec3s* pathPoints;
    s16 unk_1D8;
    s16 unk_1DA;
    s16 unk_1DC;
    s8 unk_1DE;
    s8 unk_1DF;
    s8 unk_1E0;
    s32 unk_1E4;
    NvMmBeanUnkFunc unk_1E8;
    s16 unk_1EC;
    s16 unk_1EE;
    s16 unk_1F0;
    s16 unk_1F2;
    s16 unk_1F4;
    s16 unk_1F6;
    s16 unk_1F8;
    s16 unk_1FA;
    s16 unk_1FC;
    u8 unk_1FE;
    u8 unk_1FF;
    u8 unk_200;
    s16 csId; // (MM's actor->csId)
} NvMmBean;

const size_t gNvMmBeanSize = sizeof(NvMmBean);

static void func_80937C10(NvMmBean* this);
static void func_80937C24(NvMmBean* this);
static void func_80937CA0(NvMmBean* this);
static void func_80937CE4(NvMmBean* this);
static void func_80937D54(NvMmBean* this);
static void func_80937DD8(NvMmBean* this);
static void func_80937DEC(NvMmBean* this, PlayState* play);
static void func_80937FB0(NvMmBean* this);
static void func_80937FC8(NvMmBean* this, PlayState* play);
static void func_809381B0(NvMmBean* this);
static void func_809381C4(NvMmBean* this, PlayState* play);
static void func_80938284(NvMmBean* this);
static void func_80938298(NvMmBean* this, PlayState* play);
static void func_8093833C(NvMmBean* this);
static void func_80938358(NvMmBean* this, PlayState* play);
static void func_809383B4(NvMmBean* this);
static void func_809383D0(NvMmBean* this, PlayState* play);
static void func_80938408(NvMmBean* this);
static void func_80938444(NvMmBean* this, PlayState* play);
static void func_809384E8(NvMmBean* this);
static void func_80938504(NvMmBean* this, PlayState* play);
static void func_80938588(NvMmBean* this);
static void func_809385A8(NvMmBean* this, PlayState* play);
static void func_80938670(NvMmBean* this);
static void func_8093868C(NvMmBean* this, PlayState* play);
static void func_80938704(NvMmBean* this);
static void func_80938728(NvMmBean* this, PlayState* play);
static void func_8093876C(NvMmBean* this);
static void func_80938780(NvMmBean* this, PlayState* play);
static void func_80938804(NvMmBean* this);
static void func_80938834(NvMmBean* this, PlayState* play);
static void func_80938874(NvMmBean* this);
static void func_809388A8(NvMmBean* this, PlayState* play);
static void func_8093892C(NvMmBean* this);
static void func_80938958(NvMmBean* this, PlayState* play);
static void func_80938998(NvMmBean* this);
static void func_809389BC(NvMmBean* this, PlayState* play);
static void func_80938A14(NvMmBean* this);
static void func_80938A5C(NvMmBean* this, PlayState* play);
static void func_80938AA4(NvMmBean* this);
static void func_80938AD8(NvMmBean* this, PlayState* play);
static void func_80938C1C(Actor* thisx, PlayState* play);
void NvMmBean_Draw(Actor* thisx, PlayState* play);
static void func_80938F50(Actor* thisx, PlayState* play);

static ColliderCylinderInit sCylinderInit1 = {
    {
        COLTYPE_NONE,
        AT_NONE,
        AC_NONE,
        OC1_ON | OC1_TYPE_PLAYER,
        OC2_TYPE_2,
        COLSHAPE_CYLINDER,
    },
    {
        ELEMTYPE_UNK0,
        { 0x00000000, 0x00, 0x00 },
        { 0x00000000, 0x00, 0x00 },
        TOUCH_NONE | TOUCH_SFX_NORMAL,
        BUMP_NONE,
        OCELEM_ON,
    },
    { 64, 30, -31, { 0, 0, 0 } },
};

// (hit only by MM's spring water, Obj_Aqua, not yet in: its damage flags are MM's)
static ColliderCylinderInit sCylinderInit2 = {
    {
        COLTYPE_NONE,
        AT_NONE,
        AC_ON | AC_TYPE_OTHER,
        OC1_NONE,
        OC2_TYPE_2,
        COLSHAPE_CYLINDER,
    },
    {
        ELEMTYPE_UNK0,
        { 0x00000000, 0x00, 0x00 },
        { 0xF7CFFFFF, 0x00, 0x00 },
        TOUCH_NONE | TOUCH_SFX_NORMAL,
        BUMP_ON,
        OCELEM_NONE,
    },
    { 10, 10, 0, { 0, 0, 0 } },
};

// the lift's speed (x) and its step (y) by home.rot.z
static Vec2f D_80938FF8[4] = {
    { 3.0f, 0.3f },
    { 10.0f, 0.5f },
    { 30.0f, 0.5f },
    { 3.0f, 0.3f },
};

static void func_80936CF0(NvMmBean* this, PlayState* play) {
    Vec3f sp24;
    s32 bgId;

    sp24.x = this->dyna.actor.world.pos.x;
    sp24.y = this->dyna.actor.world.pos.y + 29.999998f;
    sp24.z = this->dyna.actor.world.pos.z;
    this->dyna.actor.floorHeight =
        BgCheck_EntityRaycastFloor5(play, &play->colCtx, &this->dyna.actor.floorPoly, &bgId, &this->dyna.actor, &sp24);
}

/** MM's func_80936D58: settles the soil on the ground below it, tilted to the slope. */
static s32 func_80936D58(NvMmBean* this, PlayState* play) {
    static Vec3f D_80939018 = { 0.0f, 30.0f, 0.0f };
    s32 bgId;
    Vec3f spAC;
    Vec3f spA0;
    Vec3f sp94;
    Vec3f sp88;
    MtxF sp48;

    Matrix_RotateY(BINANG_TO_RAD(this->dyna.actor.shape.rot.y), MTXMODE_NEW);
    Matrix_RotateX(BINANG_TO_RAD(this->dyna.actor.shape.rot.x), MTXMODE_APPLY);
    Matrix_RotateZ(BINANG_TO_RAD(this->dyna.actor.shape.rot.z), MTXMODE_APPLY);
    Matrix_MultVec3f(&D_80939018, &spAC);
    Math_Vec3f_Sum(&this->dyna.actor.world.pos, &spAC, &spA0);
    Math_Vec3f_Diff(&this->dyna.actor.world.pos, &spAC, &sp94);

    if (BgCheck_EntityLineTest2(&play->colCtx, &spA0, &sp94, &sp88, &this->dyna.actor.floorPoly, true, true, true, true,
                                &bgId, &this->dyna.actor)) {
        this->dyna.actor.world.pos.x = (COLPOLY_GET_NORMAL(this->dyna.actor.floorPoly->normal.x) * 1.9f) + sp88.x;
        this->dyna.actor.world.pos.y = (COLPOLY_GET_NORMAL(this->dyna.actor.floorPoly->normal.y) * 1.9f) + sp88.y;
        this->dyna.actor.world.pos.z = (COLPOLY_GET_NORMAL(this->dyna.actor.floorPoly->normal.z) * 1.9f) + sp88.z;
        // (MM's func_800C0094 is OoT's func_80038A28)
        func_80038A28(this->dyna.actor.floorPoly, this->dyna.actor.world.pos.x, this->dyna.actor.world.pos.y,
                      this->dyna.actor.world.pos.z, &sp48);
        Matrix_Put(&sp48);
        Matrix_RotateY(BINANG_TO_RAD(this->dyna.actor.shape.rot.y), MTXMODE_APPLY);
        Matrix_Get(&sp48);
        Matrix_MtxFToYXZRotS(&sp48, &this->dyna.actor.shape.rot, false);
        return true;
    }
    return false;
}

static void func_80936F04(NvMmBean* this) {
    this->unk_1AC = this->unk_1AE = this->unk_1B0 = 0;
    this->unk_1C8 = 0.0f;
}

/** MM's func_80936F24: the lift's sway. */
static void func_80936F24(NvMmBean* this) {
    this->unk_1AC += 0xB6;
    this->unk_1AE += 0xFB;
    this->unk_1B0 += 0x64;
    Math_StepToF(&this->unk_1C8, 2.0f, 0.1f);
    this->unk_1CC = (Math_SinS(this->unk_1AC * 3) + Math_SinS(this->unk_1AE * 3)) * this->unk_1C8;
    this->unk_1D0 = (Math_CosS(this->unk_1AC * 4) + Math_CosS(this->unk_1AE * 4)) * this->unk_1C8;
    this->dyna.actor.scale.z =
        ((Math_SinS(this->unk_1B0 * 5) * 0.06f) + (Math_SinS(this->unk_1AE * 8) * 0.01f) + 1.07f) * 0.1f;
    this->dyna.actor.scale.x = this->dyna.actor.scale.z;
    this->dyna.actor.scale.y = ((Math_CosS(this->unk_1B0 * 10) * 0.2f) + 1.0f) * 0.1f;
    this->dyna.actor.shape.rot.y = (this->dyna.actor.home.rot.y + (s32)(Math_SinS(this->unk_1AC * 3) * 1000.0f)) +
                                   (s32)(Math_SinS(this->unk_1B0 * 2) * 2100.0f);
}

static void func_80937130(NvMmBean* this) {
    this->unk_1AC = this->unk_1AE = this->unk_1B0 = 0;
    Actor_SetScale(&this->dyna.actor, 0.0f);
}

/** MM's func_80937160: the lift growing out of the ground. */
static void func_80937160(NvMmBean* this) {
    this->unk_1AC += 0x384;
    if (this->unk_1AC > 0x5FFF) {
        this->unk_1AC = 0x5FFF;
    }

    this->unk_1AE += 0x258;
    if (this->unk_1AE > 0x4000) {
        this->unk_1AE = 0x4000;
    }

    this->dyna.actor.scale.y = Math_SinS(this->unk_1AC) * 0.16970563f;
    this->dyna.actor.scale.x = this->dyna.actor.scale.z = Math_SinS(this->unk_1AE) * 0.10700001f;
    Math_StepToF(&this->unk_1CC, 0.0f, 0.1f);
    Math_StepToF(&this->unk_1D0, 0.0f, 0.1f);
    Math_ScaledStepToS(&this->dyna.actor.shape.rot.y, this->dyna.actor.home.rot.y, 0x64);
}

static void func_80937238(NvMmBean* this) {
    this->dyna.actor.world.pos.x = this->unk_1BC.x + this->unk_1CC;
    this->dyna.actor.world.pos.y = this->unk_1BC.y;
    this->dyna.actor.world.pos.z = this->unk_1BC.z + this->unk_1D0;
}

static void func_80937268(NvMmBean* this, PlayState* play) {
    this->unk_1D8 = play->setupPathList[OBJBEAN_GET_PATH_INDEX(&this->dyna.actor)].count - 1;
    this->unk_1DA = 0;
    this->unk_1DC = 1;
}

static void func_809372A8(NvMmBean* this) {
    Math_Vec3s_ToVec3f(&this->unk_1BC, this->pathPoints);
}

/** MM's func_809372D0: the lift's ride along its path. */
static void func_809372D0(NvMmBean* this) {
    Actor* actor = &this->dyna.actor;
    Vec3f sp38;
    f32 sp34;
    f32 temp_f2;
    f32 temp_f12;

    Math_Vec3s_ToVec3f(&sp38, &this->pathPoints[this->unk_1DC]);
    Math_Vec3f_Diff(&sp38, &this->unk_1BC, &actor->velocity);

    sp34 = Math3D_Vec3fMagnitude(&actor->velocity);
    temp_f2 = D_80938FF8[this->unk_1DE].x;
    temp_f12 = D_80938FF8[this->unk_1DE].y;
    if (sp34 < (actor->speedXZ * 8.0f)) {
        temp_f2 = ((temp_f2 - 2.0f) * 0.1f) + 2.0f;
        temp_f12 *= 0.4f;
    }

    Math_StepToF(&actor->speedXZ, temp_f2, temp_f12);

    if ((actor->speedXZ + 0.05f) < sp34) {
        Math_Vec3f_Scale(&actor->velocity, actor->speedXZ / sp34);
        this->unk_1BC.x += actor->velocity.x;
        this->unk_1BC.y += actor->velocity.y;
        this->unk_1BC.z += actor->velocity.z;
    } else {
        Math_Vec3f_Copy(&this->unk_1BC, &sp38);
        this->unk_1DA = this->unk_1DC;
        if (this->unk_1DA >= this->unk_1D8) {
            this->unk_1DC = 0;
        } else {
            this->unk_1DC++;
        }
        actor->speedXZ *= 0.5f;
    }
}

/** MM's func_80937468: whether a horse (OoT's En_Horse, Epona) is within 100 units. */
static s32 func_80937468(NvMmBean* this, PlayState* play) {
    Actor* bgActor = play->actorCtx.actorLists[ACTORCAT_BG].head;

    while (bgActor != NULL) {
        if ((bgActor->id == ACTOR_EN_HORSE) &&
            (Math3D_Vec3fDistSq(&bgActor->world.pos, &this->dyna.actor.world.pos) < SQ(100.0f))) {
            return true;
        }
        bgActor = bgActor->next;
    }

    return false;
}

/** MM's func_809374F8: the soil's bean lift (hidden, on its switch flag, within 10 units). */
static NvMmBean* func_809374F8(NvMmBean* this, PlayState* play) {
    Actor* bgActor = play->actorCtx.actorLists[ACTORCAT_BG].head;
    s32 switchFlag = OBJBEAN_GET_SWITCH_FLAG_2(&this->dyna.actor, 0);
    s16 beanId = NvMmActor_Id(MM_OBJ_BEAN);

    while (bgActor != NULL) {
        if (bgActor->id == beanId) {
            s32 params2 = OBJBEAN_GET_C000(bgActor);

            if (!params2 && (bgActor->room == this->dyna.actor.room) && !OBJBEAN_GET_80(bgActor) &&
                (switchFlag == OBJBEAN_GET_SWITCH_FLAG_1(bgActor, 0)) &&
                (Math3D_Vec3fDistSq(&bgActor->world.pos, &this->dyna.actor.world.pos) < SQ(10.0f))) {
                break;
            }
        }
        bgActor = bgActor->next;
    }

    return (NvMmBean*)bgActor;
}

static void func_809375C8(NvMmBean* this, PlayState* play) {
    NvMmBean* bean = func_809374F8(this, play);

    if (bean != NULL) {
        bean->unk_200 = 1;
    }
}

/** MM's func_809375F4: leaves bursting (the lift going under for a horse). */
static void func_809375F4(NvMmBean* this, PlayState* play) {
    static Gfx* D_80939024[] = {
        KEEP("gKakeraLeafMiddleDL"),
        KEEP("gKakeraLeafTipDL"),
    };
    Vec3f spC4;
    Vec3f spB8;
    f32 temp_f20;
    s32 temp_s2;
    s16 temp_s1 = 0;
    s32 phi_s3;
    s32 phi_v0;
    s32 i;

    for (i = 0; i < 36; i++) {
        temp_s1 += 0x4E20;
        temp_f20 = Rand_ZeroOne() * 60.0f;

        spC4.x = (Math_SinS(temp_s1) * temp_f20) + this->dyna.actor.world.pos.x;
        spC4.y = this->dyna.actor.world.pos.y;
        spC4.z = (Math_CosS(temp_s1) * temp_f20) + this->dyna.actor.world.pos.z;

        spB8.x = Math_SinS(temp_s1) * 3.5f;
        spB8.y = Rand_ZeroOne() * 13.0f;
        spB8.z = Math_CosS(temp_s1) * 3.5f;

        spB8.x += this->dyna.actor.world.pos.x - this->dyna.actor.prevPos.x;
        spB8.y += this->dyna.actor.world.pos.y - this->dyna.actor.prevPos.y;
        spB8.z += this->dyna.actor.world.pos.z - this->dyna.actor.prevPos.z;

        temp_s2 = (s32)(Rand_ZeroOne() * 180.0f) + 30;

        phi_v0 = 0x40;
        if (temp_s2 < 0x5A) {
            phi_s3 = -0x50;
            if (Rand_ZeroOne() < 0.1f) {
                phi_v0 = 0x60;
            } else {
                phi_v0 = 0x40;
            }
        } else {
            phi_s3 = -100;
            phi_v0 = 0x40;
        }
        EffectSsKakera_Spawn(play, &spC4, &spB8, &spC4, phi_s3, phi_v0, 40, 3, 0, temp_s2, 0, 0, (temp_s2 >> 3) + 40,
                             -1, 1, D_80939024[i & 1]);
    }
}

static InitChainEntry sInitChain[] = {
    ICHAIN_VEC3F_DIV1000(scale, 100, ICHAIN_CONTINUE),
    ICHAIN_F32(uncullZoneForward, 2500, ICHAIN_CONTINUE),
    ICHAIN_F32(uncullZoneScale, 200, ICHAIN_CONTINUE),
    ICHAIN_F32(uncullZoneDownward, 200, ICHAIN_STOP),
};

void NvMmBean_Init(Actor* thisx, PlayState* play) {
    NvMmBean* this = (NvMmBean*)thisx;
    s32 sp2C = OBJBEAN_GET_C000(&this->dyna.actor);

    this->csId = NvMmCs_SpawningCsId();
    Actor_ProcessInitChain(&this->dyna.actor, sInitChain);
    this->unk_1FE = 0;
    this->unk_1B8 = 0.1f;
    this->dyna.bgId = BGACTOR_NEG_ONE;
    DynaPolyActor_Init(&this->dyna, DPM_UNK3); // (MM: DYNA_TRANSFORM_POS | DYNA_TRANSFORM_ROT_Y)
    Collider_InitCylinder(play, &this->collider);

    if ((sp2C == ENOBJBEAN_GET_C000_1) || (sp2C == ENOBJBEAN_GET_C000_2)) {
        this->dyna.actor.update = func_80938C1C;
        this->dyna.actor.textId = NV_MM_TEXT(0xFD);
        if (sp2C == ENOBJBEAN_GET_C000_1) {
            Collider_SetCylinder(play, &this->collider, &this->dyna.actor, &sCylinderInit2);
            Collider_UpdateCylinder(&this->dyna.actor, &this->collider);
        }
        this->dyna.actor.flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED;
        func_80937C10(this);
        if (!func_80936D58(this, play)) {
            Actor_Kill(&this->dyna.actor);
            return;
        }

        Actor_ChangeCategory(play, &play->actorCtx, &this->dyna.actor, ACTORCAT_ITEMACTION);
        func_80937DD8(this);
    } else {
        s32 pathIndex = OBJBEAN_GET_PATH_INDEX(&this->dyna.actor);
        Path* path;
        CollisionHeader* colHeader = NULL;

        if (play->setupPathList == NULL) {
            Actor_Kill(&this->dyna.actor);
            return;
        }
        path = &play->setupPathList[pathIndex];

        this->unk_1DE = OBJBEAN_GET_3(&this->dyna.actor);
        this->dyna.actor.world.rot.z = 0;
        this->dyna.actor.home.rot.z = 0;
        this->dyna.actor.shape.rot.z = 0;
        this->unk_1FE |= 2;

        CollisionHeader_GetVirtual((void*)"__OTR__mm/objects/object_mamenoki/object_mamenoki_Colheader_0004BC",
                                   &colHeader);
        this->dyna.bgId = DynaPoly_SetBgActor(play, &play->colCtx.dyna, &this->dyna.actor, colHeader);
        Collider_SetCylinder(play, &this->collider, &this->dyna.actor, &sCylinderInit1);
        Collider_UpdateCylinder(&this->dyna.actor, &this->collider);

        this->pathPoints = SEGMENTED_TO_VIRTUAL(path->points);

        func_80937268(this, play);
        func_809372A8(this);
        func_80937238(this);
        ActorShape_Init(&this->dyna.actor.shape, 0.0f, ActorShadow_DrawCircle, 8.8f);
        func_80936CF0(this, play);

        if (!OBJBEAN_GET_80(&this->dyna.actor) &&
            Flags_GetSwitch(play, OBJBEAN_GET_SWITCH_FLAG_1(&this->dyna.actor, 0)) &&
            !Flags_GetSwitch(play, OBJBEAN_GET_SWITCH_FLAG_1(&this->dyna.actor, 1)) && NvMmWeather_IsRaining(play)) {
            Flags_SetSwitch(play, OBJBEAN_GET_SWITCH_FLAG_1(&this->dyna.actor, 1));
        }

        if (OBJBEAN_GET_80(&this->dyna.actor) ||
            Flags_GetSwitch(play, OBJBEAN_GET_SWITCH_FLAG_1(&this->dyna.actor, 1))) {
            func_80938804(this);
        } else {
            func_8003EBF8(play, &play->colCtx.dyna, this->dyna.bgId); // (MM's DynaPoly_DisableCollision)
            func_80938704(this);
        }
    }
}

void NvMmBean_Destroy(Actor* thisx, PlayState* play) {
    NvMmBean* this = (NvMmBean*)thisx;

    if (this->dyna.bgId != BGACTOR_NEG_ONE) {
        DynaPoly_DeleteBgActor(play, &play->colCtx.dyna, this->dyna.bgId);
    }
    Collider_DestroyCylinder(play, &this->collider);
}

/** MM's func_80937B54: the sprout's wobble. */
static void func_80937B54(NvMmBean* this) {
    Math_StepToS(&this->unk_1EE, this->unk_1F0, this->unk_1F2);
    Math_StepToS(&this->unk_1F4, this->unk_1F6, this->unk_1F8);
    this->unk_1FA += this->unk_1F4;
    this->unk_1FC = 6372.0f - (Math_SinS(this->unk_1FA) * this->unk_1EE);
    this->dyna.actor.scale.y = Math_SinS(this->unk_1FC) * 0.17434467f;
    this->dyna.actor.scale.x = this->dyna.actor.scale.z = Math_CosS(this->unk_1FC) * 0.12207746f;
}

static void func_80937C10(NvMmBean* this) {
    this->unk_1E8 = func_80937C24;
}

static void func_80937C24(NvMmBean* this) {
}

static void func_80937C30(NvMmBean* this) {
    this->unk_1E8 = func_80937CA0;
    this->unk_1EC = Rand_S16Offset(12, 40);
    this->unk_1F0 = Rand_S16Offset(200, 400);
    this->unk_1F2 = 20;
    this->unk_1F6 = Rand_S16Offset(100, 800);
    this->unk_1F8 = 20;
}

static void func_80937CA0(NvMmBean* this) {
    this->unk_1EC--;
    func_80937B54(this);
    if (this->unk_1EC < 0) {
        func_80937CE4(this);
    }
}

static void func_80937CE4(NvMmBean* this) {
    this->unk_1E8 = func_80937D54;
    this->unk_1EC = Rand_S16Offset(30, 4);
    this->unk_1F0 = Rand_S16Offset(2000, 1000);
    this->unk_1F2 = 200;
    this->unk_1F6 = Rand_S16Offset(14000, 6000);
    this->unk_1F8 = 4000;
}

static void func_80937D54(NvMmBean* this) {
    this->unk_1EC--;
    if (this->unk_1EC == 14) {
        this->unk_1F0 = Rand_S16Offset(200, 400);
        this->unk_1F6 = Rand_S16Offset(100, 500);
        this->unk_1F8 = 2000;
    }

    func_80937B54(this);

    if (this->unk_1EC < 0) {
        func_80937C30(this);
    }
}

static void func_80937DD8(NvMmBean* this) {
    this->actionFunc = func_80937DEC;
}

/** MM's func_80937DEC: the soil, once in: gone if its sprout was watered, else drawn (with it, if planted). */
static void func_80937DEC(NvMmBean* this, PlayState* play) {
    s32 sp20 = OBJBEAN_GET_C000(&this->dyna.actor);

    if (sp20 == ENOBJBEAN_GET_C000_1) {
        this->unk_1FF = (func_809374F8(this, play) != NULL);
    } else {
        this->unk_1FF = false;
    }

    if (this->unk_1FF && !Flags_GetSwitch(play, OBJBEAN_GET_SWITCH_FLAG_2(&this->dyna.actor, 1)) &&
        Flags_GetSwitch(play, OBJBEAN_GET_SWITCH_FLAG_2(&this->dyna.actor, 0)) && NvMmWeather_IsRaining(play)) {
        Flags_SetSwitch(play, OBJBEAN_GET_SWITCH_FLAG_2(&this->dyna.actor, 1));
    }

    if (this->unk_1FF && Flags_GetSwitch(play, OBJBEAN_GET_SWITCH_FLAG_2(&this->dyna.actor, 1))) {
        Actor_Kill(&this->dyna.actor);
        return;
    }

    if (sp20 == ENOBJBEAN_GET_C000_2) {
        this->dyna.actor.draw = func_80938F50;
    } else {
        this->dyna.actor.draw = NvMmBean_Draw;
    }

    if (this->unk_1FF && Flags_GetSwitch(play, OBJBEAN_GET_SWITCH_FLAG_2(&this->dyna.actor, 0))) {
        this->unk_1FE |= 5;
        func_80937C30(this);
    } else {
        this->unk_1FE |= 1;
        func_80937C10(this);
    }

    if (Flags_GetSwitch(play, OBJBEAN_GET_SWITCH_FLAG_1(&this->dyna.actor, 0))) {
        this->unk_1E4 = 5;
    } else {
        this->unk_1E4 = 0;
    }

    func_80937FB0(this);
}

/** MM: hit by its spring water (Obj_Aqua, poured from a bottle): not yet in (mm/BACKLOG.md), so never. */
static s32 NvMmBean_HitByAqua(NvMmBean* this) {
    return false;
}

static void func_80937FB0(NvMmBean* this) {
    this->unk_1E0 = 0;
    this->actionFunc = func_80937FC8;
}

/** MM's func_80937FC8: the soil waiting for a bean, then for water. */
static void func_80937FC8(NvMmBean* this, PlayState* play) {
    this->unk_1E8(this);

    // (MM's Actor_TalkOfferAccepted and Player_GetExchangeItemAction: OoT's bean exchange)
    if (Actor_ProcessTalkRequest(&this->dyna.actor, play)) {
        if (Actor_GetPlayerExchangeItemId(play) == EXCH_ITEM_BEAN) {
            func_809383B4(this);
            Flags_SetSwitch(play, OBJBEAN_GET_SWITCH_FLAG_2(&this->dyna.actor, 0));
            printf("NVMM soft soil: a bean planted\n");
        }

        if (Flags_GetSwitch(play, OBJBEAN_GET_SWITCH_FLAG_1(&this->dyna.actor, 0))) {
            this->unk_1E4 = 5;
        } else {
            this->unk_1E4 = 0;
        }
    } else if (this->unk_1E4 == 1) {
        this->unk_1DF = 16;
        func_809381B0(this);
    } else if (NvMmBean_HitByAqua(this) ||
               ((this->unk_1FF != 0) && (this->unk_1FE & 4) && (this->dyna.actor.xzDistToPlayer < 300.0f) &&
                NvMmWeather_IsRaining(play))) {
        func_809375C8(this, play);
        Flags_SetSwitch(play, OBJBEAN_GET_SWITCH_FLAG_2(&this->dyna.actor, 1));
        this->unk_1E4 = 6;
        func_80938670(this);
        printf("NVMM soft soil: the sprout watered\n");
    } else if (this->unk_1FF != 0) {
        if (this->unk_1FE & 4) {
            this->collider.base.acFlags &= ~AC_HIT;
            if (this->dyna.actor.xzDistToPlayer < 150.0f) {
                CollisionCheck_SetAC(play, &play->colChkCtx, &this->collider.base);
            }
        } else {
            Actor_OfferTalkExchangeEquiCylinder(&this->dyna.actor, play, 28.0f, EXCH_ITEM_BEAN);
        }
    }
}

static void func_809381B0(NvMmBean* this) {
    this->actionFunc = func_809381C4;
}

static void func_809381C4(NvMmBean* this, PlayState* play) {
    this->unk_1E8(this);

    if (NvMmCsMgr_IsNext(this->csId)) {
        NvMmCsMgr_StartWithPlayerCs(this->csId, &this->dyna.actor);
        if (this->csId > -1) { // (MM: CS_ID_NONE)
            Player_SetCsActionWithHaltedActors(play, &this->dyna.actor, 1); // (PLAYER_CSACTION_WAIT)
        }
        this->unk_1E4 = 2;
        func_80938284(this);
    } else if (this->unk_1E4 == 4) {
        NvMmCsMgr_Stop(this->csId);
        Sfx_PlaySfxCentered(NV_MM_SE_SY_ERROR);
        this->unk_1E4 = 0;
        func_80937FB0(this);
    } else {
        NvMmCsMgr_Queue(this->csId);
    }
}

static void func_80938284(NvMmBean* this) {
    this->actionFunc = func_80938298;
}

static void func_80938298(NvMmBean* this, PlayState* play) {
    this->unk_1E8(this);

    if (this->unk_1E0 >= 3) {
        this->unk_1E4 = 3;
        Flags_SetSwitch(play, OBJBEAN_GET_SWITCH_FLAG_1(&this->dyna.actor, 0));
        this->unk_1E4 = 5;
        func_8093833C(this);
    } else if (this->unk_1E4 == 4) {
        NvMmCsMgr_Stop(this->csId);
        Sfx_PlaySfxCentered(NV_MM_SE_SY_ERROR);
        this->unk_1E4 = 0;
        func_80937FB0(this);
    }
}

static void func_8093833C(NvMmBean* this) {
    this->actionFunc = func_80938358;
    this->unk_1B2 = 4;
}

static void func_80938358(NvMmBean* this, PlayState* play) {
    this->unk_1E8(this);

    if (this->unk_1B2 <= 0) {
        NvMmCsMgr_Stop(this->csId);
        func_80937FB0(this);
    }
}

static void func_809383B4(NvMmBean* this) {
    this->unk_1B2 = 60;
    this->actionFunc = func_809383D0;
}

/** MM's func_809383D0: Link planting (OoT's player does it), then the sprout. */
static void func_809383D0(NvMmBean* this, PlayState* play) {
    if (this->unk_1B2 <= 0) {
        this->unk_1FE |= 4;
        func_80938408(this);
    }
}

static void func_80938408(NvMmBean* this) {
    Actor_SetScale(&this->dyna.actor, 0.01f);
    this->actionFunc = func_80938444;
}

static void func_80938444(NvMmBean* this, PlayState* play) {
    s32 sp20 = Math_StepToF(&this->dyna.actor.scale.y, 0.16672663f, 0.01f) & 1;

    sp20 &= Math_StepToF(&this->dyna.actor.scale.x, 0.03569199f, 0.00113f);

    this->dyna.actor.scale.z = this->dyna.actor.scale.x;
    if (sp20) {
        if (this->unk_1B2 <= 0) {
            func_809384E8(this);
        }
    } else {
        this->unk_1B2 = 1;
    }
    Actor_PlaySfx_Flagged(&this->dyna.actor, NV_MM_SE_PL_PLANT_GROW_UP - SFX_FLAG);
}

static void func_809384E8(NvMmBean* this) {
    this->unk_1AC = 0x33E9;
    this->actionFunc = func_80938504;
}

static void func_80938504(NvMmBean* this, PlayState* play) {
    this->unk_1AC -= 2400;
    this->dyna.actor.scale.y = Math_SinS(this->unk_1AC) * 0.17434467f;
    this->dyna.actor.scale.x = this->dyna.actor.scale.z = Math_CosS(this->unk_1AC) * 0.12207746f;
    if (this->unk_1AC < 6372) {
        func_80938588(this);
    }
}

static void func_80938588(NvMmBean* this) {
    this->unk_1AC = 0;
    this->unk_1AE = 3000;
    this->actionFunc = func_809385A8;
}

static void func_809385A8(NvMmBean* this, PlayState* play) {
    s16 sp22;

    this->unk_1AC += 16000;
    this->unk_1AE -= 200;
    sp22 = 6372.0f - (Math_SinS(this->unk_1AC) * this->unk_1AE);
    this->dyna.actor.scale.y = Math_SinS(sp22) * 0.17434467f;
    this->dyna.actor.scale.x = this->dyna.actor.scale.z = Math_CosS(sp22) * 0.12207746f;
    if (this->unk_1AE < 0) {
        func_80937C30(this);
        func_80937FB0(this);
    }
}

static void func_80938670(NvMmBean* this) {
    this->actionFunc = func_8093868C;
    this->unk_1B2 = 73;
}

/** MM's func_8093868C: the watered sprout shrinking away (its lift grows meanwhile). */
static void func_8093868C(NvMmBean* this, PlayState* play) {
    if (this->unk_1B2 <= 0) {
        Actor_Kill(&this->dyna.actor);
        return;
    }

    if (this->unk_1B2 <= 20) {
        this->dyna.actor.scale.x *= 0.89f;
        this->dyna.actor.scale.y *= 0.89f;
        this->dyna.actor.scale.z *= 0.89f;
        this->unk_1B8 *= 0.89f;
    }
}

static void func_80938704(NvMmBean* this) {
    this->dyna.actor.flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED;
    this->dyna.actor.draw = NULL;
    this->actionFunc = func_80938728;
}

/** MM's func_80938728: the hidden lift, waiting for its sprout to be watered. */
static void func_80938728(NvMmBean* this, PlayState* play) {
    if (this->unk_200 != 0) {
        NvMmCsMgr_Queue(this->csId);
        func_8093876C(this);
    }
}

static void func_8093876C(NvMmBean* this) {
    this->actionFunc = func_80938780;
}

static void func_80938780(NvMmBean* this, PlayState* play) {
    if (NvMmCsMgr_IsNext(this->csId)) {
        NvMmCsMgr_StartWithPlayerCs(this->csId, &this->dyna.actor);
        if (this->csId > -1) { // (MM: CS_ID_NONE)
            Player_SetCsActionWithHaltedActors(play, &this->dyna.actor, 1); // (PLAYER_CSACTION_WAIT)
        }
        this->unk_1B4 = 36;
        func_80937130(this);
        func_80938AA4(this);
        printf("NVMM bean lift: grows\n");
    } else {
        NvMmCsMgr_Queue(this->csId);
    }
}

static void func_80938804(NvMmBean* this) {
    this->dyna.actor.flags &= ~ACTOR_FLAG_UPDATE_CULLING_DISABLED;
    this->dyna.actor.draw = NvMmBean_Draw;
    this->actionFunc = func_80938834;
}

/** MM's func_80938834: the lift at rest, waiting for Link to step on. */
static void func_80938834(NvMmBean* this, PlayState* play) {
    if (DynaPolyActor_IsPlayerOnTop(&this->dyna)) {
        func_80938874(this);
        printf("NVMM bean lift: rides\n");
    }
    func_80936F24(this);
}

static void func_80938874(NvMmBean* this) {
    this->actionFunc = func_809388A8;
    this->dyna.actor.draw = NvMmBean_Draw;
    this->dyna.actor.flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED;
    this->dyna.actor.speedXZ = 0.0f;
}

static void func_809388A8(NvMmBean* this, PlayState* play) {
    func_809372D0(this);
    if (this->unk_1DA == this->unk_1D8) {
        func_80937268(this, play);
        func_809372A8(this);
        func_8093892C(this);
    } else if (DynaPolyActor_IsPlayerOnTop(&this->dyna)) {
        Actor_PlaySfx_Flagged(&this->dyna.actor, NV_MM_SE_PL_PLANT_MOVE - SFX_FLAG);
    }
    func_80936F24(this);
}

static void func_8093892C(NvMmBean* this) {
    this->dyna.actor.flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED;
    this->dyna.actor.draw = NvMmBean_Draw;
    this->actionFunc = func_80938958;
}

static void func_80938958(NvMmBean* this, PlayState* play) {
    if (!DynaPolyActor_IsPlayerAbove(&this->dyna)) {
        func_80938804(this);
    }
    func_80936F24(this);
}

static void func_80938998(NvMmBean* this) {
    this->dyna.actor.flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED;
    this->dyna.actor.draw = NULL;
    this->actionFunc = func_809389BC;
}

static void func_809389BC(NvMmBean* this, PlayState* play) {
    if (!DynaPolyActor_IsPlayerOnTop(&this->dyna)) {
        func_80937268(this, play);
        func_809372A8(this);
        func_80937238(this);
        func_80938A14(this);
    }
}

static void func_80938A14(NvMmBean* this) {
    this->dyna.actor.draw = NULL;
    this->dyna.actor.flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED;
    this->unk_1B2 = 100;
    func_80937130(this);
    this->actionFunc = func_80938A5C;
}

static void func_80938A5C(NvMmBean* this, PlayState* play) {
    if (func_80937468(this, play)) {
        this->unk_1B2 = 100;
    } else if (this->unk_1B2 <= 0) {
        func_80938AA4(this);
    }
}

static void func_80938AA4(NvMmBean* this) {
    this->dyna.actor.flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED;
    this->dyna.actor.draw = NvMmBean_Draw;
    this->unk_1B2 = 30;
    this->actionFunc = func_80938AD8;
}

/** MM's func_80938AD8: the lift growing, pushing Link out of its way. */
static void func_80938AD8(NvMmBean* this, PlayState* play) {
    s32 sp30 = func_80937468(this, play);

    func_80937160(this);
    if (this->unk_1B2 == 25) {
        Audio_PlayActorSound2(&this->dyna.actor, NV_MM_SE_PL_PLANT_GROW_BIG);
    }

    // (MM enables it either way)
    func_8003EC50(play, &play->colCtx.dyna, this->dyna.bgId); // (MM's DynaPoly_EnableCollision)

    if (this->dyna.actor.xzDistToPlayer < 74.0f) {
        Player* player = GET_PLAYER(play);
        f32 sp28 = 74.0f - this->dyna.actor.xzDistToPlayer;
        f32 sin;
        f32 cos;

        if (sp28 > 8.0f) {
            sp28 = 8.0f;
        }

        sin = Math_SinS(this->dyna.actor.yawTowardsPlayer) * sp28;
        cos = Math_CosS(this->dyna.actor.yawTowardsPlayer) * sp28;

        player->actor.world.pos.x += sin;
        player->actor.world.pos.z += cos;
    }

    if ((this->unk_1B2 <= 0) && (sp30 == 0)) {
        func_80936F04(this);
        func_80938804(this);
    }
}

/** MM's func_80938C1C: the soil's update. */
static void func_80938C1C(Actor* thisx, PlayState* play) {
    NvMmBean* this = (NvMmBean*)thisx;

    if (this->unk_1B2 > 0) {
        this->unk_1B2--;
    }

    if (this->unk_1DF > 0) {
        this->unk_1DF--;
        if (this->unk_1DF == 0) {
            Sfx_PlaySfxCentered(NV_MM_SE_SY_TRE_BOX_APPEAR);
        }
    }

    this->actionFunc(this, play);
}

/** MM's ObjBean_Update: the lift's. */
void NvMmBean_Update(Actor* thisx, PlayState* play) {
    NvMmBean* this = (NvMmBean*)thisx;

    if (this->unk_1B2 > 0) {
        this->unk_1B2--;
    }

    this->actionFunc(this, play);

    if (this->unk_1B4 > 0) {
        this->unk_1B4--;
        if (this->unk_1B4 == 0) {
            NvMmCsMgr_Stop(this->csId);
        }
    }

    if (this->dyna.actor.draw != NULL) {
        func_80937238(this);
        if (this->dyna.actor.xzDistToPlayer < 150.0f) {
            this->collider.dim.radius = (this->dyna.actor.scale.x * 640.0f) + 0.5f;
            Collider_UpdateCylinder(&this->dyna.actor, &this->collider);
            CollisionCheck_SetOC(play, &play->colChkCtx, &this->collider.base);
        }
        func_80936CF0(this, play);
        this->dyna.actor.shape.shadowDraw = ActorShadow_DrawCircle;
        this->dyna.actor.shape.shadowScale = this->dyna.actor.scale.x * 88.0f;
        if (func_80937468(this, play)) {
            func_809375F4(this, play);
            func_8003EBF8(play, &play->colCtx.dyna, this->dyna.bgId); // (MM's DynaPoly_DisableCollision)
            func_80938998(this);
        }
    } else {
        this->dyna.actor.shape.shadowDraw = NULL;
    }
    Actor_SetFocus(&this->dyna.actor, 6.0f);
}

/** MM's func_80938E00: the sprout, the lift and the soil. */
void NvMmBean_Draw(Actor* thisx, PlayState* play) {
    NvMmBean* this = (NvMmBean*)thisx;

    OPEN_DISPS(play->state.gfxCtx);

    Gfx_SetupDL_25Opa(play->state.gfxCtx);

    gSPMatrix(POLY_OPA_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);

    if (this->unk_1FE & 4) {
        gSPDisplayList(POLY_OPA_DISP++, MAMENOKI("object_mamenoki_DL_000090"));
    }

    if (this->unk_1FE & 2) {
        gSPDisplayList(POLY_OPA_DISP++, MAMENOKI("object_mamenoki_DL_0002D0"));
    }

    if (this->unk_1FE & 1) {
        Matrix_SetTranslateRotateYXZ(this->dyna.actor.world.pos.x, this->dyna.actor.world.pos.y,
                                     this->dyna.actor.world.pos.z, &this->dyna.actor.shape.rot);
        Matrix_Scale(this->unk_1B8, this->unk_1B8, this->unk_1B8, MTXMODE_APPLY);

        gSPMatrix(POLY_OPA_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
        gSPDisplayList(POLY_OPA_DISP++, MAMENOKI("object_mamenoki_DL_000530"));
    }

    CLOSE_DISPS(play->state.gfxCtx);
}

/** MM's func_80938F50: the see-through soil. */
static void func_80938F50(Actor* thisx, PlayState* play) {
    Gfx_DrawDListXlu(play, MAMENOKI("object_mamenoki_DL_002208"));
}
