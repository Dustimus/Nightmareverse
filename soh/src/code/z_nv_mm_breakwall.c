/*
 * Nightmareverse: MM's Bg_Breakwall (MM id 0x036), ported closely (mm/README.md "The field's scenery"): a
 * many-purpose actor that draws one of 13 pieces of scenery by its params' low nibble, each from its own
 * object, under its own condition. In the scenes brought over: type 2, the snowy mountain backdrop
 * (object_keikoku_obj's z2_00_yama01, with its texture animation; 9 of them), and the Post Office's types
 * 4 and 5, the cap that's gone once its switch flag is set and the curtain (with its collision) that
 * draws out wide once it is. Type 3 (the second mountain, the same object) is in too.
 * Not yet (mm/BACKLOG.md): the other types, whose objects and places aren't in (the ranch house's day-2
 * wall, Snowhead's, Great Bay's sky and storm, the Deku Palace's, Ikana's, the pirates', the swamp's
 * wooden step).
 */
#include "global.h"
#include "nv_mm_sfx.h"

#define KEIKOKU(name) ("__OTR__mm/objects/object_keikoku_obj/" name)
#define POSTHOUSE(name) ("__OTR__mm/objects/object_posthouse_obj/" name)

void NvMmMatAnim_Draw(PlayState* play, const char* path);

#define BGBREAKWALL_GET_F(thisx) ((thisx)->params & 0xF)
#define BGBREAKWALL_SWITCH_FLAG(thisx) (((thisx)->params & 0xFE00) >> 9)

struct NvMmBreakwall;
typedef void (*NvMmBreakwallActionFunc)(struct NvMmBreakwall*, PlayState*);
typedef s32 (*NvMmBreakwallCheckFunc)(struct NvMmBreakwall*, PlayState*);

typedef struct NvMmBreakwall {
    DynaPolyActor dyna;
    u8 switchFlag;
    u8 unk_15E;
    NvMmBreakwallActionFunc actionFunc;
} NvMmBreakwall;

const size_t gNvMmBreakwallSize = sizeof(NvMmBreakwall);

void NvMmBreakwall_Draw(Actor* thisx, PlayState* play);

typedef struct {
    const char* opaDL;   // (MM's unk_04)
    const char* xluDL;   // (unk_08)
    const char* matAnim; // (unk_0C: an "mm/..." path, as NvMmMatAnim_Draw takes)
    const char* col;     // (unk_10)
    NvMmBreakwallCheckFunc check;  // (unk_14)
    NvMmBreakwallActionFunc action; // (unk_18)
} NvMmBreakwallType;

static s32 NvMmBreakwall_Always(NvMmBreakwall* this, PlayState* play) {
    return true;
}

/** MM's func_808B7410: the Post Office's cap, gone once its switch flag is set. */
static s32 NvMmBreakwall_CapInit(NvMmBreakwall* this, PlayState* play) {
    if (Flags_GetSwitch(play, this->switchFlag)) {
        this->dyna.actor.draw = NULL;
    }
    Actor_SetScale(&this->dyna.actor, 0.1f);
    return true;
}

/** MM's func_808B7460: the Post Office's curtain, drawn in until its switch flag is set. */
static s32 NvMmBreakwall_CurtainInit(NvMmBreakwall* this, PlayState* play) {
    if (!Flags_GetSwitch(play, this->switchFlag)) {
        this->dyna.actor.scale.x = 0.1f;
    }
    return true;
}

static void NvMmBreakwall_Noop(NvMmBreakwall* this, PlayState* play) {
}

/** MM's func_808B77E0. */
static void NvMmBreakwall_Cap(NvMmBreakwall* this, PlayState* play) {
    this->dyna.actor.draw = Flags_GetSwitch(play, this->switchFlag) ? NULL : NvMmBreakwall_Draw;
}

/** MM's func_808B782C. */
static void NvMmBreakwall_Curtain(NvMmBreakwall* this, PlayState* play) {
    Math_SmoothStepToF(&this->dyna.actor.scale.x, Flags_GetSwitch(play, this->switchFlag) ? 1.0f : 0.1f, 0.2f, 0.3f,
                       0.06f);
}

// MM's D_808B8140, the types with their objects in (the rest NULL: not yet)
static NvMmBreakwallType sTypes[13] = {
    { NULL },
    { NULL },
    { KEIKOKU("object_keikoku_obj_DL_0027D8"), NULL, "mm/objects/object_keikoku_obj/object_keikoku_obj_Matanimheader_004290",
      NULL, NvMmBreakwall_Always, NvMmBreakwall_Noop },
    { KEIKOKU("object_keikoku_obj_DL_0044A8"), NULL, NULL, NULL, NvMmBreakwall_Always, NvMmBreakwall_Noop },
    { POSTHOUSE("object_posthouse_obj_DL_000A50"), NULL, NULL, NULL, NvMmBreakwall_CapInit, NvMmBreakwall_Cap },
    { POSTHOUSE("object_posthouse_obj_DL_001870"), NULL, NULL, POSTHOUSE("object_posthouse_obj_Colheader_002948"),
      NvMmBreakwall_CurtainInit, NvMmBreakwall_Curtain },
};

static InitChainEntry sInitChain[] = {
    ICHAIN_VEC3F(scale, 1, ICHAIN_CONTINUE),
    ICHAIN_F32(uncullZoneForward, 4000, ICHAIN_CONTINUE),
    ICHAIN_F32(uncullZoneScale, 400, ICHAIN_CONTINUE),
    ICHAIN_F32(uncullZoneDownward, 800, ICHAIN_STOP),
};

void NvMmBreakwall_Init(Actor* thisx, PlayState* play) {
    NvMmBreakwall* this = (NvMmBreakwall*)thisx;
    NvMmBreakwallType* type = &sTypes[BGBREAKWALL_GET_F(thisx)];

    Actor_ProcessInitChain(thisx, sInitChain);
    this->dyna.bgId = BGACTOR_NEG_ONE;
    this->switchFlag = BGBREAKWALL_SWITCH_FLAG(thisx);

    // (MM's Init asks the check before the object is in; drawn by path here, so all of func_808B76CC at once)
    thisx->draw = NvMmBreakwall_Draw;
    if ((BGBREAKWALL_GET_F(thisx) >= 13) || (type->check == NULL) || !type->check(this, play)) {
        Actor_Kill(thisx);
        return;
    }

    if ((BGBREAKWALL_GET_F(thisx) != 7) && (BGBREAKWALL_GET_F(thisx) != 9) && (BGBREAKWALL_GET_F(thisx) != 11)) {
        thisx->flags &= ~ACTOR_FLAG_UPDATE_CULLING_DISABLED;
    }

    if (type->col != NULL) {
        CollisionHeader* colHeader = NULL;

        DynaPolyActor_Init(&this->dyna, 0);
        CollisionHeader_GetVirtual((void*)type->col, &colHeader);
        this->dyna.bgId = DynaPoly_SetBgActor(play, &play->colCtx.dyna, thisx, colHeader);
    }

    this->actionFunc = type->action;
}

void NvMmBreakwall_Destroy(Actor* thisx, PlayState* play) {
    NvMmBreakwall* this = (NvMmBreakwall*)thisx;

    if (this->dyna.bgId != BGACTOR_NEG_ONE) {
        DynaPoly_DeleteBgActor(play, &play->colCtx.dyna, this->dyna.bgId);
    }
}

void NvMmBreakwall_Update(Actor* thisx, PlayState* play) {
    NvMmBreakwall* this = (NvMmBreakwall*)thisx;

    this->actionFunc(this, play);
}

void NvMmBreakwall_Draw(Actor* thisx, PlayState* play) {
    NvMmBreakwallType* type = &sTypes[BGBREAKWALL_GET_F(thisx)];

    OPEN_DISPS(play->state.gfxCtx);

    if (type->matAnim != NULL) {
        NvMmMatAnim_Draw(play, type->matAnim);
    }

    if (type->opaDL != NULL) {
        Gfx_SetupDL_25Opa(play->state.gfxCtx);
        gSPMatrix(POLY_OPA_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
        gSPDisplayList(POLY_OPA_DISP++, (Gfx*)type->opaDL);
    }

    if (type->xluDL != NULL) {
        Gfx_SetupDL_25Xlu(play->state.gfxCtx);
        gSPMatrix(POLY_XLU_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
        gSPDisplayList(POLY_XLU_DISP++, (Gfx*)type->xluDL);
    }

    CLOSE_DISPS(play->state.gfxCtx);
}
