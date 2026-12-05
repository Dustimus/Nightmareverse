/*
 * Nightmareverse: MM's Guay that circles Clock Town (En_Ruppecrow, MM id 0x266), ported closely
 * (mm/README.md "The field's other actors"). It flies round its path over the field, crying; played the Sonata of Awakening, the Goron Lullaby or the New Wave Bossa Nova within 1000
 * units (by Link's form: MM's check), it plays its cutscene and drops 20 rupees along its way (green,
 * a red last; blue every fifth when Link's a Goron or on horseback, and it then flies faster), then flies
 * off. Shot or cut down, it falls (frozen, burnt or lit by MM's arrows) and is gone in a puff.
 * MM's songs aren't on the ocarina yet (BACKLOG.md), so for now it only circles and can be shot.
 */
#include "global.h"
#include <stdio.h>
#include <stdlib.h>
#include "nv_mm_sfx.h"
#include "nv_mm_enemy.h"
#include "z_nv_mm_csmgr.h"

#define CROW(name) ("__OTR__mm/objects/object_crow/" name)
#define ANIM(name) ((AnimationHeader*)CROW(name))

#define ENRUPPECROW_GET_PATH_INDEX(thisx) (((thisx)->params & 0xFC00) >> 0xA)
#define ENRUPPECROW_PATH_INDEX_NONE 0x3F
#define ENRUPPECROW_RUPEE_COUNT 20
#define OBJECT_CROW_LIMB_MAX 9

typedef enum {
    ENRUPPECROW_EFFECT_NONE = 0,
    ENRUPPECROW_EFFECT_ICE = 10,
    ENRUPPECROW_EFFECT_LIGHT = 20
} NvMmRuppecrowEffect;

#define ENRUPPECROW_BODYPART_MAX 4

struct NvMmRuppecrow;
typedef void (*NvMmRuppecrowActionFunc)(struct NvMmRuppecrow*, PlayState*);

typedef struct NvMmRuppecrow {
    Actor actor;
    EnItem00* rupees[ENRUPPECROW_RUPEE_COUNT];
    SkelAnime skelAnime;
    NvMmRuppecrowActionFunc actionFunc;
    Vec3s jointTable[OBJECT_CROW_LIMB_MAX];
    Vec3s morphTable[OBJECT_CROW_LIMB_MAX];
    Path* path;
    s32 currentPoint;
    ColliderJntSph collider;
    ColliderJntSphElement colliderElements[1];
    u16 isGoingCounterClockwise;
    f32 speedModifier;
    s16 rupeeIndex;
    s16 yOffset;
    u8 currentEffect;
    f32 unk_2C8; // set but not used
    f32 unk_2CC; // set but not used
    f32 iceSfxTimer;
    Vec3f bodyPartsPos[ENRUPPECROW_BODYPART_MAX];
    s16 csId; // (MM's actor->csId)
} NvMmRuppecrow;

const size_t gNvMmRuppecrowSize = sizeof(NvMmRuppecrow);

s32 NvMmGoron_Curled(Player* player);
s32 NvMmForm_Get(void);

static void NvMmRuppecrow_FallToDespawn(NvMmRuppecrow* this, PlayState* play);
static void NvMmRuppecrow_HandleSongCutscene(NvMmRuppecrow* this, PlayState* play);
static void NvMmRuppecrow_FlyWhileDroppingRupees(NvMmRuppecrow* this, PlayState* play);
static void NvMmRuppecrow_FlyToDespawn(NvMmRuppecrow* this, PlayState* play);

// MM's forms (NvMmForm_Get)
enum { FORM_FD, FORM_GORON, FORM_ZORA, FORM_DEKU, FORM_HUMAN };

static ColliderJntSphElementInit sJntSphElementsInit[1] = {
    {
        {
            ELEMTYPE_UNK0,
            { 0xF7CFFFFF, 0x00, 0x00 },
            { 0xFFCFFFFF, 0x00, 0x00 }, // (MM's 0xF7CFFFFF: every OoT weapon, read as MM's below)
            TOUCH_NONE | TOUCH_SFX_NORMAL,
            BUMP_ON,
            OCELEM_ON,
        },
        { 1, { { 0, 0, 0 }, 20 }, 100 },
    },
};

static ColliderJntSphInit sJntSphInit = {
    {
        COLTYPE_HIT3,
        AT_NONE,
        AC_ON | AC_TYPE_PLAYER,
        OC1_ON | OC1_TYPE_ALL,
        OC2_TYPE_1,
        COLSHAPE_JNTSPH,
    },
    ARRAY_COUNT(sJntSphElementsInit),
    sJntSphElementsInit,
};

static CollisionCheckInfoInit sColChkInfoInit = { 1, 15, 30, 30 };

static u8 sDamageTable[32] = {
    /* Deku Nut       */ NV_MM_DMG_ENTRY(0, 0x1),
    /* Deku Stick     */ NV_MM_DMG_ENTRY(1, 0x0),
    /* Horse trample  */ NV_MM_DMG_ENTRY(1, 0x0),
    /* Explosives     */ NV_MM_DMG_ENTRY(1, 0x0),
    /* Zora boomerang */ NV_MM_DMG_ENTRY(1, 0x0),
    /* Normal arrow   */ NV_MM_DMG_ENTRY(1, 0x0),
    /* UNK_DMG_0x06   */ NV_MM_DMG_ENTRY(0, 0x0),
    /* Hookshot       */ NV_MM_DMG_ENTRY(1, 0x0),
    /* Goron punch    */ NV_MM_DMG_ENTRY(1, 0x0),
    /* Sword          */ NV_MM_DMG_ENTRY(1, 0x0),
    /* Goron pound    */ NV_MM_DMG_ENTRY(1, 0x0),
    /* Fire arrow     */ NV_MM_DMG_ENTRY(2, 0x2),
    /* Ice arrow      */ NV_MM_DMG_ENTRY(2, 0x3),
    /* Light arrow    */ NV_MM_DMG_ENTRY(2, 0x4),
    /* Goron spikes   */ NV_MM_DMG_ENTRY(1, 0x0),
    /* Deku spin      */ NV_MM_DMG_ENTRY(1, 0x0),
    /* Deku bubble    */ NV_MM_DMG_ENTRY(1, 0x0),
    /* Deku launch    */ NV_MM_DMG_ENTRY(2, 0x0),
    /* UNK_DMG_0x12   */ NV_MM_DMG_ENTRY(0, 0x1),
    /* Zora barrier   */ NV_MM_DMG_ENTRY(0, 0x0),
    /* Normal shield  */ NV_MM_DMG_ENTRY(0, 0x0),
    /* Light ray      */ NV_MM_DMG_ENTRY(0, 0x0),
    /* Thrown object  */ NV_MM_DMG_ENTRY(1, 0x0),
    /* Zora punch     */ NV_MM_DMG_ENTRY(1, 0x0),
    /* Spin attack    */ NV_MM_DMG_ENTRY(1, 0x0),
    /* Sword beam     */ NV_MM_DMG_ENTRY(0, 0x0),
    /* Normal Roll    */ NV_MM_DMG_ENTRY(0, 0x0),
    /* UNK_DMG_0x1B   */ NV_MM_DMG_ENTRY(0, 0x0),
    /* UNK_DMG_0x1C   */ NV_MM_DMG_ENTRY(0, 0x0),
    /* Unblockable    */ NV_MM_DMG_ENTRY(0, 0x0),
    /* UNK_DMG_0x1E   */ NV_MM_DMG_ENTRY(0, 0x0),
    /* Powder Keg     */ NV_MM_DMG_ENTRY(1, 0x0),
};

static void NvMmRuppecrow_UpdateCollision(NvMmRuppecrow* this, PlayState* play) {
    this->collider.elements[0].dim.worldSphere.center.x = this->actor.world.pos.x;
    this->collider.elements[0].dim.worldSphere.center.y =
        sJntSphInit.elements[0].dim.modelSphere.center.y + this->actor.world.pos.y;
    this->collider.elements[0].dim.worldSphere.center.z = this->actor.world.pos.z;

    CollisionCheck_SetAC(play, &play->colChkCtx, &this->collider.base);
    Actor_UpdateBgCheckInfo(play, &this->actor, 12.0f, 25.0f, 50.0f, 1 | 2 | 4); // (MM's UPDBGCHECKINFO_FLAG_1|2|4)
}

/** MM's EnRuppecrow_HasReachedPointClockwise / CounterClockwise (the way past it, by its neighbours). */
static s32 NvMmRuppecrow_HasReachedPoint(NvMmRuppecrow* this, Path* path, s32 index, s32 counterClockwise) {
    Vec3s* points = SEGMENTED_TO_VIRTUAL(path->points);
    s32 count = path->count;
    f32 diffX;
    f32 diffZ;
    f32 px;
    f32 pz;
    f32 d;
    Vec3f point;

    Math_Vec3s_ToVec3f(&point, &points[index]);

    if (index == 0) {
        diffX = points[1].x - points[0].x;
        diffZ = points[1].z - points[0].z;
    } else if (index == (count - 1)) {
        diffX = points[count - 1].x - points[count - 2].x;
        diffZ = points[count - 1].z - points[count - 2].z;
    } else {
        diffX = points[index + 1].x - points[index - 1].x;
        diffZ = points[index + 1].z - points[index - 1].z;
    }
    if (counterClockwise) {
        diffX = -diffX;
        diffZ = -diffZ;
    }

    Math3D_RotateXZPlane(&point, RADF_TO_BINANG(Math_FAtan2F(diffX, diffZ)), &px, &pz, &d);

    return ((px * this->actor.world.pos.x) + (pz * this->actor.world.pos.z) + d) > 0.0f;
}

static void NvMmRuppecrow_GetPointDirection(Path* path, s32 pointIndex, PosRot* world, Vec3s* direction) {
    Vec3s* points = SEGMENTED_TO_VIRTUAL(path->points);
    Vec3f point;

    points = &points[pointIndex];
    point.x = points->x;
    point.y = points->y;
    point.z = points->z;

    direction->y = Math_Vec3f_Yaw(&world->pos, &point);
    direction->x = Math_Vec3f_Pitch(&world->pos, &point);
}

static void NvMmRuppecrow_ShatterIce(NvMmRuppecrow* this, PlayState* play) {
    if (this->currentEffect == ENRUPPECROW_EFFECT_ICE) {
        this->currentEffect = ENRUPPECROW_EFFECT_NONE;
        this->unk_2C8 = 0.0f;
        NvMmEnemy_SpawnIceEffects(play, &this->actor, this->bodyPartsPos, ENRUPPECROW_BODYPART_MAX, 2, 0.2f, 0.2f);
    }
}

/** Link on horseback (OoT's Epona) or a Goron: blue rupees, and the Guay flies faster. */
static s32 NvMmRuppecrow_CanSpawnBlueRupees(PlayState* play) {
    Player* player = GET_PLAYER(play);

    switch (NvMmForm_Get()) {
        case FORM_GORON:
            return true;
        case FORM_HUMAN:
            return (player->stateFlags1 & PLAYER_STATE1_ON_HORSE) ? true : false;
        default:
            return false;
    }
}

/** Whether `rupee` is still one of the scene's actors (MM reads its own pointers even once a rupee's
 * been taken and its memory freed: here they're checked first). */
static s32 NvMmRuppecrow_RupeeAlive(PlayState* play, EnItem00* rupee) {
    Actor* actor;

    for (actor = play->actorCtx.actorLists[ACTORCAT_MISC].head; actor != NULL; actor = actor->next) {
        if (actor == &rupee->actor) {
            return true;
        }
    }
    return false;
}

static void NvMmRuppecrow_UpdateRupees(NvMmRuppecrow* this, PlayState* play) {
    s16 rupeeIndex;
    EnItem00* rupee;

    for (rupeeIndex = 0; rupeeIndex < ENRUPPECROW_RUPEE_COUNT; rupeeIndex++) {
        rupee = this->rupees[rupeeIndex];
        if (rupee == NULL) {
            continue;
        }
        if (!NvMmRuppecrow_RupeeAlive(play, rupee)) {
            this->rupees[rupeeIndex] = NULL;
        } else if (rupee->unk_15A == 0) { // (MM's unk152: its despawn timer)
            Actor_Kill(&rupee->actor);
            this->rupees[rupeeIndex] = NULL;
        }
    }
}

static void NvMmRuppecrow_SpawnRupee(NvMmRuppecrow* this, PlayState* play) {
    Player* player = GET_PLAYER(play);
    f32 xOffset;
    EnItem00* rupee;
    s16 rupeeIndex = this->rupeeIndex;
    s16 type;

    if (!NvMmGoron_Curled(player)) { // (MM's PLAYER_STATE3_1000)
        xOffset = (this->rupeeIndex & 1) ? 10.0f : -10.0f;
    } else {
        xOffset = 0.0f;
    }

    if (this->rupeeIndex == 19) {
        type = ITEM00_RUPEE_RED;
    } else if (NvMmRuppecrow_CanSpawnBlueRupees(play) && ((this->rupeeIndex % 5) == 4)) {
        type = ITEM00_RUPEE_BLUE;
    } else {
        type = ITEM00_RUPEE_GREEN;
    }

    rupee = (EnItem00*)Actor_Spawn(&play->actorCtx, play, ACTOR_EN_ITEM00, this->actor.world.pos.x + xOffset,
                                   this->actor.world.pos.y, this->actor.world.pos.z, 0, 0, 0, type);
    this->rupees[rupeeIndex] = rupee;
    Audio_PlayActorSound2(&this->actor, NV_MM_SE_EV_RUPY_FALL);
    if (rupee != NULL) {
        rupee->actor.gravity = -5.0f;
        rupee->actor.velocity.y = 0.0f;
        rupee->unk_15A = 60;
        rupee->actor.flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED;
    }
    if (getenv("NV_LOG") != NULL) {
        printf("NVMM guay ring: rupee %d (%d)\n", this->rupeeIndex, type);
        fflush(stdout);
    }

    this->rupeeIndex++;
}

static void NvMmRuppecrow_UpdatePosition(NvMmRuppecrow* this, PlayState* play) {
    Vec3s nextPointDirection;
    s32 passed;

    NvMmRuppecrow_GetPointDirection(this->path, this->currentPoint, &this->actor.world, &nextPointDirection);
    if (this->actor.bgCheckFlags & 8) { // (BGCHECKFLAG_WALL)
        nextPointDirection.y = this->actor.wallYaw;
    }

    Math_SmoothStepToS(&this->actor.world.rot.y, nextPointDirection.y, 0x4, 0x3E8, 0x1);
    this->actor.shape.rot.y = this->actor.world.rot.y;
    Math_SmoothStepToS(&this->actor.world.rot.x, -nextPointDirection.x, 0x4, 0x3E8, 0x1);

    passed = NvMmRuppecrow_HasReachedPoint(this, this->path, this->currentPoint, this->isGoingCounterClockwise & 1);
    if (!passed) {
        return;
    }
    if (this->isGoingCounterClockwise & 1) {
        if (this->currentPoint <= 0) {
            this->currentPoint = this->path->count - 1;
        } else {
            this->currentPoint--;
        }
    } else if (this->currentPoint >= this->path->count - 1) {
        this->currentPoint = 0;
    } else {
        this->currentPoint++;
    }

    if ((this->actionFunc == NvMmRuppecrow_FlyWhileDroppingRupees) &&
        (!NvMmRuppecrow_CanSpawnBlueRupees(play) || (this->currentPoint % -2) == 0)) {
        NvMmRuppecrow_SpawnRupee(this, play);
    }
}

/** MM's EnRuppecrow_CheckPlayedMatchingSong: the Sonata (Deku), the Goron Lullaby (Goron), the New Wave
 * Bossa Nova (Zora), any of them (human). MM's songs aren't on the ocarina yet, so never (BACKLOG.md). */
static s32 NvMmRuppecrow_CheckPlayedMatchingSong(PlayState* play) {
    return false;
}

static void NvMmRuppecrow_UpdateSpeed(NvMmRuppecrow* this, PlayState* play) {
    Player* player = GET_PLAYER(play);

    switch (NvMmForm_Get()) {
        case FORM_GORON:
            this->speedModifier = NvMmGoron_Curled(player) ? 19.0f : 7.0f;
            break;
        case FORM_HUMAN:
            this->speedModifier = (player->stateFlags1 & PLAYER_STATE1_ON_HORSE) ? 16.0f : 7.0f;
            break;
        case FORM_DEKU:
        case FORM_ZORA:
            this->speedModifier = 7.0f;
            break;
        default:
            break;
    }

    this->skelAnime.playSpeed = this->speedModifier / 6.0f;
    if (this->actor.xzDistToPlayer > 800.0f) {
        this->speedModifier *= 0.5f;
    } else if (this->actor.xzDistToPlayer > 500.0f) {
        this->speedModifier *= 0.8f;
    } else if (this->actor.xzDistToPlayer < 150.0f) {
        this->speedModifier *= 1.2f;
    }
}

static void NvMmRuppecrow_HandleDeath(NvMmRuppecrow* this) {
    f32 scale;

    this->actor.speedXZ *= Math_CosS(this->actor.world.rot.x);
    this->actor.velocity.y = 0.0f;
    Animation_Change(&this->skelAnime, ANIM("gGuayFlyAnim"), 0.4f, 0.0f, 0.0f, ANIMMODE_LOOP_INTERP, -3.0f);

    this->actor.shape.yOffset = 0.0f;
    this->actor.targetArrowOffset = 0.0f;
    this->actor.bgCheckFlags &= ~1; // (BGCHECKFLAG_GROUND)

    scale = this->actor.scale.x * 100.0f;
    this->actor.world.pos.y += 20.0f * scale;

    Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_KAICHO_DEAD);

    this->unk_2CC = 0.5f;
    if (this->actor.colChkInfo.damageEffect == 0x3) {
        this->currentEffect = ENRUPPECROW_EFFECT_ICE;
        this->unk_2C8 = 1.0f;
        this->iceSfxTimer = 0.75f;
    } else if (this->actor.colChkInfo.damageEffect == 0x4) {
        this->currentEffect = ENRUPPECROW_EFFECT_LIGHT;
        this->unk_2C8 = 5.0f;
    } else if (this->actor.colChkInfo.damageEffect == 0x2) {
        this->currentEffect = ENRUPPECROW_EFFECT_NONE;
        this->unk_2C8 = 5.0f;
    }

    Actor_SetColorFilter(&this->actor, 0x4000, 255, 0, 40); // (MM's COLORFILTER_COLORFLAG_RED, _BUFFLAG_OPA)
    if (this->actor.flags & ACTOR_FLAG_ATTACHED_TO_ARROW) {
        this->actor.speedXZ = 0.0f;
    }

    this->collider.base.acFlags &= ~AC_ON;
    this->actor.flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED;
    this->actionFunc = NvMmRuppecrow_FallToDespawn;
}

static void NvMmRuppecrow_UpdateDamage(NvMmRuppecrow* this, PlayState* play) {
    if (this->collider.base.acFlags & AC_HIT) {
        this->collider.base.acFlags &= ~AC_HIT;
        if (!NvMmEnemy_TakeDamage(&this->actor, &this->collider.elements[0].info, sDamageTable)) {
            return;
        }
        NvMmEnemy_SetDropFlag(&this->actor, &this->collider.elements[0].info);

        if (this->actor.colChkInfo.damageEffect != 0x1) {
            this->actor.colChkInfo.health = 0;
            this->actor.flags &= ~ACTOR_FLAG_ATTENTION_ENABLED;
            Enemy_StartFinishingBlow(play, &this->actor);
            NvMmRuppecrow_HandleDeath(this);
            if (getenv("NV_LOG") != NULL) {
                printf("NVMM guay ring: shot down (effect %d)\n", this->actor.colChkInfo.damageEffect);
                fflush(stdout);
            }
        }
    }
}

static void NvMmRuppecrow_HandleSong(NvMmRuppecrow* this, PlayState* play) {
    Player* player = GET_PLAYER(play);

    NvMmRuppecrow_UpdatePosition(this, play);
    if ((this->actor.xzDistToPlayer < 1000.0f) && NvMmRuppecrow_CheckPlayedMatchingSong(play)) {
        // If Link is in front, the guay turns around and goes the other way
        if (Actor_IsFacingPlayer(&this->actor, 0x4000)) {
            this->isGoingCounterClockwise |= 1;
            if (this->currentPoint > 0) {
                this->currentPoint--;
            } else {
                this->currentPoint = this->path->count - 1;
            }
        }

        NvMmCsMgr_Queue(this->csId);
        this->actionFunc = NvMmRuppecrow_HandleSongCutscene;
    }

    if (player->stateFlags2 & PLAYER_STATE2_OCARINA_PLAYING) {
        Math_ApproachF(&this->actor.speedXZ, 0.0f, 0.1f, 1.0f);
    } else {
        Math_ApproachF(&this->actor.speedXZ, 6.0f, 0.1f, 0.1f);
    }

    Actor_MoveXYZ(&this->actor);
    this->yOffset += 0x1000;
    this->actor.shape.yOffset = Math_SinS(this->yOffset) * 500.0f;

    if ((play->state.frames % 43) == 0) {
        Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_KAICHO_CRY);
    }
}

static void NvMmRuppecrow_HandleSongCutscene(NvMmRuppecrow* this, PlayState* play) {
    NvMmRuppecrow_UpdatePosition(this, play);

    if ((this->csId == -1) || NvMmCsMgr_IsNext(this->csId)) {
        if (this->csId != -1) {
            NvMmCsMgr_Start(this->csId, &this->actor);
        }
        NvMmRuppecrow_UpdateSpeed(this, play);
        this->actionFunc = NvMmRuppecrow_FlyWhileDroppingRupees;
    } else {
        NvMmCsMgr_Queue(this->csId);
    }

    Actor_MoveXYZ(&this->actor);
}

static void NvMmRuppecrow_FlyWhileDroppingRupees(NvMmRuppecrow* this, PlayState* play) {
    NvMmRuppecrow_UpdatePosition(this, play);

    if (this->rupeeIndex >= ENRUPPECROW_RUPEE_COUNT) {
        // Finished spawning rupees; fly up and then despawn
        this->speedModifier = 6.0f;

        //! @bug (MM's): the "Termina Field Guay Glitch", the guay no longer falls if killed after this
        this->actor.gravity = 0.0f;

        Math_ApproachF(&this->actor.speedXZ, 6.0f, 0.2f, 0.5f);
        Math_ApproachF(&this->actor.velocity.y, 3.0f, 0.2f, 0.5f);

        this->actionFunc = NvMmRuppecrow_FlyToDespawn;
        this->skelAnime.playSpeed = 1.0f;
        Actor_MoveXZGravity(&this->actor);
    } else {
        if (NvMmCsMgr_GetCurrentCsId() != this->csId) {
            NvMmRuppecrow_UpdateSpeed(this, play);
            Math_ApproachF(&this->actor.speedXZ, this->speedModifier, 0.2f, 0.5f);
        }

        Actor_MoveXYZ(&this->actor);
        this->yOffset += 0x1000;
        this->actor.shape.yOffset = Math_SinS(this->yOffset) * 500.0f;

        if ((play->state.frames % 43) == 0) {
            Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_KAICHO_CRY);
        }
    }
}

static void NvMmRuppecrow_FlyToDespawn(NvMmRuppecrow* this, PlayState* play) {
    if (this->actor.bgCheckFlags & 8) { // (BGCHECKFLAG_WALL)
        this->actor.world.rot.y *= -0x1;
    }

    Math_ApproachF(&this->actor.speedXZ, this->speedModifier, 0.1f, 0.1f);
    Math_ApproachF(&this->actor.velocity.y, 3.0f, 0.2f, 0.5f);

    if ((this->actor.world.pos.y > 1000.0f) || (this->actor.xzDistToPlayer > 2000.0f)) {
        Actor_Kill(&this->actor);
        return;
    }

    this->yOffset += 0x800;
    this->actor.shape.yOffset = Math_SinS(this->yOffset) * 500.0f;

    Actor_MoveXZGravity(&this->actor);

    if ((play->state.frames % 43) == 0) {
        Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_KAICHO_CRY);
    }
}

static void NvMmRuppecrow_FallToDespawn(NvMmRuppecrow* this, PlayState* play) {
    static Vec3f sZeroVec = { 0.0f, 0.0f, 0.0f };

    Math_StepToF(&this->actor.speedXZ, 0.0f, 0.5f);

    if (this->currentEffect != ENRUPPECROW_EFFECT_ICE) {
        Math_StepToF(&this->unk_2C8, 0.0f, 0.05f);
        this->unk_2CC = (this->unk_2C8 + 1.0f) * 0.25f;
        this->unk_2CC = CLAMP_MAX(this->unk_2CC, 0.5f);
    } else if (!Math_StepToF(&this->iceSfxTimer, 0.5f, 0.0125f)) {
        Actor_PlaySfx_Flagged(&this->actor, NV_MM_SE_EV_ICE_FREEZE - SFX_FLAG);
    }

    this->actor.colorFilterTimer = 40;
    if (!(this->actor.flags & ACTOR_FLAG_ATTACHED_TO_ARROW)) {
        if (this->currentEffect != ENRUPPECROW_EFFECT_ICE) {
            Math_ScaledStepToS(&this->actor.shape.rot.x, 0x4000, 0x200);
            this->actor.shape.rot.z += 0x1780;
        }

        if ((this->actor.bgCheckFlags & 1) || (this->actor.floorHeight == BGCHECK_Y_MIN)) {
            NvMmRuppecrow_ShatterIce(this, play);
            NvMmEnemy_SpawnDeathSmoke(play, &this->actor.world.pos, &sZeroVec, &sZeroVec,
                                      (this->actor.scale.x * 10000.0f), 0, 0);
            SoundSource_PlaySfxAtFixedWorldPos(play, &this->actor.world.pos, 11, NV_MM_SE_EN_EXTINCT);
            Actor_Kill(&this->actor);
            return;
        }
    }

    Actor_MoveXZGravity(&this->actor);
}

void NvMmRuppecrow_Init(Actor* thisx, PlayState* play) {
    NvMmRuppecrow* this = (NvMmRuppecrow*)thisx;
    s32 pathIndex = ENRUPPECROW_GET_PATH_INDEX(&this->actor);

    this->csId = NvMmCs_SpawningCsId();
    this->actor.gravity = -0.5f;           // (MM's ICHAIN_F32_DIV1000(gravity, -500))
    this->actor.targetArrowOffset = 2000.0f; // (MM's lockOnArrowOffset)
    SkelAnime_InitFlex(play, &this->skelAnime, (FlexSkeletonHeader*)CROW("gGuaySkel"), ANIM("gGuayFlyAnim"),
                       this->jointTable, this->morphTable, OBJECT_CROW_LIMB_MAX);
    ActorShape_Init(&this->actor.shape, 2000.0f, ActorShadow_DrawCircle, 20.0f);

    Collider_InitJntSph(play, &this->collider);
    Collider_SetJntSph(play, &this->collider, &this->actor, &sJntSphInit, this->colliderElements);
    this->collider.elements[0].dim.worldSphere.radius = sJntSphInit.elements[0].dim.modelSphere.radius;
    CollisionCheck_SetInfo(&this->actor.colChkInfo, &gNvMmNoDamageTable, &sColChkInfoInit);

    Actor_SetScale(&this->actor, 0.01f);
    this->actor.flags |= ACTOR_FLAG_UPDATE_DURING_OCARINA;

    this->path = NULL;
    if ((pathIndex != ENRUPPECROW_PATH_INDEX_NONE) && (play->setupPathList != NULL)) {
        this->path = &play->setupPathList[pathIndex];
    }
    if ((this->path != NULL) && (this->path->count >= 2)) {
        this->actionFunc = NvMmRuppecrow_HandleSong;
        if (getenv("NV_LOG") != NULL) {
            printf("NVMM guay ring: circling (path %d, %d points)\n", pathIndex, this->path->count);
            fflush(stdout);
        }
    } else {
        Actor_Kill(&this->actor);
    }
}

void NvMmRuppecrow_Destroy(Actor* thisx, PlayState* play) {
    NvMmRuppecrow* this = (NvMmRuppecrow*)thisx;

    Collider_DestroyJntSph(play, &this->collider);
}

void NvMmRuppecrow_Update(Actor* thisx, PlayState* play) {
    NvMmRuppecrow* this = (NvMmRuppecrow*)thisx;

    NvMmRuppecrow_UpdateDamage(this, play);
    this->actionFunc(this, play);
    if (this->actor.update == NULL) {
        return;
    }
    NvMmRuppecrow_UpdateRupees(this, play);
    this->actor.focus.pos = this->actor.world.pos;
    SkelAnime_Update(&this->skelAnime);
    NvMmRuppecrow_UpdateCollision(this, play);
}

void NvMmRuppecrow_Draw(Actor* thisx, PlayState* play) {
    NvMmRuppecrow* this = (NvMmRuppecrow*)thisx;

    Gfx_SetupDL_25Opa(play->state.gfxCtx);
    SkelAnime_DrawFlexOpa(play, this->skelAnime.skeleton, this->skelAnime.jointTable, this->skelAnime.dListCount, NULL,
                          NULL, &this->actor);
}
