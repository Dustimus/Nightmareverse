/*
 * Nightmareverse: MM's soft-soil prize (Obj_Swprize, MM id 0x2AE), ported closely (mm/README.md "The
 * field's scenery"). Once its switch flag is set (by its soft soil, z_nv_mm_bean.c), it plays its cutscene
 * and drops its prize, thrown out along the slope it stands on: a red rupee, a purple rupee, three blue
 * rupees or 30 arrows, by type.
 */
#include "global.h"
#include "z_nv_mm_csmgr.h"

#define OBJ_SWPRIZE_GET_SWITCH_FLAG(thisx) ((thisx)->params & 0x7F)
#define OBJ_SWPRIZE_GET_TYPE(thisx) (((thisx)->params >> 8) & 3)

struct NvMmSwprize;
typedef void (*NvMmSwprizeActionFunc)(struct NvMmSwprize*, PlayState*);

typedef struct NvMmSwprize {
    Actor actor;
    NvMmSwprizeActionFunc actionFunc;
    s16 timer;
    s16 csId; // (MM's actor->csId)
} NvMmSwprize;

const size_t gNvMmSwprizeSize = sizeof(NvMmSwprize);

static void NvMmSwprize_DoNothing(NvMmSwprize* this, PlayState* play);
static void func_80C25654(NvMmSwprize* this, PlayState* play);
static void func_80C256AC(NvMmSwprize* this, PlayState* play);
static void func_80C2572C(NvMmSwprize* this, PlayState* play);

// MM's D_80C257F0 (MM's ITEM00_RUPEE_RED, _RUPEE_PURPLE, _RUPEE_BLUE, _ARROWS_30) as OoT's
static s16 D_80C257F0[] = { ITEM00_RUPEE_RED, ITEM00_RUPEE_PURPLE, ITEM00_RUPEE_BLUE, ITEM00_ARROWS_LARGE };

static s16 D_80C257F8[] = { -0x888, 0, 0x888 };

/** MM's func_80C25360: the way up from where it stands. */
static void func_80C25360(NvMmSwprize* this, Vec3f* vec) {
    static Vec3f sUp = { 0.0f, 1.0f, 0.0f };

    Matrix_Push();
    Matrix_RotateY(BINANG_TO_RAD(this->actor.shape.rot.y), MTXMODE_NEW);
    Matrix_RotateX(BINANG_TO_RAD(this->actor.shape.rot.x), MTXMODE_APPLY);
    Matrix_RotateZ(BINANG_TO_RAD(this->actor.shape.rot.z), MTXMODE_APPLY);
    Matrix_MultVec3f(&sUp, vec); // (MM's Matrix_MultVecY)
    Matrix_Pop();
}

/** MM's func_80C253D0: the prize. */
static void func_80C253D0(NvMmSwprize* this, PlayState* play) {
    Actor* thisx = &this->actor;
    s32 i;
    Actor* collectible;
    Vec3f sp78;
    s32 type = OBJ_SWPRIZE_GET_TYPE(thisx);
    s32 temp_s0 = D_80C257F0[type];
    s16 yaw;

    func_80C25360(this, &sp78);
    yaw = RADF_TO_BINANG(Math_FAtan2F(sp78.x, sp78.z)); // (MM's Math_Atan2S_XY(z, x): the slope's way down)

    if (type == 2) {
        for (i = 0; i < 3; i++) {
            collectible = (Actor*)Item_DropCollectible(play, &thisx->world.pos, temp_s0);
            if (collectible != NULL) {
                if (sp78.y < 0.98f) {
                    collectible->velocity.y = (sp78.y + 1.0f) * 4.0f;
                    collectible->speedXZ = (2.0f * (1.0f - fabsf(sp78.y))) + 2.0f;
                    collectible->world.rot.y = yaw + D_80C257F8[i];
                } else {
                    collectible->world.rot.y = i * (0x10000 / 3);
                }
            }
        }
    } else {
        collectible = (Actor*)Item_DropCollectible(play, &thisx->world.pos, temp_s0);
        if ((collectible != NULL) && (sp78.y < 0.98f)) {
            collectible->velocity.y = (sp78.y + 1.0f) * 4.0f;
            collectible->speedXZ = (2.0f * (1.0f - fabsf(sp78.y))) + 2.0f;
            collectible->world.rot.y = yaw;
        }
    }
    printf("NVMM soft soil prize: dropped (type %d)\n", type);
}

void NvMmSwprize_Init(Actor* thisx, PlayState* play) {
    NvMmSwprize* this = (NvMmSwprize*)thisx;

    this->csId = NvMmCs_SpawningCsId();
    if (Flags_GetSwitch(play, OBJ_SWPRIZE_GET_SWITCH_FLAG(&this->actor))) {
        this->actionFunc = NvMmSwprize_DoNothing;
    } else {
        this->actionFunc = func_80C25654;
    }
}

void NvMmSwprize_Destroy(Actor* thisx, PlayState* play) {
}

static void func_80C25654(NvMmSwprize* this, PlayState* play) {
    if (Flags_GetSwitch(play, OBJ_SWPRIZE_GET_SWITCH_FLAG(&this->actor))) {
        this->actionFunc = func_80C256AC;
    }
}

static void func_80C256AC(NvMmSwprize* this, PlayState* play) {
    if (NvMmCsMgr_IsNext(this->csId)) {
        NvMmCsMgr_StartWithPlayerCs(this->csId, &this->actor);
        func_80C253D0(this, play);
        this->timer = 40;
        this->actionFunc = func_80C2572C;
    } else {
        NvMmCsMgr_Queue(this->csId);
    }
}

static void func_80C2572C(NvMmSwprize* this, PlayState* play) {
    if (this->timer > 0) {
        this->timer--;
        if (this->timer == 0) {
            NvMmCsMgr_Stop(this->csId);
            this->actionFunc = NvMmSwprize_DoNothing;
        }
    }
}

static void NvMmSwprize_DoNothing(NvMmSwprize* this, PlayState* play) {
}

void NvMmSwprize_Update(Actor* thisx, PlayState* play) {
    NvMmSwprize* this = (NvMmSwprize*)thisx;

    this->actionFunc(this, play);
}

void NvMmSwprize_Draw(Actor* thisx, PlayState* play) {
}
