/*
 * Nightmareverse: MM's bean seller (En_Ms, MM id 0x0A5), ported closely (mm/README.md "The grottos"): MM's
 * model (object_ms), eating beans in his grotto. Talked to from in front (within 90 units), he sells a
 * magic bean for 10 rupees (not with fewer rupees, nor with 20 beans held); the first is free (his first
 * text, while Link has none, ends in the bean itself).
 *
 * Adapted from MM: MM's message chains (a text's next id) followed by hand (NvMmText_Next); MM's magic beans are OoT's (MM's get-item gives OoT's bean, z_nv_mm_getitem.c, as the
 * soft soil takes it, z_nv_mm_bean.c); OoT's talk and get-item calls for MM's; MM's texts (0xB000 + id).
 */
#include "global.h"

#define NV_MM_TEXT(id) (0xB000 + (id))
#define MM_GI_MAGIC_BEANS 0x35

GetItemEntry NvMmGetItem_Entry(s32 mmGi);
u16 NvMmText_Next(u16 id);

#define MS(name) ("__OTR__mm/objects/object_ms/" name)
#define BEAN_SALESMAN_LIMB_MAX 9

struct NvMmMs;
typedef void (*NvMmMsFunc)(struct NvMmMs*, PlayState*);

typedef struct NvMmMs {
    Actor actor;
    SkelAnime skelAnime;
    Vec3s jointTable[BEAN_SALESMAN_LIMB_MAX];
    Vec3s morphTable[BEAN_SALESMAN_LIMB_MAX];
    NvMmMsFunc actionFunc;
    ColliderCylinder collider;
} NvMmMs;

const size_t gNvMmMsSize = sizeof(NvMmMs);

static void NvMmMs_Wait(NvMmMs* this, PlayState* play);
static void NvMmMs_Talk(NvMmMs* this, PlayState* play);
static void NvMmMs_Sell(NvMmMs* this, PlayState* play);
static void NvMmMs_TalkAfterPurchase(NvMmMs* this, PlayState* play);

static ColliderCylinderInitType1 sCylinderInit = {
    { COLTYPE_NONE, AT_NONE, AC_ON | AC_TYPE_PLAYER, OC1_ON | OC1_TYPE_ALL, COLSHAPE_CYLINDER },
    { ELEMTYPE_UNK0, { 0x00000000, 0x00, 0x00 }, { 0xFFCFFFFF, 0x00, 0x00 }, TOUCH_NONE | TOUCH_SFX_NORMAL, BUMP_ON,
      OCELEM_ON },
    { 22, 37, 0, { 0, 0, 0 } },
};

static InitChainEntry sInitChain[] = {
    ICHAIN_U8(targetMode, 2, ICHAIN_CONTINUE),
    ICHAIN_F32(targetArrowOffset, 500, ICHAIN_STOP),
};

/** MM's Actor_OfferGetItem: in range up to and including (MM's <=; OoT's checks are <, and he offers it at
 * Link's own distance), so a hair more here. */
static void NvMmMs_OfferBean(NvMmMs* this, PlayState* play, f32 xzRange, f32 yRange) {
    GiveItemEntryFromActor(&this->actor, play, NvMmGetItem_Entry(MM_GI_MAGIC_BEANS), xzRange + 1.0f,
                           fabsf(yRange) + 1.0f);
}

void NvMmMs_Init(Actor* thisx, PlayState* play) {
    NvMmMs* this = (NvMmMs*)thisx;

    Actor_ProcessInitChain(thisx, sInitChain);
    SkelAnime_InitFlex(play, &this->skelAnime, (FlexSkeletonHeader*)MS("gBeanSalesmanSkel"),
                       (AnimationHeader*)MS("gBeanSalesmanEatingAnim"), this->jointTable, this->morphTable,
                       BEAN_SALESMAN_LIMB_MAX);
    Collider_InitCylinder(play, &this->collider);
    Collider_SetCylinderType1(play, &this->collider, &this->actor, &sCylinderInit);
    ActorShape_Init(&this->actor.shape, 0.0f, ActorShadow_DrawCircle, 35.0f);
    Actor_SetScale(&this->actor, 0.015f);
    this->actor.colChkInfo.mass = MASS_IMMOVABLE;
    this->actionFunc = NvMmMs_Wait;
    this->actor.speedXZ = 0.0f;
    this->actor.velocity.y = 0.0f;
    this->actor.gravity = -1.0f;
}

void NvMmMs_Destroy(Actor* thisx, PlayState* play) {
    NvMmMs* this = (NvMmMs*)thisx;

    Collider_DestroyCylinder(play, &this->collider);
}

static void NvMmMs_Wait(NvMmMs* this, PlayState* play) {
    s16 yawDiff = this->actor.yawTowardsPlayer - this->actor.shape.rot.y;

    if (INV_CONTENT(ITEM_BEAN) == ITEM_NONE) {
        this->actor.textId = NV_MM_TEXT(0x92E);
    } else {
        this->actor.textId = NV_MM_TEXT(0x932);
    }

    if (Actor_ProcessTalkRequest(&this->actor, play)) {
        this->actionFunc = NvMmMs_Talk;
    } else if ((this->actor.xzDistToPlayer < 90.0f) && (ABS(yawDiff) < 0x2000)) {
        Actor_OfferTalk(&this->actor, play, 90.0f);
    }
}

static void NvMmMs_Talk(NvMmMs* this, PlayState* play) {
    switch (Message_GetState(&play->msgCtx)) {
        case TEXT_STATE_DONE:
            if (Message_ShouldAdvance(play)) {
                u16 next = NvMmText_Next(play->msgCtx.textId - NV_MM_TEXT(0));

                if (next != 0xFFFF) { // MM's message chain (its "next" id): followed by hand here
                    Message_ContinueTextbox(play, NV_MM_TEXT(next));
                } else {
                    this->actionFunc = NvMmMs_Wait;
                }
            }
            break;

        case TEXT_STATE_EVENT:
            if (Message_ShouldAdvance(play)) {
                Message_CloseTextbox(play);
                NvMmMs_OfferBean(this, play, this->actor.xzDistToPlayer, this->actor.yDistToPlayer);
                this->actionFunc = NvMmMs_Sell;
            }
            break;

        case TEXT_STATE_CHOICE:
            if (Message_ShouldAdvance(play)) {
                switch (play->msgCtx.choiceIndex) {
                    case 0: // yes
                        Message_CloseTextbox(play);
                        if (gSaveContext.rupees < 10) {
                            Sfx_PlaySfxCentered(NA_SE_SY_ERROR);
                            Message_ContinueTextbox(play, NV_MM_TEXT(0x935));
                        } else if (AMMO(ITEM_BEAN) >= 20) {
                            Sfx_PlaySfxCentered(NA_SE_SY_ERROR);
                            Message_ContinueTextbox(play, NV_MM_TEXT(0x937));
                        } else {
                            Sfx_PlaySfxCentered(NA_SE_SY_DECIDE);
                            NvMmMs_OfferBean(this, play, 90.0f, 10.0f);
                            Rupees_ChangeBy(-10);
                            this->actionFunc = NvMmMs_Sell;
                        }
                        break;

                    case 1: // no
                    default:
                        Sfx_PlaySfxCentered(NA_SE_SY_CANCEL);
                        Message_ContinueTextbox(play, NV_MM_TEXT(0x934));
                        break;
                }
            }
            break;

        default:
            break;
    }
}

static void NvMmMs_Sell(NvMmMs* this, PlayState* play) {
    if (Actor_HasParent(&this->actor, play)) {
        // MM's: text 0, swapped for 0x936 as it opens; OoT would open its own text 0, so 0x936 from the start
        this->actor.textId = NV_MM_TEXT(0x936);
        Actor_OfferTalkExchange(&this->actor, play, this->actor.xzDistToPlayer, this->actor.yDistToPlayer,
                                EXCH_ITEM_NONE);
        this->actionFunc = NvMmMs_TalkAfterPurchase;
    } else {
        NvMmMs_OfferBean(this, play, this->actor.xzDistToPlayer, this->actor.yDistToPlayer);
    }
}

static void NvMmMs_TalkAfterPurchase(NvMmMs* this, PlayState* play) {
    if (Actor_ProcessTalkRequest(&this->actor, play)) {
        this->actionFunc = NvMmMs_Talk;
    } else {
        Actor_OfferTalkExchange(&this->actor, play, this->actor.xzDistToPlayer, this->actor.yDistToPlayer,
                                EXCH_ITEM_NONE); // (MM's PLAYER_IA_MINUS1)
    }
}

void NvMmMs_Update(Actor* thisx, PlayState* play) {
    NvMmMs* this = (NvMmMs*)thisx;

    Actor_SetFocus(&this->actor, 20.0f);
    this->actor.targetArrowOffset = 500.0f;
    Actor_SetScale(&this->actor, 0.015f);
    SkelAnime_Update(&this->skelAnime);
    this->actionFunc(this, play);
    Collider_UpdateCylinder(&this->actor, &this->collider);
    CollisionCheck_SetOC(play, &play->colChkCtx, &this->collider.base);
}

void NvMmMs_Draw(Actor* thisx, PlayState* play) {
    NvMmMs* this = (NvMmMs*)thisx;

    Gfx_SetupDL_25Opa(play->state.gfxCtx);
    SkelAnime_DrawFlexOpa(play, this->skelAnime.skeleton, this->skelAnime.jointTable, this->skelAnime.dListCount,
                          NULL, NULL, &this->actor);
}
