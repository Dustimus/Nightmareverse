/*
 * Nightmareverse: MM's cows (En_Cow, MM id 0x0F3), ported closely (mm/README.md "The grottos"): MM's
 * model (object_cow), chewing and mooing, its head following Link, its tail (a second actor of its own,
 * params 1) swishing at him from behind. Play Epona's Song within 150 units in front of one and it
 * offers milk (into an empty bottle; MM's get-item for it, NvMmGetItem_Entry). Params & 0xF: 0 a cow,
 * 1 its tail, 2 one of the ranch's (gone after day 1 unless the aliens were driven off).
 *
 * Adapted from MM:
 * - MM's gHorsePlayedEponasSong is OoT's DREG(53), which OoT's message code sets when Epona's Song is
 *   played (as OoT's own cows read it);
 * - the voice-recognition word ("milk", the Japanese VRS) isn't kept;
 * - OoT's talk, get-item and movement calls for MM's; MM's texts (0xB000 + MM's id).
 */
#include "global.h"
#include "nv_mm_sfx.h"

#define NV_MM_TEXT(id) (0xB000 + (id))
#define MM_GI_MILK 0x92
#define MM_WEEKEVENTREG_DEFENDED_AGAINST_ALIENS ((22 << 8) | 0x01)

GetItemEntry NvMmGetItem_Entry(s32 mmGi);
s32 NvMm_CheckWeekEvent(s32 flag);
s32 NvMmClock_Day(void);
s32 NvMmActor_Id(s32 mmId);

#define COW(name) ("__OTR__mm/objects/object_cow/" name)
#define ANIM(name) ((AnimationHeader*)COW(name))
// (one pointer each: the animation in play is compared with them)
static AnimationHeader* const sCowChewAnim = ANIM("gCowChewAnim");
static AnimationHeader* const sCowMooAnim = ANIM("gCowMooAnim");
static AnimationHeader* const sCowTailIdleAnim = ANIM("gCowTailIdleAnim");
static AnimationHeader* const sCowTailSwishAnim = ANIM("gCowTailSwishAnim");

#define EN_COW_TYPE(thisx) ((thisx)->params & 0xF)
#define EN_COW_TYPE_DEFAULT 0
#define EN_COW_TYPE_TAIL 1
#define EN_COW_TYPE_ABDUCTED 2

#define EN_COW_FLAG_PLAYER_HAS_APPROACHED (1 << 1)
#define EN_COW_FLAG_WONT_GIVE_MILK (1 << 2)

#define COW_LIMB_HEAD 2
#define COW_LIMB_NOSE_RING 5
#define COW_LIMB_MAX 6
#define COW_TAIL_LIMB_MAX 6

#define gHorsePlayedEponasSong DREG(53)

struct NvMmCow;
typedef void (*NvMmCowFunc)(struct NvMmCow*, PlayState*);

typedef struct NvMmCow {
    Actor actor;
    ColliderCylinder colliders[2];
    SkelAnime skelAnime;
    Vec3s jointTable[COW_LIMB_MAX];
    Vec3s morphTable[COW_LIMB_MAX];
    Vec3s headTilt;
    u16 flags;
    u16 animTimer;
    u16 animCycle;
    NvMmCowFunc actionFunc;
} NvMmCow;

const size_t gNvMmCowSize = sizeof(NvMmCow);

static void NvMmCow_Idle(NvMmCow* this, PlayState* play);
static void NvMmCow_Talk(NvMmCow* this, PlayState* play);
static void NvMmCow_DoTail(NvMmCow* this, PlayState* play);
static void NvMmCow_UpdateTail(Actor* thisx, PlayState* play);
static void NvMmCow_DrawTail(Actor* thisx, PlayState* play);

static ColliderCylinderInit sCylinderInit = {
    { COLTYPE_NONE, AT_NONE, AC_ON | AC_TYPE_ENEMY, OC1_ON | OC1_TYPE_ALL, OC2_TYPE_1, COLSHAPE_CYLINDER },
    { ELEMTYPE_UNK0, { 0x00000000, 0x00, 0x00 }, { 0xF7CFFFFF, 0x00, 0x00 }, TOUCH_NONE | TOUCH_SFX_NORMAL, BUMP_ON,
      OCELEM_ON },
    { 30, 40, 0, { 0, 0, 0 } },
};

static Vec3f sFocusOffset = { 0.0f, -1300.0f, 1100.0f };

static void NvMmCow_RotatePoint(Vec3f* vec, s16 angle) {
    f32 x = (Math_CosS(angle) * vec->x) + (Math_SinS(angle) * vec->z);

    vec->z = (-Math_SinS(angle) * vec->x) + (Math_CosS(angle) * vec->z);
    vec->x = x;
}

static void NvMmCow_SetColliderPos(NvMmCow* this) {
    Vec3f vec;

    vec.x = vec.y = 0.0f;
    vec.z = 30.0f;
    NvMmCow_RotatePoint(&vec, this->actor.shape.rot.y);
    this->colliders[0].dim.pos.x = this->actor.world.pos.x + vec.x;
    this->colliders[0].dim.pos.y = this->actor.world.pos.y;
    this->colliders[0].dim.pos.z = this->actor.world.pos.z + vec.z;

    vec.x = vec.y = 0.0f;
    vec.z = -20.0f;
    NvMmCow_RotatePoint(&vec, this->actor.shape.rot.y);
    this->colliders[1].dim.pos.x = this->actor.world.pos.x + vec.x;
    this->colliders[1].dim.pos.y = this->actor.world.pos.y;
    this->colliders[1].dim.pos.z = this->actor.world.pos.z + vec.z;
}

static void NvMmCow_SetTailPos(NvMmCow* this) {
    Vec3f vec = { 0.0f, 57.0f, -36.0f };

    NvMmCow_RotatePoint(&vec, this->actor.shape.rot.y);
    this->actor.world.pos.x += vec.x;
    this->actor.world.pos.y += vec.y;
    this->actor.world.pos.z += vec.z;
}

void NvMmCow_Init(Actor* thisx, PlayState* play) {
    NvMmCow* this = (NvMmCow*)thisx;

    ActorShape_Init(&this->actor.shape, 0.0f, ActorShadow_DrawCircle, 72.0f);

    switch (EN_COW_TYPE(thisx)) {
        case EN_COW_TYPE_DEFAULT:
        case EN_COW_TYPE_ABDUCTED:
            SkelAnime_InitFlex(play, &this->skelAnime, (FlexSkeletonHeader*)COW("gCowSkel"), NULL, this->jointTable,
                               this->morphTable, COW_LIMB_MAX);
            Animation_PlayLoop(&this->skelAnime, sCowChewAnim);

            Collider_InitCylinder(play, &this->colliders[0]);
            Collider_SetCylinder(play, &this->colliders[0], &this->actor, &sCylinderInit);
            Collider_InitCylinder(play, &this->colliders[1]);
            Collider_SetCylinder(play, &this->colliders[1], &this->actor, &sCylinderInit);
            NvMmCow_SetColliderPos(this);

            this->actionFunc = NvMmCow_Idle;

            if (!NvMm_CheckWeekEvent(MM_WEEKEVENTREG_DEFENDED_AGAINST_ALIENS) && (NvMmClock_Day() != 1) &&
                (EN_COW_TYPE(thisx) == EN_COW_TYPE_ABDUCTED)) {
                Actor_Kill(&this->actor);
                return;
            }

            Actor_SpawnAsChild(&play->actorCtx, &this->actor, play, NvMmActor_Id(0x0F3), this->actor.world.pos.x,
                               this->actor.world.pos.y, this->actor.world.pos.z, 0, this->actor.shape.rot.y, 0,
                               EN_COW_TYPE_TAIL);

            this->animTimer = Rand_ZeroFloat(1000.0f) + 40.0f;
            this->animCycle = 0;
            this->actor.targetMode = 6;
            gHorsePlayedEponasSong = false;
            break;

        case EN_COW_TYPE_TAIL:
            SkelAnime_InitFlex(play, &this->skelAnime, (FlexSkeletonHeader*)COW("gCowTailSkel"), NULL,
                               this->jointTable, this->morphTable, COW_TAIL_LIMB_MAX);
            Animation_PlayLoop(&this->skelAnime, sCowTailIdleAnim);

            this->actor.update = NvMmCow_UpdateTail;
            this->actor.draw = NvMmCow_DrawTail;
            this->actionFunc = NvMmCow_DoTail;

            NvMmCow_SetTailPos(this);

            this->actor.flags &= ~ACTOR_FLAG_ATTENTION_ENABLED;
            this->animTimer = Rand_ZeroFloat(1000.0f) + 40.0f;
            break;

        default:
            break;
    }

    this->actor.colChkInfo.mass = MASS_IMMOVABLE;
    Actor_SetScale(&this->actor, 0.01f);
    this->flags = 0;
}

void NvMmCow_Destroy(Actor* thisx, PlayState* play) {
    NvMmCow* this = (NvMmCow*)thisx;

    if (this->actor.params == EN_COW_TYPE_DEFAULT) { // (MM's: the ranch's cows don't destroy theirs)
        Collider_DestroyCylinder(play, &this->colliders[0]);
        Collider_DestroyCylinder(play, &this->colliders[1]);
    }
}

static void NvMmCow_UpdateAnimation(NvMmCow* this, PlayState* play) {
    if (this->animTimer > 0) {
        this->animTimer--;
    } else {
        this->animTimer = Rand_ZeroFloat(500.0f) + 40.0f;
        Animation_Change(&this->skelAnime, sCowChewAnim, 1.0f, this->skelAnime.curFrame,
                         Animation_GetLastFrame(sCowChewAnim), ANIMMODE_ONCE, 1.0f);
    }
    if (this->actor.xzDistToPlayer < 150.0f) {
        if (!(this->flags & EN_COW_FLAG_PLAYER_HAS_APPROACHED)) {
            this->flags |= EN_COW_FLAG_PLAYER_HAS_APPROACHED;
            if (this->skelAnime.animation == sCowChewAnim) {
                this->animTimer = 0;
            }
        }
    }
    this->animCycle++;
    if (this->animCycle > 0x30) {
        this->animCycle = 0;
    }

    if (this->animCycle < 0x20) {
        this->actor.scale.x = ((Math_SinS(this->animCycle * 0x400) * (1.0f / 100.0f)) + 1.0f) * 0.01f;
    } else {
        this->actor.scale.x = 0.01f;
    }

    if (this->animCycle > 0x10) {
        this->actor.scale.y = ((Math_SinS((this->animCycle * 0x400) - 0x4000) * (1.0f / 100.0f)) + 1.0f) * 0.01f;
    } else {
        this->actor.scale.y = 0.01f;
    }
}

static void NvMmCow_TalkEnd(NvMmCow* this, PlayState* play) {
    if ((Message_GetState(&play->msgCtx) == TEXT_STATE_EVENT) && Message_ShouldAdvance(play)) {
        this->actor.flags &= ~ACTOR_FLAG_TALK_OFFER_AUTO_ACCEPTED;
        Message_CloseTextbox(play);
        this->actionFunc = NvMmCow_Idle;
    }
}

static void NvMmCow_GiveMilkEnd(NvMmCow* this, PlayState* play) {
    if (Actor_TextboxIsClosing(&this->actor, play)) {
        this->actor.flags &= ~ACTOR_FLAG_TALK_OFFER_AUTO_ACCEPTED;
        this->actionFunc = NvMmCow_Idle;
    }
}

static void NvMmCow_GiveMilkWait(NvMmCow* this, PlayState* play) {
    if (Actor_HasParent(&this->actor, play)) {
        this->actor.parent = NULL;
        this->actionFunc = NvMmCow_GiveMilkEnd;
    } else {
        GiveItemEntryFromActor(&this->actor, play, NvMmGetItem_Entry(MM_GI_MILK), 10000.0f, 100.0f);
    }
}

static void NvMmCow_GiveMilk(NvMmCow* this, PlayState* play) {
    if ((Message_GetState(&play->msgCtx) == TEXT_STATE_EVENT) && Message_ShouldAdvance(play)) {
        this->actor.flags &= ~ACTOR_FLAG_TALK_OFFER_AUTO_ACCEPTED;
        Message_CloseTextbox(play);
        this->actionFunc = NvMmCow_GiveMilkWait;
        GiveItemEntryFromActor(&this->actor, play, NvMmGetItem_Entry(MM_GI_MILK), 10000.0f, 100.0f);
    }
}

static void NvMmCow_CheckForEmptyBottle(NvMmCow* this, PlayState* play) {
    if ((Message_GetState(&play->msgCtx) == TEXT_STATE_EVENT) && Message_ShouldAdvance(play)) {
        if (Inventory_HasEmptyBottle()) {
            Message_ContinueTextbox(play, NV_MM_TEXT(0x32C9)); // the milk
            this->actionFunc = NvMmCow_GiveMilk;
        } else {
            Message_ContinueTextbox(play, NV_MM_TEXT(0x32CA)); // no empty bottle
            this->actionFunc = NvMmCow_TalkEnd;
        }
    }
}

static void NvMmCow_Talk(NvMmCow* this, PlayState* play) {
    if (Actor_ProcessTalkRequest(&this->actor, play)) {
        if (this->actor.textId == NV_MM_TEXT(0x32C8)) { // after Epona's Song
            this->actionFunc = NvMmCow_CheckForEmptyBottle;
        } else if (this->actor.textId == NV_MM_TEXT(0x32C9)) {
            this->actionFunc = NvMmCow_GiveMilk;
        } else {
            this->actionFunc = NvMmCow_TalkEnd;
        }
    } else {
        this->actor.flags |= ACTOR_FLAG_TALK_OFFER_AUTO_ACCEPTED;
        Actor_OfferTalk(&this->actor, play, 170.0f);
        this->actor.textId = NV_MM_TEXT(0x32C8); // (MM's: reset to this whatever it was)
    }
    NvMmCow_UpdateAnimation(this, play);
}

static void NvMmCow_Idle(NvMmCow* this, PlayState* play) {
    if ((play->msgCtx.ocarinaMode == OCARINA_MODE_00) || (play->msgCtx.ocarinaMode == OCARINA_MODE_04)) {
        if (gHorsePlayedEponasSong) {
            if (this->flags & EN_COW_FLAG_WONT_GIVE_MILK) {
                this->flags &= ~EN_COW_FLAG_WONT_GIVE_MILK;
                gHorsePlayedEponasSong = false;
            } else if ((this->actor.xzDistToPlayer < 150.0f) &&
                       (ABS((s16)(this->actor.yawTowardsPlayer - this->actor.shape.rot.y)) < 25000)) {
                gHorsePlayedEponasSong = false;
                this->actionFunc = NvMmCow_Talk;
                this->actor.flags |= ACTOR_FLAG_TALK_OFFER_AUTO_ACCEPTED;
                Actor_OfferTalk(&this->actor, play, 170.0f);
                this->actor.textId = NV_MM_TEXT(0x32C8);
                NvMmCow_UpdateAnimation(this, play);
                return;
            } else {
                this->flags |= EN_COW_FLAG_WONT_GIVE_MILK;
            }
        } else {
            this->flags &= ~EN_COW_FLAG_WONT_GIVE_MILK;
        }
    }
    NvMmCow_UpdateAnimation(this, play);
}

static void NvMmCow_DoTail(NvMmCow* this, PlayState* play) {
    if (this->animTimer > 0) {
        this->animTimer--;
    } else {
        this->animTimer = Rand_ZeroFloat(200.0f) + 40.0f;
        Animation_Change(&this->skelAnime, sCowTailIdleAnim, 1.0f, this->skelAnime.curFrame,
                         Animation_GetLastFrame(sCowTailIdleAnim), ANIMMODE_ONCE, 1.0f);
    }

    if ((this->actor.xzDistToPlayer < 150.0f) &&
        (ABS((s16)(this->actor.yawTowardsPlayer - this->actor.shape.rot.y)) > 0x61A8)) {
        if (!(this->flags & EN_COW_FLAG_PLAYER_HAS_APPROACHED)) {
            this->flags |= EN_COW_FLAG_PLAYER_HAS_APPROACHED;
            if (this->skelAnime.animation == sCowTailIdleAnim) {
                this->animTimer = 0;
            }
        }
    }
}

void NvMmCow_Update(Actor* thisx, PlayState* play) {
    NvMmCow* this = (NvMmCow*)thisx;
    Player* player = GET_PLAYER(play);
    s16 targetX;
    s16 targetY;

    CollisionCheck_SetOC(play, &play->colChkCtx, &this->colliders[0].base);
    CollisionCheck_SetOC(play, &play->colChkCtx, &this->colliders[1].base);

    Actor_MoveXZGravity(&this->actor);
    Actor_UpdateBgCheckInfo(play, &this->actor, 0.0f, 0.0f, 0.0f, 4); // MM's UPDBGCHECKINFO_FLAG_4

    if (SkelAnime_Update(&this->skelAnime)) {
        if (this->skelAnime.animation == sCowChewAnim) {
            Audio_PlayActorSound2(&this->actor, NA_SE_EV_COW_CRY);
            Animation_Change(&this->skelAnime, sCowMooAnim, 1.0f, 0.0f,
                             Animation_GetLastFrame(sCowMooAnim), ANIMMODE_ONCE, 1.0f);
        } else {
            Animation_Change(&this->skelAnime, sCowChewAnim, 1.0f, 0.0f,
                             Animation_GetLastFrame(sCowChewAnim), ANIMMODE_LOOP, 1.0f);
        }
    }

    this->actionFunc(this, play);

    if ((this->actor.xzDistToPlayer < 150.0f) &&
        (ABS(Math_Vec3f_Yaw(&thisx->world.pos, &player->actor.world.pos)) < 0xC000)) {
        targetX = Math_Vec3f_Pitch(&thisx->focus.pos, &player->actor.focus.pos);
        targetY = Math_Vec3f_Yaw(&thisx->focus.pos, &player->actor.focus.pos) - this->actor.shape.rot.y;
        targetX = CLAMP(targetX, -0x1000, 0x1000);
        targetY = CLAMP(targetY, -0x2500, 0x2500);
    } else {
        targetX = targetY = 0;
    }

    Math_SmoothStepToS(&this->headTilt.x, targetX, 10, 0xC8, 0xA);
    Math_SmoothStepToS(&this->headTilt.y, targetY, 10, 0xC8, 0xA);
}

static void NvMmCow_UpdateTail(Actor* thisx, PlayState* play) {
    NvMmCow* this = (NvMmCow*)thisx;

    if (SkelAnime_Update(&this->skelAnime)) {
        if (this->skelAnime.animation == sCowTailIdleAnim) {
            Animation_Change(&this->skelAnime, sCowTailSwishAnim, 1.0f, 0.0f,
                             Animation_GetLastFrame(sCowTailSwishAnim), ANIMMODE_ONCE, 1.0f);
        } else {
            Animation_Change(&this->skelAnime, sCowTailIdleAnim, 1.0f, 0.0f,
                             Animation_GetLastFrame(sCowTailIdleAnim), ANIMMODE_LOOP, 1.0f);
        }
    }
    this->actionFunc(this, play);
}

static s32 NvMmCow_OverrideLimbDraw(PlayState* play, s32 limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot,
                                    void* thisx) {
    NvMmCow* this = (NvMmCow*)thisx;

    if (limbIndex == COW_LIMB_HEAD) {
        rot->y += this->headTilt.y;
        rot->x += this->headTilt.x;
    }
    if (limbIndex == COW_LIMB_NOSE_RING) {
        *dList = NULL;
    }
    return false;
}

static void NvMmCow_PostLimbDraw(PlayState* play, s32 limbIndex, Gfx** dList, Vec3s* rot, void* thisx) {
    NvMmCow* this = (NvMmCow*)thisx;

    if (limbIndex == COW_LIMB_HEAD) {
        Matrix_MultVec3f(&sFocusOffset, &this->actor.focus.pos);
    }
}

void NvMmCow_Draw(Actor* thisx, PlayState* play) {
    NvMmCow* this = (NvMmCow*)thisx;

    Gfx_SetupDL_37Opa(play->state.gfxCtx);
    SkelAnime_DrawFlexOpa(play, this->skelAnime.skeleton, this->skelAnime.jointTable, this->skelAnime.dListCount,
                          NvMmCow_OverrideLimbDraw, NvMmCow_PostLimbDraw, &this->actor);
}

static void NvMmCow_DrawTail(Actor* thisx, PlayState* play) {
    NvMmCow* this = (NvMmCow*)thisx;

    Gfx_SetupDL_37Opa(play->state.gfxCtx);
    SkelAnime_DrawFlexOpa(play, this->skelAnime.skeleton, this->skelAnime.jointTable, this->skelAnime.dListCount,
                          NULL, NULL, &this->actor);
}
