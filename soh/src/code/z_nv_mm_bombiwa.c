/*
 * Nightmareverse: MM's bombable boulders (Obj_Bombiwa, MM id 0x092), ported closely (mm/README.md "The
 * field's scenery"). MM's two kinds (object_bombiwa): params bit 8 clear, the brown boulder (it fades
 * far off), blown up by a bomb within 95 units, MM's Powder Keg within 150 or a Goron's punch or pound;
 * bit 8 set, the big grey one, by a bomb within 115 or a Powder Keg within 175 only, breaking into four
 * chunks that tumble and shatter. Bits 0-6: the switch flag that keeps it broken; bit 15: the puzzle
 * chime as it goes.
 * Adapted: what hits it is OoT's, read as MM's damage types (z_nv_mm_enemy.c): OoT's explosives are MM's,
 * the Megaton Hammer reads as Goron Link's pound.
 */
#include "global.h"
#include <stdio.h>
#include <stdlib.h>
#include "nv_mm_sfx.h"
#include "nv_mm_enemy.h"
#include "overlays/effects/ovl_Effect_Ss_Kakera/z_eff_ss_kakera.h"

#define BOMBIWA(name) ((Gfx*)("__OTR__mm/objects/object_bombiwa/" name))

#define OBJBOMBIWA_GET_SWITCH_FLAG(thisx) ((thisx)->params & 0x7F)
#define OBJBOMBIWA_GET_100(thisx) (((thisx)->params >> 8) & 1)
#define OBJBOMBIWA_GET_8000(thisx) (((thisx)->params >> 0xF) & 1)
#define OBJBOMBIWA_100_0 0

// MM's damage types (NvMmEnemy_MmDamageType)
#define MM_DMG_EXPLOSIVES 3
#define MM_DMG_GORON_PUNCH 8
#define MM_DMG_GORON_POUND 10
#define MM_DMG_POWDER_KEG 31

typedef struct {
    f32 scale;
    Vec3f pos;
    f32 velY;
    Vec3s rot;
    s16 landed;
} NvMmBombiwaChunk; // MM's ObjBombiwaStruct

struct NvMmBombiwa;
typedef void (*NvMmBombiwaFunc)(struct NvMmBombiwa*, PlayState*);

typedef struct NvMmBombiwa {
    Actor actor;
    ColliderCylinder collider;
    NvMmBombiwaChunk chunks[4];
    s8 landedCount;
    s8 timer;
    s8 hardTimer;
    u8 flags; // bit 0: underwater
    NvMmBombiwaFunc actionFunc;
} NvMmBombiwa;

const size_t gNvMmBombiwaSize = sizeof(NvMmBombiwa);

static void NvMmBombiwa_DrawSmall(Actor* thisx, PlayState* play);
static void NvMmBombiwa_DrawBig(Actor* thisx, PlayState* play);
static s32 NvMmBombiwa_SmallBroken(Actor* thisx);
static s32 NvMmBombiwa_BigBroken(Actor* thisx);
static void NvMmBombiwa_SetupIdle(NvMmBombiwa* this);
static void NvMmBombiwa_Idle(NvMmBombiwa* this, PlayState* play);
static void NvMmBombiwa_SetupChunks(NvMmBombiwa* this);
static void NvMmBombiwa_Chunks(NvMmBombiwa* this, PlayState* play);

static void NvMmBombiwa_Log(NvMmBombiwa* this, const char* what) {
    if (getenv("NV_LOG") != NULL) {
        printf("NVMM bombable boulder: %s (%.0f %.0f %.0f)\n", what, this->actor.world.pos.x, this->actor.world.pos.y,
               this->actor.world.pos.z);
        fflush(stdout);
    }
}

static ColliderCylinderInit sCylinderInit1 = {
    { COLTYPE_HARD, AT_NONE, AC_ON | AC_HARD | AC_TYPE_PLAYER, OC1_ON | OC1_TYPE_ALL, OC2_TYPE_2, COLSHAPE_CYLINDER },
    { ELEMTYPE_UNK0, { 0x00000000, 0x00, 0x00 }, { 0x81C37FBE, 0x00, 0x00 }, TOUCH_NONE | TOUCH_SFX_NORMAL, BUMP_ON,
      OCELEM_ON },
    { 55, 70, 0, { 0, 0, 0 } },
};

static ColliderCylinderInit sCylinderInit2 = {
    { COLTYPE_HARD, AT_NONE, AC_ON | AC_HARD | AC_TYPE_PLAYER, OC1_ON | OC1_TYPE_ALL, OC2_TYPE_2, COLSHAPE_CYLINDER },
    { ELEMTYPE_UNK0, { 0x00000000, 0x00, 0x00 }, { 0x81C37BBE, 0x00, 0x00 }, TOUCH_NONE | TOUCH_SFX_NORMAL, BUMP_ON,
      OCELEM_ON },
    { 75, 130, 0, { 0, 0, 0 } },
};

typedef struct {
    ColliderCylinderInit* collider;
    ActorShadowFunc shadow;
    ActorFunc draw;
    s32 (*isBroken)(Actor*);
} NvMmBombiwaKind;

static NvMmBombiwaKind sKinds[] = {
    { &sCylinderInit1, ActorShadow_DrawCircle, NvMmBombiwa_DrawSmall, NvMmBombiwa_SmallBroken },
    { &sCylinderInit2, NULL, NvMmBombiwa_DrawBig, NvMmBombiwa_BigBroken },
};

static CollisionCheckInfoInit sColChkInfoInit = { 0, 12, 60, MASS_IMMOVABLE };

static InitChainEntry sInitChain[] = {
    ICHAIN_VEC3F_DIV1000(scale, 100, ICHAIN_CONTINUE),
    ICHAIN_F32(uncullZoneForward, 2000, ICHAIN_CONTINUE),
    ICHAIN_F32(uncullZoneScale, 400, ICHAIN_CONTINUE),
    ICHAIN_F32(uncullZoneDownward, 500, ICHAIN_STOP),
};

static s16 sSmallDebrisScales[] = { 17, 14, 10, 8, 7, 5, 3, 2 };
static s16 sChunkDebrisScales[] = { 16, 12, 8, 6, 5, 4, 3, 2 };

// MM's gActorSetupOpaDL / XluDL (segment 8 of the big boulder's display list)
static Gfx sSetupOpaDL[] = {
    gsDPSetRenderMode(G_RM_FOG_SHADE_A, G_RM_AA_ZB_OPA_SURF2),
    gsSPEndDisplayList(),
};
static Gfx sSetupXluDL[] = {
    gsDPSetRenderMode(G_RM_FOG_SHADE_A, G_RM_AA_ZB_XLU_SURF2),
    gsSPEndDisplayList(),
};

/** The hit's MM damage type, or -1 with no hit. */
static s32 NvMmBombiwa_HitType(NvMmBombiwa* this) {
    ColliderInfo* at = this->collider.info.acHitInfo;

    if (!(this->collider.base.acFlags & AC_HIT) || (at == NULL)) {
        return -1;
    }
    return NvMmEnemy_MmDamageType(at->toucher.dmgFlags);
}

/** MM's func_809393B0. */
static s32 NvMmBombiwa_SmallBroken(Actor* thisx) {
    NvMmBombiwa* this = (NvMmBombiwa*)thisx;
    s32 type = NvMmBombiwa_HitType(this);
    Actor* ac = this->collider.base.ac;

    if (type == MM_DMG_POWDER_KEG) {
        return (ac != NULL) && (Math3D_Vec3fDistSq(&this->actor.world.pos, &ac->world.pos) < SQ(150.0f));
    } else if (type == MM_DMG_EXPLOSIVES) {
        return (ac != NULL) && (Math3D_Vec3fDistSq(&this->actor.world.pos, &ac->world.pos) < SQ(95.0f));
    } else if ((type == MM_DMG_GORON_PUNCH) || (type == MM_DMG_GORON_POUND)) {
        return true;
    }
    return false;
}

/** MM's func_80939470. */
static s32 NvMmBombiwa_BigBroken(Actor* thisx) {
    NvMmBombiwa* this = (NvMmBombiwa*)thisx;
    s32 type = NvMmBombiwa_HitType(this);
    Actor* ac = this->collider.base.ac;

    if (ac != NULL) {
        if (type == MM_DMG_POWDER_KEG) {
            return Math3D_Vec3fDistSq(&this->actor.world.pos, &ac->world.pos) < SQ(175.0f);
        } else if (type == MM_DMG_EXPLOSIVES) {
            return Math3D_Vec3fDistSq(&this->actor.world.pos, &ac->world.pos) < SQ(115.0f);
        }
    }
    return false;
}

static s32 NvMmBombiwa_IsUnderwater(NvMmBombiwa* this, PlayState* play) {
    WaterBox* waterBox;
    f32 waterSurface;

    return WaterBox_GetSurface1(play, &play->colCtx, this->actor.world.pos.x, this->actor.world.pos.z, &waterSurface,
                                &waterBox) &&
           (this->actor.world.pos.y < waterSurface);
}

static void NvMmBombiwa_FindFloor(NvMmBombiwa* this, PlayState* play) {
    Vec3f pos;
    s32 bgId;

    pos.x = this->actor.world.pos.x;
    pos.y = this->actor.world.pos.y + 30.0f;
    pos.z = this->actor.world.pos.z;

    this->actor.floorHeight =
        BgCheck_EntityRaycastFloor4(&play->colCtx, &this->actor.floorPoly, &bgId, &this->actor, &pos);
}

void NvMmBombiwa_Init(Actor* thisx, PlayState* play) {
    NvMmBombiwa* this = (NvMmBombiwa*)thisx;
    s32 kind = OBJBOMBIWA_GET_100(&this->actor);
    ColliderCylinderInit init;

    Actor_ProcessInitChain(&this->actor, sInitChain);
    Collider_InitCylinder(play, &this->collider);

    if (Flags_GetSwitch(play, OBJBOMBIWA_GET_SWITCH_FLAG(&this->actor))) {
        Actor_Kill(&this->actor);
        return;
    }

    init = *sKinds[kind].collider;
    init.info.bumper.dmgFlags = NvMmEnemy_OotDmgFlags(init.info.bumper.dmgFlags); // (MM's mask, OoT's weapons)
    Collider_SetCylinder(play, &this->collider, &this->actor, &init);
    Collider_UpdateCylinder(&this->actor, &this->collider);
    CollisionCheck_SetInfo(&this->actor.colChkInfo, NULL, &sColChkInfoInit);

    if (kind == OBJBOMBIWA_100_0) {
        if (this->actor.shape.rot.y == 0) {
            this->actor.shape.rot.y = this->actor.world.rot.y = Rand_Next() >> 0x10;
        }
        NvMmBombiwa_FindFloor(this, play);
    }
    ActorShape_Init(&this->actor.shape, -200.0f, sKinds[kind].shadow, 9.8f);
    this->actor.world.pos.y = this->actor.home.pos.y + 20.0f;
    this->actor.draw = sKinds[kind].draw;
    if (NvMmBombiwa_IsUnderwater(this, play)) {
        this->flags |= 1;
    }
    NvMmBombiwa_SetupIdle(this);
}

void NvMmBombiwa_Destroy(Actor* thisx, PlayState* play) {
    NvMmBombiwa* this = (NvMmBombiwa*)thisx;

    Collider_DestroyCylinder(play, &this->collider);
}

/** MM's func_80939794: the brown boulder's shards. */
static void NvMmBombiwa_SpawnSmallDebris(NvMmBombiwa* this, PlayState* play) {
    Vec3f pos;
    Vec3f vel;
    s32 arg5;
    s32 i;

    for (i = 0; i < ARRAY_COUNT(sSmallDebrisScales); i++) {
        pos.x = ((Rand_ZeroOne() - 0.5f) * 10.0f) + this->actor.home.pos.x;
        pos.y = (Rand_ZeroOne() * 5.0f) + this->actor.home.pos.y + 8.0f;
        pos.z = ((Rand_ZeroOne() - 0.5f) * 10.0f) + this->actor.home.pos.z;

        vel.x = (Rand_ZeroOne() - 0.5f) * 15.0f;
        vel.y = (Rand_ZeroOne() * 16.0f) + 5.0f;
        vel.z = (Rand_ZeroOne() - 0.5f) * 15.0f;

        arg5 = (sSmallDebrisScales[i] > 10) ? 0x25 : 0x21;
        EffectSsKakera_Spawn(play, &pos, &vel, &pos, -400, arg5, 10, 2, 0, sSmallDebrisScales[i], 1, 0, 60,
                             KAKERA_COLOR_NONE, OBJECT_GAMEPLAY_KEEP, BOMBIWA("object_bombiwa_DL_0009E0"));
    }

    // MM's func_800BBFB0 is OoT's func_80033480 (the same dust ring)
    func_80033480(play, &this->actor.world.pos, 60.0f, 8, 80, 140, true);
}

/** MM's func_80939994: the big boulder's shards as it breaks into its chunks. */
static void NvMmBombiwa_SpawnBigDebris(PlayState* play, Vec3f* center) {
    Vec3f pos;
    Vec3f vel;
    s16 arg5;
    s16 life;
    s32 i;

    for (i = 0; i < 16; i++) {
        pos.x = (Rand_ZeroOne() - 0.5f) * 80.0f;
        pos.y = Rand_ZeroOne() * 120.0f;
        pos.z = (Rand_ZeroOne() - 0.5f) * 80.0f;

        vel.x = ((Rand_ZeroOne() - 0.5f) * 3.0f) + (pos.x * 0.2f);
        vel.y = (Rand_ZeroOne() * 16.0f) + 5.0f;
        vel.z = ((Rand_ZeroOne() - 0.5f) * 3.0f) + (pos.z * 0.2f);

        pos.x += center->x;
        pos.y += center->y;
        pos.z += center->z;

        if (i >= 14) {
            arg5 = 33;
            life = 60;
        } else if (i >= 12) {
            arg5 = 65;
            life = 60;
        } else {
            life = 40;
            arg5 = (Rand_ZeroOne() < 0.7f) ? 64 : 32;
        }
        EffectSsKakera_Spawn(play, &pos, &vel, &pos, -450, arg5, 15, 0, 0, i, 1, 0, life, KAKERA_COLOR_NONE,
                             OBJECT_GAMEPLAY_KEEP, BOMBIWA("object_bombiwa_DL_005990"));
    }

    func_80033480(play, center, 120.0f, 3, 80, 140, true);

    pos.x = center->x;
    pos.y = center->y + 70.0f;
    pos.z = center->z;

    func_80033480(play, &pos, 120.0f, 3, 80, 140, true);
}

/** MM's func_80939C50: a chunk shattering where it lands. */
static void NvMmBombiwa_SpawnChunkDebris(PlayState* play, Vec3f* center) {
    Vec3f pos;
    Vec3f vel;
    s32 arg5;
    s32 life;
    s32 i;

    for (i = 0; i < ARRAY_COUNT(sChunkDebrisScales); i++) {
        pos.x = (Rand_ZeroOne() - 0.5f) * 15.0f;
        pos.y = (Rand_ZeroOne() - 0.2f) * 10.0f;
        pos.z = (Rand_ZeroOne() - 0.5f) * 15.0f;

        vel.x = ((Rand_ZeroOne() - 0.5f) * 3.0f) + (pos.x * 0.85f);
        vel.y = (Rand_ZeroOne() * 15.0f) + 8.0f;
        vel.z = ((Rand_ZeroOne() - 0.5f) * 3.0f) + (pos.z * 0.85f);

        pos.x += center->x;
        pos.y += center->y;
        pos.z += center->z;

        if (i == 0) {
            arg5 = 33;
            life = 60;
        } else if (i == 1) {
            arg5 = 65;
            life = 60;
        } else {
            life = 40;
            arg5 = (Rand_ZeroOne() < 0.7f) ? 64 : 32;
        }
        EffectSsKakera_Spawn(play, &pos, &vel, &pos, -450, arg5, 15, 0, 0, sChunkDebrisScales[i], 1, 0, life,
                             KAKERA_COLOR_NONE, OBJECT_GAMEPLAY_KEEP, BOMBIWA("object_bombiwa_DL_005990"));
    }

    func_80033480(play, center, 60.0f, 4, 80, 140, true);
}

static void NvMmBombiwa_SetupIdle(NvMmBombiwa* this) {
    this->actionFunc = NvMmBombiwa_Idle;
}

static void NvMmBombiwa_Idle(NvMmBombiwa* this, PlayState* play) {
    s32 kind = OBJBOMBIWA_GET_100(&this->actor);

    if (this->collider.base.acFlags & AC_HIT) {
        this->hardTimer = 5;
        if (getenv("NV_LOG") != NULL) {
            Actor* ac = this->collider.base.ac;

            printf("NVMM bombable boulder: hit, MM type %d, %.0f away\n", NvMmBombiwa_HitType(this),
                   (ac != NULL) ? Math_Vec3f_DistXYZ(&this->actor.world.pos, &ac->world.pos) : -1.0f);
            fflush(stdout);
        }
    }

    if (sKinds[kind].isBroken(&this->actor)) {
        Flags_SetSwitch(play, OBJBOMBIWA_GET_SWITCH_FLAG(&this->actor));
        SoundSource_PlaySfxAtFixedWorldPos(play, &this->actor.world.pos, 80, NV_MM_SE_EV_WALL_BROKEN);
        if (OBJBOMBIWA_GET_8000(&this->actor)) {
            Sfx_PlaySfxCentered(NA_SE_SY_CORRECT_CHIME);
        }

        if (kind == OBJBOMBIWA_100_0) {
            NvMmBombiwa_Log(this, "blown up");
            NvMmBombiwa_SpawnSmallDebris(this, play);
            Actor_Kill(&this->actor);
        } else {
            NvMmBombiwa_Log(this, "breaks into chunks");
            NvMmBombiwa_SpawnBigDebris(play, &this->actor.world.pos);
            this->actor.flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED;
            NvMmBombiwa_SetupChunks(this);
        }
    } else {
        this->collider.base.acFlags &= ~AC_HIT;

        if (this->actor.xzDistToPlayer < 1400.0f) {
            if (this->hardTimer > 0) {
                this->hardTimer--;
                this->collider.base.colType = (this->hardTimer == 0) ? COLTYPE_HARD : COLTYPE_NONE;
            }
            CollisionCheck_SetAC(play, &play->colChkCtx, &this->collider.base);
            CollisionCheck_SetOC(play, &play->colChkCtx, &this->collider.base);
        }
    }
}

/** MM's func_8093A080: four chunks thrown out each way. */
static void NvMmBombiwa_SetupChunks(NvMmBombiwa* this) {
    NvMmBombiwaChunk* ptr;
    s16 angle;
    s32 i;

    for (i = 0, angle = 0; i < ARRAY_COUNT(this->chunks); i++, angle += 0x4000) {
        ptr = &this->chunks[i];

        ptr->scale = (Rand_ZeroOne() * 0.1f) + 0.05f;

        ptr->pos.x = (Math_SinS(angle) * 50.0f) + this->actor.world.pos.x;
        ptr->pos.y = ((i + 1) * 31.0f) + this->actor.world.pos.y;
        ptr->pos.z = (Math_CosS(angle) * 50.0f) + this->actor.world.pos.z;

        ptr->velY = i + 3.0f;
        ptr->rot.x = angle;
        ptr->rot.y = Rand_Next() >> 0x10;
        ptr->rot.z = 0;
        ptr->landed = 0;
    }

    this->landedCount = 0;
    this->timer = 80;
    this->actionFunc = NvMmBombiwa_Chunks;
}

static void NvMmBombiwa_Chunks(NvMmBombiwa* this, PlayState* play) {
    s32 i;
    Vec3f pos;
    NvMmBombiwaChunk* ptr;
    CollisionPoly* poly;
    s32 bgId;
    f32 floorY;
    s16 angle;

    for (i = 0, angle = 0; i < ARRAY_COUNT(this->chunks); i++, angle += 0x4000) {
        ptr = &this->chunks[i];

        if (ptr->landed != 0) {
            continue;
        }

        ptr->velY -= 3.0f;

        ptr->pos.x += Math_SinS(angle) * 1.5f;
        ptr->pos.y += ptr->velY;
        ptr->pos.z += Math_CosS(angle) * 1.5f;

        ptr->rot.x += 0x5DC;

        pos.x = ptr->pos.x;
        pos.y = ptr->pos.y + 30.0f;
        pos.z = ptr->pos.z;

        floorY = BgCheck_EntityRaycastFloor4(&play->colCtx, &poly, &bgId, &this->actor, &pos);
        if ((floorY <= (BGCHECK_Y_MIN + 10.0f)) || ((ptr->pos.y - (200.0f * ptr->scale)) < floorY)) {
            this->landedCount++;
            ptr->landed = 1;
            NvMmBombiwa_SpawnChunkDebris(play, &ptr->pos);
        }
    }

    this->timer--;
    if ((this->landedCount >= 4) || (this->timer <= 0)) {
        NvMmBombiwa_Log(this, "gone");
        Actor_Kill(&this->actor);
    }
}

void NvMmBombiwa_Update(Actor* thisx, PlayState* play) {
    NvMmBombiwa* this = (NvMmBombiwa*)thisx;

    this->actionFunc(this, play);
}

/** MM's func_8093A418: the brown boulder, fading out between 2200 and 2300 units away. */
static void NvMmBombiwa_DrawSmall(Actor* thisx, PlayState* play) {
    NvMmBombiwa* this = (NvMmBombiwa*)thisx;
    f32 alpha;

    if ((this->actor.projectedPos.z <= 2200.0f) || ((this->flags & 1) && (this->actor.projectedPos.z < 2300.0f))) {
        this->actor.shape.shadowAlpha = 160;
        Gfx_DrawDListOpa(play, BOMBIWA("object_bombiwa_DL_0009E0"));
        return;
    }

    if (this->actor.projectedPos.z < 2300.0f) {
        OPEN_DISPS(play->state.gfxCtx);

        alpha = (2300.0f - this->actor.projectedPos.z) * 2.55f;

        this->actor.shape.shadowAlpha = alpha * (160.0f / 255.0f);
        Gfx_SetupDL_25Xlu(play->state.gfxCtx);

        gSPMatrix(POLY_XLU_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
        gDPSetPrimColor(POLY_XLU_DISP++, 0, 0, 255, 255, 255, (s32)alpha);
        gSPDisplayList(POLY_XLU_DISP++, BOMBIWA("object_bombiwa_DL_000AF0"));

        CLOSE_DISPS(play->state.gfxCtx);
    } else {
        this->actor.shape.shadowAlpha = 0;
    }
}

/** MM's func_8093A608: the big boulder, or its four chunks once it's broken. */
static void NvMmBombiwa_DrawBig(Actor* thisx, PlayState* play) {
    NvMmBombiwa* this = (NvMmBombiwa*)thisx;
    f32 alpha;
    s32 i;
    NvMmBombiwaChunk* ptr;

    OPEN_DISPS(play->state.gfxCtx);

    if (this->actionFunc == NvMmBombiwa_Idle) {
        if ((this->actor.projectedPos.z <= 2200.0f) ||
            ((this->flags & 1) && (this->actor.projectedPos.z < 2300.0f))) {
            Gfx_SetupDL_25Opa(play->state.gfxCtx);

            gSPSegment(POLY_OPA_DISP++, 0x08, sSetupOpaDL);
            gSPMatrix(POLY_OPA_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
            gDPSetPrimColor(POLY_OPA_DISP++, 0, 0x9B, 255, 255, 255, 255);
            gSPDisplayList(POLY_OPA_DISP++, BOMBIWA("object_bombiwa_DL_004560"));

            Gfx_SetupDL_25Xlu(play->state.gfxCtx);

            gSPMatrix(POLY_XLU_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
            gSPDisplayList(POLY_XLU_DISP++, BOMBIWA("object_bombiwa_DL_004688"));
        } else if (this->actor.projectedPos.z < 2300.0f) {
            alpha = (2300.0f - this->actor.projectedPos.z) * 2.55f;
            Gfx_SetupDL_25Xlu(play->state.gfxCtx);

            gSPSegment(POLY_XLU_DISP++, 0x08, sSetupXluDL);
            gSPMatrix(POLY_XLU_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
            gDPSetPrimColor(POLY_XLU_DISP++, 0, 0x9B, 255, 255, 255, (s32)alpha);
            gSPDisplayList(POLY_XLU_DISP++, BOMBIWA("object_bombiwa_DL_004560"));
        }
    } else {
        Gfx_SetupDL_25Opa(play->state.gfxCtx);

        for (i = 0; i < ARRAY_COUNT(this->chunks); i++) {
            ptr = &this->chunks[i];

            if (ptr->landed == 0) {
                Matrix_SetTranslateRotateYXZ(ptr->pos.x, ptr->pos.y, ptr->pos.z, &ptr->rot);
                Matrix_Scale(ptr->scale, ptr->scale, ptr->scale, MTXMODE_APPLY);

                gSPMatrix(POLY_OPA_DISP++, MATRIX_NEWMTX(play->state.gfxCtx),
                          G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
                gSPDisplayList(POLY_OPA_DISP++, BOMBIWA("object_bombiwa_DL_005990"));
            }
        }
    }

    CLOSE_DISPS(play->state.gfxCtx);
}
