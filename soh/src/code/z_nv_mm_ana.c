/*
 * Nightmareverse: Majora's Mask's grotto holes, from MM's Door_Ana (zeldaret/mm, ovl_Door_Ana), ported
 * closely (mm/README.md "The grotto holes"). Its model is MM's own (gameplay_field_keep's hole).
 *
 * Open (type 0), or hidden until a bomb opens it (type 0x200; MM's 0x100, opened by the Song of Storms,
 * is OoT's leftover and never opens in MM either, as here); 0x300 leaves by the scene's exit list
 * (params & 0x1F). Standing on it, Link falls in: the way back is OoT's grotto return (the respawn
 * point, its height and the hole's facing; the item flags for the grotto's chest), and he goes to MM's
 * grotto (KAKUSIANA) start ((params >> 12) & 7) - 1, or rot.z + 1 when that's -1.
 *
 * Adapted from MM:
 * - MM's grotto entrances are ours (KAKUSIANA's arrive entrances, start by start: the table below is
 *   filled from ENTR_MM_KAKUSIANA_0 on, as mm_entrances.py lays them out);
 * - MM's RESPAWN_MODE_UNK_3 (its grottos' respawn) is OoT's RESPAWN_MODE_RETURN, MM's grotto start
 *   (PLAYER_PARAMS(0xFF, PLAYER_START_MODE_GROTTO)) OoT's 0x4FF, as OoT's own Door_Ana;
 * - MM's cutscene manager is ours (z_nv_mm_csmgr.c), its csId the room entry's.
 */
#include "global.h"
#include <stdio.h>
#include <stdlib.h>

#define DOORANA_TYPE_BITMASK 0x300
#define DOORANA_TYPE_VISIBLE 0x000
#define DOORANA_TYPE_HIDDEN_STORMS 0x100
#define DOORANA_TYPE_HIDDEN_BOMB 0x200
#define DOORANA_TYPE_VISIBLE_SCENE_EXIT 0x300
#define DOORANA_GET_TYPE(thisx) ((thisx)->params & DOORANA_TYPE_BITMASK)
#define DOORANA_GET_ENTRANCE(thisx) ((((thisx)->params >> 12) & 0x7) - 1)
#define DOORANA_GET_EX_ENTRANCE(thisx) ((thisx)->home.rot.z + 1)
#define DOORANA_GET_EXIT_INDEX(thisx) ((thisx)->params & 0x1F)
#define DOORANA_GET_ITEMFLAGS(thisx) ((thisx)->params & 0xFF)
#define DOORANA_SET_TYPE(thisx, t) ((thisx)->params = ((thisx)->params & ~DOORANA_TYPE_BITMASK) + (t))
#define CS_ID_NONE_MM (-1)

#define FIELD(name) ((Gfx*)("__OTR__mm/objects/gameplay_field_keep/" name))

struct NvMmAna;
typedef void (*NvMmAnaActionFunc)(struct NvMmAna*, PlayState*);

typedef struct NvMmAna {
    Actor actor;
    ColliderCylinder bombCollider;
    NvMmAnaActionFunc actionFunc;
    s16 csId;
} NvMmAna;

const size_t gNvMmAnaSize = sizeof(NvMmAna);

static void NvMmAna_WaitClosed(NvMmAna* this, PlayState* play);
static void NvMmAna_WaitOpen(NvMmAna* this, PlayState* play);
static void NvMmAna_GrabLink(NvMmAna* this, PlayState* play);

static ColliderCylinderInit sCylinderInit = {
    { COLTYPE_NONE, AT_NONE, AC_ON | AC_TYPE_PLAYER, OC1_NONE, OC2_NONE, COLSHAPE_CYLINDER },
    { ELEMTYPE_UNK2, { 0x00000000, 0x00, 0x00 }, { 0x00000008, 0x00, 0x00 }, TOUCH_NONE | TOUCH_SFX_NORMAL, BUMP_ON,
      OCELEM_NONE },
    { 50, 10, 0, { 0, 0, 0 } },
};

/** MM's sEntrances: [0] unused (MM's UNSET_0D), then its grottos' starts 0-13. */
static u16 NvMmAna_Entrance(s32 i) {
    return (i <= 0) ? ENTR_MM_KAKUSIANA_0 : (ENTR_MM_KAKUSIANA_0 + 4 * (i - 1));
}

static void NvMmAna_SetupAction(NvMmAna* this, NvMmAnaActionFunc actionFunc) {
    this->actionFunc = actionFunc;
}

void NvMmAna_Init(Actor* thisx, PlayState* play) {
    s32 NvMmCs_SpawningCsId(void);
    NvMmAna* this = (NvMmAna*)thisx;
    s32 grottoType = DOORANA_GET_TYPE(thisx);

    this->csId = NvMmCs_SpawningCsId();
    thisx->shape.rot.y = thisx->shape.rot.z = 0;
    if ((grottoType == DOORANA_TYPE_HIDDEN_STORMS) || (grottoType == DOORANA_TYPE_HIDDEN_BOMB)) {
        if (grottoType == DOORANA_TYPE_HIDDEN_BOMB) {
            Collider_InitCylinder(play, &this->bombCollider);
            Collider_SetCylinder(play, &this->bombCollider, thisx, &sCylinderInit);
        } else {
            thisx->flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED;
        }
        Actor_SetScale(thisx, 0);
        NvMmAna_SetupAction(this, NvMmAna_WaitClosed);
    } else {
        NvMmAna_SetupAction(this, NvMmAna_WaitOpen);
    }
    thisx->targetMode = 0;
}

void NvMmAna_Destroy(Actor* thisx, PlayState* play) {
    NvMmAna* this = (NvMmAna*)thisx;

    if (DOORANA_GET_TYPE(thisx) == DOORANA_TYPE_HIDDEN_BOMB) {
        Collider_DestroyCylinder(play, &this->bombCollider);
    }
}

static void NvMmAna_WaitClosed(NvMmAna* this, PlayState* play) {
    s32 grottoIsOpen = false;
    u32 grottoType = DOORANA_GET_TYPE(&this->actor);

    if (grottoType == DOORANA_TYPE_HIDDEN_STORMS) {
        // (MM's leftover from OoT: its cutscene flag 5 is never set by MM's Song of Storms; left so)
        if ((this->actor.xyzDistToPlayerSq < SQ(200.0f)) && Flags_GetEnv(play, 5)) {
            grottoIsOpen = true;
            this->actor.flags &= ~ACTOR_FLAG_UPDATE_CULLING_DISABLED;
        }
    } else if (this->bombCollider.base.acFlags & AC_HIT) {
        grottoIsOpen = true;
        Collider_DestroyCylinder(play, &this->bombCollider);
    } else {
        Collider_UpdateCylinder(&this->actor, &this->bombCollider);
        CollisionCheck_SetAC(play, &play->colChkCtx, &this->bombCollider.base);
    }

    if (grottoIsOpen) {
        DOORANA_SET_TYPE(&this->actor, DOORANA_TYPE_VISIBLE);
        NvMmAna_SetupAction(this, NvMmAna_WaitOpen);
        Sfx_PlaySfxCentered(NA_SE_SY_CORRECT_CHIME);
    }
    Actor_SetClosestSecretDistance(&this->actor, play);
}

static void NvMmAna_WaitOpen(NvMmAna* this, PlayState* play) {
    Player* player = GET_PLAYER(play);
    s32 grottoType = DOORANA_GET_TYPE(&this->actor);

    if (Math_StepToF(&this->actor.scale.x, 0.01f, 0.001f)) {
        if ((this->actor.targetMode != 0) && (play->transitionTrigger == TRANS_TRIGGER_OFF) &&
            (play->transitionMode == TRANS_MODE_OFF) && (player->stateFlags1 & PLAYER_STATE1_FLOOR_DISABLED) &&
            (player->av1.actionVar1 == 0)) {
            if (grottoType == DOORANA_TYPE_VISIBLE_SCENE_EXIT) {
                play->nextEntranceIndex = play->setupExitList[DOORANA_GET_EXIT_INDEX(&this->actor)];
            } else {
                s32 destinationIdx = DOORANA_GET_ENTRANCE(&this->actor);

                Play_SetupRespawnPoint(play, RESPAWN_MODE_RETURN, 0x4FF);
                gSaveContext.respawn[RESPAWN_MODE_RETURN].pos.y = this->actor.world.pos.y;
                gSaveContext.respawn[RESPAWN_MODE_RETURN].yaw = this->actor.home.rot.y;
                // the item and chest flag the grotto's chest is made from (MM's En_Torch)
                gSaveContext.respawn[RESPAWN_MODE_RETURN].data = DOORANA_GET_ITEMFLAGS(&this->actor);
                if (destinationIdx < 0) {
                    destinationIdx = DOORANA_GET_EX_ENTRANCE(&this->actor);
                }
                play->nextEntranceIndex = NvMmAna_Entrance(destinationIdx);
                if (getenv("NV_LOG") != NULL) {
                    printf("NVMM grotto: start %d (entrance 0x%X)\n", (int)destinationIdx,
                           (unsigned)play->nextEntranceIndex);
                    fflush(stdout);
                }
            }
            NvMmAna_SetupAction(this, NvMmAna_GrabLink);
        } else if (!Player_InCsMode(play) &&
                   !(player->stateFlags1 & (PLAYER_STATE1_IN_WATER | PLAYER_STATE1_ON_HORSE)) &&
                   (this->actor.xzDistToPlayer <= 20.0f) && (this->actor.yDistToPlayer >= -50.0f) &&
                   (this->actor.yDistToPlayer <= 15.0f)) {
            player->stateFlags1 |= PLAYER_STATE1_FLOOR_DISABLED;
            this->actor.targetMode = 1;
        } else {
            this->actor.targetMode = 0;
        }
    }
    Actor_SetScale(&this->actor, this->actor.scale.x);
}

static void NvMmAna_GrabLink(NvMmAna* this, PlayState* play) {
    s16 NvMmCsMgr_GetCurrentCsId(void);
    s16 NvMmCsMgr_IsNext(s16 csId);
    s16 NvMmCsMgr_StartWithPlayerCs(s16 csId, Actor* actor);
    void NvMmCsMgr_Queue(s16 csId);

    if (NvMmCsMgr_GetCurrentCsId() != this->csId) {
        if (NvMmCsMgr_IsNext(this->csId)) {
            NvMmCsMgr_StartWithPlayerCs(this->csId, &this->actor);
        } else {
            NvMmCsMgr_Queue(this->csId);
        }
    }
    if ((this->actor.yDistToPlayer <= 0.0f) && (this->actor.xzDistToPlayer > 20.0f)) {
        Player* player = GET_PLAYER(play);

        player->actor.world.pos.x = this->actor.world.pos.x + Math_SinS(this->actor.yawTowardsPlayer) * 20.0f;
        player->actor.world.pos.z = this->actor.world.pos.z + Math_CosS(this->actor.yawTowardsPlayer) * 20.0f;
    }
}

void NvMmAna_Update(Actor* thisx, PlayState* play) {
    NvMmAna* this = (NvMmAna*)thisx;

    this->actionFunc(this, play);
    thisx->shape.rot.y = Camera_GetCamDirYaw(GET_ACTIVE_CAM(play)) + 0x8000; // (MM: BINANG_ROT180)
}

void NvMmAna_Draw(Actor* thisx, PlayState* play) {
    OPEN_DISPS(play->state.gfxCtx);
    Gfx_SetupDL_25Xlu(play->state.gfxCtx);
    gSPMatrix(POLY_XLU_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    gSPDisplayList(POLY_XLU_DISP++, FIELD("gGrottoDL"));
    CLOSE_DISPS(play->state.gfxCtx);
}

/*
 * MM's En_Torch (ovl_En_Torch): a grotto's chest, made as the grotto starts from the hole Link fell
 * through (its item flags, kept in the respawn data above): a small chest, its contents MM's table by
 * bits 5-7, its chest flag the low five. MM's get-item ids; OoT's En_Box gives them as MM's in Termina
 * (z_nv_mm_getitem.c). MM's En_Box turns its shape half round from its rotation, OoT's doesn't: half
 * round here, as mm_actors.py does for placed chests.
 */
#define MM_GI_RUPEE_BLUE 0x02
#define MM_GI_RUPEE_RED 0x04
#define MM_GI_RUPEE_PURPLE 0x05
#define MM_GI_RUPEE_SILVER 0x06
#define MM_GI_BOMBCHUS_1 0x36
#define MM_GI_BOMBCHUS_5 0x3A
#define MM_GI_BOMBS_1 0x14

static u8 sChestContents[] = {
    MM_GI_RUPEE_BLUE, MM_GI_RUPEE_RED, MM_GI_RUPEE_PURPLE, MM_GI_RUPEE_SILVER,
    MM_GI_BOMBCHUS_1, MM_GI_BOMBCHUS_5, MM_GI_BOMBS_1,    MM_GI_BOMBS_1,
};

const size_t gNvMmTorchSize = sizeof(Actor);

void NvMmTorch_Init(Actor* thisx, PlayState* play) {
    s8 returnData = gSaveContext.respawn[RESPAWN_MODE_RETURN].data;
    s32 params = (5 << 12) | (sChestContents[(returnData >> 5) & 7] << 5) | (returnData & 0x1F); // (ENBOX_TYPE_SMALL)

    Actor* box = Actor_Spawn(&play->actorCtx, play, ACTOR_EN_BOX, thisx->world.pos.x, thisx->world.pos.y,
                             thisx->world.pos.z, 0, thisx->shape.rot.y + 0x8000, 0, params);

    if (getenv("NV_LOG") != NULL) {
        printf("NVMM grotto chest: params %04X%s\n", (unsigned)params, (box != NULL) ? "" : " (not spawned)");
        fflush(stdout);
    }
    Actor_Kill(thisx);
}

void NvMmTorch_Destroy(Actor* thisx, PlayState* play) {
}

void NvMmTorch_Update(Actor* thisx, PlayState* play) {
}
