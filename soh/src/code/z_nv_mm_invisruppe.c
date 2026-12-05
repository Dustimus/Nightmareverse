/*
 * Nightmareverse: MM's invisible rupees (En_Invisible_Ruppe, MM id 0x2AF), ported closely (mm/README.md
 * "The field's hidden things"). Unseen; walked into, it's collected at once (a green, blue or red rupee
 * by params & 3) with the rupee chime, and its switch flag set so it stays taken.
 */
#include "global.h"
#include <stdio.h>
#include <stdlib.h>

#define INVISIBLERUPPE_GET_3(thisx) ((thisx)->params & 3)
#define INVISIBLERUPPE_GET_SWITCH_FLAG(thisx) (((thisx)->params & 0x1FC) >> 2)
#define INVISIBLERUPPE_SWITCH_FLAG_NONE 0x7F
#define MM_SWITCH_FLAG_NONE -1

struct NvMmInvisRuppe;
typedef void (*NvMmInvisRuppeActionFunc)(struct NvMmInvisRuppe*, PlayState*);

typedef struct NvMmInvisRuppe {
    Actor actor;
    ColliderCylinder collider;
    s16 switchFlag;
    NvMmInvisRuppeActionFunc actionFunc;
} NvMmInvisRuppe;

const size_t gNvMmInvisRuppeSize = sizeof(NvMmInvisRuppe);

static ColliderCylinderInit sCylinderInit = {
    {
        COLTYPE_NONE,
        AT_NONE,
        AC_NONE,
        OC1_ON | OC1_NO_PUSH | OC1_TYPE_PLAYER,
        OC2_TYPE_2,
        COLSHAPE_CYLINDER,
    },
    {
        ELEMTYPE_UNK4,
        { 0x00000000, 0x00, 0x00 },
        { 0x00000000, 0x00, 0x00 },
        TOUCH_NONE | TOUCH_SFX_NORMAL,
        BUMP_NONE,
        OCELEM_ON,
    },
    { 10, 30, 0, { 0, 0, 0 } },
};

static void NvMmInvisRuppe_Kill(NvMmInvisRuppe* this, PlayState* play) {
    Actor_Kill(&this->actor);
}

/** MM's func_80C2590C: walked into. */
static void NvMmInvisRuppe_Wait(NvMmInvisRuppe* this, PlayState* play) {
    static const s16 sDrops[3] = { ITEM00_RUPEE_GREEN, ITEM00_RUPEE_BLUE, ITEM00_RUPEE_RED };

    if (this->collider.base.ocFlags1 & OC1_HIT) {
        if (INVISIBLERUPPE_GET_3(&this->actor) < 3) {
            Sfx_PlaySfxCentered(NA_SE_SY_GET_RUPY);
            Item_DropCollectible(play, &this->actor.world.pos, 0x8000 | sDrops[INVISIBLERUPPE_GET_3(&this->actor)]);
        }
        if (this->switchFlag > MM_SWITCH_FLAG_NONE) {
            Flags_SetSwitch(play, this->switchFlag);
        }
        if (getenv("NV_LOG") != NULL) {
            printf("NVMM invisible rupee: found (type %d, flag %d)\n", INVISIBLERUPPE_GET_3(&this->actor),
                   this->switchFlag);
        }
        this->actionFunc = NvMmInvisRuppe_Kill;
    }
}

void NvMmInvisRuppe_Init(Actor* thisx, PlayState* play) {
    NvMmInvisRuppe* this = (NvMmInvisRuppe*)thisx;

    this->switchFlag = INVISIBLERUPPE_GET_SWITCH_FLAG(&this->actor);
    if (this->switchFlag == INVISIBLERUPPE_SWITCH_FLAG_NONE) {
        this->switchFlag = MM_SWITCH_FLAG_NONE;
    }
    if ((this->switchFlag > MM_SWITCH_FLAG_NONE) && Flags_GetSwitch(play, this->switchFlag)) {
        Actor_Kill(&this->actor);
        return;
    }

    Collider_InitCylinder(play, &this->collider);
    Collider_SetCylinder(play, &this->collider, &this->actor, &sCylinderInit);
    this->actionFunc = NvMmInvisRuppe_Wait;
}

void NvMmInvisRuppe_Destroy(Actor* thisx, PlayState* play) {
    NvMmInvisRuppe* this = (NvMmInvisRuppe*)thisx;

    Collider_DestroyCylinder(play, &this->collider);
}

void NvMmInvisRuppe_Update(Actor* thisx, PlayState* play) {
    NvMmInvisRuppe* this = (NvMmInvisRuppe*)thisx;

    this->actionFunc(this, play);
    if (this->actor.update == NULL) {
        return;
    }
    // MM's func_80C258A0
    Collider_UpdateCylinder(&this->actor, &this->collider);
    CollisionCheck_SetOC(play, &play->colChkCtx, &this->collider.base);
    Actor_UpdateBgCheckInfo(play, &this->actor, 32.0f, 30.0f, 0.0f, 4); // (MM: UPDBGCHECKINFO_FLAG_4, the floor)
}

void NvMmInvisRuppe_Draw(Actor* thisx, PlayState* play) {
}
