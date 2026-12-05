/*
 * Nightmareverse: Kamaro, the dancing ghost (En_Yb, MM id 0x27A), ported closely (mm/README.md "The
 * field's other actors"). He fades in at midnight on his rock in the north of the field and dances (MM's
 * player dance, on his own skeleton) to his music, which plays round him (MM's Kamaro dance, out to 900
 * units). Talked to (from in front, within 100 units, Link facing him), he asks for his dance to be passed on
 * (MM's 0x147B; 0x147C with his mask on). With Link human, the Song of Healing played near him has him teach
 * the dance in his cutscene and give his mask, then fade away for good (MM's week event 82 & 0x04); MM's
 * songs aren't on the ocarina yet (BACKLOG.md), so that part waits. Taking out the ocarina near him chimes.
 */
#include "global.h"
#include <stdio.h>
#include <stdlib.h>
#include "nv_mm_sfx.h"
#include "nv_mm_enemy.h"
#include "z_nv_mm_csmgr.h"

#define YB(name) ("__OTR__mm/objects/object_yb/" name)
#define MMANIM(name) ((LinkAnimationHeader*)("__OTR__mm/player_anim/" name))
#define NV_MM_TEXT(id) (0xB000 + (id))

#define YB_LIMB_LEGS_ROOT 3
#define YB_LIMB_HEAD 11
#define YB_LIMB_MAX 22

#define MM_CLOCK_TIME_6AM 0x4000
#define MM_WEEKEVENTREG_82_04 ((82 << 8) | 0x04)
#define MM_ITEM_MASK_KAMARO 0x43
#define MM_GI_MASK_KAMARO 0x89
#define MM_PLAYER_MASK_KAMARO 14
#define NOTEBOOK_MET_KAMARO 0x0F
#define NOTEBOOK_RECEIVED_KAMAROS_MASK 0x34
#define MM_SEQ_KAMARO_DANCE 0x71 // (MM's NA_BGM_KAMARO_DANCE)
#define MM_SEQ_HEALING_SONG -1   // (MM's OCARINA_SONG_HEALING: not on the ocarina yet)

struct NvMmYb;
typedef void (*NvMmYbActionFunc)(struct NvMmYb*, PlayState*);

typedef struct NvMmYb {
    Actor actor;
    SkelAnime skelAnime;
    Vec3s jointTable[YB_LIMB_MAX + 2]; // (MM's padding: the player animations' extra frame data)
    Vec3s morphTable[YB_LIMB_MAX + 2];
    ColliderCylinder collider;
    Vec3f shadowPos;
    u16 playerOcarinaOut;
    s16 animIndex;
    s16 alpha;
    s16 csIdList[2];
    s16 csIdIndex;
    s16 teachingCutsceneTimer;
    NvMmYbActionFunc actionFunc;
} NvMmYb;

const size_t gNvMmYbSize = sizeof(NvMmYb);

u16 NvMmClock_Time(void);
s32 NvMm_CheckWeekEvent(s32 flag);
void NvMm_SetWeekEvent(s32 flag);
void NvMm_NotebookEvent(u16 event);
s32 NvMmItem_Check(s32 item);
s32 NvMmForm_Get(void);
GetItemEntry NvMmGetItem_Entry(s32 mmGi);
void NvMmAudio_PlaySeqAtPos(u8 playerIdx, Vec3f* projectedPos, s32 mmSeqId, f32 maxDist);

static void NvMmYb_Idle(NvMmYb* this, PlayState* play);
static void NvMmYb_TeachingDanceFinish(NvMmYb* this, PlayState* play);
static void NvMmYb_SetupLeaving(NvMmYb* this, PlayState* play);
static void NvMmYb_UpdateAnimation(NvMmYb* this, PlayState* play);
static void NvMmYb_FinishTeachingCutscene(NvMmYb* this);
static void NvMmYb_Disappear(NvMmYb* this, PlayState* play);
static void NvMmYb_ReceiveMask(NvMmYb* this, PlayState* play);
static void NvMmYb_Talk(NvMmYb* this, PlayState* play);
static void NvMmYb_TeachingDance(NvMmYb* this, PlayState* play);
static void NvMmYb_WaitForMidnight(NvMmYb* this, PlayState* play);
static void NvMmYb_ActorShadowFunc(Actor* thisx, Lights* mapper, PlayState* play);
static void NvMmYb_ChangeAnim(PlayState* play, NvMmYb* this, s16 animIndex, u8 animMode, f32 morphFrames);

static ColliderCylinderInit sCylinderInit = {
    {
        COLTYPE_NONE,
        AT_NONE,
        AC_ON | AC_TYPE_ENEMY,
        OC1_ON | OC1_TYPE_ALL,
        OC2_TYPE_1,
        COLSHAPE_CYLINDER,
    },
    {
        ELEMTYPE_UNK0,
        { 0x00000000, 0x00, 0x00 },
        { 0xF7CFFFFF, 0x00, 0x00 },
        TOUCH_NONE | TOUCH_SFX_NORMAL,
        BUMP_ON,
        OCELEM_ON,
    },
    { 20, 40, 0, { 0, 0, 0 } },
};

static Vec3f D_80BFB2E8 = { 0.0f, 0.5f, 0.0f };
static Vec3f D_80BFB2F4 = { 500.0f, -500.0f, 0.0f };
static Vec3f D_80BFB300 = { 500.0f, -500.0f, 0.0f };
static Vec3f sZeroVec = { 0.0f, 0.0f, 0.0f };

static void NvMmYb_Log(const char* what) {
    if (getenv("NV_LOG") != NULL) {
        printf("NVMM Kamaro: %s\n", what);
        fflush(stdout);
    }
}

void NvMmYb_Init(Actor* thisx, PlayState* play) {
    NvMmYb* this = (NvMmYb*)thisx;
    s16 csId;
    s32 i;

    Actor_SetScale(&this->actor, 0.01f);
    ActorShape_Init(&this->actor.shape, 0.0f, NvMmYb_ActorShadowFunc, 20.0f);

    SkelAnime_InitFlex(play, &this->skelAnime, (FlexSkeletonHeader*)YB("gYbSkel"),
                       (AnimationHeader*)YB("object_yb_Anim_000200"), this->jointTable, this->morphTable, YB_LIMB_MAX);
    Animation_PlayLoop(&this->skelAnime, (AnimationHeader*)YB("object_yb_Anim_000200"));

    Collider_InitCylinder(play, &this->collider);
    Collider_SetCylinder(play, &this->collider, &this->actor, &sCylinderInit);
    this->actor.colChkInfo.mass = MASS_IMMOVABLE;
    this->actionFunc = NvMmYb_Idle;
    this->animIndex = 3; // gets overwritten to 2 in NvMmYb_ChangeAnim later
    this->actor.minVelocityY = -9.0f; // (MM's terminalVelocity)
    this->actor.gravity = -1.0f;

    NvMmYb_ChangeAnim(play, this, 2, ANIMMODE_LOOP, 0.0f);

    csId = NvMmCs_SpawningCsId();
    for (i = 0; i < ARRAY_COUNT(this->csIdList); i++) {
        this->csIdList[i] = csId;
        if (csId != -1) { // (CS_ID_NONE)
            csId = NvMmCsMgr_GetAdditionalCsId(csId);
        }
    }
    this->csIdIndex = -1;

    // between midnight and morning start spawned
    if (NvMmClock_Time() < MM_CLOCK_TIME_6AM) {
        this->alpha = 255;
    } else { // else (night 6pm to midnight): wait to appear
        this->alpha = 0;
        this->actionFunc = NvMmYb_WaitForMidnight;
        this->actor.flags &= ~ACTOR_FLAG_ATTENTION_ENABLED;
    }

    if (NvMm_CheckWeekEvent(MM_WEEKEVENTREG_82_04)) {
        Actor_Kill(&this->actor);
        return;
    }
    NvMmYb_Log((this->alpha == 255) ? "dancing" : "waiting for midnight");
}

void NvMmYb_Destroy(Actor* thisx, PlayState* play) {
    NvMmYb* this = (NvMmYb*)thisx;

    Collider_DestroyCylinder(play, &this->collider);
}

static void func_80BFA2FC(PlayState* play) {
    if (NvMmItem_Check(MM_ITEM_MASK_KAMARO)) {
        NvMm_NotebookEvent(NOTEBOOK_RECEIVED_KAMAROS_MASK);
    }
    NvMm_NotebookEvent(NOTEBOOK_MET_KAMARO);
}

/** MM's EnYb_ActorShadowFunc: his shadow under his legs, stretched as he dances. */
static void NvMmYb_ActorShadowFunc(Actor* thisx, Lights* mapper, PlayState* play) {
    Vec3f oldPos;
    NvMmYb* this = (NvMmYb*)thisx;

    if (this->alpha > 0) {
        if (this->animIndex == 2) {
            f32 tempScale = (((27.0f - this->shadowPos.y) + this->actor.world.pos.y) * ((1 / 2.25f) * 0.001f)) + 0.01f;
            this->actor.scale.x = tempScale;
        }
        Math_Vec3f_Copy(&oldPos, &this->actor.world.pos);
        Math_Vec3f_Copy(&this->actor.world.pos, &this->shadowPos);
        { // (MM's func_800B4AEC: the floor under him, from 50 units up)
            Vec3f checkPos = this->actor.world.pos;
            CollisionPoly* poly;
            s32 bgId;

            checkPos.y += 50.0f;
            this->actor.floorHeight =
                BgCheck_EntityRaycastFloor4(&play->colCtx, &poly, &bgId, &this->actor, &checkPos);
        }

        if (oldPos.y < this->actor.floorHeight) {
            this->actor.world.pos.y = this->actor.floorHeight;
        } else {
            this->actor.world.pos.y = oldPos.y;
        }

        ActorShadow_DrawCircle(&this->actor, mapper, play);
        Math_Vec3f_Copy(&this->actor.world.pos, &oldPos);
        this->actor.scale.x = 0.01f;
    }
}

static void NvMmYb_ChangeAnim(PlayState* play, NvMmYb* this, s16 animIndex, u8 animMode, f32 morphFrames) {
    static LinkAnimationHeader* sPlayerAnimations[] = {
        MMANIM("gPlayerAnim_link_normal_wait_free"),
        MMANIM("gPlayerAnim_alink_dance_loop"),
    };

    if ((animIndex < 0) || (animIndex > 2)) {
        return;
    }
    if ((animIndex == this->animIndex) && (animMode == ANIMMODE_LOOP)) {
        return;
    }

    if (animIndex > 0) {
        LinkAnimation_Change(play, &this->skelAnime, sPlayerAnimations[animIndex - 1], 1.0f, 0.0f,
                             Animation_GetLastFrame(sPlayerAnimations[animIndex - 1]), ANIMMODE_LOOP, morphFrames);
    } else {
        Animation_Change(&this->skelAnime, (AnimationHeader*)YB("object_yb_Anim_000200"), 1.0f, 0.0f,
                         Animation_GetLastFrame(YB("object_yb_Anim_000200")), animMode, morphFrames);
    }
    this->animIndex = animIndex;
}

static s32 NvMmYb_CanTalk(NvMmYb* this, PlayState* play) {
    return (this->actor.xzDistToPlayer < 100.0f) && Player_IsFacingActor(&this->actor, 0x3000, play) &&
           Actor_IsFacingPlayer(&this->actor, 0x3000);
}

static void NvMmYb_UpdateAnimation(NvMmYb* this, PlayState* play) {
    if (this->animIndex <= 0) {
        SkelAnime_Update(&this->skelAnime);
    } else {
        LinkAnimation_Update(play, &this->skelAnime);
    }
}

static void NvMmYb_FinishTeachingCutscene(NvMmYb* this) {
    if (this->csIdIndex != -1) {
        if (NvMmCsMgr_GetCurrentCsId() == this->csIdList[this->csIdIndex]) {
            NvMmCsMgr_Stop(this->csIdList[this->csIdIndex]);
        }
        this->csIdIndex = -1;
    }
}

static void NvMmYb_ChangeCutscene(NvMmYb* this, s16 csIdIndex) {
    NvMmYb_FinishTeachingCutscene(this);
    this->csIdIndex = csIdIndex;
}

/** MM's EnYb_EnableProximityMusic (Actor_PlaySeq_FlaggedKamaroDance): his music round him. */
static void NvMmYb_EnableProximityMusic(NvMmYb* this) {
    NvMmAudio_PlaySeqAtPos(SEQ_PLAYER_BGM_MAIN, &this->actor.projectedPos, MM_SEQ_KAMARO_DANCE, 900.0f);
}

static void NvMmYb_Disappear(NvMmYb* this, PlayState* play) {
    Vec3f sp60;
    s32 i;

    NvMmYb_UpdateAnimation(this, play);
    for (i = 3; i >= 0; i--) {
        sp60.x = Rand_CenteredFloat(60.0f) + this->actor.world.pos.x;
        sp60.z = Rand_CenteredFloat(60.0f) + this->actor.world.pos.z;
        sp60.y = Rand_CenteredFloat(50.0f) + (this->actor.world.pos.y + 20.0f);
        NvMmEnemy_SpawnDeathSmoke(play, &sp60, &D_80BFB2E8, &D_80BFB2E8, 100, 0, 2);
    }

    SoundSource_PlaySfxAtFixedWorldPos(play, &this->actor.world.pos, 20, NV_MM_SE_EN_EXTINCT);
    if (this->alpha > 10) {
        this->alpha -= 10;
    } else {
        NvMmYb_Log("gone");
        Actor_Kill(&this->actor);
    }
}

static void NvMmYb_SetupLeaving(NvMmYb* this, PlayState* play) {
    NvMmYb_UpdateAnimation(this, play);
    this->actor.textId = NV_MM_TEXT(0x147D);
    if (Actor_ProcessTalkRequest(&this->actor, play)) {
        this->actor.flags &= ~ACTOR_FLAG_TALK_OFFER_AUTO_ACCEPTED;
        this->actionFunc = NvMmYb_Talk;
        // I am counting on you
        func_80BFA2FC(play);
    } else {
        Actor_OfferTalk(&this->actor, play, 1000.0f); // (MM's Actor_OfferTalkExchange(.., PLAYER_IA_MINUS1))
    }
    NvMmYb_EnableProximityMusic(this);
}

static void NvMmYb_ReceiveMask(NvMmYb* this, PlayState* play) {
    NvMmYb_UpdateAnimation(this, play);
    // Player is parent: receiving the Kamaro mask
    if (Actor_HasParent(&this->actor, play)) {
        this->actor.parent = NULL;
        this->actionFunc = NvMmYb_SetupLeaving;
        this->actor.flags |= ACTOR_FLAG_TALK_OFFER_AUTO_ACCEPTED;
        Actor_OfferTalk(&this->actor, play, 1000.0f);
    } else {
        GiveItemEntryFromActor(&this->actor, play, NvMmGetItem_Entry(MM_GI_MASK_KAMARO), 10000.0f, 100.0f);
    }
    NvMmYb_EnableProximityMusic(this);
}

static void NvMmYb_Talk(NvMmYb* this, PlayState* play) {
    Math_SmoothStepToS(&this->actor.shape.rot.y, this->actor.yawTowardsPlayer, 2, 0x1000, 0x200);
    this->actor.world.rot.y = this->actor.shape.rot.y;
    NvMmYb_UpdateAnimation(this, play);

    if ((Message_GetState(&play->msgCtx) == TEXT_STATE_EVENT) && Message_ShouldAdvance(play)) {
        switch (play->msgCtx.textId) {
            case NV_MM_TEXT(0x147D): // I am counting on you
                Message_CloseTextbox(play);
                this->actionFunc = NvMmYb_Disappear;
                NvMm_SetWeekEvent(MM_WEEKEVENTREG_82_04);
                break;

            case NV_MM_TEXT(0x147C): // Spread my dance across the world
                if (NvMmMask_Worn() == MM_PLAYER_MASK_KAMARO) {
                    Message_CloseTextbox(play);
                    this->actionFunc = NvMmYb_Idle;
                } else if (NvMmItem_Check(MM_ITEM_MASK_KAMARO)) {
                    Message_ContinueTextbox(play, NV_MM_TEXT(0x147D)); // I am counting on you
                    func_80BFA2FC(play);
                } else {
                    Message_CloseTextbox(play);
                    this->actionFunc = NvMmYb_ReceiveMask;
                    NvMmYb_ReceiveMask(this, play);
                }
                break;

            default:
                Message_CloseTextbox(play);
                this->actionFunc = NvMmYb_Idle;
                break;
        }
    }
    NvMmYb_EnableProximityMusic(this);
}

static void NvMmYb_TeachingDanceFinish(NvMmYb* this, PlayState* play) {
    NvMmYb_UpdateAnimation(this, play);
    this->actor.textId = NV_MM_TEXT(0x147C);
    if (Actor_ProcessTalkRequest(&this->actor, play)) {
        this->actionFunc = NvMmYb_Talk;
        // Spread my dance across the world
        this->actor.flags &= ~ACTOR_FLAG_TALK_OFFER_AUTO_ACCEPTED;
    } else {
        Actor_OfferTalk(&this->actor, play, 1000.0f);
    }
    NvMmYb_EnableProximityMusic(this);
}

// dancing countdown
static void NvMmYb_TeachingDance(NvMmYb* this, PlayState* play) {
    NvMmYb_UpdateAnimation(this, play);

    if (this->teachingCutsceneTimer > 0) {
        this->teachingCutsceneTimer--;
    } else {
        NvMmYb_FinishTeachingCutscene(this);
        this->actionFunc = NvMmYb_TeachingDanceFinish;
        this->actor.flags |= ACTOR_FLAG_TALK_OFFER_AUTO_ACCEPTED;
        Actor_OfferTalk(&this->actor, play, 1000.0f);
    }
    NvMmYb_EnableProximityMusic(this);
}

/** MM's check for the Song of Healing just played: not on the ocarina yet (BACKLOG.md). */
static s32 NvMmYb_HeardHealing(PlayState* play) {
    return false;
}

static void NvMmYb_Idle(NvMmYb* this, PlayState* play) {
    Player* player = GET_PLAYER(play);

    NvMmYb_UpdateAnimation(this, play);
    if ((this->actor.xzDistToPlayer < 180.0f) && (fabsf(this->actor.yDistToPlayer) < 50.0f) &&
        NvMmYb_HeardHealing(play) && (NvMmForm_Get() == 4)) { // (MM's PLAYER_FORM_HUMAN)
        this->actionFunc = NvMmYb_TeachingDance;
        this->teachingCutsceneTimer = 200;
        NvMmYb_ChangeCutscene(this, 0);
    } else if (Actor_ProcessTalkRequest(&this->actor, play)) {
        func_80BFA2FC(play);
        this->actionFunc = NvMmYb_Talk;
        NvMmYb_Log("talked to");
    } else if (NvMmYb_CanTalk(this, play)) {
        // (MM picks the text once talked to: OoT shows the actor's textId)
        // MM: "I have taught you, go use it" with his mask on, else his first words
        this->actor.textId = NV_MM_TEXT((NvMmMask_Worn() == MM_PLAYER_MASK_KAMARO) ? 0x147C : 0x147B);
        Actor_OfferTalk(&this->actor, play, 120.0f);
    }

    if (this->playerOcarinaOut & 1) {
        if (!(player->stateFlags2 & PLAYER_STATE2_OCARINA_PLAYING)) {
            this->playerOcarinaOut &= ~1;
        }
    } else if ((player->stateFlags2 & PLAYER_STATE2_OCARINA_PLAYING) && (this->actor.xzDistToPlayer < 180.0f) &&
               (fabsf(this->actor.yDistToPlayer) < 50.0f)) {
        this->playerOcarinaOut |= 1;
        Audio_PlayActorSound2(&this->actor, NV_MM_SE_SY_TRE_BOX_APPEAR);
    }

    NvMmYb_EnableProximityMusic(this);
}

static void NvMmYb_WaitForMidnight(NvMmYb* this, PlayState* play) {
    if (NvMmClock_Time() < MM_CLOCK_TIME_6AM) {
        NvMmYb_UpdateAnimation(this, play);
        this->alpha += 5;
        if (this->alpha > 250) {
            this->alpha = 255;
            this->actor.flags |= ACTOR_FLAG_ATTENTION_ENABLED;
            this->actionFunc = NvMmYb_Idle;
            NvMmYb_Log("appears");
        }
        NvMmYb_EnableProximityMusic(this);
    }
}

void NvMmYb_Update(Actor* thisx, PlayState* play) {
    NvMmYb* this = (NvMmYb*)thisx;

    if (CHECK_FLAG_ALL(this->actor.flags, ACTOR_FLAG_ATTENTION_ENABLED)) {
        Collider_UpdateCylinder(&this->actor, &this->collider);
        CollisionCheck_SetOC(play, &play->colChkCtx, &this->collider.base);
    }
    if (CHECK_FLAG_ALL(this->actor.flags, ACTOR_FLAG_ATTENTION_ENABLED)) {
        Actor_MoveXZGravity(&this->actor);
        Actor_UpdateBgCheckInfo(play, &this->actor, 40.0f, 25.0f, 40.0f, 1 | 4); // (MM's UPDBGCHECKINFO_FLAG_1|4)
    }

    this->actionFunc(this, play);
    if (this->actor.update == NULL) {
        return;
    }

    if ((this->csIdIndex != -1) && (NvMmCsMgr_GetCurrentCsId() != this->csIdList[this->csIdIndex])) {
        if (NvMmCsMgr_IsNext(this->csIdList[this->csIdIndex])) {
            if (this->csIdIndex == 0) {
                NvMmCsMgr_StartWithPlayerCs(this->csIdList[this->csIdIndex], &this->actor);
            }
        } else {
            NvMmCsMgr_Queue(this->csIdList[this->csIdIndex]);
        }
    }
}

static void NvMmYb_PostLimbDrawOpa(PlayState* play, s32 limbIndex, Gfx** dList, Vec3s* rot, void* thisx) {
    NvMmYb* this = (NvMmYb*)thisx;

    if (limbIndex == YB_LIMB_HEAD) {
        Matrix_MultVec3f(&D_80BFB2F4, &this->actor.focus.pos);
    }
    if (limbIndex == YB_LIMB_LEGS_ROOT) {
        Matrix_MultVec3f(&sZeroVec, &this->shadowPos);
    }
}

static void NvMmYb_PostLimbDrawXlu(PlayState* play, s32 limbIndex, Gfx** dList, Vec3s* rot, void* thisx, Gfx** gfx) {
    NvMmYb* this = (NvMmYb*)thisx;

    if (limbIndex == YB_LIMB_HEAD) {
        Matrix_MultVec3f(&D_80BFB300, &this->actor.focus.pos);
    }
    if (limbIndex == YB_LIMB_LEGS_ROOT) {
        Matrix_MultVec3f(&sZeroVec, &this->shadowPos);
    }
}

// MM's gSetupDLs[SETUPDL_71] and [SETUPDL_72] (OoT's table stops at 70): see-through, by prim alpha
static Gfx sSetupDL71[] = {
    gsDPPipeSync(),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON),
    gsDPSetCombineMode(G_CC_MODULATEIDECALA, G_CC_MODULATEIA_PRIM2),
    gsDPSetOtherMode(G_AD_PATTERN | G_CD_BAYER | G_CK_NONE | G_TC_FILT | G_TF_BILERP | G_TT_NONE | G_TL_TILE |
                         G_TD_CLAMP | G_TP_PERSP | G_CYC_2CYCLE | G_PM_NPRIMITIVE,
                     G_AC_NONE | G_ZS_PIXEL | G_RM_FOG_SHADE_A | G_RM_AA_ZB_XLU_SURF2),
    gsSPLoadGeometryMode(G_ZBUFFER | G_SHADE | G_CULL_BACK | G_FOG | G_LIGHTING | G_SHADING_SMOOTH),
    gsSPEndDisplayList(),
};
static Gfx sSetupDL72[] = {
    gsDPPipeSync(),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON),
    gsDPSetCombineMode(G_CC_MODULATEIDECALA, G_CC_MODULATEIA_PRIM2),
    gsDPSetOtherMode(G_AD_PATTERN | G_CD_BAYER | G_CK_NONE | G_TC_FILT | G_TF_BILERP | G_TT_NONE | G_TL_TILE |
                         G_TD_CLAMP | G_TP_PERSP | G_CYC_2CYCLE | G_PM_NPRIMITIVE,
                     G_AC_NONE | G_ZS_PIXEL | G_RM_FOG_SHADE_A | G_RM_ZB_CLD_SURF2),
    gsSPLoadGeometryMode(G_ZBUFFER | G_SHADE | G_FOG | G_LIGHTING | G_SHADING_SMOOTH),
    gsSPEndDisplayList(),
};

// MM's Scene_SetRenderModeXlu's lists (segment 0x0C, which his limbs call)
static Gfx sRenderModeSetNoneDL[] = {
    gsSPEndDisplayList(),
};
static Gfx sRenderModeSetXluSingleCycleDL[] = {
    gsDPSetRenderMode(AA_EN | Z_CMP | IM_RD | CLR_ON_CVG | CVG_DST_WRAP | ZMODE_XLU | FORCE_BL |
                          GBL_c1(G_BL_CLR_IN, G_BL_0, G_BL_CLR_IN, G_BL_1),
                      G_RM_AA_ZB_XLU_SURF2),
    gsSPEndDisplayList(),
};
static Gfx sRenderModeSetXluTwoCycleDL[] = {
    gsDPSetRenderMode(AA_EN | Z_CMP | Z_UPD | IM_RD | CLR_ON_CVG | CVG_DST_WRAP | ZMODE_XLU | FORCE_BL |
                          GBL_c1(G_BL_CLR_IN, G_BL_0, G_BL_CLR_IN, G_BL_1),
                      AA_EN | Z_CMP | Z_UPD | IM_RD | CLR_ON_CVG | CVG_DST_WRAP | ZMODE_XLU | FORCE_BL |
                          GBL_c2(G_BL_CLR_IN, G_BL_A_IN, G_BL_CLR_MEM, G_BL_1MA)),
    gsSPEndDisplayList(),
};

void NvMmYb_Draw(Actor* thisx, PlayState* play) {
    NvMmYb* this = (NvMmYb*)thisx;

    OPEN_DISPS(play->state.gfxCtx);

    if (this->alpha != 0) {
        if (this->alpha < 255) {
            if (this->alpha > 128) {
                gSPDisplayList(POLY_XLU_DISP++, sSetupDL71);
                gSPSegment(POLY_XLU_DISP++, 0x0C, sRenderModeSetXluTwoCycleDL); // (MM's index 2)
            } else {
                gSPDisplayList(POLY_XLU_DISP++, sSetupDL72);
                gSPSegment(POLY_XLU_DISP++, 0x0C, sRenderModeSetXluSingleCycleDL); // (MM's index 1)
            }
            gDPSetEnvColor(POLY_XLU_DISP++, 0, 0, 0, this->alpha);

            POLY_XLU_DISP =
                SkelAnime_DrawFlex(play, this->skelAnime.skeleton, this->skelAnime.jointTable,
                                   this->skelAnime.dListCount, NULL, NvMmYb_PostLimbDrawXlu, &this->actor, POLY_XLU_DISP);
        } else {
            Gfx_SetupDL_25Opa(play->state.gfxCtx);
            gSPSegment(POLY_OPA_DISP++, 0x0C, sRenderModeSetNoneDL); // (MM's Scene_SetRenderModeXlu(play, 0, 1))
            SkelAnime_DrawFlexOpa(play, this->skelAnime.skeleton, this->skelAnime.jointTable,
                                  this->skelAnime.dListCount, NULL, NvMmYb_PostLimbDrawOpa, &this->actor);
        }
    }

    CLOSE_DISPS(play->state.gfxCtx);
}
