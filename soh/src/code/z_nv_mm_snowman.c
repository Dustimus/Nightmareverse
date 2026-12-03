/*
 * Nightmareverse: MM's Eenos (En_Snowman, MM id 0x1E6), ported closely (mm/README.md "MM's enemies"):
 * MM's model and animations (object_snowman: the Eeno, the snow pile it moves about under), moving
 * about under the snow near its spot, coming up when Link is near (not on Epona, not with the Stone
 * Mask), throwing three snowballs at him (small ones, or a big one rolling at him from a big Eeno),
 * then down again. A big Eeno hit splits into three small ones, which come back together into a big one
 * after a while if they're left alone; fire melts any of them. MM's damage table worked out MM's way,
 * MM's snowball fragments and snow dust. Params: the type (0 small, 1 big, 2 a split one, 3/4 a small or
 * big snowball, this actor too), the attack range's extra (high byte, x4 units).
 * Not yet (mm/BACKLOG.md): the light arrow's rays on one (MM's En_Clear_Tag), Tatl's hint.
 */
#include "global.h"
#include <stdio.h>
#include <stdlib.h>
#include "nv_mm_sfx.h"
#include "nv_mm_enemy.h"

#define SNOWMAN(name) ("__OTR__mm/objects/object_snowman/" name)

s32 NvMmActor_Id(s32 mmId);
#define MM_ACTOR_EN_SNOWMAN 0x1E6

#define EN_SNOWMAN_GET_TYPE(thisx) ((thisx)->params)
#define EN_SNOWMAN_GET_ATTACK_RANGE(thisx) (((thisx)->params >> 8) & 0xFF)

enum {
    EN_SNOWMAN_TYPE_SMALL,
    EN_SNOWMAN_TYPE_LARGE,
    EN_SNOWMAN_TYPE_SPLIT,
    EN_SNOWMAN_TYPE_SMALL_SNOWBALL,
    EN_SNOWMAN_TYPE_LARGE_SNOWBALL,
};

enum {
    EN_SNOWMAN_COMBINE_STATE_NONE,
    EN_SNOWMAN_COMBINE_STATE_ACTIVE,
    EN_SNOWMAN_COMBINE_STATE_NO_ABSORPTION,
    EN_SNOWMAN_COMBINE_STATE_BEING_ABSORBED_OR_DONE,
};

// MM's EenoLimb / EenoSnowPileLimb
enum {
    EENO_LIMB_NONE,
    EENO_LIMB_ROOT,
    EENO_LIMB_BODY_TOP,
    EENO_LIMB_LEFT_EYE,
    EENO_LIMB_RIGHT_EYE,
    EENO_LIMB_LEFT_UPPER_ARM,
    EENO_LIMB_LEFT_FOREARM,
    EENO_LIMB_LEFT_HAND,
    EENO_LIMB_RIGHT_UPPER_ARM,
    EENO_LIMB_RIGHT_FOREARM,
    EENO_LIMB_RIGHT_HAND,
    EENO_LIMB_BODY_BOTTOM,
    EENO_LIMB_MAX
};
#define EENO_SNOW_PILE_LIMB_MAX 3

#define BODYPART_NONE -1
#define EN_SNOWMAN_BODYPART_4 4
#define EN_SNOWMAN_BODYPART_MAX 9

struct NvMmSnowman;
typedef void (*NvMmSnowmanFunc)(struct NvMmSnowman*, PlayState*);

typedef struct NvMmSnowman {
    Actor actor;
    SkelAnime skelAnime;
    SkelAnime snowPileSkelAnime;
    Vec3s jointTable[EENO_LIMB_MAX];
    Vec3s morphTable[EENO_LIMB_MAX];
    Vec3s snowPileJointTable[EENO_SNOW_PILE_LIMB_MAX];
    Vec3s snowPileMorphTable[EENO_SNOW_PILE_LIMB_MAX];
    NvMmSnowmanFunc actionFunc;
    NvMmSnowmanFunc prevActionFunc;
    u8 isHoldingSnowball;
    u8 combineState;
    u8 turningOnSteepSlope;
    u8 drawDmgEffType;
    union {
        s16 timer;
        s16 snowballsToThrowBeforeIdling;
    } work;
    s16 snowPileTargetRotY;
    s16 combineTimer;
    f32 eenoScale;
    union {
        f32 frameToStartHoldingSnowball;
        f32 frameToThrowSnowball;
        f32 targetScaleDuringCombine;
    } fwork;
    f32 attackRange;
    f32 drawDmgEffAlpha;
    f32 drawDmgEffScale;
    Vec3f combinePos;
    Vec3f snowballPos;
    Vec3f bodyPartsPos[EN_SNOWMAN_BODYPART_MAX];
    ColliderCylinder collider;
} NvMmSnowman;

const size_t gNvMmSnowmanSize = sizeof(NvMmSnowman);

static ColliderCylinderInit sEenoCylinderInit = {
    { COLTYPE_HIT4, AT_NONE, AC_ON | AC_TYPE_PLAYER, OC1_ON | OC1_TYPE_ALL, OC2_TYPE_1, COLSHAPE_CYLINDER },
    { ELEMTYPE_UNK0, { 0x00000000, 0x00, 0x00 }, { 0xF7CFFFFF, 0x00, 0x00 }, TOUCH_NONE | TOUCH_SFX_NORMAL,
      BUMP_ON | BUMP_HOOKABLE, OCELEM_ON },
    { 60, 80, 0, { 0, 0, 0 } },
};

static ColliderCylinderInit sSnowballCylinderInit = {
    { COLTYPE_NONE, AT_ON | AT_TYPE_ENEMY, AC_ON | AC_TYPE_PLAYER, OC1_NONE | OC1_TYPE_ALL, OC2_TYPE_1,
      COLSHAPE_CYLINDER },
    { ELEMTYPE_UNK0, { 0xF7CFFFFF, 0x00, 0x04 }, { 0xF7CFFFFF, 0x00, 0x00 }, TOUCH_ON | TOUCH_SFX_NONE, BUMP_ON,
      OCELEM_ON },
    { 60, 80, 0, { 0, 0, 0 } },
};

enum {
    EN_SNOWMAN_DMGEFF_NONE = 0x0,
    EN_SNOWMAN_DMGEFF_STUN = 0x1,
    EN_SNOWMAN_DMGEFF_MELT = 0x2,
    EN_SNOWMAN_DMGEFF_LIGHT_ORB = 0x4,
    EN_SNOWMAN_DMGEFF_ELECTRIC_STUN = 0x5,
    EN_SNOWMAN_DMGEFF_HOOKSHOT = 0xF, // hurts a small Eeno, pulls Link to a big one
};

static const u8 sDamageTable[32] = {
    /* Deku Nut       */ NV_MM_DMG_ENTRY(0, EN_SNOWMAN_DMGEFF_STUN),
    /* Deku Stick     */ NV_MM_DMG_ENTRY(1, EN_SNOWMAN_DMGEFF_NONE),
    /* Horse trample  */ NV_MM_DMG_ENTRY(1, EN_SNOWMAN_DMGEFF_NONE),
    /* Explosives     */ NV_MM_DMG_ENTRY(1, EN_SNOWMAN_DMGEFF_NONE),
    /* Zora boomerang */ NV_MM_DMG_ENTRY(1, EN_SNOWMAN_DMGEFF_NONE),
    /* Normal arrow   */ NV_MM_DMG_ENTRY(1, EN_SNOWMAN_DMGEFF_NONE),
    /* UNK_DMG_0x06   */ NV_MM_DMG_ENTRY(0, EN_SNOWMAN_DMGEFF_NONE),
    /* Hookshot       */ NV_MM_DMG_ENTRY(1, EN_SNOWMAN_DMGEFF_HOOKSHOT),
    /* Goron punch    */ NV_MM_DMG_ENTRY(2, EN_SNOWMAN_DMGEFF_NONE),
    /* Sword          */ NV_MM_DMG_ENTRY(1, EN_SNOWMAN_DMGEFF_NONE),
    /* Goron pound    */ NV_MM_DMG_ENTRY(1, EN_SNOWMAN_DMGEFF_NONE),
    /* Fire arrow     */ NV_MM_DMG_ENTRY(2, EN_SNOWMAN_DMGEFF_MELT),
    /* Ice arrow      */ NV_MM_DMG_ENTRY(1, EN_SNOWMAN_DMGEFF_NONE),
    /* Light arrow    */ NV_MM_DMG_ENTRY(2, EN_SNOWMAN_DMGEFF_LIGHT_ORB),
    /* Goron spikes   */ NV_MM_DMG_ENTRY(1, EN_SNOWMAN_DMGEFF_NONE),
    /* Deku spin      */ NV_MM_DMG_ENTRY(0, EN_SNOWMAN_DMGEFF_STUN),
    /* Deku bubble    */ NV_MM_DMG_ENTRY(1, EN_SNOWMAN_DMGEFF_NONE),
    /* Deku launch    */ NV_MM_DMG_ENTRY(2, EN_SNOWMAN_DMGEFF_NONE),
    /* UNK_DMG_0x12   */ NV_MM_DMG_ENTRY(0, EN_SNOWMAN_DMGEFF_STUN),
    /* Zora barrier   */ NV_MM_DMG_ENTRY(0, EN_SNOWMAN_DMGEFF_ELECTRIC_STUN),
    /* Normal shield  */ NV_MM_DMG_ENTRY(0, EN_SNOWMAN_DMGEFF_NONE),
    /* Light ray      */ NV_MM_DMG_ENTRY(0, EN_SNOWMAN_DMGEFF_NONE),
    /* Thrown object  */ NV_MM_DMG_ENTRY(1, EN_SNOWMAN_DMGEFF_NONE),
    /* Zora punch     */ NV_MM_DMG_ENTRY(1, EN_SNOWMAN_DMGEFF_NONE),
    /* Spin attack    */ NV_MM_DMG_ENTRY(1, EN_SNOWMAN_DMGEFF_NONE),
    /* Sword beam     */ NV_MM_DMG_ENTRY(0, EN_SNOWMAN_DMGEFF_NONE),
    /* Normal Roll    */ NV_MM_DMG_ENTRY(0, EN_SNOWMAN_DMGEFF_NONE),
    /* UNK_DMG_0x1B   */ NV_MM_DMG_ENTRY(0, EN_SNOWMAN_DMGEFF_NONE),
    /* UNK_DMG_0x1C   */ NV_MM_DMG_ENTRY(0, EN_SNOWMAN_DMGEFF_NONE),
    /* Unblockable    */ NV_MM_DMG_ENTRY(0, EN_SNOWMAN_DMGEFF_NONE),
    /* UNK_DMG_0x1E   */ NV_MM_DMG_ENTRY(0, EN_SNOWMAN_DMGEFF_NONE),
    /* Powder Keg     */ NV_MM_DMG_ENTRY(1, EN_SNOWMAN_DMGEFF_NONE),
};

static CollisionCheckInfoInit sColChkInfoInit = { 2, 60, 80, 150 };

static Color_RGBA8 sDustPrimColor = { 250, 250, 250, 255 };
static Color_RGBA8 sDustEnvColor = { 180, 180, 180, 255 };
static Vec3f sDustVelocity = { 0.0f, 1.5f, 0.0f };
static Vec3f sZeroVec = { 0.0f, 0.0f, 0.0f };

static const char* sSnowballDLs[] = {
    SNOWMAN("gEenoSmallSnowballDL"),
    SNOWMAN("gEenoLargeSnowballDL"),
    SNOWMAN("gEenoSmallSnowballDL"),
};

static const char* sSnowballFragmentDLs[] = {
    SNOWMAN("gEenoSnowballFragment1DL"),
    SNOWMAN("gEenoSnowballFragment2DL"),
    SNOWMAN("gEenoSnowballFragment3DL"),
};

#define ANIM(name) ((AnimationHeader*)SNOWMAN(name))

static void NvMmSnowman_SetupMoveSnowPile(NvMmSnowman* this);
static void NvMmSnowman_MoveSnowPile(NvMmSnowman* this, PlayState* play);
static void NvMmSnowman_SetupEmerge(NvMmSnowman* this, PlayState* play);
static void NvMmSnowman_Emerge(NvMmSnowman* this, PlayState* play);
static void NvMmSnowman_SetupReadySnowball(NvMmSnowman* this);
static void NvMmSnowman_ReadySnowball(NvMmSnowman* this, PlayState* play);
static void NvMmSnowman_SetupThrowSnowball(NvMmSnowman* this);
static void NvMmSnowman_ThrowSnowball(NvMmSnowman* this, PlayState* play);
static void NvMmSnowman_SetupIdle(NvMmSnowman* this);
static void NvMmSnowman_Idle(NvMmSnowman* this, PlayState* play);
static void NvMmSnowman_SetupSubmerge(NvMmSnowman* this, PlayState* play);
static void NvMmSnowman_Submerge(NvMmSnowman* this, PlayState* play);
static void NvMmSnowman_Melt(NvMmSnowman* this, PlayState* play);
static void NvMmSnowman_Stun(NvMmSnowman* this, PlayState* play);
static void NvMmSnowman_Damaged(NvMmSnowman* this, PlayState* play);
static void NvMmSnowman_SetupDead(NvMmSnowman* this);
static void NvMmSnowman_Dead(NvMmSnowman* this, PlayState* play);
static void NvMmSnowman_SetupSplitDoNothing(NvMmSnowman* this);
static void NvMmSnowman_SplitDoNothing(NvMmSnowman* this, PlayState* play);
static void NvMmSnowman_SetupKill(NvMmSnowman* this);
static void NvMmSnowman_Kill(NvMmSnowman* this, PlayState* play);
static void NvMmSnowman_CreateSplitEeno(NvMmSnowman* this, Vec3f* basePos, s32 yRot);
static void NvMmSnowman_SetupCombine(NvMmSnowman* this, PlayState* play, Vec3f* combinePos);
static void NvMmSnowman_Combine(NvMmSnowman* this, PlayState* play);
static void NvMmSnowman_UpdateSnowball(Actor* thisx, PlayState* play);
void NvMmSnowman_Draw(Actor* thisx, PlayState* play);
static void NvMmSnowman_DrawSnowPile(Actor* thisx, PlayState* play);
static void NvMmSnowman_DrawSnowball(Actor* thisx, PlayState* play);

static void NvMmSnowman_Log(NvMmSnowman* this, const char* what) {
    if (getenv("NV_LOG") != NULL) {
        printf("NVMM eeno: %s (type %d, at %.0f,%.0f)\n", what, this->actor.params, this->actor.world.pos.x,
               this->actor.world.pos.z);
        fflush(stdout);
    }
}

/** MM's Player_GetMask(play) != PLAYER_MASK_STONE and not on Epona (PLAYER_STATE1_800000). */
static s32 NvMmSnowman_CanSeePlayer(PlayState* play) {
    Player* player = GET_PLAYER(play);

    return (NvMmMask_Worn() != MM_PLAYER_MASK_STONE) && !(player->stateFlags1 & PLAYER_STATE1_ON_HORSE);
}

/** MM's func_800B0DE0: dust (EffectSsDust, draw flags 0, life 10). */
static void NvMmSnowman_Dust(PlayState* play, Vec3f* pos, Vec3f* velocity, s16 scale, s16 scaleStep) {
    EffectSsDust_Spawn(play, 0, pos, velocity, &sZeroVec, &sDustPrimColor, &sDustEnvColor, scale, scaleStep, 10, 0);
}

/** MM's func_800BE3D0: the shape tilted with the floor under it. */
static void NvMmSnowman_TiltToFloor(Actor* actor, s16 angle, Vec3s* rot) {
    if (actor->floorPoly != NULL) {
        CollisionPoly* floorPoly = actor->floorPoly;
        f32 nx = COLPOLY_GET_NORMAL(floorPoly->normal.x);
        f32 ny = COLPOLY_GET_NORMAL(floorPoly->normal.y);
        f32 nz = COLPOLY_GET_NORMAL(floorPoly->normal.z);
        f32 s = Math_SinS(angle);
        f32 c = Math_CosS(angle);

        // (MM's Math_Atan2S(y, x) is OoT's Math_Atan2S(x, y))
        rot->x = (s16)-Math_Atan2S(1.0f, (-(nx * s) - (nz * c)) * ny);
        s = Math_SinS(angle - 0x3FF7);
        c = Math_CosS(angle - 0x3FF7);
        rot->z = (s16)-Math_Atan2S(1.0f, (-(nx * s) - (nz * c)) * ny);
    }
}

void NvMmSnowman_Init(Actor* thisx, PlayState* play) {
    NvMmSnowman* this = (NvMmSnowman*)thisx;
    s32 attackRange;

    thisx->targetArrowOffset = 3000.0f;
    thisx->gravity = -1.0f;
    attackRange = EN_SNOWMAN_GET_ATTACK_RANGE(thisx);
    if (attackRange == 0xFF) {
        attackRange = 0;
    }
    thisx->params &= 7;
    if (EN_SNOWMAN_GET_TYPE(thisx) < EN_SNOWMAN_TYPE_SMALL_SNOWBALL) {
        SkelAnime_InitFlex(play, &this->skelAnime, (FlexSkeletonHeader*)SNOWMAN("gEenoSkel"),
                           ANIM("gEenoEmergeAnim"), this->jointTable, this->morphTable, EENO_LIMB_MAX);
        SkelAnime_InitFlex(play, &this->snowPileSkelAnime, (FlexSkeletonHeader*)SNOWMAN("gEenoSnowPileSkel"),
                           ANIM("gEenoSnowPileMoveAnim"), this->snowPileJointTable, this->snowPileMorphTable,
                           EENO_SNOW_PILE_LIMB_MAX);
        CollisionCheck_SetInfo(&thisx->colChkInfo, &gNvMmNoDamageTable, &sColChkInfoInit);
        Collider_InitCylinder(play, &this->collider);
        Collider_SetCylinder(play, &this->collider, thisx, &sEenoCylinderInit);
        if (EN_SNOWMAN_GET_TYPE(thisx) == EN_SNOWMAN_TYPE_LARGE) {
            // the three small ones it splits into, waiting (MM's: one its child, one its parent)
            thisx->flags |= ACTOR_FLAG_HOOKSHOT_PULLS_PLAYER;
            Actor_SpawnAsChild(&play->actorCtx, thisx, play, NvMmActor_Id(MM_ACTOR_EN_SNOWMAN), thisx->world.pos.x,
                               thisx->world.pos.y, thisx->world.pos.z, 0, 0, 0, EN_SNOWMAN_TYPE_SPLIT);
            thisx->parent = Actor_Spawn(&play->actorCtx, play, NvMmActor_Id(MM_ACTOR_EN_SNOWMAN), thisx->world.pos.x,
                                        thisx->world.pos.y, thisx->world.pos.z, 0, 0, 0, EN_SNOWMAN_TYPE_SPLIT);
            if ((thisx->child == NULL) || (thisx->parent == NULL)) {
                if (thisx->child != NULL) {
                    Actor_Kill(thisx->child);
                }
                if (thisx->parent != NULL) {
                    Actor_Kill(thisx->parent);
                }
                Actor_Kill(thisx);
                return;
            }
            // each split Eeno the parent or child of the others
            thisx->parent->child = thisx;
            thisx->child->child = thisx->parent;
            thisx->parent->parent = thisx->child;
            Actor_SetScale(thisx, 0.02f);
        }
        this->eenoScale = thisx->scale.x * 100.0f;
        this->attackRange = (240.0f * this->eenoScale) + (attackRange * 0.1f * 40.0f);
        if (EN_SNOWMAN_GET_TYPE(thisx) == EN_SNOWMAN_TYPE_SPLIT) {
            NvMmSnowman_SetupSplitDoNothing(this);
        } else {
            NvMmSnowman_SetupMoveSnowPile(this);
        }
    } else {
        Player* player = GET_PLAYER(play);

        thisx->flags &= ~ACTOR_FLAG_ATTENTION_ENABLED;
        thisx->flags &= ~ACTOR_FLAG_HOSTILE;
        Collider_InitCylinder(play, &this->collider);
        Collider_SetCylinder(play, &this->collider, thisx, &sSnowballCylinderInit);
        thisx->world.rot.y = Actor_WorldYawTowardActor(thisx, &player->actor);
        thisx->velocity.y = (Actor_WorldDistXZToActor(thisx, &player->actor) * 0.035f) + -5.0f;
        thisx->velocity.y = CLAMP_MAX(thisx->velocity.y, 3.5f);
        if (EN_SNOWMAN_GET_TYPE(thisx) == EN_SNOWMAN_TYPE_SMALL_SNOWBALL) {
            thisx->speedXZ = 15.0f;
        } else {
            thisx->speedXZ = 22.5f;
            thisx->velocity.y *= 1.5f;
        }
        thisx->world.pos.x += thisx->speedXZ * Math_SinS(thisx->world.rot.y);
        thisx->world.pos.y += thisx->velocity.y;
        thisx->world.pos.z += thisx->speedXZ * Math_CosS(thisx->world.rot.y);
        if (EN_SNOWMAN_GET_TYPE(thisx) == EN_SNOWMAN_TYPE_SMALL_SNOWBALL) {
            this->collider.dim.radius = 8;
            this->collider.dim.height = 12;
            this->collider.dim.yShift = -6;
            ActorShape_Init(&thisx->shape, 0.0f, ActorShadow_DrawCircle, 10.0f);
        } else {
            this->collider.dim.radius = 50;
            this->collider.dim.height = 122;
            this->collider.dim.yShift = -8;
            this->collider.info.toucher.damage = 16;
            thisx->world.pos.y -= 32.0f;
            Actor_SetScale(thisx, 0.006f);
            ActorShape_Init(&thisx->shape, 16000.0f / 3.0f, ActorShadow_DrawCircle, 170.0f);
            thisx->gravity = -1.5f;
        }
        thisx->flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED;
        thisx->update = NvMmSnowman_UpdateSnowball;
        thisx->draw = NvMmSnowman_DrawSnowball;
        this->work.timer = 5;
    }
}

void NvMmSnowman_Destroy(Actor* thisx, PlayState* play) {
    Collider_DestroyCylinder(play, &((NvMmSnowman*)thisx)->collider);
}

/** A circle of snow dust around it. */
static void NvMmSnowman_SpawnCircularDustEffect(NvMmSnowman* this, PlayState* play) {
    s16 angle = 0;
    Vec3f pos;
    f32 offset;
    s32 i;

    pos.y = (Rand_ZeroFloat(10.0f) * this->eenoScale) + this->actor.world.pos.y;
    for (i = 0; i < 16; i++) {
        offset = (Rand_ZeroFloat(10.0f) + 20.0f) * this->eenoScale;
        pos.x = (Math_SinS(angle) * offset) + this->actor.world.pos.x;
        pos.z = (Math_CosS(angle) * offset) + this->actor.world.pos.z;
        NvMmSnowman_Dust(play, &pos, &sDustVelocity, this->eenoScale * 400.0f, 10);
        angle += 0x1000;
    }
}

/** A big snowball's fragments and dust at snowballPos. */
static void NvMmSnowman_SpawnBigSnowballFragmentEffects(NvMmSnowman* this, PlayState* play) {
    static Vec3f sAccel = { 0.0f, -1.0f, 0.0f };
    s16 altitude, azimuth;
    Vec3f pos, velocity;
    f32 speed;
    s32 i;

    for (i = 0; i < 15; i++) {
        altitude = Rand_S16Offset(0x1800, 0x2800);
        azimuth = Rand_Next() >> 0x10;
        speed = Rand_ZeroFloat(3.0f) + 8.0f;
        velocity.x = (speed * Math_CosS(altitude)) * Math_SinS(azimuth);
        velocity.y = speed * Math_SinS(altitude);
        velocity.z = (speed * Math_CosS(altitude)) * Math_CosS(azimuth);
        pos.x = (Rand_ZeroFloat(10.0f) * velocity.x) + this->snowballPos.x;
        pos.y = (Rand_ZeroFloat(8.0f) * velocity.y) + this->snowballPos.y;
        pos.z = (Rand_ZeroFloat(10.0f) * velocity.z) + this->snowballPos.z;
        // (MM's object_snowman fragments: OoT's effect wants a loaded object, gameplay_keep stands in)
        EffectSsHahen_Spawn(play, &pos, &velocity, &sAccel, 0,
                            Rand_S16Offset((((i % 3) * 50) + 50), (((i % 3) * 25) + 25)), OBJECT_GAMEPLAY_KEEP, 20,
                            (Gfx*)sSnowballFragmentDLs[i % 3]);
    }
    EffectSsDust_Spawn(play, 0, &this->snowballPos, &sZeroVec, &sZeroVec, &sDustPrimColor, &sDustEnvColor, 1000, 150,
                       10, 0);
}

static void NvMmSnowman_SetupMoveSnowPile(NvMmSnowman* this) {
    Animation_PlayLoop(&this->snowPileSkelAnime, ANIM("gEenoSnowPileMoveAnim"));
    this->actor.scale.y = this->actor.scale.x;
    this->actor.speedXZ = 2.0f;
    this->actor.draw = NvMmSnowman_DrawSnowPile;
    this->work.timer = 40;
    this->turningOnSteepSlope = false;
    this->collider.dim.radius = this->eenoScale * 30.0f;
    this->collider.dim.height = this->eenoScale * 10.0f;
    this->actionFunc = NvMmSnowman_MoveSnowPile;
}

/** Moving about under the snow, a snow pile. */
static void NvMmSnowman_MoveSnowPile(NvMmSnowman* this, PlayState* play) {
    Vec3f combinePos;

    SkelAnime_Update(&this->snowPileSkelAnime);
    if (EN_SNOWMAN_GET_TYPE(&this->actor) == EN_SNOWMAN_TYPE_LARGE) {
        Actor_PlaySfx_Flagged(&this->actor, NV_MM_SE_EN_YMAJIN_MOVE - SFX_FLAG);
    } else {
        Actor_PlaySfx_Flagged(&this->actor, NV_MM_SE_EN_YMAJIN_MINI_MOVE - SFX_FLAG);
    }
    if (this->work.timer > 0) {
        this->work.timer--;
    }
    if (this->work.timer == 0) {
        this->collider.base.acFlags |= AC_ON;
    }
    if ((this->combineTimer == 0) && (EN_SNOWMAN_GET_TYPE(&this->actor) == EN_SNOWMAN_TYPE_SPLIT)) {
        // where the living split ones are, on average
        if ((this->actor.parent->colChkInfo.health != 0) && (this->actor.child->colChkInfo.health != 0)) {
            combinePos.x =
                (this->actor.parent->world.pos.x + this->actor.child->world.pos.x + this->actor.world.pos.x) *
                (1.0f / 3.0f);
            combinePos.z =
                (this->actor.parent->world.pos.z + this->actor.child->world.pos.z + this->actor.world.pos.z) *
                (1.0f / 3.0f);
        } else if (this->actor.parent->colChkInfo.health != 0) {
            combinePos.x = (this->actor.parent->world.pos.x + this->actor.world.pos.x) / 2.0f;
            combinePos.z = (this->actor.parent->world.pos.z + this->actor.world.pos.z) / 2.0f;
        } else if (this->actor.child->colChkInfo.health != 0) {
            combinePos.x = (this->actor.child->world.pos.x + this->actor.world.pos.x) / 2.0f;
            combinePos.z = (this->actor.child->world.pos.z + this->actor.world.pos.z) / 2.0f;
        } else {
            combinePos.x = this->actor.world.pos.x;
            combinePos.z = this->actor.world.pos.z;
        }
        combinePos.y = this->actor.world.pos.y;
        NvMmSnowman_SetupCombine((NvMmSnowman*)this->actor.parent, play, &combinePos);
        NvMmSnowman_SetupCombine((NvMmSnowman*)this->actor.child, play, &combinePos);
        NvMmSnowman_SetupCombine(this, play, &combinePos);
    } else if ((this->work.timer == 0) && (fabsf(this->actor.yDistToPlayer) < 60.0f) &&
               (this->actor.xzDistToPlayer < this->attackRange) && NvMmSnowman_CanSeePlayer(play)) {
        NvMmSnowman_SetupEmerge(this, play);
    } else if (this->snowPileTargetRotY != this->actor.shape.rot.y) {
        if (Math_ScaledStepToS(&this->actor.shape.rot.y, this->snowPileTargetRotY, 0x100)) {
            this->turningOnSteepSlope = false;
        }
        this->actor.world.rot.y = this->actor.shape.rot.y;
    } else if (this->actor.bgCheckFlags & BGCHECKFLAG_WALL) {
        this->snowPileTargetRotY = this->actor.wallYaw;
    } else if (Actor_WorldDistXZToPoint(&this->actor, &this->actor.home.pos) > 200.0f) {
        this->snowPileTargetRotY =
            Actor_WorldYawTowardPoint(&this->actor, &this->actor.home.pos) + ((s32)Rand_Next() >> 0x14);
    } else if (Rand_ZeroOne() < 0.02f) {
        this->snowPileTargetRotY += (s16)(((Rand_Next() >> 0x13) + 0x1000) * ((Rand_ZeroOne() < 0.5f) ? -1 : 1));
    }
}

static void NvMmSnowman_SetupEmerge(NvMmSnowman* this, PlayState* play) {
    Animation_PlayOnce(&this->skelAnime, ANIM("gEenoEmergeAnim"));
    Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_YMAJIN_SURFACE);
    this->collider.dim.radius = this->eenoScale * 40.0f;
    this->collider.dim.height = this->eenoScale * 25.0f;
    this->actor.draw = NvMmSnowman_Draw;
    this->actor.scale.y = this->actor.scale.x * 0.4f;
    this->actor.speedXZ = 0.0f;
    this->actor.shape.rot.y = this->actor.yawTowardsPlayer;
    NvMmSnowman_SpawnCircularDustEffect(this, play);
    this->collider.base.acFlags &= ~AC_ON;
    NvMmSnowman_Log(this, "up");
    this->actionFunc = NvMmSnowman_Emerge;
}

/** Up out of the snow, facing Link. */
static void NvMmSnowman_Emerge(NvMmSnowman* this, PlayState* play) {
    Math_StepToF(&this->actor.scale.y, this->actor.scale.x,
                 (this->actor.scale.x * 0.6f) / Animation_GetLastFrame(ANIM("gEenoEmergeAnim")));
    Math_ApproachS(&this->actor.shape.rot.y, this->actor.yawTowardsPlayer, 0xA, 0x1000);
    if (SkelAnime_Update(&this->skelAnime)) {
        if (this->combineState == EN_SNOWMAN_COMBINE_STATE_ACTIVE) {
            NvMmSnowman_SetupSubmerge(this, play);
        } else if (NvMmSnowman_CanSeePlayer(play)) {
            this->collider.base.acFlags |= AC_ON;
            this->work.snowballsToThrowBeforeIdling = 3;
            NvMmSnowman_SetupReadySnowball(this);
        } else {
            this->collider.base.acFlags |= AC_ON;
            this->actor.scale.y = this->actor.scale.x;
            NvMmSnowman_SetupIdle(this);
        }
    }
}

static void NvMmSnowman_SetupReadySnowball(NvMmSnowman* this) {
    this->actor.scale.y = this->actor.scale.x;
    if (EN_SNOWMAN_GET_TYPE(&this->actor) == EN_SNOWMAN_TYPE_LARGE) {
        this->fwork.frameToStartHoldingSnowball = 15.0f;
        Animation_PlayOnce(&this->skelAnime, ANIM("gEenoLargeSnowballCreateAnim"));
    } else {
        this->fwork.frameToStartHoldingSnowball = 6.0f;
        Animation_PlayOnce(&this->skelAnime, ANIM("gEenoSmallSnowballCreateAnim"));
    }
    this->actionFunc = NvMmSnowman_ReadySnowball;
}

/** Making a snowball, with snow dust about it. */
static void NvMmSnowman_ReadySnowball(NvMmSnowman* this, PlayState* play) {
    Vec3f pos;

    Math_ApproachS(&this->actor.shape.rot.y, this->actor.yawTowardsPlayer, 0xA, 0x1000);
    if ((EN_SNOWMAN_GET_TYPE(&this->actor) != EN_SNOWMAN_TYPE_LARGE) && this->isHoldingSnowball &&
        ((play->gameplayFrames % 2) != 0)) {
        pos.x = Rand_CenteredFloat(10.0f) + this->snowballPos.x;
        pos.y = Rand_CenteredFloat(10.0f) + this->snowballPos.y;
        pos.z = Rand_CenteredFloat(10.0f) + this->snowballPos.z;
        NvMmSnowman_Dust(play, &pos, &sDustVelocity, 500, 30);
    } else if (EN_SNOWMAN_GET_TYPE(&this->actor) == EN_SNOWMAN_TYPE_LARGE) {
        if ((this->skelAnime.curFrame > 3.0f) && (this->skelAnime.curFrame < 14.0f) &&
            ((play->gameplayFrames % 2) != 0)) {
            pos.x =
                (this->actor.world.pos.x + (70.0f * Math_SinS(this->actor.shape.rot.y))) + Rand_CenteredFloat(40.0f);
            pos.y = this->actor.world.pos.y + Rand_CenteredFloat(20.0f);
            pos.z =
                (this->actor.world.pos.z + (70.0f * Math_CosS(this->actor.shape.rot.y))) + Rand_CenteredFloat(40.0f);
            NvMmSnowman_Dust(play, &pos, &sDustVelocity, 1000, 150);
        }
    }
    if (SkelAnime_Update(&this->skelAnime)) {
        NvMmSnowman_SetupThrowSnowball(this);
    } else if (Animation_OnFrame(&this->skelAnime, this->fwork.frameToStartHoldingSnowball)) {
        if (EN_SNOWMAN_GET_TYPE(&this->actor) == EN_SNOWMAN_TYPE_LARGE) {
            Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_YMAJIN_HOLD_SNOW);
        } else {
            Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_YMAJIN_MINI_HOLD);
        }
        this->isHoldingSnowball = true;
    }
}

static void NvMmSnowman_SetupThrowSnowball(NvMmSnowman* this) {
    if (EN_SNOWMAN_GET_TYPE(&this->actor) == EN_SNOWMAN_TYPE_LARGE) {
        Animation_PlayOnce(&this->skelAnime, ANIM("gEenoLargeSnowballThrowAnim"));
        this->fwork.frameToThrowSnowball = 17.0f;
    } else {
        Animation_PlayOnce(&this->skelAnime, ANIM("gEenoSmallSnowballThrowAnim"));
        this->fwork.frameToThrowSnowball = 15.0f;
    }
    this->work.snowballsToThrowBeforeIdling--;
    this->actionFunc = NvMmSnowman_ThrowSnowball;
}

/** The snowball thrown at Link, then another (three in all) or a rest. */
static void NvMmSnowman_ThrowSnowball(NvMmSnowman* this, PlayState* play) {
    s32 params;

    Math_ApproachS(&this->actor.shape.rot.y, this->actor.yawTowardsPlayer, 0xA, 0x1000);
    if (SkelAnime_Update(&this->skelAnime)) {
        if ((this->work.snowballsToThrowBeforeIdling != 0) && NvMmSnowman_CanSeePlayer(play)) {
            NvMmSnowman_SetupReadySnowball(this);
        } else {
            this->work.snowballsToThrowBeforeIdling = 0;
            NvMmSnowman_SetupIdle(this);
        }
    } else if (Animation_OnFrame(&this->skelAnime, this->fwork.frameToThrowSnowball)) {
        this->isHoldingSnowball = false;
        if (EN_SNOWMAN_GET_TYPE(&this->actor) == EN_SNOWMAN_TYPE_LARGE) {
            params = EN_SNOWMAN_TYPE_LARGE_SNOWBALL;
            Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_YMAJIN_THROW);
        } else {
            params = EN_SNOWMAN_TYPE_SMALL_SNOWBALL;
            Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_YMAJIN_MINI_THROW);
        }
        NvMmSnowman_Log(this, "throws");
        Actor_Spawn(&play->actorCtx, play, NvMmActor_Id(MM_ACTOR_EN_SNOWMAN), this->snowballPos.x,
                    this->snowballPos.y, this->snowballPos.z, 0, this->actor.yawTowardsPlayer, 0, params);
    }
}

static void NvMmSnowman_SetupIdle(NvMmSnowman* this) {
    Animation_PlayLoop(&this->skelAnime, ANIM("gEenoIdleAnim"));
    this->work.timer = 60;
    this->actionFunc = NvMmSnowman_Idle;
}

static void NvMmSnowman_Idle(NvMmSnowman* this, PlayState* play) {
    SkelAnime_Update(&this->skelAnime);
    if (this->work.timer > 0) {
        this->work.timer--;
    } else {
        NvMmSnowman_SetupSubmerge(this, play);
    }
}

static void NvMmSnowman_SetupSubmerge(NvMmSnowman* this, PlayState* play) {
    Animation_Change(&this->skelAnime, ANIM("gEenoEmergeAnim"), -1.0f,
                     Animation_GetLastFrame(ANIM("gEenoEmergeAnim")), 0.0f, ANIMMODE_ONCE, -3.0f);
    NvMmSnowman_SpawnCircularDustEffect(this, play);
    Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_YMAJIN_HIDE);
    this->actionFunc = NvMmSnowman_Submerge;
}

/** Down under the snow, a snow pile again. */
static void NvMmSnowman_Submerge(NvMmSnowman* this, PlayState* play) {
    Math_StepToF(&this->actor.scale.y, this->actor.scale.x * 0.4f,
                 (this->actor.scale.x * 0.6f) / Animation_GetLastFrame(ANIM("gEenoEmergeAnim")));
    if (SkelAnime_Update(&this->skelAnime)) {
        if (this->combineState == EN_SNOWMAN_COMBINE_STATE_ACTIVE) {
            this->actor.draw = NvMmSnowman_DrawSnowPile;
            this->collider.base.acFlags |= AC_ON;
            // (MM's "Mega Eeno" bug kept: its target scale here is whatever fwork held)
            NvMmSnowman_SetupCombine(this, play, &this->combinePos);
        } else {
            NvMmSnowman_SetupMoveSnowPile(this);
        }
    }
}

static void NvMmSnowman_SetupMelt(NvMmSnowman* this) {
    Actor_SetColorFilter(&this->actor, 0x4000, 255, 0, 50);
    this->collider.base.acFlags &= ~AC_ON;
    this->work.timer = 50;
    this->actor.flags &= ~ACTOR_FLAG_ATTENTION_ENABLED;
    this->actor.flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED;
    this->actor.scale.y = this->actor.scale.x;
    this->actor.speedXZ = 0.0f;
    NvMmSnowman_Log(this, "melting");
    this->actionFunc = NvMmSnowman_Melt;
}

/** Steaming and shrinking away (fire). */
static void NvMmSnowman_Melt(NvMmSnowman* this, PlayState* play) {
    Vec3f smokeVelocity, smokePos;

    this->work.timer--;
    if ((this->work.timer >= 38) && !(this->work.timer & 1)) {
        smokeVelocity.y = (this->work.timer - 38) * (1.0f / 12.0f);
        smokeVelocity.x = Rand_CenteredFloat(1.5f) * smokeVelocity.y;
        smokeVelocity.z = Rand_CenteredFloat(1.5f) * smokeVelocity.y;
        smokeVelocity.y += 0.8f;
        smokePos.x = ((smokeVelocity.x >= 0.0f ? 1.0f : -1.0f) * Rand_ZeroFloat(20.0f) * this->eenoScale) +
                     this->actor.world.pos.x;
        smokePos.z = ((smokeVelocity.z >= 0.0f ? 1.0f : -1.0f) * Rand_ZeroFloat(20.0f) * this->eenoScale) +
                     this->actor.world.pos.z;
        smokePos.y = this->actor.world.pos.y + 3.0f;
        EffectSsIceSmoke_Spawn(play, &smokePos, &smokeVelocity, &sZeroVec, this->eenoScale * 300.0f);
    }
    if (this->work.timer == 0) {
        Item_DropCollectibleRandom(play, &this->actor, &this->actor.world.pos, 0x60);
        if (EN_SNOWMAN_GET_TYPE(&this->actor) == EN_SNOWMAN_TYPE_SPLIT) {
            NvMmSnowman_SetupSplitDoNothing(this);
        } else if (EN_SNOWMAN_GET_TYPE(&this->actor) == EN_SNOWMAN_TYPE_LARGE) {
            Actor_Kill(this->actor.parent);
            Actor_Kill(this->actor.child);
            Actor_Kill(&this->actor);
        } else {
            Actor_Kill(&this->actor);
        }
    }
    this->actor.scale.y = this->work.timer * 0.0002f * this->eenoScale;
    this->actor.scale.x = (this->eenoScale * (1.4f * 0.01f)) - (0.4f * this->actor.scale.y);
    this->actor.scale.z = (this->eenoScale * (1.4f * 0.01f)) - (0.4f * this->actor.scale.y);
}

static void NvMmSnowman_SetupStun(NvMmSnowman* this) {
    if (this->actionFunc != NvMmSnowman_Stun) {
        this->prevActionFunc = this->actionFunc;
    }
    this->actionFunc = NvMmSnowman_Stun;
}

/** Still until the stun's colour wears off, then what it was doing. */
static void NvMmSnowman_Stun(NvMmSnowman* this, PlayState* play) {
    if (this->actor.colorFilterTimer == 0) {
        this->actionFunc = this->prevActionFunc;
    }
}

static void NvMmSnowman_SetupDamaged(NvMmSnowman* this) {
    Animation_PlayLoop(&this->skelAnime, ANIM("gEenoDamageAnim"));
    Actor_SetColorFilter(&this->actor, 0x4000, 255, 0, 20);
    this->collider.base.acFlags &= ~AC_ON;
    this->work.timer = 20;
    this->actor.draw = NvMmSnowman_Draw;
    this->actor.scale.y = this->actor.scale.x;
    this->actor.speedXZ = 10.0f;
    NvMmEnemy_KnockbackYaw(&this->actor, &this->collider);
    if (EN_SNOWMAN_GET_TYPE(&this->actor) == EN_SNOWMAN_TYPE_LARGE) {
        Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_YMAJIN_DAMAGE);
    } else {
        Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_YMAJIN_MINI_DAMAGE);
    }
    this->actionFunc = NvMmSnowman_Damaged;
}

/** Spun round; a big one then splits into three small ones, a small one goes under or dies. */
static void NvMmSnowman_Damaged(NvMmSnowman* this, PlayState* play) {
    s32 angularVelocityScale;

    SkelAnime_Update(&this->skelAnime);
    angularVelocityScale = CLAMP_MAX(this->work.timer, 10);
    this->actor.shape.rot.y += angularVelocityScale * 0x300;
    Math_StepToF(&this->actor.speedXZ, 0.0f, 0.5f);
    if (EN_SNOWMAN_GET_TYPE(&this->actor) == EN_SNOWMAN_TYPE_LARGE) {
        Math_StepToF(&this->actor.scale.y, 1.3f * 0.01f, 0.7f * 0.001f);
        this->actor.scale.x = this->actor.scale.y;
        this->actor.scale.z = this->actor.scale.y;
    }
    if (this->work.timer > 0) {
        this->work.timer--;
    } else if (EN_SNOWMAN_GET_TYPE(&this->actor) == EN_SNOWMAN_TYPE_LARGE) {
        Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_YMAJIN_SPLIT);
        NvMmSnowman_SpawnCircularDustEffect(this, play);
        this->drawDmgEffAlpha = 0.0f;
        NvMmSnowman_Log(this, "splits");
        NvMmSnowman_CreateSplitEeno((NvMmSnowman*)this->actor.parent, &this->actor.world.pos,
                                    this->actor.shape.rot.y + 0x10000 / 3);
        NvMmSnowman_CreateSplitEeno((NvMmSnowman*)this->actor.child, &this->actor.world.pos,
                                    this->actor.shape.rot.y - 0x10000 / 3);
        NvMmSnowman_CreateSplitEeno(this, &this->actor.world.pos, this->actor.shape.rot.y);
        // (MM's fragments come from snowballPos)
        Math_Vec3f_Copy(&this->snowballPos, &this->actor.world.pos);
        NvMmSnowman_SpawnBigSnowballFragmentEffects(this, play);
    } else if (this->actor.colChkInfo.health != 0) {
        this->collider.base.acFlags |= AC_ON;
        NvMmSnowman_SetupSubmerge(this, play);
    } else {
        NvMmSnowman_SetupDead(this);
    }
}

static void NvMmSnowman_SetupDead(NvMmSnowman* this) {
    this->drawDmgEffAlpha = 0.0f;
    this->actionFunc = NvMmSnowman_Dead;
}

/** Burst into snow: fragments, dust, a drop. */
static void NvMmSnowman_Dead(NvMmSnowman* this, PlayState* play) {
    static Vec3f sAccel = { 0.0f, -0.5f, 0.0f };
    Vec3f velocity, pos;
    s16 altitude, azimuth;
    f32 speed;
    s32 i;

    for (i = 0; i < 15; i++) {
        altitude = Rand_S16Offset(0x1000, 0x3000);
        azimuth = (Rand_Next() >> 0x10);
        speed = Rand_ZeroFloat(2.0f) + 4.0f;
        velocity.x = (speed * Math_CosS(altitude)) * Math_SinS(azimuth);
        velocity.y = speed * Math_SinS(altitude);
        velocity.z = (speed * Math_CosS(altitude)) * Math_CosS(azimuth);
        pos.x = (Rand_ZeroFloat(6.0f) * velocity.x) + this->actor.world.pos.x;
        pos.y = (Rand_ZeroFloat(3.0f) * velocity.y) + this->actor.world.pos.y;
        pos.z = (Rand_ZeroFloat(6.0f) * velocity.z) + this->actor.world.pos.z;
        EffectSsHahen_Spawn(play, &pos, &velocity, &sAccel, 0,
                            Rand_S16Offset((((i % 3) * 20) + 20), (((i % 3) * 10) + 10)), OBJECT_GAMEPLAY_KEEP, 20,
                            (Gfx*)sSnowballFragmentDLs[i % 3]);
    }
    EffectSsDust_Spawn(play, 0, &this->actor.world.pos, &sZeroVec, &sZeroVec, &sDustPrimColor, &sDustEnvColor, 500,
                       30, 10, 0);
    SoundSource_PlaySfxAtFixedWorldPos(play, &this->actor.world.pos, 30, NV_MM_SE_EN_YMAJIN_DEAD_BREAK);
    Item_DropCollectibleRandom(play, &this->actor, &this->actor.world.pos, 0x60);
    NvMmSnowman_Log(this, "dead");
    if (EN_SNOWMAN_GET_TYPE(&this->actor) == EN_SNOWMAN_TYPE_SPLIT) {
        NvMmSnowman_SetupSplitDoNothing(this);
    } else {
        Actor_Kill(&this->actor);
    }
}

/**
 * A split Eeno out of play (not drawn, not hit) but kept until all three are, then all three gone.
 */
static void NvMmSnowman_SetupSplitDoNothing(NvMmSnowman* this) {
    this->collider.base.acFlags &= ~AC_HIT;
    this->actor.draw = NULL;
    if (this->combineState == EN_SNOWMAN_COMBINE_STATE_ACTIVE) {
        this->combineState = EN_SNOWMAN_COMBINE_STATE_NO_ABSORPTION;
    }
    this->actor.flags &= ~(ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_UPDATE_CULLING_DISABLED);
    if ((this->actor.parent != NULL) &&
        (((NvMmSnowman*)this->actor.parent)->actionFunc == NvMmSnowman_SplitDoNothing)) {
        if ((this->actor.child != NULL) &&
            (((NvMmSnowman*)this->actor.child)->actionFunc == NvMmSnowman_SplitDoNothing)) {
            NvMmSnowman_SetupKill((NvMmSnowman*)this->actor.parent);
            NvMmSnowman_SetupKill((NvMmSnowman*)this->actor.child);
            Actor_Kill(&this->actor);
        }
    }
    this->actionFunc = NvMmSnowman_SplitDoNothing;
}

static void NvMmSnowman_SplitDoNothing(NvMmSnowman* this, PlayState* play) {
}

static void NvMmSnowman_SetupKill(NvMmSnowman* this) {
    this->collider.base.acFlags &= ~(AC_ON | AC_HIT);
    this->collider.base.ocFlags1 &= ~(OC1_ON | OC1_HIT);
    this->actionFunc = NvMmSnowman_Kill;
}

static void NvMmSnowman_Kill(NvMmSnowman* this, PlayState* play) {
    Actor_Kill(&this->actor);
}

/** A small split Eeno put out from a big one's spot, at yRot. */
static void NvMmSnowman_CreateSplitEeno(NvMmSnowman* this, Vec3f* basePos, s32 yRot) {
    this->actor.flags |= ACTOR_FLAG_ATTENTION_ENABLED;
    Actor_SetScale(&this->actor, 0.01f);
    this->actor.shape.rot.y = yRot;
    this->actor.world.rot.y = this->actor.shape.rot.y;
    this->combineState = EN_SNOWMAN_COMBINE_STATE_NONE;
    this->actor.colChkInfo.health = 2;
    this->eenoScale = 1.0f;
    this->actor.world.pos.x = (Math_SinS(yRot) * 40.0f) + basePos->x;
    this->actor.world.pos.y = basePos->y;
    this->actor.world.pos.z = (Math_CosS(yRot) * 40.0f) + basePos->z;
    this->combineTimer = 600;
    this->actor.params = EN_SNOWMAN_TYPE_SPLIT;
    this->actor.flags &= ~ACTOR_FLAG_HOOKSHOT_PULLS_PLAYER;
    this->collider.base.ocFlags1 |= OC1_ON;
    this->collider.base.acFlags &= ~AC_ON;
    NvMmSnowman_SetupMoveSnowPile(this);
}

/** The smaller one taken into the bigger: it shrinks away, the bigger grows. */
static void NvMmSnowman_AbsorbEeno(NvMmSnowman* smallerEeno, NvMmSnowman* largerEeno) {
    Audio_PlayActorSound2(&largerEeno->actor, NV_MM_SE_EN_YMAJIN_UNITE);
    largerEeno->fwork.targetScaleDuringCombine += 0.005f;
    smallerEeno->combineState = EN_SNOWMAN_COMBINE_STATE_BEING_ABSORBED_OR_DONE;
    smallerEeno->collider.base.ocFlags1 &= ~OC1_HIT;
    smallerEeno->collider.base.acFlags &= ~AC_HIT;
    smallerEeno->collider.base.ocFlags1 &= ~OC1_ON;
    smallerEeno->collider.base.acFlags &= ~AC_ON;
    smallerEeno->fwork.targetScaleDuringCombine = 0.0f;
}

static void NvMmSnowman_SetupCombine(NvMmSnowman* this, PlayState* play, Vec3f* combinePos) {
    if (this->actor.colChkInfo.health == 0) {
        this->combineState = EN_SNOWMAN_COMBINE_STATE_NO_ABSORPTION;
    } else {
        this->actor.flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED;
        Math_Vec3f_Copy(&this->combinePos, combinePos);
        this->combineState = EN_SNOWMAN_COMBINE_STATE_ACTIVE;
        if (this->actionFunc != NvMmSnowman_Submerge) {
            this->combineTimer = 400;
            this->fwork.targetScaleDuringCombine = 0.01f;
        }
        if (this->actor.draw == NvMmSnowman_DrawSnowPile) {
            this->actor.speedXZ = 3.0f;
            this->actionFunc = NvMmSnowman_Combine;
        } else {
            this->isHoldingSnowball = false;
            this->actor.speedXZ = 0.0f;
            NvMmSnowman_SetupSubmerge(this, play);
        }
    }
}

/** The split ones gathering to become a big one again, taking each other in. */
static void NvMmSnowman_Combine(NvMmSnowman* this, PlayState* play) {
    NvMmSnowman* parent;
    NvMmSnowman* child;

    SkelAnime_Update(&this->snowPileSkelAnime);
    parent = (NvMmSnowman*)this->actor.parent;
    child = (NvMmSnowman*)this->actor.child;
    Math_ScaledStepToS(&this->actor.shape.rot.y, Actor_WorldYawTowardPoint(&this->actor, &this->combinePos), 0x1000);
    this->actor.world.rot.y = this->actor.shape.rot.y;
    if (this->combineState == EN_SNOWMAN_COMBINE_STATE_ACTIVE) {
        if (this->collider.base.ocFlags1 & OC1_HIT) {
            if ((this->collider.base.oc == this->actor.parent) &&
                (parent->combineState == EN_SNOWMAN_COMBINE_STATE_ACTIVE)) {
                if (this->actor.scale.x < this->actor.parent->scale.x) {
                    NvMmSnowman_AbsorbEeno(this, parent);
                } else {
                    NvMmSnowman_AbsorbEeno(parent, this);
                }
            } else if ((this->collider.base.oc == this->actor.child) &&
                       (child->combineState == EN_SNOWMAN_COMBINE_STATE_ACTIVE)) {
                if (this->actor.scale.x < this->actor.child->scale.x) {
                    NvMmSnowman_AbsorbEeno(this, child);
                } else {
                    NvMmSnowman_AbsorbEeno(child, this);
                }
            }
        }
        if (parent->combineState == EN_SNOWMAN_COMBINE_STATE_NO_ABSORPTION) {
            NvMmSnowman_AbsorbEeno(parent, this);
        }
        if (child->combineState == EN_SNOWMAN_COMBINE_STATE_NO_ABSORPTION) {
            NvMmSnowman_AbsorbEeno(child, this);
        }
    }
    if ((this->combineTimer == 0) && (parent->fwork.targetScaleDuringCombine > 0.0f) &&
        (child->fwork.targetScaleDuringCombine > 0.0f) && (this->fwork.targetScaleDuringCombine < 0.011f) &&
        (this->combineState != EN_SNOWMAN_COMBINE_STATE_BEING_ABSORBED_OR_DONE)) {
        this->combineState = EN_SNOWMAN_COMBINE_STATE_NO_ABSORPTION;
        this->fwork.targetScaleDuringCombine = 0.0f;
    }
    if (Actor_WorldDistXZToPoint(&this->actor, &this->combinePos) < 20.0f) {
        this->actor.speedXZ = 0.0f;
    }
    if (Math_StepToF(&this->actor.scale.x, this->fwork.targetScaleDuringCombine, 0.0005f)) {
        if (this->fwork.targetScaleDuringCombine < 0.01f) {
            NvMmSnowman_SetupSplitDoNothing(this);
        } else if (this->fwork.targetScaleDuringCombine > 0.018f) {
            Actor_SetScale(&this->actor, 0.02f);
            this->actor.params = EN_SNOWMAN_TYPE_LARGE;
            this->actor.flags |= ACTOR_FLAG_HOOKSHOT_PULLS_PLAYER;
            this->collider.base.ocFlags1 |= OC1_ON;
            this->combineState = EN_SNOWMAN_COMBINE_STATE_BEING_ABSORBED_OR_DONE;
            this->eenoScale = 2.0f;
            NvMmSnowman_Log(this, "whole again");
            NvMmSnowman_SetupMoveSnowPile(this);
        }
    }
    this->actor.scale.y = this->actor.scale.x;
    this->actor.scale.z = this->actor.scale.x;
}

static void NvMmSnowman_UpdateDamage(NvMmSnowman* this, PlayState* play) {
    if (!(this->collider.base.acFlags & AC_HIT)) {
        return;
    }
    this->collider.base.acFlags &= ~AC_HIT;
    if (!NvMmEnemy_TakeDamage(&this->actor, &this->collider.info, sDamageTable)) {
        return;
    }
    NvMmEnemy_SetDropFlag(&this->actor, &this->collider.info);
    if ((this->actor.colChkInfo.damageEffect != EN_SNOWMAN_DMGEFF_HOOKSHOT) ||
        (EN_SNOWMAN_GET_TYPE(&this->actor) != EN_SNOWMAN_TYPE_LARGE)) {
        if (this->actor.colChkInfo.damageEffect == EN_SNOWMAN_DMGEFF_MELT) {
            Enemy_StartFinishingBlow(play, &this->actor);
            Actor_ApplyDamage(&this->actor);
            NvMmSnowman_SetupMelt(this);
        } else {
            if ((this->actionFunc == NvMmSnowman_MoveSnowPile) || (this->actionFunc == NvMmSnowman_Combine)) {
                NvMmSnowman_SetupEmerge(this, play);
            } else if (this->actor.colChkInfo.damageEffect == EN_SNOWMAN_DMGEFF_STUN) {
                Actor_SetColorFilter(&this->actor, 0, 255, 0, 40);
                Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_COMMON_FREEZE);
                NvMmSnowman_SetupStun(this);
            } else if (this->actor.colChkInfo.damageEffect == EN_SNOWMAN_DMGEFF_ELECTRIC_STUN) {
                Actor_SetColorFilter(&this->actor, 0, 255, 0, 40);
                this->drawDmgEffScale = 0.55f;
                this->drawDmgEffAlpha = 2.0f;
                this->drawDmgEffType = NV_MM_DMGEFF_ELECTRIC_SPARKS_LARGE;
                Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_COMMON_FREEZE);
                NvMmSnowman_SetupStun(this);
            } else if (EN_SNOWMAN_GET_TYPE(&this->actor) == EN_SNOWMAN_TYPE_LARGE) {
                if (this->isHoldingSnowball == true) {
                    this->isHoldingSnowball = false;
                    NvMmSnowman_SpawnBigSnowballFragmentEffects(this, play);
                }
                NvMmSnowman_SetupDamaged(this);
            } else {
                if (Actor_ApplyDamage(&this->actor) == 0) {
                    Enemy_StartFinishingBlow(play, &this->actor);
                }
                NvMmSnowman_SetupDamaged(this);
            }
        }
        if (this->actor.colChkInfo.damageEffect == EN_SNOWMAN_DMGEFF_LIGHT_ORB) {
            // (MM's En_Clear_Tag light rays aren't here yet)
            this->drawDmgEffScale = 0.55f;
            this->drawDmgEffAlpha = 4.0f;
            this->drawDmgEffType = NV_MM_DMGEFF_LIGHT_ORBS;
        }
    }
}

void NvMmSnowman_Update(Actor* thisx, PlayState* play) {
    NvMmSnowman* this = (NvMmSnowman*)thisx;
    f32 wallCheckRadius;

    if (this->actionFunc == NvMmSnowman_SplitDoNothing) {
        return;
    }
    DECR(this->combineTimer);
    NvMmSnowman_UpdateDamage(this, play);
    this->actionFunc(this, play);
    if (this->actionFunc == NvMmSnowman_Kill) {
        return;
    }
    Actor_MoveXZGravity(thisx);
    if ((EN_SNOWMAN_GET_TYPE(thisx) == EN_SNOWMAN_TYPE_LARGE) && (this->actionFunc == NvMmSnowman_ReadySnowball)) {
        wallCheckRadius = (this->skelAnime.curFrame * (1.0f / 60.0f)) + 1.0f;
        wallCheckRadius = CLAMP_MAX(wallCheckRadius, 1.3f);
        wallCheckRadius *= this->collider.dim.radius;
    } else {
        wallCheckRadius = this->collider.dim.radius;
    }
    Actor_UpdateBgCheckInfo(play, thisx, 30.0f, wallCheckRadius, 0.0f, 1 | 4 | 8 | 0x10);
    if ((thisx->floorPoly != NULL) && (COLPOLY_GET_NORMAL(thisx->floorPoly->normal.y) < 0.7f)) {
        // too steep: back where it was, turning away down the slope
        Math_Vec3f_Copy(&thisx->world.pos, &thisx->prevPos);
        if (!this->turningOnSteepSlope) {
            this->snowPileTargetRotY = Math_Atan2S(COLPOLY_GET_NORMAL(thisx->floorPoly->normal.z),
                                                   COLPOLY_GET_NORMAL(thisx->floorPoly->normal.x));
            this->turningOnSteepSlope = true;
        }
    } else {
        NvMmSnowman_TiltToFloor(thisx, thisx->shape.rot.y, &thisx->shape.rot);
    }
    Collider_UpdateCylinder(thisx, &this->collider);
    if (this->collider.base.acFlags & AC_ON) {
        CollisionCheck_SetAC(play, &play->colChkCtx, &this->collider.base);
    }
    CollisionCheck_SetOC(play, &play->colChkCtx, &this->collider.base);
    if (thisx->draw == NvMmSnowman_Draw) {
        Actor_SetFocus(thisx, thisx->scale.y * 1800.0f);
    } else {
        Actor_SetFocus(thisx, thisx->scale.y * 720.0f);
    }
    if (this->drawDmgEffAlpha > 0.0f) {
        Math_StepToF(&this->drawDmgEffAlpha, 0.0f, 0.05f);
        this->drawDmgEffScale = (this->drawDmgEffAlpha + 1.0f) * 0.275f;
        this->drawDmgEffScale = CLAMP_MAX(this->drawDmgEffScale, 0.55f);
    }
}

/** A snowball in flight: broken on anything it meets. */
static void NvMmSnowman_UpdateSnowball(Actor* thisx, PlayState* play) {
    NvMmSnowman* this = (NvMmSnowman*)thisx;
    s16 scale;
    s32 i;

    if (this->work.timer > 0) {
        this->work.timer--;
    } else {
        this->collider.base.ocFlags1 |= OC1_ON;
    }
    if ((thisx->bgCheckFlags & BGCHECKFLAG_WALL) || (thisx->bgCheckFlags & BGCHECKFLAG_GROUND) ||
        (thisx->bgCheckFlags & BGCHECKFLAG_CEILING) || (this->collider.base.atFlags & AT_HIT) ||
        (this->collider.base.acFlags & AC_HIT) || (this->collider.base.ocFlags1 & OC1_HIT)) {
        if (EN_SNOWMAN_GET_TYPE(thisx) == EN_SNOWMAN_TYPE_SMALL_SNOWBALL) {
            scale = 10;
            for (i = 0; i < 3; i++) {
                EffectSsHahen_SpawnBurst(play, &thisx->world.pos, 5.0f, 0, scale, scale >> 1, 3, OBJECT_GAMEPLAY_KEEP,
                                         20, (Gfx*)sSnowballFragmentDLs[i]);
                scale *= 2;
            }
            EffectSsDust_Spawn(play, 0, &thisx->world.pos, &sZeroVec, &sZeroVec, &sDustPrimColor, &sDustEnvColor, 500,
                               30, 10, 0);
            SoundSource_PlaySfxAtFixedWorldPos(play, &thisx->world.pos, 20, NV_MM_SE_EV_SMALL_SNOWBALL_BROKEN);
        } else {
            Math_Vec3f_Copy(&this->snowballPos, &thisx->world.pos);
            NvMmSnowman_SpawnBigSnowballFragmentEffects(this, play);
            SoundSource_PlaySfxAtFixedWorldPos(play, &thisx->world.pos, 20, NV_MM_SE_EV_SNOWBALL_BROKEN);
        }
        if (getenv("NV_LOG") != NULL) {
            printf("NVMM eeno: snowball broken (%s%s)\n", (this->collider.base.atFlags & AT_HIT) ? "hit " : "",
                   (thisx->bgCheckFlags & BGCHECKFLAG_GROUND) ? "ground" : "");
            fflush(stdout);
        }
        SoundSource_PlaySfxAtFixedWorldPos(play, &thisx->world.pos, 20, NV_MM_SE_IT_REFLECTION_WOOD);
        Actor_Kill(thisx);
        return;
    }
    thisx->shape.rot.x += 0xF00;
    Actor_MoveXZGravity(thisx);
    Actor_UpdateBgCheckInfo(play, thisx, 30.0f, this->collider.dim.radius * 0.6f,
                            this->collider.dim.height - this->collider.dim.yShift, 1 | 2 | 4 | 8 | 0x10);
    Collider_UpdateCylinder(thisx, &this->collider);
    CollisionCheck_SetAT(play, &play->colChkCtx, &this->collider.base);
    CollisionCheck_SetAC(play, &play->colChkCtx, &this->collider.base);
    CollisionCheck_SetOC(play, &play->colChkCtx, &this->collider.base);
}

static s8 sLimbToBodyParts[EENO_LIMB_MAX] = {
    BODYPART_NONE, // EENO_LIMB_NONE
    BODYPART_NONE, // EENO_LIMB_ROOT
    BODYPART_NONE, // EENO_LIMB_BODY_TOP
    BODYPART_NONE, // EENO_LIMB_LEFT_EYE
    BODYPART_NONE, // EENO_LIMB_RIGHT_EYE
    BODYPART_NONE, // EENO_LIMB_LEFT_UPPER_ARM
    0,             // EENO_LIMB_LEFT_FOREARM
    1,             // EENO_LIMB_LEFT_HAND
    BODYPART_NONE, // EENO_LIMB_RIGHT_UPPER_ARM
    2,             // EENO_LIMB_RIGHT_FOREARM
    3,             // EENO_LIMB_RIGHT_HAND
    4,             // EENO_LIMB_BODY_BOTTOM
};

// the last five body parts: the bottom limb's, each offset
static Vec3f sBodyBottomBodyPartOffsets[] = {
    { 2000.0f, 3000.0f, 0.0f }, { 2000.0f, -2000.0f, 0.0f }, { 3000.0f, 0.0f, 0.0f },
    { 1000.0f, 0.0f, 3000.0f }, { 1000.0f, 0.0f, -3000.0f },
};

static void NvMmSnowman_PostLimbDraw(PlayState* play, s32 limbIndex, Gfx** dList, Vec3s* rot, void* thisx) {
    NvMmSnowman* this = (NvMmSnowman*)thisx;
    s32 i;

    if (sLimbToBodyParts[limbIndex] != BODYPART_NONE) {
        if (sLimbToBodyParts[limbIndex] == EN_SNOWMAN_BODYPART_4) {
            for (i = 0; i < ARRAY_COUNT(sBodyBottomBodyPartOffsets); i++) {
                Matrix_MultVec3f(&sBodyBottomBodyPartOffsets[i], &this->bodyPartsPos[EN_SNOWMAN_BODYPART_4 + i]);
            }
        } else {
            Matrix_MultVec3f(&sZeroVec, &this->bodyPartsPos[sLimbToBodyParts[limbIndex]]);
        }
    }
    if ((limbIndex == EENO_LIMB_RIGHT_HAND) && (this->isHoldingSnowball == true)) {
        OPEN_DISPS(play->state.gfxCtx);
        if (EN_SNOWMAN_GET_TYPE(&this->actor) != EN_SNOWMAN_TYPE_LARGE) {
            Matrix_Translate(800.0f, -600.0f, 0.0f, MTXMODE_APPLY);
        } else {
            Matrix_Translate(300.0f, -2300.0f, -1900.0f, MTXMODE_APPLY);
            Matrix_Scale(0.3f, 0.3f, 0.3f, MTXMODE_APPLY);
        }
        gSPMatrix(POLY_OPA_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
        gSPDisplayList(POLY_OPA_DISP++, (Gfx*)sSnowballDLs[EN_SNOWMAN_GET_TYPE(&this->actor)]);
        CLOSE_DISPS(play->state.gfxCtx);
        Matrix_MultVec3f(&sZeroVec, &this->snowballPos);
    }
}

void NvMmSnowman_Draw(Actor* thisx, PlayState* play) {
    NvMmSnowman* this = (NvMmSnowman*)thisx;

    Gfx_SetupDL_25Opa(play->state.gfxCtx);
    SkelAnime_DrawFlexOpa(play, this->skelAnime.skeleton, this->skelAnime.jointTable, this->skelAnime.dListCount, NULL,
                          NvMmSnowman_PostLimbDraw, &this->actor);
    NvMmEnemy_DrawDamageEffects(play, thisx, this->bodyPartsPos, EN_SNOWMAN_BODYPART_MAX,
                                this->drawDmgEffScale * this->eenoScale, 0.0f, this->drawDmgEffAlpha,
                                this->drawDmgEffType);
}

static void NvMmSnowman_DrawSnowPile(Actor* thisx, PlayState* play) {
    NvMmSnowman* this = (NvMmSnowman*)thisx;

    Gfx_SetupDL_25Opa(play->state.gfxCtx);
    SkelAnime_DrawFlexOpa(play, this->snowPileSkelAnime.skeleton, this->snowPileSkelAnime.jointTable,
                          this->snowPileSkelAnime.dListCount, NULL, NULL, &this->actor);
}

static void NvMmSnowman_DrawSnowball(Actor* thisx, PlayState* play) {
    Gfx_DrawDListOpa(play, (Gfx*)sSnowballDLs[EN_SNOWMAN_GET_TYPE(thisx) - EN_SNOWMAN_TYPE_SMALL_SNOWBALL]);
}
