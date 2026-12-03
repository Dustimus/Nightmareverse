/*
 * Nightmareverse: Majora's Mask's field grass, from MM's Obj_Grass_Unit, Obj_Grass and Obj_Grass_Carry
 * (zeldaret/mm), ported closely (mm/README.md "The field grass"). Termina Field's tall grass is these:
 * - Obj_Grass_Unit (MM id 0x10D, placed): a patch, MM's two patterns (a ring of eight round one, or
 *   twelve scattered), each blade put on the floor under it, and handed to the room's one grass manager;
 * - Obj_Grass (0x10B): the manager, drawing every blade (MM's own model, the blade from the overlay's
 *   display list on gameplay_field_keep's texture and vertices, fading out from 1080 to 1180 away) and
 *   checking only the twenty nearest Link for being cut (four nearest patches), the nearest ones
 *   swaying (MM's distortion matrices);
 * - Obj_Grass_Carry (0x10C): the blade Link pulls up and carries (two, taking turns), thrown and broken.
 * A cut or thrown blade drops from its patch's drop table and is gone till the room comes back.
 *
 * Adapted from MM:
 * - what cuts it is OoT's weapons (OoT's own grass's damage flags, as z_nv_mm_kusa.c takes them), its
 *   random drop OoT's random drop table at the same index (as the bushes', MM's own tables aren't over);
 * - MM resets its statics as its overlay unloads, right after a room's patches have all handed in: here
 *   when a patch starts in another frame (a room's patches all start together), so each room load gets
 *   its own manager, as MM;
 * - the overlay's display lists are written out below (MM's gObjGrass_D_809AA9F0/AA68/AAE0: the opaque
 *   and translucent setups and the blade);
 * - MM's culling test (func_809A9110) takes the projection's diagonal from OoT's view's projection;
 * - MM's BgCheck_EntityRaycastFloor5 is OoT's Floor4; OoT's Lights_BindAll and Matrix_Get/Put.
 */
#include "global.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "overlays/effects/ovl_Effect_Ss_Kakera/z_eff_ss_kakera.h"

#define FIELD(name) ("__OTR__mm/objects/gameplay_field_keep/" name)
#define KEEP(name) ((Gfx*)("__OTR__mm/objects/gameplay_keep/" name))

#define MM_OBJ_GRASS 0x10B
#define MM_OBJ_GRASS_CARRY 0x10C

#define OBJGRASSUNIT_GET_DROPTABLE(thisx) (((thisx)->params >> 8) & 0x1F)
#define OBJGRASSUNIT_GET_PATTERN(thisx) ((thisx)->params & 1)

#define OBJ_GRASS_NEAREST_GROUP_MAX 4
#define OBJ_GRASS_NEAREST_ELEM_MAX 20
#define OBJ_GRASS_GROUP_ELEM_COUNT_MAX 12
#define OBJ_GRASS_GROUP_DRAW 1
#define OBJ_GRASS_ELEM_DRAW 1
#define OBJ_GRASS_ELEM_ANIM 2
#define OBJ_GRASS_ELEM_REMOVED 4
#define OBJ_GRASS_ELEM_UNDERWATER 8

s32 NvMmActor_Id(s32 mmId);

typedef struct {
    f32 distance;
    s16 angle;
} NvVecPolar;

typedef struct ObjGrassElement {
    Vec3f pos;
    s16 rotY;
    s8 dropTable;
    u8 flags;
    u8 alpha;
} ObjGrassElement;

typedef struct {
    Vec3f homePos;
    ObjGrassElement elements[OBJ_GRASS_GROUP_ELEM_COUNT_MAX];
    s16 count;
    u8 flags;
} ObjGrassGroup;

typedef struct {
    ColliderCylinder collider;
    ObjGrassElement* entity;
} ObjGrassCollider;

struct NvMmGrassCarry;

typedef struct NvMmGrass {
    Actor actor;
    ObjGrassGroup grassGroups[40];
    s16 activeGrassGroups;
    ObjGrassCollider grassElemColliders[OBJ_GRASS_NEAREST_ELEM_MAX];
    MtxF distortionMtx[OBJ_GRASS_GROUP_ELEM_COUNT_MAX];
    s16 unk_3288;
    s16 unk_328A;
    s16 unk_328C;
    s16 unk_328E;
    s16 unk_3290;
    s16 activeGrassCarry;
    ObjGrassElement* carryGrassElem;
    struct NvMmGrassCarry* grassCarry[2];
} NvMmGrass;

typedef void (*NvMmGrassCarryFunc)(struct NvMmGrassCarry*, PlayState*);

typedef struct NvMmGrassCarry {
    Actor actor;
    ColliderCylinder collider;
    NvMmGrass* grassManager;
    ObjGrassElement* grassElem;
    s16 dropTable;
    s16 fallTimer;
    NvMmGrassCarryFunc actionFunc;
} NvMmGrassCarry;

const size_t gNvMmGrassUnitSize = sizeof(Actor);
const size_t gNvMmGrassSize = sizeof(NvMmGrass);
const size_t gNvMmGrassCarrySize = sizeof(NvMmGrassCarry);

static Vec3f sUnitDirections[] = {
    { 0.0f, 0.7071f, 0.7071f },
    { 0.7071f, 0.7071f, 0.0f },
    { 0.0f, 0.7071f, -0.7071f },
    { -0.7071f, 0.7071f, 0.0f },
};

static s16 sFragmentScales[] = { 108, 102, 96, 84, 66, 55, 42, 38 };

/* ---------------------------------------------------------------------------------------------- */
/* The blade's model (MM's ovl_Obj_Grass display lists)                                           */

static const char sBladeTex[] = FIELD("gameplay_field_keepTex_007010");
static char sBladeVtx[] = FIELD("gameplay_field_keepVtx_007810");

/** gObjGrass_D_809AA9F0 / _809AAA68: the setup (opaque, or translucent by the primitive alpha). */
static Gfx* NvMmGrass_Setup(Gfx* g, s32 xlu) {
    gDPPipeSync(g++);
    gDPSetTextureLUT(g++, G_TT_NONE);
    gSPTexture(g++, 0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON);
    gDPLoadTextureBlock(g++, sBladeTex, G_IM_FMT_RGBA, G_IM_SIZ_16b, 32, 32, 0, G_TX_NOMIRROR | G_TX_CLAMP,
                        G_TX_NOMIRROR | G_TX_CLAMP, 5, 5, G_TX_NOLOD, G_TX_NOLOD);
    if (xlu) {
        gDPSetCombine(g++, 0x127E03, 0xFF0FF3FF);
        gDPSetRenderMode(g++, 0xC81049D8, 0);
    } else {
        gDPSetCombine(g++, 0x127E03, 0xFFFFF3F8);
        gDPSetRenderMode(g++, 0xC8113078, 0);
    }
    gSPGeometryMode(g++, G_TEXTURE_GEN | G_TEXTURE_GEN_LINEAR | G_CULL_BACK, 0);
    gSPGeometryMode(g++, 0, G_FOG | G_LIGHTING);
    return g;
}

/** gObjGrass_D_809AAAE0: the blade. */
static Gfx* NvMmGrass_Blade(Gfx* g) {
    gSPVertex(g++, sBladeVtx, 9, 0);
    gSP2Triangles(g++, 0, 1, 2, 0, 3, 4, 5, 0);
    gSP1Triangle(g++, 6, 7, 8, 0);
    return g;
}

/* ---------------------------------------------------------------------------------------------- */
/* Obj_Grass_Unit                                                                                 */

static NvVecPolar sGrassPatternCircle[] = {
    { 0.0f, 0x0000 },  { 80.0f, 0x0000 }, { 80.0f, 0x2000 }, { 80.0f, 0x4000 }, { 80.0f, 0x6000 },
    { 80.0f, 0x8000 }, { 80.0f, 0xA000 }, { 80.0f, 0xC000 }, { 80.0f, 0xE000 },
};

static NvVecPolar sGrassPatternMixed[] = {
    { 40.0f, 0x0666 }, { 40.0f, 0x2CCC }, { 40.0f, 0x5999 }, { 40.0f, 0x8667 }, { 20.0f, 0xC000 }, { 80.0f, 0x1333 },
    { 80.0f, 0x4000 }, { 80.0f, 0x6CCC }, { 80.0f, 0x9334 }, { 80.0f, 0xACCD }, { 80.0f, 0xC667 }, { 60.0f, 0xE000 },
};

typedef struct {
    s32 count;
    NvVecPolar* positions;
} ObjGrassUnitPattern;

static ObjGrassUnitPattern sGrassPatterns[2] = {
    { ARRAY_COUNT(sGrassPatternCircle), sGrassPatternCircle },
    { ARRAY_COUNT(sGrassPatternMixed), sGrassPatternMixed },
};

static NvMmGrass* sGrassManager = NULL;
static NvMmGrassCarry* sGrassCarry0 = NULL;
static NvMmGrassCarry* sGrassCarry1 = NULL;
static s32 sInitialized = false;
static u32 sUnitFrame;
static PlayState* sUnitPlay;

/** MM's ObjGrassUnit_Reset (as its overlay unloads). */
static void NvMmGrassUnit_Reset(void) {
    sGrassManager = NULL;
    sGrassCarry0 = NULL;
    sGrassCarry1 = NULL;
    sInitialized = false;
}

static s32 NvMmGrassUnit_SpawnManager(Actor* this, PlayState* play) {
    sGrassManager = (NvMmGrass*)Actor_Spawn(&play->actorCtx, play, NvMmActor_Id(MM_OBJ_GRASS), 0.0f, 0.0f, 0.0f, 0, 0,
                                            0, -1);
    if (sGrassManager != NULL) {
        sGrassManager->actor.room = this->room;
        return true;
    }
    return false;
}

static NvMmGrassCarry* NvMmGrassUnit_SpawnCarry(Actor* this, PlayState* play, s32 params) {
    NvMmGrassCarry* carry = (NvMmGrassCarry*)Actor_Spawn(&play->actorCtx, play, NvMmActor_Id(MM_OBJ_GRASS_CARRY), 0.0f,
                                                         0.0f, 0.0f, 0, 0, 0, params);

    if (carry != NULL) {
        carry->actor.room = this->room;
    }
    return carry;
}

static s32 NvMmGrassUnit_IsUnderwater(PlayState* play, Vec3f* pos) {
    WaterBox* waterBox;
    f32 waterSurface;

    return WaterBox_GetSurface1(play, &play->colCtx, pos->x, pos->z, &waterSurface, &waterBox) &&
           (pos->y < waterSurface);
}

void NvMmGrassUnit_Init(Actor* this, PlayState* play) {
    ObjGrassGroup* grassGroup;
    NvMmGrass* grassManager;
    f32 homePosYSum;
    f32 tmp;
    s32 i;
    NvVecPolar* grassPos;
    CollisionPoly* poly;
    s32 bgId;
    ObjGrassElement* grassElem;
    ObjGrassUnitPattern* grassPattern;
    s8 dropTable = OBJGRASSUNIT_GET_DROPTABLE(this);

    if ((sUnitPlay != play) || (sUnitFrame != play->state.frames)) { // (a new room's patches: MM's overlay reset)
        NvMmGrassUnit_Reset();
        sUnitPlay = play;
        sUnitFrame = play->state.frames;
    }
    if ((sGrassManager == NULL) && !NvMmGrassUnit_SpawnManager(this, play)) {
        Actor_Kill(this);
        return;
    }
    if ((sGrassCarry0 == NULL) && ((sGrassCarry0 = NvMmGrassUnit_SpawnCarry(this, play, 0)) != NULL)) {
        sGrassCarry0->grassManager = sGrassManager;
    }
    if ((sGrassCarry1 == NULL) && ((sGrassCarry1 = NvMmGrassUnit_SpawnCarry(this, play, 1)) != NULL)) {
        sGrassCarry1->grassManager = sGrassManager;
    }
    if (!sInitialized && (sGrassManager != NULL) && (sGrassCarry0 != NULL) && (sGrassCarry1 != NULL)) {
        if (getenv("NV_LOG") != NULL) {
            printf("NVMM field grass: the room's manager and its two carried blades\n");
            fflush(stdout);
        }
        sInitialized = true;
        sGrassManager->grassCarry[0] = sGrassCarry0;
        sGrassManager->grassCarry[1] = sGrassCarry1;
        sGrassCarry0->grassManager = sGrassManager;
        sGrassCarry1->grassManager = sGrassManager;
    }

    grassManager = sGrassManager;
    if (sGrassManager->activeGrassGroups >= ARRAY_COUNT(sGrassManager->grassGroups)) {
        Actor_Kill(this);
        return;
    }

    homePosYSum = 0.0f;
    grassGroup = &grassManager->grassGroups[sGrassManager->activeGrassGroups];
    grassGroup->count = 0;
    grassPattern = &sGrassPatterns[OBJGRASSUNIT_GET_PATTERN(this)];

    for (i = 0; i < grassPattern->count; i++) {
        grassElem = &grassGroup->elements[grassGroup->count];
        grassPos = &grassPattern->positions[i];

        grassElem->pos.x = this->home.pos.x + (Math_CosS(this->home.rot.y + grassPos->angle) * grassPos->distance);
        grassElem->pos.y = this->home.pos.y + 100.0f;
        grassElem->pos.z = this->home.pos.z + (Math_SinS(this->home.rot.y + grassPos->angle) * grassPos->distance);
        grassElem->pos.y = BgCheck_EntityRaycastFloor4(&play->colCtx, &poly, &bgId, this, &grassElem->pos);
        tmp = grassElem->pos.y - this->home.pos.y;
        if ((fabsf(tmp) < 80.0f) && (grassElem->pos.y > BGCHECK_Y_MIN)) {
            grassGroup->count++;
            grassElem->rotY = (s16)(Rand_Next() >> 0x10);
            grassElem->dropTable = dropTable;
            grassElem->flags = 0;
            if (NvMmGrassUnit_IsUnderwater(play, &grassElem->pos)) {
                grassElem->flags |= OBJ_GRASS_ELEM_UNDERWATER;
            }
            homePosYSum += grassElem->pos.y;
        }
    }

    if (grassGroup->count > 0) {
        grassManager->activeGrassGroups++;
        grassGroup->homePos.x = this->home.pos.x;
        grassGroup->homePos.y = (homePosYSum / grassGroup->count);
        grassGroup->homePos.z = this->home.pos.z;
    }
    Actor_Kill(this);
}

void NvMmGrassUnit_Destroy(Actor* thisx, PlayState* play) {
}

void NvMmGrassUnit_Update(Actor* thisx, PlayState* play) {
}

/* ---------------------------------------------------------------------------------------------- */
/* Obj_Grass                                                                                      */

static ObjGrassGroup* sNearestGrassGroups[OBJ_GRASS_NEAREST_GROUP_MAX];
static f32 sNearestGrassGroupsDist[OBJ_GRASS_NEAREST_GROUP_MAX];
static ObjGrassElement* sNearestGrassElements[OBJ_GRASS_NEAREST_ELEM_MAX];
static f32 sNearestGrassElementsDistSq[OBJ_GRASS_NEAREST_ELEM_MAX];

// MM's size; what cuts it OoT's own grass's (z_nv_mm_kusa.c)
static ColliderCylinderInit sGrassCylinderInit = {
    { COLTYPE_NONE, AT_NONE, AC_ON | AC_TYPE_PLAYER, OC1_ON | OC1_TYPE_PLAYER | OC1_TYPE_2, OC2_TYPE_2,
      COLSHAPE_CYLINDER },
    { ELEMTYPE_UNK0, { 0x00000000, 0x00, 0x00 }, { 0x4FC00758, 0x00, 0x00 }, TOUCH_NONE | TOUCH_SFX_NORMAL, BUMP_ON,
      OCELEM_ON },
    { 6, 44, 0, { 0, 0, 0 } },
};

/** MM's func_809A9110: a point in view (with a 130 margin). */
static s32 NvMmGrass_InView(PlayState* play, Vec3f* pos) {
    f32 w;
    Vec3f projectedPos;
    MtxF proj;

    Matrix_MtxToMtxF(&play->view.projection, &proj);
    SkinMatrix_Vec3fMtxFMultXYZW(&play->viewProjectionMtxF, pos, &projectedPos, &w);
    if ((proj.zz * -130.13191f) < projectedPos.z) {
        if (w < 1.0f) {
            w = 1.0f;
        }
        if (((fabsf(projectedPos.x) - (130.13191f * proj.xx)) < w) &&
            ((fabsf(projectedPos.y) - (130.13191f * proj.yy)) < w)) {
            return true;
        }
    }
    return false;
}

static void NvMmGrass_OverrideMatrixCurrent(MtxF* matrix) {
    MtxF cur;
    f32* tmp = &cur.xx;
    f32* tmp2 = &matrix->xx;
    s32 i;

    Matrix_Get(&cur);
    for (i = 0; i < 16; i++) {
        *tmp++ += *tmp2++;
    }
    Matrix_Put(&cur);
}

static void NvMmGrass_DropCollectible(Vec3f* pos, s32 dropTable, PlayState* play) {
    if (!(dropTable & 0x10)) {
        Item_DropCollectibleRandom(play, NULL, pos, dropTable * 0x10);
    }
}

static void NvMmGrass_SpawnFragments(Vec3f* basePos, PlayState* play) {
    Vec3f velocity;
    Vec3f pos;
    s32 i;
    Vec3f* dir;

    for (i = 0; i < ARRAY_COUNT(sUnitDirections); i++) {
        dir = &sUnitDirections[i];

        pos.x = basePos->x + (dir->x * 8.0f);
        pos.y = basePos->y + (dir->y * 8.0f) + 10.0f;
        pos.z = basePos->z + (dir->z * 8.0f);
        velocity.x = (Rand_ZeroOne() - 0.5f) * 8.0f;
        velocity.y = Rand_ZeroOne() * 10.0f;
        velocity.z = (Rand_ZeroOne() - 0.5f) * 8.0f;
        EffectSsKakera_Spawn(play, &pos, &velocity, &pos, -100, 64, 40, 3, 0,
                             sFragmentScales[(s32)(Rand_ZeroOne() * 111.1f) & 7], 0, 0, 80, -1, 1,
                             KEEP("gKakeraLeafMiddleDL"));

        pos.x = basePos->x + (dir->x * 16.0f);
        pos.y = basePos->y + (dir->y * 16.0f) + 10.0f;
        pos.z = basePos->z + (dir->z * 16.0f);
        velocity.x = (Rand_ZeroOne() - 0.5f) * 6.0f;
        velocity.y = Rand_ZeroOne() * 10.0f;
        velocity.z = (Rand_ZeroOne() - 0.5f) * 6.0f;
        EffectSsKakera_Spawn(play, &pos, &velocity, &pos, -100, 64, 40, 3, 0,
                             sFragmentScales[(s32)(Rand_ZeroOne() * 111.1f) % 7], 0, 0, 80, -1, 1,
                             KEEP("gKakeraLeafTipDL"));
    }
}

void NvMmGrass_Init(Actor* thisx, PlayState* play) {
    NvMmGrass* this = (NvMmGrass*)thisx;
    s32 i;

    Actor_SetScale(&this->actor, 0.4f);
    for (i = 0; i < ARRAY_COUNT(this->grassElemColliders); i++) {
        Collider_InitCylinder(play, &this->grassElemColliders[i].collider);
        Collider_SetCylinder(play, &this->grassElemColliders[i].collider, &this->actor, &sGrassCylinderInit);
    }
    this->actor.colChkInfo.mass = MASS_IMMOVABLE;
    this->unk_3288 = Rand_Next() >> 0x10;
    this->unk_328A = Rand_Next() >> 0x10;
    this->unk_328C = Rand_Next() >> 0x10;
    this->unk_328E = Rand_Next() >> 0x10;
    this->unk_3290 = Rand_Next() >> 0x10;
}

void NvMmGrass_Destroy(Actor* thisx, PlayState* play) {
    NvMmGrass* this = (NvMmGrass*)thisx;
    s32 i;

    for (i = 0; i < ARRAY_COUNT(this->grassElemColliders); i++) {
        Collider_DestroyCylinder(play, &this->grassElemColliders[i].collider);
    }
    for (i = 0; i < ARRAY_COUNT(this->grassCarry); i++) {
        NvMmGrassCarry** grassCarry = &this->grassCarry[i];

        if (*grassCarry != NULL) {
            (*grassCarry)->grassManager = NULL;
            *grassCarry = NULL;
        }
    }
    if (sGrassManager == this) {
        NvMmGrassUnit_Reset();
    }
}

static void NvMmGrass_ProcessColliders(NvMmGrass* this, PlayState* play) {
    s32 i;

    for (i = 0; i < ARRAY_COUNT(this->grassElemColliders); i++) {
        ObjGrassElement* grassElem = this->grassElemColliders[i].entity;

        if ((grassElem != NULL) && (this->grassElemColliders[i].collider.base.acFlags & AC_HIT)) {
            NvMmGrass_SpawnFragments(&grassElem->pos, play);
            NvMmGrass_DropCollectible(&grassElem->pos, grassElem->dropTable, play);
            grassElem->flags |= OBJ_GRASS_ELEM_REMOVED;
            SoundSource_PlaySfxAtFixedWorldPos(play, &grassElem->pos, 20, NA_SE_EV_PLANT_BROKEN);
        }
    }
}

static void NvMmGrass_UpdateGrass(NvMmGrass* this, PlayState* play) {
    Player* player = GET_PLAYER(play);
    s32 i;
    s32 j;
    s32 x;
    s32 y;
    f32 distSq;
    ObjGrassGroup* grassGroup;
    s16 yaw;

    for (i = 0; i < OBJ_GRASS_NEAREST_ELEM_MAX; i++) {
        sNearestGrassElements[i] = NULL;
        sNearestGrassElementsDistSq[i] = SQ(650.0f);
    }
    for (i = 0; i < OBJ_GRASS_NEAREST_GROUP_MAX; i++) {
        sNearestGrassGroups[i] = NULL;
        sNearestGrassGroupsDist[i] = SQ(650.0f);
    }
    for (i = 0; i < this->activeGrassGroups; i++) {
        grassGroup = &this->grassGroups[i];
        for (j = 0; j < grassGroup->count; j++) {
            grassGroup->elements[j].flags &= (u16)~OBJ_GRASS_ELEM_ANIM;
        }
    }

    for (i = 0; i < this->activeGrassGroups; i++) {
        grassGroup = &this->grassGroups[i];
        distSq = Math3D_Vec3fDistSq(&grassGroup->homePos, &player->actor.world.pos);
        for (j = 0; j < OBJ_GRASS_NEAREST_GROUP_MAX; j++) {
            if (distSq < sNearestGrassGroupsDist[j]) {
                break;
            }
        }
        if (j < OBJ_GRASS_NEAREST_GROUP_MAX) {
            for (x = OBJ_GRASS_NEAREST_GROUP_MAX - 2; x >= j; x--) {
                sNearestGrassGroupsDist[x + 1] = sNearestGrassGroupsDist[x];
                sNearestGrassGroups[x + 1] = sNearestGrassGroups[x];
            }
            sNearestGrassGroupsDist[j] = distSq;
            sNearestGrassGroups[j] = grassGroup;
        }
    }

    this->carryGrassElem = NULL;
    for (i = 0; i < OBJ_GRASS_NEAREST_GROUP_MAX; i++) {
        grassGroup = sNearestGrassGroups[i];
        if (grassGroup == NULL) {
            continue;
        }
        for (j = 0; j < grassGroup->count; j++) {
            if (grassGroup->elements[j].flags & OBJ_GRASS_ELEM_REMOVED) {
                continue;
            }
            distSq = Math3D_Vec3fDistSq(&grassGroup->elements[j].pos, &player->actor.world.pos);
            for (x = 0; x < OBJ_GRASS_NEAREST_ELEM_MAX; x++) {
                if (distSq < sNearestGrassElementsDistSq[x]) {
                    break;
                }
            }
            if (x < OBJ_GRASS_NEAREST_ELEM_MAX) {
                for (y = OBJ_GRASS_NEAREST_ELEM_MAX - 2; y >= x; y--) {
                    sNearestGrassElementsDistSq[y + 1] = sNearestGrassElementsDistSq[y];
                    sNearestGrassElements[y + 1] = sNearestGrassElements[y];
                }
                sNearestGrassElementsDistSq[x] = distSq;
                sNearestGrassElements[x] = &grassGroup->elements[j];
                if (distSq < SQ(50.0f)) {
                    yaw = player->actor.shape.rot.y -
                          Math_Vec3f_Yaw(&player->actor.world.pos, &grassGroup->elements[j].pos);
                    if (ABS(yaw) < 0x2000) {
                        this->carryGrassElem = &grassGroup->elements[j];
                    }
                }
            }
        }
    }

    for (i = 0; i < ARRAY_COUNT(this->grassElemColliders); i++) {
        ObjGrassCollider* grassCol = &this->grassElemColliders[i];
        ObjGrassElement* grassElem;

        grassCol->collider.base.acFlags &= (u16)~AC_HIT;
        grassCol->collider.base.ocFlags1 &= (u16)~OC1_HIT;
        grassElem = sNearestGrassElements[i];
        if (grassElem != NULL) {
            grassCol->collider.dim.pos.x = grassElem->pos.x;
            grassCol->collider.dim.pos.y = grassElem->pos.y;
            grassCol->collider.dim.pos.z = grassElem->pos.z;
            CollisionCheck_SetAC(play, &play->colChkCtx, &grassCol->collider.base);
            CollisionCheck_SetOC(play, &play->colChkCtx, &grassCol->collider.base);
            grassElem->flags |= OBJ_GRASS_ELEM_ANIM;
            grassCol->entity = grassElem;
        } else {
            grassCol->entity = NULL;
        }
    }
}

static void NvMmGrass_CalcAnimationMatrices(NvMmGrass* this) {
    s32 i;
    f32* ptr;
    f32 temp_f28, spA4, spA0, temp_f22, temp_f24, sp94, sp90, temp_f26, temp_f16, temp_f20;
    f32 sp6C[8];
    f32 tempf1, tempf2, tempf3, tempf4, tempf5;

    this->unk_3288 += 70;
    this->unk_328A += 300;
    this->unk_328C += 700;
    this->unk_328E += 1300;
    this->unk_3290 += 8900;

    temp_f24 = Math_SinS(this->unk_3288);
    temp_f28 = Math_SinS(this->unk_328A);
    temp_f26 = Math_SinS(this->unk_328C);
    spA4 = Math_SinS(this->unk_328E) * 1.2f;
    spA0 = Math_SinS(this->unk_3290) * 1.5f;
    temp_f22 = Math_CosS(this->unk_3288);
    temp_f20 = Math_CosS(this->unk_328A);
    sp94 = Math_CosS(this->unk_328C);
    sp90 = Math_CosS(this->unk_328E) * 1.3f;
    temp_f16 = Math_CosS(this->unk_3290) * 1.7f;

    sp6C[0] = (temp_f24 - temp_f20) * temp_f26 * temp_f22 * temp_f24 * 0.0015f;
    sp6C[1] = (temp_f28 - sp94) * spA4 * temp_f20 * temp_f24 * 0.0015f;
    sp6C[2] = (temp_f26 - sp90) * sp94 * temp_f24 * temp_f22 * 0.0015f;
    sp6C[3] = (spA4 - temp_f20) * sp90 * temp_f28 * temp_f22 * 0.0015f;
    sp6C[4] = (temp_f24 - sp94) * temp_f24 * temp_f28 * spA0 * 0.0015f;
    sp6C[5] = (temp_f28 - sp90) * temp_f26 * spA4 * spA0 * 0.0015f;
    sp6C[6] = (temp_f26 - temp_f22) * temp_f22 * temp_f20 * temp_f16 * 0.0015f;
    sp6C[7] = (spA4 - temp_f20) * sp94 * sp90 * temp_f16 * 0.0015f;

    for (i = 0; i < ARRAY_COUNT(this->distortionMtx); i++) {
        ptr = &this->distortionMtx[i].mf[0][0];
        tempf1 = sp6C[(i + 0) & 7];
        tempf2 = sp6C[(i + 1) & 7];
        tempf3 = sp6C[(i + 2) & 7];
        tempf4 = sp6C[(i + 3) & 7];
        tempf5 = sp6C[(i + 4) & 7];

        ptr[0] = sp6C[1] * 0.2f;
        ptr[1] = tempf1;
        ptr[2] = tempf2;
        ptr[3] = 0.0f;
        ptr[4] = tempf3;
        ptr[5] = sp6C[0];
        ptr[6] = tempf3;
        ptr[7] = 0.0f;
        ptr[8] = tempf4;
        ptr[9] = tempf5;
        ptr[10] = sp6C[3] * 0.2f;
        ptr[11] = 0.0f;
        ptr[12] = 0.0f;
        ptr[13] = 0.0f;
        ptr[14] = 0.0f;
        ptr[15] = 0.0f;
    }
}

void NvMmGrass_Update(Actor* thisx, PlayState* play) {
    NvMmGrass* this = (NvMmGrass*)thisx;

    NvMmGrass_ProcessColliders(this, play);
    NvMmGrass_UpdateGrass(this, play);
    NvMmGrass_CalcAnimationMatrices(this);
}

static void NvMmGrass_InitDraw(NvMmGrass* this, PlayState* play) {
    ObjGrassGroup* grassGroup;
    ObjGrassElement* grassElem;
    s32 i;
    s32 j;
    f32 distSq;
    f32 eyeDist;

    for (i = 0; i < this->activeGrassGroups; i++) {
        grassGroup = &this->grassGroups[i];
        eyeDist = Math3D_Vec3fDistSq(&grassGroup->homePos, &GET_ACTIVE_CAM(play)->eye);
        if ((eyeDist < SQ(1280.0f)) && NvMmGrass_InView(play, &grassGroup->homePos)) {
            grassGroup->flags |= OBJ_GRASS_GROUP_DRAW;
            for (j = 0; j < grassGroup->count; j++) {
                grassElem = &grassGroup->elements[j];
                if (grassElem->flags & OBJ_GRASS_ELEM_REMOVED) {
                    grassElem->alpha = 255;
                    grassElem->flags &= ~OBJ_GRASS_ELEM_DRAW;
                } else {
                    grassElem->flags |= OBJ_GRASS_ELEM_DRAW;
                    if (eyeDist < SQ(980.0f)) {
                        grassElem->alpha = 255;
                    } else {
                        distSq = Math3D_Vec3fDistSq(&grassElem->pos, &GET_ACTIVE_CAM(play)->eye);
                        if ((distSq <= SQ(1080.0f)) ||
                            ((grassElem->flags & OBJ_GRASS_ELEM_UNDERWATER) && (distSq < SQ(1180.0f)))) {
                            grassElem->alpha = 255;
                        } else if (distSq >= SQ(1180.0f)) {
                            grassElem->alpha = 0;
                        } else {
                            grassElem->alpha = (1180.0f - sqrtf(distSq)) * 2.55f;
                        }
                    }
                }
            }
        } else {
            grassGroup->flags &= ~OBJ_GRASS_GROUP_DRAW;
        }
    }
}

static void NvMmGrass_DrawOpa(NvMmGrass* this, PlayState* play) {
    Lights* lights;
    ObjGrassGroup* grassGroup;
    ObjGrassElement* grassElem;
    Vec3s rot = { 0, 0, 0 };
    s32 i;
    s32 j;

    OPEN_DISPS(play->state.gfxCtx);
    Gfx_SetupDL_25Opa(play->state.gfxCtx);
    gDPSetPrimColor(POLY_OPA_DISP++, 0, 0, 255, 255, 255, 255);
    POLY_OPA_DISP = NvMmGrass_Setup(POLY_OPA_DISP, false);

    for (i = 0; i < this->activeGrassGroups; i++) {
        grassGroup = &this->grassGroups[i];
        if (!(grassGroup->flags & OBJ_GRASS_GROUP_DRAW)) {
            continue;
        }
        lights = LightContext_NewLights(&play->lightCtx, play->state.gfxCtx);
        Lights_BindAll(lights, play->lightCtx.listHead, &grassGroup->homePos);
        Lights_Draw(lights, play->state.gfxCtx);
        for (j = 0; j < grassGroup->count; j++) {
            grassElem = &grassGroup->elements[j];
            if ((grassElem->flags & OBJ_GRASS_ELEM_DRAW) && (grassElem->alpha == 255)) {
                rot.y = grassElem->rotY;
                Matrix_SetTranslateRotateYXZ(grassElem->pos.x, grassElem->pos.y, grassElem->pos.z, &rot);
                Matrix_Scale(this->actor.scale.x, this->actor.scale.y, this->actor.scale.z, MTXMODE_APPLY);
                if (grassElem->flags & OBJ_GRASS_ELEM_ANIM) {
                    NvMmGrass_OverrideMatrixCurrent(&this->distortionMtx[j]);
                }
                gSPMatrix(POLY_OPA_DISP++, MATRIX_NEWMTX(play->state.gfxCtx),
                          G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
                POLY_OPA_DISP = NvMmGrass_Blade(POLY_OPA_DISP);
            }
        }
    }
    CLOSE_DISPS(play->state.gfxCtx);
}

static void NvMmGrass_DrawXlu(NvMmGrass* this, PlayState* play) {
    ObjGrassGroup* grassGroup;
    ObjGrassElement* grassElem;
    Vec3s rot = { 0, 0, 0 };
    s32 i;
    s32 j;

    OPEN_DISPS(play->state.gfxCtx);
    Gfx_SetupDL_25Xlu(play->state.gfxCtx);
    POLY_XLU_DISP = NvMmGrass_Setup(POLY_XLU_DISP, true);

    for (i = 0; i < this->activeGrassGroups; i++) {
        grassGroup = &this->grassGroups[i];
        if (!(grassGroup->flags & OBJ_GRASS_GROUP_DRAW)) {
            continue;
        }
        for (j = 0; j < grassGroup->count; j++) {
            grassElem = &grassGroup->elements[j];
            if ((grassElem->flags & OBJ_GRASS_ELEM_DRAW) && (grassElem->alpha > 0) && (grassElem->alpha < 255)) {
                rot.y = grassElem->rotY;
                Matrix_SetTranslateRotateYXZ(grassElem->pos.x, grassElem->pos.y, grassElem->pos.z, &rot);
                Matrix_Scale(this->actor.scale.x, this->actor.scale.y, this->actor.scale.z, MTXMODE_APPLY);
                gSPMatrix(POLY_XLU_DISP++, MATRIX_NEWMTX(play->state.gfxCtx),
                          G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
                gDPSetPrimColor(POLY_XLU_DISP++, 0, 0, 255, 255, 255, grassElem->alpha);
                POLY_XLU_DISP = NvMmGrass_Blade(POLY_XLU_DISP);
            }
        }
    }
    CLOSE_DISPS(play->state.gfxCtx);
}

void NvMmGrass_Draw(Actor* thisx, PlayState* play) {
    NvMmGrass* this = (NvMmGrass*)thisx;

    NvMmGrass_InitDraw(this, play);
    NvMmGrass_DrawOpa(this, play);
    NvMmGrass_DrawXlu(this, play);
}

/* ---------------------------------------------------------------------------------------------- */
/* Obj_Grass_Carry                                                                                */

static ColliderCylinderInit sCarryCylinderInit = {
    { COLTYPE_NONE, AT_ON | AT_TYPE_PLAYER, AC_NONE, OC1_ON | OC1_TYPE_PLAYER | OC1_TYPE_2, OC2_TYPE_2,
      COLSHAPE_CYLINDER },
    { ELEMTYPE_UNK0, { 0x00400000, 0x00, 0x02 }, { 0x00000000, 0x00, 0x00 }, TOUCH_ON | TOUCH_SFX_NONE, BUMP_NONE,
      OCELEM_ON },
    { 10, 44, 0, { 0, 0, 0 } },
};

static s16 sRotSpeedXTarget = 0;
static s16 sRotSpeedX = 0;
static s16 sRotSpeedYTarget = 0;
static s16 sRotSpeedY = 0;

static void NvMmGrassCarry_AwaitSpawnManager(NvMmGrassCarry* this, PlayState* play);
static void NvMmGrassCarry_Idle(NvMmGrassCarry* this, PlayState* play);
static void NvMmGrassCarry_Main(NvMmGrassCarry* this, PlayState* play);
static void NvMmGrassCarry_LiftedUp(NvMmGrassCarry* this, PlayState* play);
static void NvMmGrassCarry_Fall(NvMmGrassCarry* this, PlayState* play);
static void NvMmGrassCarry_Draw(Actor* thisx, PlayState* play);

static void NvMmGrassCarry_UpdateVelY(NvMmGrassCarry* this) {
    this->actor.velocity.y += this->actor.gravity;
    if (this->actor.velocity.y < this->actor.minVelocityY) {
        this->actor.velocity.y = this->actor.minVelocityY;
    }
}

static void NvMmGrassCarry_RandScaleVecToZero(Vec3f* velocity, f32 scale) {
    scale += ((Rand_ZeroOne() * 0.2f) - 0.1f) * scale;
    velocity->x -= velocity->x * scale;
    velocity->y -= velocity->y * scale;
    velocity->z -= velocity->z * scale;
}

static void NvMmGrassCarry_UpdatePos(NvMmGrassCarry* this) {
    NvMmGrassCarry_UpdateVelY(this);
    NvMmGrassCarry_RandScaleVecToZero(&this->actor.velocity, 0.05f);
    Actor_UpdatePos(&this->actor);
}

static void NvMmGrassCarry_UpdateBgCheckInfo(NvMmGrassCarry* this, PlayState* play) {
    Actor_UpdateBgCheckInfo(play, &this->actor, 7.5f, 35.0f, 0.0f, 0xC5); // (MM's 1 | 4 | 0x40 | 0x80)
}

void NvMmGrassCarry_Init(Actor* thisx, PlayState* play) {
    NvMmGrassCarry* this = (NvMmGrassCarry*)thisx;

    thisx->gravity = -3.2f;
    thisx->minVelocityY = -17.0f;
    Actor_SetScale(thisx, 0.4f);
    Collider_InitCylinder(play, &this->collider);
    Collider_SetCylinder(play, &this->collider, thisx, &sCarryCylinderInit);
    thisx->colChkInfo.mass = 80;
    this->actionFunc = NvMmGrassCarry_AwaitSpawnManager;
}

void NvMmGrassCarry_Destroy(Actor* thisx, PlayState* play) {
    NvMmGrassCarry* this = (NvMmGrassCarry*)thisx;

    Collider_DestroyCylinder(play, &this->collider);
    if (this->grassManager != NULL) {
        NvMmGrassCarry** carry = &this->grassManager->grassCarry[this->actor.params];

        if (this == *carry) {
            *carry = NULL;
            this->grassManager = NULL;
        }
    }
    if (this == sGrassCarry0) {
        sGrassCarry0 = NULL;
    }
    if (this == sGrassCarry1) {
        sGrassCarry1 = NULL;
    }
}

static void NvMmGrassCarry_Reset(NvMmGrassCarry* this) {
    this->actionFunc = NvMmGrassCarry_Main;
    this->grassElem = NULL;
    this->actor.world.rot.x = this->actor.world.rot.y = this->actor.world.rot.z = this->actor.shape.rot.x =
        this->actor.shape.rot.y = this->actor.shape.rot.z = 0;
}

static void NvMmGrassCarry_AwaitSpawnManager(NvMmGrassCarry* this, PlayState* play) {
    if (this->grassManager != NULL) {
        if (this->actor.params != this->grassManager->activeGrassCarry) {
            NvMmGrassCarry_Reset(this);
        } else {
            this->actionFunc = NvMmGrassCarry_Idle;
        }
    }
}

static void NvMmGrassCarry_Idle(NvMmGrassCarry* this, PlayState* play) {
    if (this->actor.params != this->grassManager->activeGrassCarry) {
        NvMmGrassCarry_Reset(this);
    }
}

static void NvMmGrassCarry_Main(NvMmGrassCarry* this, PlayState* play) {
    Actor* thisx = &this->actor;

    if (Actor_HasParent(thisx, play)) {
        this->actionFunc = NvMmGrassCarry_LiftedUp;
        if (this->grassElem != NULL) {
            this->grassElem->flags |= OBJ_GRASS_ELEM_REMOVED;
        }
        thisx->draw = NvMmGrassCarry_Draw;
        thisx->shape.shadowDraw = ActorShadow_DrawCircle;
        thisx->shape.shadowAlpha = 60;
        thisx->shape.shadowScale = 1.0f;
        this->grassManager->activeGrassCarry ^= 1;
        thisx->room = -1;
        SoundSource_PlaySfxAtFixedWorldPos(play, &thisx->world.pos, 20, NA_SE_PL_PULL_UP_PLANT);
    } else if (this->grassManager->carryGrassElem != NULL) {
        Player* player = GET_PLAYER(play);

        if ((this->grassElem != this->grassManager->carryGrassElem) && (getenv("NV_LOG") != NULL)) {
            printf("NVMM field grass: a blade to pull up at %d,%d\n", (int)this->grassManager->carryGrassElem->pos.x,
                   (int)this->grassManager->carryGrassElem->pos.z);
            fflush(stdout);
        }
        this->grassElem = this->grassManager->carryGrassElem;
        Math_Vec3f_Copy(&thisx->world.pos, &this->grassElem->pos);
        thisx->shape.rot.y = thisx->world.rot.y = this->grassElem->rotY;
        this->dropTable = this->grassElem->dropTable;
        thisx->xzDistToPlayer = Actor_WorldDistXZToActor(&this->actor, &player->actor);
        thisx->yDistToPlayer = Actor_HeightDiff(&this->actor, &player->actor);
        thisx->xyzDistToPlayerSq = SQ(thisx->xzDistToPlayer) + SQ(thisx->yDistToPlayer);
        thisx->yawTowardsPlayer = Actor_WorldYawTowardActor(&this->actor, &player->actor);
        Actor_OfferCarry(&this->actor, play);
    }
}

static void NvMmGrassCarry_LiftedUp(NvMmGrassCarry* this, PlayState* play) {
    if (Actor_HasNoParent(&this->actor, play)) {
        this->actionFunc = NvMmGrassCarry_Fall;
        sRotSpeedXTarget = -0xBB8;
        sRotSpeedYTarget = (Rand_ZeroOne() - 0.5f) * 1600.0f;
        sRotSpeedX = 0;
        sRotSpeedY = 0;
        this->fallTimer = 60;
        this->actor.velocity.x = Math_SinS(this->actor.world.rot.y) * this->actor.speedXZ;
        this->actor.velocity.z = Math_CosS(this->actor.world.rot.y) * this->actor.speedXZ;
        this->actor.gravity = -0.1f;
        this->actor.minVelocityY = -17.0f;
        NvMmGrassCarry_UpdatePos(this);
        NvMmGrassCarry_UpdateBgCheckInfo(this, play);
        this->actor.gravity = -3.2f;
    } else {
        Vec3f pos;
        s32 bgId;

        pos.x = this->actor.world.pos.x;
        pos.y = this->actor.world.pos.y + 20.0f;
        pos.z = this->actor.world.pos.z;
        this->actor.floorHeight =
            BgCheck_EntityRaycastFloor4(&play->colCtx, &this->actor.floorPoly, &bgId, &this->actor, &pos);
    }
}

static void NvMmGrassCarry_Fall(NvMmGrassCarry* this, PlayState* play) {
    s16 angle;
    s32 atHit = (this->collider.base.atFlags & AT_HIT) != 0;
    Vec3f pos;
    s32 i;

    if (atHit) {
        this->collider.base.atFlags &= ~AT_HIT;
    }
    this->fallTimer--;
    if ((this->actor.bgCheckFlags & (BGCHECKFLAG_GROUND | BGCHECKFLAG_GROUND_TOUCH | BGCHECKFLAG_WALL)) || atHit ||
        (this->fallTimer <= 0)) {
        NvMmGrass_SpawnFragments(&this->actor.world.pos, play);
        NvMmGrass_DropCollectible(&this->actor.world.pos, this->dropTable, play);
        this->actor.draw = NULL;
        this->actor.shape.shadowDraw = NULL;
        if (this->grassManager != NULL) {
            this->actor.room = this->grassManager->actor.room;
        }
        if (!(this->actor.bgCheckFlags & BGCHECKFLAG_WATER)) {
            SoundSource_PlaySfxAtFixedWorldPos(play, &this->actor.world.pos, 20, NA_SE_EV_PLANT_BROKEN);
        }
        this->actionFunc = NvMmGrassCarry_Idle;
        return;
    }
    if (this->actor.bgCheckFlags & BGCHECKFLAG_WATER_TOUCH) {
        pos.y = this->actor.world.pos.y + this->actor.yDistToWater;
        for (angle = 0, i = 0; i < 4; i++, angle += 0x4000) {
            pos.x = this->actor.world.pos.x + (Math_SinS((s32)(Rand_ZeroOne() * 7200.0f) + angle) * 15.0f);
            pos.z = this->actor.world.pos.z + (Math_CosS((s32)(Rand_ZeroOne() * 7200.0f) + angle) * 15.0f);
            EffectSsGSplash_Spawn(play, &pos, NULL, NULL, 0, 190);
        }
        pos.x = this->actor.world.pos.x;
        pos.z = this->actor.world.pos.z;
        EffectSsGSplash_Spawn(play, &pos, NULL, NULL, 0, 280);
        EffectSsGRipple_Spawn(play, &pos, 300, 700, 0);
        this->actor.minVelocityY = -3.0f;
        this->actor.velocity.x *= 0.1f;
        this->actor.velocity.y *= 0.4f;
        this->actor.velocity.z *= 0.1f;
        this->actor.gravity *= 0.5f;
        sRotSpeedX >>= 1;
        sRotSpeedXTarget >>= 1;
        sRotSpeedY >>= 1;
        sRotSpeedYTarget >>= 1;
        this->actor.bgCheckFlags &= ~BGCHECKFLAG_WATER_TOUCH;
        SoundSource_PlaySfxAtFixedWorldPos(play, &this->actor.world.pos, 40, NA_SE_EV_DIVE_INTO_WATER_L);
    }
    Math_StepToS(&sRotSpeedX, sRotSpeedXTarget, 0x1F4);
    Math_StepToS(&sRotSpeedY, sRotSpeedYTarget, 0xAA);
    this->actor.shape.rot.x += sRotSpeedX;
    this->actor.shape.rot.y += sRotSpeedY;
    NvMmGrassCarry_UpdatePos(this);
    NvMmGrassCarry_UpdateBgCheckInfo(this, play);
    Collider_UpdateCylinder(&this->actor, &this->collider);
    CollisionCheck_SetAT(play, &play->colChkCtx, &this->collider.base);
    CollisionCheck_SetOC(play, &play->colChkCtx, &this->collider.base);
}

void NvMmGrassCarry_Update(Actor* thisx, PlayState* play) {
    NvMmGrassCarry* this = (NvMmGrassCarry*)thisx;

    if (this->grassManager == NULL) {
        if ((this->actionFunc != NvMmGrassCarry_LiftedUp) && (this->actionFunc != NvMmGrassCarry_Fall)) {
            Actor_Kill(&this->actor);
            return;
        }
    }
    this->actionFunc(this, play);
}

/** MM's: the bush's model (gKusaBushType1DL), as it's carried. */
static void NvMmGrassCarry_Draw(Actor* thisx, PlayState* play) {
    OPEN_DISPS(play->state.gfxCtx);
    Gfx_SetupDL_25Opa(play->state.gfxCtx);
    gSPMatrix(POLY_OPA_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    gSPDisplayList(POLY_OPA_DISP++, (Gfx*)FIELD("gKusaBushType1DL"));
    CLOSE_DISPS(play->state.gfxCtx);
}
