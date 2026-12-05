/*
 * Nightmareverse: MM's signposts kept in gameplay_keep (En_A_Obj, MM id 0x026), ported closely (mm/README.md
 * "The field's other actors"): the oblong signpost or the arrow one (MM's own models), read from in front
 * (the arrow one also from behind); its text is MM's (0x300 + params >> 8). OoT's own En_A_Obj has the same
 * params but OoT's models and texts, so MM's are brought over as their own actor.
 */
#include "global.h"
#include <stdio.h>
#include <stdlib.h>

#define NV_MM_TEXT(id) (0xB000 + (id))
#define KEEP(name) ((Gfx*)("__OTR__mm/objects/gameplay_keep/" name))

#define AOBJ_GET_TEXTID(thisx) ((((thisx)->params >> 8) & 0xFF) | 0x300)
#define AOBJ_GET_TYPE(thisx) (((thisx)->params & 0xFF) - 9)
enum { AOBJ_SIGNPOST_OBLONG, AOBJ_SIGNPOST_ARROW };

struct NvMmAObj;
typedef void (*NvMmAObjActionFunc)(struct NvMmAObj*, PlayState*);

typedef struct NvMmAObj {
    Actor actor;
    NvMmAObjActionFunc actionFunc;
    ColliderCylinder collision;
} NvMmAObj;

const size_t gNvMmAObjSize = sizeof(NvMmAObj);

static void NvMmAObj_Idle(NvMmAObj* this, PlayState* play);
static void NvMmAObj_Talk(NvMmAObj* this, PlayState* play);

static ColliderCylinderInit sCylinderInit = {
    {
        COLTYPE_NONE,
        AT_NONE,
        AC_NONE,
        OC1_ON | OC1_TYPE_ALL,
        OC2_TYPE_2,
        COLSHAPE_CYLINDER,
    },
    {
        ELEMTYPE_UNK0,
        { 0x00000000, 0x00, 0x00 },
        { 0xF7CFFFFF, 0x00, 0x00 },
        TOUCH_NONE,
        BUMP_NONE,
        OCELEM_ON,
    },
    { 25, 60, 0, { 0, 0, 0 } },
};

void NvMmAObj_Init(Actor* thisx, PlayState* play) {
    NvMmAObj* this = (NvMmAObj*)thisx;

    this->actor.textId = NV_MM_TEXT(AOBJ_GET_TEXTID(&this->actor));
    this->actor.params = AOBJ_GET_TYPE(&this->actor);
    if ((this->actor.params != AOBJ_SIGNPOST_OBLONG) && (this->actor.params != AOBJ_SIGNPOST_ARROW)) {
        Actor_Kill(&this->actor);
        return;
    }
    this->actor.targetMode = 0; // (MM's ATTENTION_RANGE_0)
    ActorShape_Init(&this->actor.shape, 0, ActorShadow_DrawCircle, 12);
    Collider_InitCylinder(play, &this->collision);
    Collider_SetCylinder(play, &this->collision, &this->actor, &sCylinderInit);
    Collider_UpdateCylinder(&this->actor, &this->collision);
    this->actor.colChkInfo.mass = MASS_IMMOVABLE;
    this->actionFunc = NvMmAObj_Idle;
}

void NvMmAObj_Destroy(Actor* thisx, PlayState* play) {
    NvMmAObj* this = (NvMmAObj*)thisx;

    Collider_DestroyCylinder(play, &this->collision);
}

static void NvMmAObj_Idle(NvMmAObj* this, PlayState* play) {
    s32 yawDiff;

    if (Actor_ProcessTalkRequest(&this->actor, play)) {
        this->actionFunc = NvMmAObj_Talk;
        if (getenv("NV_LOG") != NULL) {
            printf("NVMM signpost: read (text 0x%X)\n", this->actor.textId);
            fflush(stdout);
        }
    } else {
        yawDiff = ABS((s16)(this->actor.yawTowardsPlayer - this->actor.shape.rot.y));

        if ((yawDiff < 0x2800) || ((this->actor.params == AOBJ_SIGNPOST_ARROW) && (yawDiff > 0x5800))) {
            Actor_OfferTalkNearColChkInfoCylinder(&this->actor, play);
        }
    }
}

static void NvMmAObj_Talk(NvMmAObj* this, PlayState* play) {
    if (Actor_TextboxIsClosing(&this->actor, play)) {
        this->actionFunc = NvMmAObj_Idle;
    }
}

void NvMmAObj_Update(Actor* thisx, PlayState* play) {
    NvMmAObj* this = (NvMmAObj*)thisx;

    this->actionFunc(this, play);
    Actor_SetFocus(&this->actor, 45.0f);
    CollisionCheck_SetOC(play, &play->colChkCtx, &this->collision.base);
}

void NvMmAObj_Draw(Actor* thisx, PlayState* play) {
    static Gfx* sDLists[] = {
        KEEP("gSignRectangularDL"), // AOBJ_SIGNPOST_OBLONG
        KEEP("gSignDirectionalDL"), // AOBJ_SIGNPOST_ARROW
    };

    Gfx_DrawDListOpa(play, sDLists[thisx->params]);
}
