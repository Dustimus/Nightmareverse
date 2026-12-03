/*
 * Nightmareverse: MM's Dodongos (En_Dodongo, MM id 0x00B), ported closely (mm/README.md "MM's enemies"):
 * MM's model and animations (object_dodongo), wandering near its spot, turning to Link within 400 and
 * breathing fire at him when he's in front of it and close (not on Epona, not with the Stone Mask),
 * sweeping its tail at him when he's beside or behind it; its head armored (a sword bounces off it), hurt
 * on its tail and body; a lit bomb near its mouth is eaten, blows up inside and takes 4 off its health;
 * dead, it blows up (OoT's bomb) and leaves a drop. MM's damage table worked out MM's way. Params: 1 for
 * the big one (twice the size, 12 health, a purple rupee).
 * MM's breath fire is EffectSsDFire, which needs object_dodongo loaded; drawn here by the actor itself
 * (the same fire: MM's object_dodongo's flame, its four textures turning, billboarded).
 * Not yet (mm/BACKLOG.md): the light arrow's rays on one (MM's En_Clear_Tag), Tatl's hint.
 */
#include "global.h"
#include <stdio.h>
#include <stdlib.h>
#include "nv_mm_sfx.h"
#include "nv_mm_enemy.h"
#include "overlays/actors/ovl_En_Bom/z_en_bom.h"
#include "overlays/actors/ovl_En_Bombf/z_en_bombf.h"

#define DODO(name) ("__OTR__mm/objects/object_dodongo/" name)
#define ANIM(name) ((AnimationHeader*)DODO(name))

#define A_DIE ANIM("object_dodongo_Anim_0013C4")
#define A_DMG ANIM("object_dodongo_Anim_001A44")
#define A_FIRE ANIM("object_dodongo_Anim_0028F0")
#define A_FIRE_WAIT ANIM("object_dodongo_Anim_003088")
#define A_RIGHT ANIM("object_dodongo_Anim_003B14")
#define A_LEFT ANIM("object_dodongo_Anim_0042C4")
#define A_WAIT ANIM("object_dodongo_Anim_004C20")
#define A_WALK ANIM("object_dodongo_Anim_008B1C")

#define OBJECT_DODONGO_LIMB_01 1
#define OBJECT_DODONGO_LIMB_07 7
#define OBJECT_DODONGO_LIMB_0D 0x0D
#define OBJECT_DODONGO_LIMB_0F 0x0F
#define OBJECT_DODONGO_LIMB_10 0x10
#define OBJECT_DODONGO_LIMB_1E 0x1E
#define OBJECT_DODONGO_LIMB_MAX 0x1F

#define SURFACE_MATERIAL_SNOW 14 // MM's (SurfaceType_GetMaterial is OoT's SurfaceType_GetSfx)

enum {
    DODONGO_BODYPART_0,
    DODONGO_BODYPART_1,
    DODONGO_BODYPART_2,
    DODONGO_BODYPART_3,
    DODONGO_BODYPART_4,
    DODONGO_BODYPART_5,
    DODONGO_BODYPART_6,
    DODONGO_BODYPART_7,
    DODONGO_BODYPART_8,
    DODONGO_BODYPART_MAX
};
#define BODYPART_NONE -1

#define NV_DODONGO_FIRES 16

typedef struct {
    Vec3f pos;
    Vec3f velocity;
    Vec3f accel;
    s16 scale;
    s16 scaleStep;
    s16 alpha;
    s16 life;
    s16 fadeDelay;
    u8 texIndex;
} NvMmDodongoFire; // MM's EffectSsDFire

struct NvMmDodongo;
typedef void (*NvMmDodongoFunc)(struct NvMmDodongo*, PlayState*);

typedef struct NvMmDodongo {
    Actor actor;
    SkelAnime skelAnime;
    Vec3s jointTable[OBJECT_DODONGO_LIMB_MAX];
    Vec3s morphTable[OBJECT_DODONGO_LIMB_MAX];
    NvMmDodongoFunc actionFunc;
    u8 drawDmgEffType;
    s16 timer;
    s16 unk_304;
    s16 unk_306;
    Vec3f unk_308; // where a bomb's held in its mouth
    Vec3f unk_314; // its cheeks' scale (puffing with an eaten bomb)
    Vec3f unk_320; // the tail's tip (its sweep's trail)
    Color_RGBA8 unk_32C;
    Color_RGBA8 unk_330;
    f32 unk_334; // its size: 1, or 2 for the big one
    s32 unk_338; // the tail's trail effect
    f32 drawDmgEffAlpha;
    f32 drawDmgEffScale;
    f32 drawDmgEffFrozenSteamScale;
    Vec3f bodyPartsPos[DODONGO_BODYPART_MAX];
    ColliderJntSph collider1;
    ColliderJntSphElement collider1Elements[10];
    ColliderJntSph collider2;
    ColliderJntSphElement collider2Elements[3];
    ColliderJntSph collider3;
    ColliderJntSphElement collider3Elements[3];
    NvMmDodongoFire fires[NV_DODONGO_FIRES];
} NvMmDodongo;

const size_t gNvMmDodongoSize = sizeof(NvMmDodongo);

void NvMmDodongo_Draw(Actor* thisx, PlayState* play);

static void func_808773C4(NvMmDodongo* this);
static void func_80877424(NvMmDodongo* this, PlayState* play);
static void func_80877494(NvMmDodongo* this);
static void func_80877500(NvMmDodongo* this, PlayState* play);
static void func_808777A8(NvMmDodongo* this);
static void func_8087784C(NvMmDodongo* this, PlayState* play);
static void func_80877D50(NvMmDodongo* this);
static void func_80877D90(NvMmDodongo* this, PlayState* play);
static void func_80877E60(NvMmDodongo* this, PlayState* play);
static void func_80878354(NvMmDodongo* this);
static void func_80878424(NvMmDodongo* this, PlayState* play);
static void func_808785B0(NvMmDodongo* this, PlayState* play);
static void func_8087864C(NvMmDodongo* this);
static void func_808786C8(NvMmDodongo* this, PlayState* play);
static void func_80878724(NvMmDodongo* this);
static void func_808787B0(NvMmDodongo* this, PlayState* play);

static Vec3f sZeroVec = { 0.0f, 0.0f, 0.0f };

static void NvMmDodongo_Log(NvMmDodongo* this, const char* what) {
    if (getenv("NV_LOG") != NULL) {
        printf("NVMM dodongo: %s (%.0f %.0f %.0f) hp %d\n", what, this->actor.world.pos.x, this->actor.world.pos.y,
               this->actor.world.pos.z, this->actor.colChkInfo.health);
        fflush(stdout);
    }
}

// MM's collider: its elements' bumper masks are MM's damage types, made OoT's in Init.
static ColliderJntSphElementInit sJntSphElementsInit1[10] = {
    { { ELEMTYPE_UNK0, { 0x00000000, 0x00, 0x00 }, { 0x800CB019, 0x00, 0x00 }, TOUCH_NONE | TOUCH_SFX_NORMAL,
        BUMP_ON | BUMP_HOOKABLE, OCELEM_ON },
      { 7, { { 500, 0, 0 }, 27 }, 100 } },
    { { ELEMTYPE_UNK0, { 0x00000000, 0x00, 0x00 }, { 0x800CB019, 0x00, 0x00 }, TOUCH_NONE | TOUCH_SFX_NORMAL,
        BUMP_ON | BUMP_HOOKABLE, OCELEM_ON },
      { 21, { { -200, 0, 0 }, 20 }, 100 } },
    { { ELEMTYPE_UNK0, { 0x00000000, 0x00, 0x00 }, { 0x800CB019, 0x00, 0x00 }, TOUCH_NONE | TOUCH_SFX_NORMAL,
        BUMP_ON | BUMP_HOOKABLE, OCELEM_ON },
      { 28, { { -200, 0, 0 }, 20 }, 100 } },
    { { ELEMTYPE_UNK0, { 0x00000000, 0x00, 0x00 }, { 0x800CB019, 0x00, 0x00 }, TOUCH_NONE | TOUCH_SFX_NORMAL,
        BUMP_ON | BUMP_HOOKABLE, OCELEM_ON },
      { 22, { { 400, -400, 0 }, 20 }, 100 } },
    { { ELEMTYPE_UNK0, { 0x00000000, 0x00, 0x00 }, { 0x800CB019, 0x00, 0x00 }, TOUCH_NONE | TOUCH_SFX_NORMAL,
        BUMP_ON | BUMP_HOOKABLE, OCELEM_ON },
      { 29, { { 400, -400, 0 }, 20 }, 100 } },
    { { ELEMTYPE_UNK0, { 0x00000000, 0x00, 0x00 }, { 0xF7CFFFFF, 0x00, 0x00 }, TOUCH_NONE | TOUCH_SFX_NORMAL,
        BUMP_ON | BUMP_HOOKABLE, OCELEM_ON },
      { 16, { { 1000, 0, 0 }, 28 }, 100 } },
    { { ELEMTYPE_UNK0, { 0xF7CFFFFF, 0x00, 0x08 }, { 0xF7CFFFFF, 0x00, 0x00 }, TOUCH_ON | TOUCH_SFX_NORMAL,
        BUMP_ON | BUMP_HOOKABLE, OCELEM_ON },
      { 14, { { -300, 300, 0 }, 17 }, 100 } },
    { { ELEMTYPE_UNK0, { 0xF7CFFFFF, 0x00, 0x08 }, { 0xF7CFFFFF, 0x00, 0x00 }, TOUCH_ON | TOUCH_SFX_NORMAL,
        BUMP_ON | BUMP_HOOKABLE, OCELEM_ON },
      { 14, { { 800, 100, 0 }, 15 }, 100 } },
    { { ELEMTYPE_UNK0, { 0xF7CFFFFF, 0x00, 0x08 }, { 0xF7CFFFFF, 0x00, 0x00 }, TOUCH_ON | TOUCH_SFX_NORMAL,
        BUMP_ON | BUMP_HOOKABLE, OCELEM_ON },
      { 13, { { 600, 0, 0 }, 12 }, 100 } },
    { { ELEMTYPE_UNK0, { 0xF7CFFFFF, 0x00, 0x08 }, { 0xF7CFFFFF, 0x00, 0x00 }, TOUCH_ON | TOUCH_SFX_NORMAL,
        BUMP_NONE, OCELEM_NONE },
      { 13, { { 1500, 0, 0 }, 12 }, 100 } },
};

static ColliderJntSphInit sJntSphInit1 = {
    { COLTYPE_HIT0, AT_NONE | AT_TYPE_ENEMY, AC_ON | AC_TYPE_PLAYER, OC1_ON | OC1_TYPE_ALL, OC2_TYPE_1,
      COLSHAPE_JNTSPH },
    ARRAY_COUNT(sJntSphElementsInit1),
    sJntSphElementsInit1,
};

// its armor: the first three of the body's spheres, hard
static ColliderJntSphInit sJntSphInit2 = {
    { COLTYPE_NONE, AT_NONE, AC_ON | AC_HARD | AC_TYPE_PLAYER, OC1_NONE, OC2_TYPE_1, COLSHAPE_JNTSPH },
    3,
    sJntSphElementsInit1,
};

// its breath
static ColliderJntSphElementInit sJntSphElementsInit2[3] = {
    { { ELEMTYPE_UNK0, { 0x20000000, 0x01, 0x10 }, { 0x00000000, 0x00, 0x00 }, TOUCH_ON | TOUCH_SFX_NORMAL,
        BUMP_NONE, OCELEM_NONE },
      { 2, { { 0, -10, 10 }, 25 }, 100 } },
    { { ELEMTYPE_UNK0, { 0x20000000, 0x01, 0x10 }, { 0x00000000, 0x00, 0x00 }, TOUCH_ON | TOUCH_SFX_NORMAL,
        BUMP_NONE, OCELEM_NONE },
      { 2, { { 0, -5, 50 }, 37 }, 100 } },
    { { ELEMTYPE_UNK0, { 0x20000000, 0x01, 0x10 }, { 0x00000000, 0x00, 0x00 }, TOUCH_ON | TOUCH_SFX_NORMAL,
        BUMP_NONE, OCELEM_NONE },
      { 2, { { 0, 0, 90 }, 50 }, 100 } },
};

static ColliderJntSphInit sJntSphInit3 = {
    { COLTYPE_NONE, AT_ON | AT_TYPE_ENEMY, AC_NONE, OC1_NONE, OC2_NONE, COLSHAPE_JNTSPH },
    ARRAY_COUNT(sJntSphElementsInit2),
    sJntSphElementsInit2,
};

static const u8 sDamageTable[32] = {
    /* Deku Nut       */ NV_MM_DMG_ENTRY(0, 0x1),
    /* Deku Stick     */ NV_MM_DMG_ENTRY(1, 0x0),
    /* Horse trample  */ NV_MM_DMG_ENTRY(1, 0x0),
    /* Explosives     */ NV_MM_DMG_ENTRY(1, 0x0),
    /* Zora boomerang */ NV_MM_DMG_ENTRY(0, 0x1),
    /* Normal arrow   */ NV_MM_DMG_ENTRY(1, 0x0),
    /* UNK_DMG_0x06   */ NV_MM_DMG_ENTRY(0, 0x0),
    /* Hookshot       */ NV_MM_DMG_ENTRY(0, 0xF),
    /* Goron punch    */ NV_MM_DMG_ENTRY(2, 0x0),
    /* Sword          */ NV_MM_DMG_ENTRY(1, 0x0),
    /* Goron pound    */ NV_MM_DMG_ENTRY(3, 0x0),
    /* Fire arrow     */ NV_MM_DMG_ENTRY(1, 0x2),
    /* Ice arrow      */ NV_MM_DMG_ENTRY(1, 0x3),
    /* Light arrow    */ NV_MM_DMG_ENTRY(2, 0x4),
    /* Goron spikes   */ NV_MM_DMG_ENTRY(1, 0x0),
    /* Deku spin      */ NV_MM_DMG_ENTRY(0, 0x1),
    /* Deku bubble    */ NV_MM_DMG_ENTRY(1, 0xE),
    /* Deku launch    */ NV_MM_DMG_ENTRY(2, 0x0),
    /* UNK_DMG_0x12   */ NV_MM_DMG_ENTRY(0, 0x1),
    /* Zora barrier   */ NV_MM_DMG_ENTRY(0, 0x5),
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

static CollisionCheckInfoInit sColChkInfoInit = { 3, 100, 100, 80 };

static InitChainEntry sInitChain[] = {
    ICHAIN_F32_DIV1000(gravity, -1000, ICHAIN_CONTINUE),
    ICHAIN_F32(targetArrowOffset, 1400, ICHAIN_STOP),
};

void NvMmDodongo_Init(Actor* thisx, PlayState* play) {
    EffectBlureInit2 blureInit = {
        2,
        8, // EFFECT_BLURE_ELEMENT_FLAG_8
        0,
        { 255, 255, 255, 255 },
        { 255, 255, 255, 64 },
        { 255, 255, 255, 0 },
        { 255, 255, 255, 0 },
        8,
        0,
        0, // EFF_BLURE_DRAW_MODE_SIMPLE
        0,
        { 0, 0, 0, 0 },
        { 0, 0, 0, 0 },
    };
    NvMmDodongo* this = (NvMmDodongo*)thisx;
    s32 i;

    Actor_ProcessInitChain(&this->actor, sInitChain);
    this->unk_32C.r = 255;
    this->unk_32C.g = 255;
    this->unk_32C.a = 200;
    this->unk_330.r = 255;
    this->unk_330.g = 10;
    this->unk_330.a = 200;
    this->unk_314.x = this->unk_314.y = this->unk_314.z = 1.0f;
    ActorShape_Init(&this->actor.shape, 0.0f, ActorShadow_DrawCircle, 48.0f);
    SkelAnime_Init(play, &this->skelAnime, (SkeletonHeader*)DODO("object_dodongo_Skel_008318"), A_WAIT,
                   this->jointTable, this->morphTable, OBJECT_DODONGO_LIMB_MAX);
    CollisionCheck_SetInfo(&this->actor.colChkInfo, &gNvMmNoDamageTable, &sColChkInfoInit);
    Collider_InitJntSph(play, &this->collider2);
    Collider_SetJntSph(play, &this->collider2, &this->actor, &sJntSphInit2, this->collider2Elements);
    Collider_InitJntSph(play, &this->collider1);
    Collider_SetJntSph(play, &this->collider1, &this->actor, &sJntSphInit1, this->collider1Elements);
    Collider_InitJntSph(play, &this->collider3);
    Collider_SetJntSph(play, &this->collider3, &this->actor, &sJntSphInit3, this->collider3Elements);

    // MM's damage-type masks as OoT's weapons' dmgFlags
    for (i = 0; i < ARRAY_COUNT(this->collider1Elements); i++) {
        this->collider1.elements[i].info.bumper.dmgFlags =
            NvMmEnemy_OotDmgFlags(sJntSphElementsInit1[i].info.bumper.dmgFlags);
    }
    for (i = 0; i < ARRAY_COUNT(this->collider2Elements); i++) {
        this->collider2.elements[i].info.elemType = ELEMTYPE_UNK2;
        this->collider2.elements[i].info.bumper.dmgFlags = NvMmEnemy_OotDmgFlags(0x77C34FE6);
    }

    Effect_Add(play, &this->unk_338, EFFECT_BLURE2, 0, 0, &blureInit);
    if (this->actor.params == 0) {
        Actor_SetScale(&this->actor, 3.0f / 160.0f);
        this->unk_334 = 1.0f;
    } else {
        Actor_SetScale(&this->actor, 3.0f / 80.0f);
        this->actor.colChkInfo.health = 12;
        this->unk_334 = 2.0f;

        for (i = 0; i < ARRAY_COUNT(this->collider1Elements); i++) {
            this->collider1.elements[i].dim.modelSphere.radius *= 2;
            this->collider1.elements[i].info.toucher.damage *= 2;
        }
        for (i = 0; i < ARRAY_COUNT(this->collider2Elements); i++) {
            this->collider2.elements[i].dim.modelSphere.radius *= 2;
        }
        for (i = 0; i < ARRAY_COUNT(this->collider3Elements); i++) {
            this->collider3.elements[i].dim.modelSphere.radius *= 2;
        }
    }

    this->actor.targetMode = 3;
    this->actor.draw = NvMmDodongo_Draw;
    func_808773C4(this);
}

void NvMmDodongo_Destroy(Actor* thisx, PlayState* play) {
    NvMmDodongo* this = (NvMmDodongo*)thisx;

    Effect_Delete(play, this->unk_338);
    Collider_DestroyJntSph(play, &this->collider2);
    Collider_DestroyJntSph(play, &this->collider3);
    Collider_DestroyJntSph(play, &this->collider1);
}

/* MM's EffectSsDFire, kept by the actor (OoT's needs object_dodongo loaded) */
static void NvMmDodongo_SpawnFire(NvMmDodongo* this, PlayState* play, Vec3f* pos, Vec3f* velocity, Vec3f* accel,
                                  s16 scale, s16 scaleStep, s16 alpha, s16 alphaStep, s16 fadeDelay, s16 life) {
    s32 i;

    for (i = 0; i < NV_DODONGO_FIRES; i++) {
        NvMmDodongoFire* fire = &this->fires[i];

        if (fire->life <= 0) {
            fire->pos = *pos;
            fire->velocity = *velocity;
            fire->accel = *accel;
            fire->scale = scale;
            fire->scaleStep = scaleStep;
            fire->alpha = alpha;
            fire->life = life;
            fire->fadeDelay = life - fadeDelay;
            fire->texIndex = (play->state.frames & 3) ^ 3;
            return;
        }
    }
}

static void NvMmDodongo_UpdateFires(NvMmDodongo* this) {
    s32 i;

    for (i = 0; i < NV_DODONGO_FIRES; i++) {
        NvMmDodongoFire* fire = &this->fires[i];

        if (fire->life <= 0) {
            continue;
        }
        fire->life--;
        Math_Vec3f_Sum(&fire->velocity, &fire->accel, &fire->velocity);
        Math_Vec3f_Sum(&fire->pos, &fire->velocity, &fire->pos);
        fire->texIndex = (fire->texIndex + 1) & 3;
        fire->scale += fire->scaleStep;
        if (fire->life < fire->fadeDelay) {
            fire->alpha -= 5; // MM's alphaStep here
            if (fire->alpha < 0) {
                fire->alpha = 0;
                fire->life = 0;
            }
        }
    }
}

static void NvMmDodongo_DrawFires(NvMmDodongo* this, PlayState* play) {
    static const char* sFireTextures[] = { DODO("gDodongoFire0Tex"), DODO("gDodongoFire1Tex"),
                                           DODO("gDodongoFire2Tex"), DODO("gDodongoFire3Tex") };
    s32 i;
    f32 scale;

    OPEN_DISPS(play->state.gfxCtx);

    for (i = 0; i < NV_DODONGO_FIRES; i++) {
        NvMmDodongoFire* fire = &this->fires[i];

        if (fire->life <= 0) {
            continue;
        }
        scale = fire->scale / 100.0f;
        Matrix_Translate(fire->pos.x, fire->pos.y, fire->pos.z, MTXMODE_NEW);
        Matrix_Scale(scale, scale, scale, MTXMODE_APPLY);
        Matrix_Mult(&play->billboardMtxF, MTXMODE_APPLY);
        gSPMatrix(POLY_XLU_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
        Gfx_SetupDL_60NoCDXlu(play->state.gfxCtx);
        gDPSetEnvColor(POLY_XLU_DISP++, 255, 0, 0, 0);
        gDPSetPrimColor(POLY_XLU_DISP++, 0, 0, 255, 255, 50, fire->alpha);
        gSPSegment(POLY_XLU_DISP++, 0x08, sFireTextures[fire->texIndex]);
        gSPDisplayList(POLY_XLU_DISP++, (Gfx*)DODO("gDodongoFireDL"));
    }

    CLOSE_DISPS(play->state.gfxCtx);
}

/* its feet's dust (brown, white on snow) */
static void func_80876930(NvMmDodongo* this, PlayState* play, Vec3f* arg2) {
    static Color_RGBA8 D_8087932C = { 250, 250, 250, 255 };
    static Color_RGBA8 D_80879330 = { 180, 180, 180, 255 };
    static Color_RGBA8 D_80879334 = { 170, 130, 90, 255 };
    static Color_RGBA8 D_80879338 = { 100, 60, 20, 255 };
    static Vec3f D_8087933C = { 0.0f, 0.3f, 0.0f };
    s32 i;
    Vec3f sp88;
    Color_RGBA8* sp80;
    Color_RGBA8* sp7C;
    s16 temp1;
    s16 temp2;
    f32 temp3;

    if ((this->actor.floorPoly != NULL) &&
        (SurfaceType_GetSfx(&play->colCtx, this->actor.floorPoly, this->actor.floorBgId) == SURFACE_MATERIAL_SNOW)) {
        sp80 = &D_8087932C;
        sp7C = &D_80879330;
    } else {
        sp80 = &D_80879334;
        sp7C = &D_80879338;
    }

    temp1 = this->unk_334 * 300.0f;
    temp2 = this->unk_334 * 15.0f;
    temp3 = this->unk_334 * 30.0f;

    for (i = 0; i < 3; i++) {
        sp88.x = Rand_CenteredFloat(temp3) + arg2->x;
        sp88.y = Rand_ZeroFloat(5.0f) + this->actor.floorHeight;
        sp88.z = Rand_CenteredFloat(temp3) + arg2->z;
        D_8087933C.x = Rand_CenteredFloat(2.0f);
        D_8087933C.z = Rand_CenteredFloat(2.0f);
        func_8002829C(play, &sp88, &sZeroVec, &D_8087933C, sp80, sp7C, temp1, temp2);
    }
}

/* in front: breathe fire; beside or behind: sweep the tail */
static void func_80876B08(NvMmDodongo* this, PlayState* play) {
    Player* player = GET_PLAYER(play);
    s16 yDiff = this->actor.yawTowardsPlayer - this->actor.shape.rot.y;

    if (ABS(yDiff) < 0x4000) {
        if (!(player->stateFlags1 & PLAYER_STATE1_ON_HORSE) && (NvMmMask_Worn() != MM_PLAYER_MASK_STONE)) {
            func_808777A8(this);
        } else {
            func_80877494(this);
        }
    } else if (NvMmMask_Worn() != MM_PLAYER_MASK_STONE) {
        func_80878354(this);
    } else {
        func_80877494(this);
    }
}

static void func_80876BD0(NvMmDodongo* this, PlayState* play, s32 arg2) {
    if (this->actor.colChkInfo.damageEffect == 2) {
        this->drawDmgEffType = NV_MM_DMGEFF_FIRE;
        this->drawDmgEffScale = 0.75f;
        this->drawDmgEffAlpha = 4.0f;
    } else if (this->actor.colChkInfo.damageEffect == 4) {
        this->drawDmgEffType = NV_MM_DMGEFF_LIGHT_ORBS;
        this->drawDmgEffScale = 0.75f;
        this->drawDmgEffAlpha = 4.0f;
        // MM also spawns En_Clear_Tag's large light rays at the hit (mm/BACKLOG.md)
    }
}

static void func_80876CAC(NvMmDodongo* this) {
    this->drawDmgEffType = NV_MM_DMGEFF_FROZEN_NO_SFX;
    this->collider1.base.colType = COLTYPE_HIT3;
    this->drawDmgEffScale = 0.75f;
    this->drawDmgEffFrozenSteamScale = 1.125f;
    this->drawDmgEffAlpha = 1.0f;
    this->timer = 80;
    this->actor.flags &= ~ACTOR_FLAG_HOOKSHOT_PULLS_PLAYER;
    Actor_SetColorFilter(&this->actor, 0x4000, 255, 0, 80);
}

static void func_80876D28(NvMmDodongo* this, PlayState* play) {
    if (this->drawDmgEffType == NV_MM_DMGEFF_FROZEN_NO_SFX) {
        this->timer = 0;
        this->actor.colorFilterTimer = 0;
        this->drawDmgEffType = NV_MM_DMGEFF_FIRE;
        this->collider1.base.colType = COLTYPE_HIT0;
        this->drawDmgEffAlpha = 0.0f;
        NvMmEnemy_SpawnIceEffects(play, &this->actor, this->bodyPartsPos, DODONGO_BODYPART_MAX, 2,
                                  this->unk_334 * 0.3f, this->unk_334 * 0.2f);
        this->actor.flags |= ACTOR_FLAG_HOOKSHOT_PULLS_PLAYER;
    }
}

/* smoke from its mouth and nostrils (an eaten bomb, its death) */
static void func_80876DC4(NvMmDodongo* this, PlayState* play) {
    Vec3f sp80;
    Vec3f sp74;
    Vec3f sp68;
    s16 sp66;
    s16 sp64;
    s16 sp62;
    f32 temp_f22;
    f32 temp_f20;

    Math_Vec3f_Copy(&sp68, &this->bodyPartsPos[DODONGO_BODYPART_0]);
    sp66 = ((s32)Rand_Next() >> 0x12) + this->actor.shape.rot.y;
    temp_f20 = Math_CosS(sp66);
    temp_f22 = Math_SinS(sp66);

    if (this->unk_32C.r > 30) {
        this->unk_32C.r -= 16;
        this->unk_32C.g += -16;
    }

    if (this->unk_32C.b < 30) {
        this->unk_32C.b += 5;
        this->unk_32C.a += 8;
        this->unk_330.a += 8;
    }

    if (this->unk_330.r != 0) {
        this->unk_330.r -= 15;
    }

    if (this->unk_330.g != 0) {
        this->unk_330.g--;
    }

    sp80.x = temp_f22 * 3.5f * this->unk_334;
    sp80.y = this->unk_330.r * 0.02f * this->unk_334;
    sp80.z = temp_f20 * 3.5f * this->unk_334;
    sp74.x = (Rand_ZeroFloat(0.1f) + 0.15f) * -temp_f22 * this->unk_334;
    sp74.y = this->unk_334 * 0.3f;
    sp74.z = (Rand_ZeroFloat(0.1f) + 0.15f) * -temp_f20 * this->unk_334;
    sp64 = this->unk_334 * 100.0f;
    sp62 = this->unk_334 * 25.0f;
    func_8002836C(play, &sp68, &sp80, &sp74, &this->unk_32C, &this->unk_330, sp64, sp62, 0x14);

    sp66 = (Rand_Next() >> 0x13) + this->actor.shape.rot.y;
    temp_f20 = Math_CosS(sp66);
    temp_f22 = Math_SinS(sp66);

    sp68.x -= (temp_f20 * 6.0f) * this->unk_334;
    sp68.z += (temp_f22 * 6.0f) * this->unk_334;

    sp80.x = -temp_f20 * 3.5f * this->unk_334;
    sp80.z = temp_f22 * 3.5f * this->unk_334;

    sp74.x = (Rand_ZeroFloat(0.1f) + 0.15f) * temp_f20 * this->unk_334;
    sp74.z = (Rand_ZeroFloat(0.1f) + 0.15f) * -temp_f22 * this->unk_334;
    func_8002836C(play, &sp68, &sp80, &sp74, &this->unk_32C, &this->unk_330, sp64, sp62, 0x14);

    sp68.x = this->bodyPartsPos[DODONGO_BODYPART_0].x + (temp_f20 * 6.0f * this->unk_334);
    sp68.z = this->bodyPartsPos[DODONGO_BODYPART_0].z - (temp_f22 * 6.0f * this->unk_334);
    sp80.x *= -1.0f;
    sp80.z *= -1.0f;
    sp74.x = (Rand_ZeroFloat(0.1f) + 0.15f) * -temp_f20 * this->unk_334;
    sp74.z = (Rand_ZeroFloat(0.1f) + 0.15f) * temp_f22 * this->unk_334;
    func_8002836C(play, &sp68, &sp80, &sp74, &this->unk_32C, &this->unk_330, sp64, sp62, 0x14);
}

/* breathing fire */
static s32 func_8087721C(NvMmDodongo* this) {
    if ((this->actionFunc == func_8087784C) && (this->skelAnime.curFrame >= 29.0f) &&
        (this->skelAnime.curFrame <= 43.0f)) {
        return true;
    }
    return false;
}

/* a lit bomb at its mouth */
static s32 func_80877278(NvMmDodongo* this, PlayState* play) {
    Player* player = GET_PLAYER(play);
    Actor* explosive = play->actorCtx.actorLists[ACTORCAT_EXPLOSIVE].head;
    Vec3f sp44;

    while (explosive != NULL) {
        if (!explosive->params && (explosive->parent == NULL) && (explosive->update != NULL) &&
            (explosive != player->interactRangeActor) &&
            (((explosive->id == ACTOR_EN_BOM) && (((EnBom*)explosive)->timer > 0)) ||
             ((explosive->id == ACTOR_EN_BOMBF) && (((EnBombf*)explosive)->timer > 0)))) {
            Math_Vec3f_Diff(&explosive->world.pos, &this->unk_308, &sp44);
            if ((fabsf(sp44.x) < 20.0f) && (fabsf(sp44.y) < 10.0f) && (fabsf(sp44.z) < 20.0f)) {
                this->actor.child = explosive;
                explosive->freezeTimer = 30000; // 25 minutes
                return true;
            }
        }
        explosive = explosive->next;
    }
    return false;
}

static void func_808773C4(NvMmDodongo* this) {
    Animation_MorphToLoop(&this->skelAnime, A_WAIT, -4.0f);
    this->actor.speedXZ = 0.0f;
    this->timer = Rand_S16Offset(30, 50);
    this->actionFunc = func_80877424;
}

/* standing */
static void func_80877424(NvMmDodongo* this, PlayState* play) {
    SkelAnime_Update(&this->skelAnime);
    if (this->timer != 0) {
        this->timer--;
    }

    if (this->timer == 0) {
        if (Animation_OnFrame(&this->skelAnime, 0.0f)) {
            func_80877494(this);
        }
    }
}

static void func_80877494(NvMmDodongo* this) {
    Animation_MorphToLoop(&this->skelAnime, A_WALK, -4.0f);
    this->actor.speedXZ = this->unk_334 * 1.5f;
    this->timer = Rand_S16Offset(50, 70);
    this->actionFunc = func_80877500;
}

/* walking: to Link within 400 of its spot, else about */
static void func_80877500(NvMmDodongo* this, PlayState* play) {
    Player* player = GET_PLAYER(play);
    Vec3f sp30;
    s16 temp_v1;

    SkelAnime_Update(&this->skelAnime);
    if (Animation_OnFrame(&this->skelAnime, 19.0f)) {
        Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_DODO_J_WALK);
        sp30.x = this->collider1Elements[2].dim.worldSphere.center.x;
        sp30.y = this->collider1Elements[2].dim.worldSphere.center.y;
        sp30.z = this->collider1Elements[2].dim.worldSphere.center.z;
        func_80876930(this, play, &sp30);
    } else if (Animation_OnFrame(&this->skelAnime, 39.0f)) {
        Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_DODO_J_WALK);
        sp30.x = this->collider1Elements[1].dim.worldSphere.center.x;
        sp30.y = this->collider1Elements[1].dim.worldSphere.center.y;
        sp30.z = this->collider1Elements[1].dim.worldSphere.center.z;
        func_80876930(this, play, &sp30);
    }

    if ((Math_Vec3f_DistXZ(&this->actor.home.pos, &player->actor.world.pos) < 400.0f) &&
        (NvMmMask_Worn() != MM_PLAYER_MASK_STONE)) {
        temp_v1 = this->actor.yawTowardsPlayer - this->actor.shape.rot.y;
        Math_ScaledStepToS(&this->actor.world.rot.y, this->actor.yawTowardsPlayer, 0x1F4);
        if (this->actor.xzDistToPlayer < (100.0f * this->unk_334)) {
            if ((ABS(temp_v1) < 0x1388) && (this->actor.yDistToPlayer < 60.0f) &&
                !(player->stateFlags1 & PLAYER_STATE1_ON_HORSE)) {
                func_808777A8(this);
            }
        }
    } else {
        if ((Actor_WorldDistXZToPoint(&this->actor, &this->actor.home.pos) > 150.0f) ||
            (NvMmMask_Worn() == MM_PLAYER_MASK_STONE)) {
            Math_ScaledStepToS(&this->actor.world.rot.y, Actor_WorldYawTowardPoint(&this->actor, &this->actor.home.pos),
                               0x1F4);
        }

        this->timer--;
        if (this->timer == 0) {
            if (Rand_ZeroOne() > 0.7f) {
                this->timer = Rand_S16Offset(50, 70);
            } else {
                func_808773C4(this);
            }
        }
    }

    this->actor.shape.rot.y = this->actor.world.rot.y;
}

static void func_808777A8(NvMmDodongo* this) {
    s32 i;
    Sphere16* sph;

    Animation_MorphToPlayOnce(&this->skelAnime, A_FIRE, -4.0f);
    this->actor.speedXZ = 0.0f;

    for (i = 0; i < ARRAY_COUNT(this->collider3Elements); i++) {
        sph = &this->collider3.elements[i].dim.worldSphere;

        sph->center.x = this->bodyPartsPos[DODONGO_BODYPART_0].x;
        sph->center.y = this->bodyPartsPos[DODONGO_BODYPART_0].y;
        sph->center.z = this->bodyPartsPos[DODONGO_BODYPART_0].z;
        sph->radius = 0;
    }

    NvMmDodongo_Log(this, "breathes fire");
    this->actionFunc = func_8087784C;
}

/* breathing fire */
static void func_8087784C(NvMmDodongo* this, PlayState* play) {
    static Vec3f D_80879348 = { 0.0f, 0.9f, 0.0f };
    static Vec3f D_80879354 = { 0.0f, 0.0f, 0.0f };
    s16 frame;
    ColliderJntSphElement* jntSphElem;
    s32 i;
    s32 end;
    f32 temp_f2;
    f32 temp_f12;

    if (Animation_OnFrame(&this->skelAnime, 24.0f)) {
        Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_DODO_J_CRY);
    }

    if (func_8087721C(this)) {
        Actor_PlaySfx_Flagged(&this->actor, NV_MM_SE_EN_DODO_J_FIRE - SFX_FLAG);
        frame = this->skelAnime.curFrame - 29.0f;
        end = frame >> 1;
        if (end > 3) {
            end = 3;
        }

        jntSphElem = &this->collider3.elements[0];
        temp_f2 = Math_SinS(this->actor.shape.rot.y) * this->unk_334;
        temp_f12 = Math_CosS(this->actor.shape.rot.y) * this->unk_334;

        for (i = 0; i < end; i++, jntSphElem++) {
            jntSphElem->dim.worldSphere.center.x =
                this->bodyPartsPos[DODONGO_BODYPART_0].x + (jntSphElem->dim.modelSphere.center.z * temp_f2);
            jntSphElem->dim.worldSphere.center.y =
                this->bodyPartsPos[DODONGO_BODYPART_0].y + (jntSphElem->dim.modelSphere.center.y * this->unk_334);
            jntSphElem->dim.worldSphere.center.z =
                this->bodyPartsPos[DODONGO_BODYPART_0].z + (jntSphElem->dim.modelSphere.center.z * temp_f12);
            jntSphElem->dim.worldSphere.radius = jntSphElem->dim.modelSphere.radius;
        }

        D_80879354.y = this->unk_334 * -4.5f;
        D_80879348.x = 2.5f * temp_f2;
        D_80879348.y = this->unk_334 * 1.4f;
        D_80879348.z = 2.5f * temp_f12;
        NvMmDodongo_SpawnFire(this, play, &this->bodyPartsPos[DODONGO_BODYPART_0], &D_80879354, &D_80879348,
                              this->unk_334 * 100.0f, this->unk_334 * 35.0f, 0xFF - (frame * 10), 5, 0, 8);
    } else if ((this->skelAnime.curFrame >= 2.0f) && (this->skelAnime.curFrame <= 20.0f)) {
        Actor_PlaySfx_Flagged(&this->actor, NV_MM_SE_EN_DODO_J_BREATH - SFX_FLAG);
    }

    if (SkelAnime_Update(&this->skelAnime)) {
        func_80877D50(this);
    }
}

static void func_80877D50(NvMmDodongo* this) {
    Animation_PlayOnce(&this->skelAnime, A_FIRE_WAIT);
    this->actionFunc = func_80877D90;
}

static void func_80877D90(NvMmDodongo* this, PlayState* play) {
    if (SkelAnime_Update(&this->skelAnime)) {
        func_808773C4(this);
        this->timer = Rand_S16Offset(10, 20);
    }
}

static void func_80877DE0(NvMmDodongo* this) {
    Animation_Change(&this->skelAnime, A_FIRE, -1.0f, 35.0f, 0.0f, ANIMMODE_ONCE, -4.0f);
    this->actor.flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED;
    this->timer = 25;
    NvMmDodongo_Log(this, "eats a bomb");
    this->actionFunc = func_80877E60;
    this->actor.speedXZ = 0.0f;
}

/* a bomb eaten, going off inside */
static void func_80877E60(NvMmDodongo* this, PlayState* play) {
    static Vec3f D_80879360 = { 0.0f, 0.6f, 0.0f };
    static Color_RGBA8 D_8087936C = { 255, 255, 255, 255 };
    Vec3f sp84;
    Vec3f sp78;
    s16 i;
    Actor* explosive = play->actorCtx.actorLists[ACTORCAT_EXPLOSIVE].head;
    Vec3f sp64;
    s16 sp5E;
    s16 sp5C;

    while (explosive != NULL) {
        if (explosive == this->actor.child) {
            break;
        }
        explosive = explosive->next;
    }

    if (explosive == NULL) {
        this->actor.child = NULL;
    }

    if (this->actor.child != NULL) {
        Math_Vec3f_Copy(&this->actor.child->world.pos, &this->unk_308);
        this->actor.child->freezeTimer = 30000; // 25 minutes
    }

    if (Animation_OnFrame(&this->skelAnime, 28.0f)) {
        Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_DODO_J_EAT);
        if (this->actor.child != NULL) {
            Actor_Kill(this->actor.child);
            this->actor.child = NULL;
        }
        this->actor.flags &= ~ACTOR_FLAG_UPDATE_CULLING_DISABLED;
    } else if (this->skelAnime.playSpeed > -0.5f) {
        this->timer--;
        if (this->timer == 10) {
            for (i = 10; i >= 0; i--) {
                sp84.x = Rand_CenteredFloat(10.0f);
                sp84.y = Rand_CenteredFloat(10.0f);
                sp84.z = Rand_CenteredFloat(10.0f);
                sp78.x = sp84.x * -0.1f;
                sp78.y = sp84.y * -0.1f;
                sp78.z = sp84.z * -0.1f;
                sp64.x = this->collider1Elements[0].dim.worldSphere.center.x + sp84.x;
                sp64.y = this->collider1Elements[0].dim.worldSphere.center.y + sp84.y;
                sp64.z = this->collider1Elements[0].dim.worldSphere.center.z + sp84.z;
                func_8002836C(play, &sp64, &sp84, &sp78, &this->unk_32C, &this->unk_330, this->unk_334 * 400.0f,
                              this->unk_334 * 10.0f, 10);
            }

            Audio_PlayActorSound2(&this->actor, NV_MM_SE_IT_BOMB_EXPLOSION);
            if (this->actor.colChkInfo.health <= 4) {
                this->actor.colChkInfo.health = 0;
                Enemy_StartFinishingBlow(play, &this->actor);
            } else {
                this->actor.colChkInfo.health -= 4;
            }
            NvMmDodongo_Log(this, "the bomb goes off inside");
            Actor_SetColorFilter(&this->actor, 0x4000, 120, 0, 8);
        }
    } else if (Animation_OnFrame(&this->skelAnime, 24.0f)) {
        this->timer--;
        this->skelAnime.playSpeed = 0.0f;
    }

    if (this->skelAnime.curFrame <= 27.0f) {
        if ((this->skelAnime.curFrame <= 25.0f) && (this->timer < 11)) {
            func_80876DC4(this, play);
        } else {
            sp5E = this->unk_334 * 50.0f;
            sp5C = this->unk_334 * 5.0f;
            Math_Vec3f_Copy(&sp64, &this->bodyPartsPos[DODONGO_BODYPART_0]);
            func_8002829C(play, &sp64, &sZeroVec, &D_80879360, &D_8087936C, &D_8087936C, sp5E, sp5C);
            sp64.x -= Math_CosS(this->actor.shape.rot.y) * 6.0f * this->unk_334;
            sp64.z += Math_SinS(this->actor.shape.rot.y) * 6.0f * this->unk_334;
            func_8002829C(play, &sp64, &sZeroVec, &D_80879360, &D_8087936C, &D_8087936C, sp5E, sp5C);
            sp64.x = (2.0f * this->bodyPartsPos[DODONGO_BODYPART_0].x) - sp64.x;
            sp64.z = (2.0f * this->bodyPartsPos[DODONGO_BODYPART_0].z) - sp64.z;
            func_8002829C(play, &sp64, &sZeroVec, &D_80879360, &D_8087936C, &D_8087936C, sp5E, sp5C);
        }
    }

    this->unk_314.z = Math_SinS((this->actor.colorFilterTimer * 0x1000) >> 1) + 1.0f;
    this->unk_314.x = Math_SinS(this->actor.colorFilterTimer * 0x1000) + 1.0f;
    this->unk_314.y = this->unk_314.z;
    SkelAnime_Update(&this->skelAnime);
    if (this->timer == 0) {
        if (this->actor.colChkInfo.health == 0) {
            func_80878724(this);
        } else {
            func_8087864C(this);
        }
        this->unk_304 = 1;
    }
}

/* the tail's sweep */
static void func_80878354(NvMmDodongo* this) {
    AnimationHeader* anim;
    s16 yDiff = this->actor.yawTowardsPlayer - this->actor.shape.rot.y;

    this->unk_306 = (0xFFFF - ABS(yDiff)) / 15;

    if (yDiff >= 0) {
        anim = A_LEFT;
        this->unk_306 = -this->unk_306;
    } else {
        anim = A_RIGHT;
    }

    Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_DODO_J_TAIL);
    Animation_PlayOnceSetSpeed(&this->skelAnime, anim, 2.0f);
    this->timer = 0;
    this->collider1.base.atFlags |= AT_ON;
    this->unk_304 = -1;
    NvMmDodongo_Log(this, "sweeps its tail");
    this->actionFunc = func_80878424;
}

static void func_80878424(NvMmDodongo* this, PlayState* play) {
    Player* player = GET_PLAYER(play);
    Vec3f sp20;

    this->timer++;
    if (SkelAnime_Update(&this->skelAnime)) {
        if (!(player->stateFlags1 & PLAYER_STATE1_ON_HORSE) && (NvMmMask_Worn() != MM_PLAYER_MASK_STONE)) {
            this->collider1.base.atFlags &= ~AT_ON;
            func_808777A8(this);
        } else {
            func_80877494(this);
        }
        return;
    }

    this->actor.world.rot.y += this->unk_306;
    this->actor.shape.rot.y = this->actor.world.rot.y;
    sp20.x = this->collider1Elements[1].dim.worldSphere.center.x;
    sp20.y = this->collider1Elements[1].dim.worldSphere.center.y;
    sp20.z = this->collider1Elements[1].dim.worldSphere.center.z;
    func_80876930(this, play, &sp20);
    sp20.x = this->collider1Elements[2].dim.worldSphere.center.x;
    sp20.y = this->collider1Elements[2].dim.worldSphere.center.y;
    sp20.z = this->collider1Elements[2].dim.worldSphere.center.z;
    func_80876930(this, play, &sp20);
    CollisionCheck_SetAT(play, &play->colChkCtx, &this->collider1.base);
    this->actor.flags |= ACTOR_FLAG_SFX_FOR_PLAYER_BODY_HIT;
}

static void func_80878594(NvMmDodongo* this) {
    this->actionFunc = func_808785B0;
    this->actor.speedXZ = 0.0f;
}

/* stunned or frozen */
static void func_808785B0(NvMmDodongo* this, PlayState* play) {
    if (this->timer != 0) {
        this->timer--;
    }

    if (this->timer == 0) {
        func_80876D28(this, play);
        if (this->actor.colChkInfo.health == 0) {
            func_80878724(this);
        } else if (this->actor.xzDistToPlayer > (100.0f * this->unk_334)) {
            func_80877494(this);
        } else {
            func_80876B08(this, play);
        }
    }
}

static void func_8087864C(NvMmDodongo* this) {
    Animation_MorphToPlayOnce(&this->skelAnime, A_DMG, -4.0f);
    Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_DODO_J_DAMAGE);
    this->timer = 0;
    this->unk_304 = 0;
    this->actor.speedXZ = 0.0f;
    Actor_SetColorFilter(&this->actor, 0x4000, 255, 0, 8);
    this->actionFunc = func_808786C8;
}

/* hurt */
static void func_808786C8(NvMmDodongo* this, PlayState* play) {
    if (this->unk_304 == 1) {
        func_80876DC4(this, play);
    }

    if (SkelAnime_Update(&this->skelAnime)) {
        func_80876B08(this, play);
    }
}

static void func_80878724(NvMmDodongo* this) {
    Animation_MorphToPlayOnce(&this->skelAnime, A_DIE, -8.0f);
    this->timer = 0;
    this->unk_304 = 0;
    Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_DODO_J_DEAD);
    this->actor.flags &= ~ACTOR_FLAG_ATTENTION_ENABLED;
    this->actor.speedXZ = 0.0f;
    Actor_SetColorFilter(&this->actor, 0x4000, 255, 0, 8);
    NvMmDodongo_Log(this, "dying");
    this->actionFunc = func_808787B0;
}

/* dying: it blows up */
static void func_808787B0(NvMmDodongo* this, PlayState* play) {
    if (this->skelAnime.curFrame < 35.0f) {
        if (this->unk_304 != 0) {
            func_80876DC4(this, play);
        }
    } else if (this->actor.colorFilterTimer == 0) {
        Actor_SetColorFilter(&this->actor, 0x4000, 120, 0, 4);
    }

    if (SkelAnime_Update(&this->skelAnime)) {
        if (this->timer == 0) {
            EnBom* bomb = (EnBom*)Actor_Spawn(&play->actorCtx, play, ACTOR_EN_BOM, this->actor.world.pos.x,
                                              this->actor.world.pos.y, this->actor.world.pos.z, 0, 0, 0, BOMB_BODY);
            if (bomb != NULL) {
                bomb->timer = 0;
            }
            this->timer = 8;
        }
    } else if (Animation_OnFrame(&this->skelAnime, 52.0f)) {
        Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_GERUDOFT_DOWN);
    }

    if (this->timer != 0) {
        this->timer--;
        if (this->timer == 0) {
            if (this->actor.params == 0) {
                Item_DropCollectibleRandom(play, &this->actor, &this->actor.world.pos, 0x90);
            } else {
                Item_DropCollectible(play, &this->actor.world.pos, ITEM00_RUPEE_PURPLE);
            }
            NvMmDodongo_Log(this, "dead");
            Actor_Kill(&this->actor);
        }
    }
}

static s32 NvMmDodongo_HitElement(ColliderJntSph* collider, s32 count) {
    s32 i;

    for (i = 0; i < count; i++) {
        if (collider->elements[i].info.bumperFlags & BUMP_HIT) {
            break;
        }
    }
    return i;
}

static void NvMmDodongo_UpdateDamage(NvMmDodongo* this, PlayState* play) {
    Vec3f sp3C;
    s32 i;

    if (this->collider2.base.acFlags & (AC_HIT | AC_BOUNCED)) {
        // its armor
        this->collider2.base.acFlags &= ~(AC_HIT | AC_BOUNCED);
        this->collider1.base.acFlags &= ~AC_HIT;

        i = NvMmDodongo_HitElement(&this->collider2, ARRAY_COUNT(this->collider2Elements));
        if ((i != ARRAY_COUNT(this->collider2Elements)) &&
            NvMmEnemy_TakeDamage(&this->actor, &this->collider2.elements[i].info, sDamageTable) &&
            ((this->drawDmgEffType != NV_MM_DMGEFF_FROZEN_NO_SFX) ||
             !((0xDB0B3 >> NvMmEnemy_MmDamageType(this->collider2.elements[i].info.acHitInfo->toucher.dmgFlags)) &
               1))) {
            func_80876D28(this, play);
            Math_Vec3s_ToVec3f(&sp3C, &this->collider2.elements[i].info.bumper.hitPos);
            if (this->actor.colChkInfo.damageEffect == 0xF) {
                CollisionCheck_BlueBlood(play, NULL, &sp3C);
                EffectSsHitMark_SpawnFixedScale(play, 0, &sp3C); // white
            } else if (this->actor.colChkInfo.damageEffect != 0xE) {
                EffectSsHitMark_SpawnFixedScale(play, 3, &sp3C); // metal
                CollisionCheck_SpawnShieldParticlesMetalSound(play, &sp3C, &this->actor.projectedPos);
            }
            NvMmDodongo_Log(this, "a hit on its armor");
        }
    } else if (this->collider1.base.acFlags & AC_HIT) {
        this->collider2.base.acFlags &= ~AC_HIT;
        this->collider1.base.acFlags &= ~AC_HIT;

        i = NvMmDodongo_HitElement(&this->collider1, ARRAY_COUNT(this->collider1Elements));
        if ((i == ARRAY_COUNT(this->collider1Elements)) ||
            !NvMmEnemy_TakeDamage(&this->actor, &this->collider1.elements[i].info, sDamageTable)) {
            return;
        }
        NvMmEnemy_SetDropFlag(&this->actor, &this->collider1.elements[i].info);

        if ((this->drawDmgEffType != NV_MM_DMGEFF_FROZEN_NO_SFX) ||
            !((0xDB0B3 >> NvMmEnemy_MmDamageType(this->collider1.elements[i].info.acHitInfo->toucher.dmgFlags)) &
              1)) {
            func_80876D28(this, play);
            if (this->actor.colChkInfo.damageEffect != 0xF) {
                if (!Actor_ApplyDamage(&this->actor)) {
                    Enemy_StartFinishingBlow(play, &this->actor);
                    if (this->actor.colChkInfo.damageEffect == 3) {
                        func_80876CAC(this);
                        this->timer = 3;
                        this->collider1.base.acFlags &= ~AC_ON;
                        this->collider2.base.acFlags &= ~AC_ON;
                        func_80878594(this);
                    } else {
                        func_80876BD0(this, play, i);
                        func_80878724(this);
                    }
                } else if (this->actor.colChkInfo.damageEffect == 1) {
                    this->timer = 40;
                    Actor_SetColorFilter(&this->actor, 0, 255, 0, 40);
                    Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_COMMON_FREEZE);
                    func_80878594(this);
                } else if (this->actor.colChkInfo.damageEffect == 5) {
                    this->timer = 40;
                    Actor_SetColorFilter(&this->actor, 0, 255, 0, 40);
                    Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_COMMON_FREEZE);
                    this->drawDmgEffType = NV_MM_DMGEFF_ELECTRIC_SPARKS_SMALL;
                    this->drawDmgEffScale = 0.75f;
                    this->drawDmgEffAlpha = 2.0f;
                    func_80878594(this);
                } else if (this->actor.colChkInfo.damageEffect == 3) {
                    func_80876CAC(this);
                    func_80878594(this);
                } else {
                    func_80876BD0(this, play, i);
                    func_8087864C(this);
                }
            }
        }
    }
}

void NvMmDodongo_Update(Actor* thisx, PlayState* play) {
    NvMmDodongo* this = (NvMmDodongo*)thisx;

    // (OoT's SetAT clears AT_HIT: looked at before)
    if (this->collider3.base.atFlags & AT_HIT) {
        this->collider3.base.atFlags &= ~AT_HIT;
        NvMmDodongo_Log(this, "burns Link");
    }
    if (this->collider1.base.atFlags & AT_HIT) {
        this->collider1.base.atFlags &= ~AT_HIT;
        NvMmDodongo_Log(this, "hits Link with its tail");
    }

    NvMmDodongo_UpdateDamage(this, play);
    this->actionFunc(this, play);
    Actor_MoveXZGravity(&this->actor);
    Actor_UpdateBgCheckInfo(play, &this->actor, 75.0f, 60.0f, 70.0f, 1 | 4 | 8 | 0x10);
    if (this->actor.bgCheckFlags & BGCHECKFLAG_GROUND_TOUCH) {
        Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_GERUDOFT_DOWN);
    }

    CollisionCheck_SetOC(play, &play->colChkCtx, &this->collider1.base);
    if (this->actionFunc != func_808787B0) {
        CollisionCheck_SetAC(play, &play->colChkCtx, &this->collider2.base);
        if ((this->actionFunc != func_808786C8) && (this->actionFunc != func_80877E60)) {
            CollisionCheck_SetAC(play, &play->colChkCtx, &this->collider1.base);
            if ((this->actionFunc != func_8087784C) && func_80877278(this, play)) {
                func_80877DE0(this);
            }
        }
    }

    if (func_8087721C(this)) {
        CollisionCheck_SetAT(play, &play->colChkCtx, &this->collider3.base);
    }

    NvMmDodongo_UpdateFires(this);

    if (this->drawDmgEffAlpha > 0.0f) {
        if (this->drawDmgEffType != NV_MM_DMGEFF_FROZEN_NO_SFX) {
            Math_StepToF(&this->drawDmgEffAlpha, 0.0f, 0.05f);
            this->drawDmgEffScale = (this->drawDmgEffAlpha + 1.0f) * 0.375f;
            this->drawDmgEffScale = (this->drawDmgEffScale > 0.75f) ? 0.75f : this->drawDmgEffScale;
        } else if (!Math_StepToF(&this->drawDmgEffFrozenSteamScale, 0.75f, 0.01875f)) {
            Actor_PlaySfx_Flagged(&this->actor, NV_MM_SE_EV_ICE_FREEZE - SFX_FLAG);
        }
    }
}

static s32 NvMmDodongo_OverrideLimbDraw(PlayState* play, s32 limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot,
                                        void* thisx) {
    NvMmDodongo* this = (NvMmDodongo*)thisx;

    if (limbIndex == OBJECT_DODONGO_LIMB_01) {
        pos->z += 1000.0f;
    } else if ((limbIndex == OBJECT_DODONGO_LIMB_0F) || (limbIndex == OBJECT_DODONGO_LIMB_10)) {
        Matrix_Scale(this->unk_314.x, this->unk_314.y, this->unk_314.z, MTXMODE_APPLY);
    }

    return false;
}

static Vec3f D_80879370 = { 1800.0f, 1200.0f, 0.0f };
static Vec3f D_8087937C = { 1500.0f, 300.0f, 0.0f };

static s8 sLimbToBodyParts[OBJECT_DODONGO_LIMB_MAX] = {
    BODYPART_NONE,      BODYPART_NONE,      BODYPART_NONE,      BODYPART_NONE,      BODYPART_NONE,
    BODYPART_NONE,      BODYPART_NONE,      BODYPART_NONE,      BODYPART_NONE,      BODYPART_NONE,
    BODYPART_NONE,      BODYPART_NONE,      BODYPART_NONE,      DODONGO_BODYPART_2, DODONGO_BODYPART_3,
    DODONGO_BODYPART_4, BODYPART_NONE,      BODYPART_NONE,      BODYPART_NONE,      BODYPART_NONE,
    BODYPART_NONE,      DODONGO_BODYPART_5, DODONGO_BODYPART_6, BODYPART_NONE,      BODYPART_NONE,
    BODYPART_NONE,      BODYPART_NONE,      BODYPART_NONE,      DODONGO_BODYPART_7, DODONGO_BODYPART_8,
    BODYPART_NONE,
};

static void NvMmDodongo_PostLimbDraw(PlayState* play, s32 limbIndex, Gfx** dList, Vec3s* rot, void* thisx) {
    NvMmDodongo* this = (NvMmDodongo*)thisx;

    Collider_UpdateSpheres(limbIndex, &this->collider1);
    Collider_UpdateSpheres(limbIndex, &this->collider2);
    if (sLimbToBodyParts[limbIndex] != BODYPART_NONE) {
        Matrix_MultVec3f(&sZeroVec, &this->bodyPartsPos[sLimbToBodyParts[limbIndex]]);
    }

    if (limbIndex == OBJECT_DODONGO_LIMB_07) {
        Vec3f down = { 0.0f, -200.0f, 0.0f };

        Matrix_MultVec3f(&D_80879370, &this->unk_308);
        Matrix_MultVec3f(&D_8087937C, &this->bodyPartsPos[DODONGO_BODYPART_0]);
        Matrix_MultVec3f(&sZeroVec, &this->actor.focus.pos);
        Matrix_MultVec3f(&down, &this->bodyPartsPos[DODONGO_BODYPART_1]);
    } else if (limbIndex == OBJECT_DODONGO_LIMB_0D) {
        Vec3f tip = { 1600.0f, 0.0f, 0.0f };

        Matrix_MultVec3f(&tip, &this->unk_320);
    }

    if ((limbIndex == OBJECT_DODONGO_LIMB_1E) && (this->actionFunc == func_80878424) &&
        (this->timer != this->unk_304)) {
        EffectBlure_AddVertex(Effect_GetByIndex(this->unk_338), &this->unk_320,
                              &this->bodyPartsPos[DODONGO_BODYPART_4]);
        this->unk_304 = this->timer;
    }
}

void NvMmDodongo_Draw(Actor* thisx, PlayState* play) {
    NvMmDodongo* this = (NvMmDodongo*)thisx;

    Gfx_SetupDL_25Opa(play->state.gfxCtx);
    SkelAnime_DrawOpa(play, this->skelAnime.skeleton, this->skelAnime.jointTable, NvMmDodongo_OverrideLimbDraw,
                      NvMmDodongo_PostLimbDraw, this);
    NvMmDodongo_DrawFires(this, play);
    NvMmEnemy_DrawDamageEffects(play, &this->actor, this->bodyPartsPos, DODONGO_BODYPART_MAX,
                                this->drawDmgEffScale * this->unk_334, this->drawDmgEffFrozenSteamScale * this->unk_334,
                                this->drawDmgEffAlpha, this->drawDmgEffType);
}
