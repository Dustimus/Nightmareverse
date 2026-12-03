/*
 * Nightmareverse: MM's rocks and silver boulders (En_Ishi, MM id 0x0B0), ported closely (mm/README.md
 * "The field's rocks"). MM's models (gameplay_field_keep's small rock, near and fading far; the silver
 * boulder and its debris), MM's params:
 *   bit 0 a silver boulder;  bit 1 bugs under it;  bit 2 sitting still on a cliff (a "cutscene rock":
 *   not lifted, blown up for its collectable);  bit 3 object_ishi's rock (MM: the swamp spider house only);
 *   bits 4-7 the drop table (4-6 the collectable's index on a cliff rock);  bit 8 no drop;
 *   bits 9-15 the collectable's flag, or the boulder's switch flag.
 * Adapted: what breaks a rock and what it takes are OoT's (OoT's own rock's damage flags: explosives and
 * the hammer for MM's explosives and Goron pound/punch); the random drop is OoT's table at the same
 * index (as the grass); a silver boulder lifts for Goron Link only (MM's rule), with OoT's silver-rock
 * carry (z_player.c asks NvMmIshi_IsBoulder). Not yet (mm/BACKLOG.md): the bugs (MM's En_Insect), a
 * cliff rock's cutscene (none in Termina Field has one), object_ishi's rock.
 */
#include "global.h"
#include <stdio.h>
#include <stdlib.h>
#include "overlays/effects/ovl_Effect_Ss_Kakera/z_eff_ss_kakera.h"

#define FIELD(name) ((Gfx*)("__OTR__mm/objects/gameplay_field_keep/" name))

#define ENISHI_GET_SIZE_FLAG(thisx) ((thisx)->params & 1)
#define ENISHI_GET_SPAWN_BUGS_FLAG(thisx) (((thisx)->params >> 1) & 1)
#define ENISHI_GET_LEVITATE_FLAG(thisx) (((thisx)->params >> 2) & 1)
#define ENISHI_GET_COLLECTABLE_ID(thisx) (((thisx)->params >> 4) & 7)
#define ENISHI_GET_DROP_TABLE(thisx) (((thisx)->params >> 4) & 0xF)
#define ENISHI_GET_IGNORE_DROP_TABLE_FLAG(thisx) (((thisx)->params >> 8) & 1)
#define ENISHI_GET_COLLECTABLE_FLAG(thisx) (((thisx)->params >> 9) & 0x7F)
#define ENISHI_GET_SWITCH_FLAG(thisx) (((thisx)->params >> 9) & 0x7F)

#define ISHI_FLAG_UNDERWATER (1 << 0)
#define ISHI_FLAG_CUTSCENE_ROCK (1 << 1)

enum { ISHI_SIZE_SMALL_ROCK, ISHI_SIZE_SILVER_BOULDER };

#define MM_EN_ISHI 0x0B0

s32 NvMmForm_Get(void); // z_nv_mm_form.c: 1 Goron
s32 NvMmActor_Id(s32 mmId);

struct NvMmIshi;
typedef void (*NvMmIshiFunc)(struct NvMmIshi*, PlayState*);

typedef struct NvMmIshi {
    Actor actor;
    ColliderCylinder collider;
    NvMmIshiFunc actionFunc;
    s8 thrownTimer;
    s8 hitTimer;
    u8 flags;
} NvMmIshi;

const size_t gNvMmIshiSize = sizeof(NvMmIshi);

static void NvMmIshi_Idle(NvMmIshi* this, PlayState* play);
static void NvMmIshi_HeldByPlayer(NvMmIshi* this, PlayState* play);
static void NvMmIshi_Thrown(NvMmIshi* this, PlayState* play);

static s16 sThrownXRotVel = 0;
static s16 sThrownYRotVel = 0;

static f32 sIshiSizes[] = { 0.1f, 0.4f };
static f32 sIshiShapeYOffsets[] = { 58.0f, 80.0f };
static f32 sIshiVelocities[] = { 0.0f, 0.005f };
static u16 sBreakSfx[] = { NA_SE_EV_ROCK_BROKEN, NA_SE_EV_WALL_BROKEN };
static u8 sBreakSfxDuration[] = { 25, 40 };
static u16 sPullSfx[] = { NA_SE_PL_PULL_UP_ROCK, NA_SE_PL_PULL_UP_BIGROCK };

// MM's (thrown, it hits as MM's), with what of OoT's breaks it OoT's own rock's
static ColliderCylinderInit sCylinderInit[] = {
    {
        { COLTYPE_HARD, AT_ON | AT_TYPE_PLAYER, AC_ON | AC_HARD | AC_TYPE_PLAYER, OC1_ON | OC1_TYPE_ALL, OC2_TYPE_2,
          COLSHAPE_CYLINDER },
        { ELEMTYPE_UNK0, { 0x00400000, 0x00, 0x02 }, { 0x4FC1FFFE, 0x00, 0x00 }, TOUCH_ON | TOUCH_SFX_NORMAL,
          BUMP_ON, OCELEM_ON },
        { 10, 18, -2, { 0, 0, 0 } },
    },
    {
        { COLTYPE_HARD, AT_ON | AT_TYPE_PLAYER, AC_ON | AC_HARD | AC_TYPE_PLAYER, OC1_ON | OC1_TYPE_ALL, OC2_TYPE_2,
          COLSHAPE_CYLINDER },
        { ELEMTYPE_UNK0, { 0x00400000, 0x00, 0x02 }, { 0x4FC1FFF6, 0x00, 0x00 }, TOUCH_ON | TOUCH_SFX_NORMAL,
          BUMP_ON, OCELEM_ON },
        { 55, 70, 0, { 0, 0, 0 } },
    },
};

// MM's 0x508 (explosives, Goron pound and punch): OoT's own rock's (explosives, the hammer)
#define ISHI_BREAK_DMG 0x40000048

static CollisionCheckInfoInit sColChkInfoInit = { 0, 12, 60, MASS_IMMOVABLE };

static s16 sSmallRockDebrisScales[] = { 16, 13, 11, 9, 7, 5 };
static s16 sBoulderDebrisScales[] = { 145, 135, 120, 100, 70, 50, 45, 40, 35 };

// MM's: none, blue, red, purple rupee, 30 arrows, green rupee (OoT's ITEM00 numbers are MM's here)
static s16 sIshiItemDrops[] = { -1, ITEM00_RUPEE_BLUE, ITEM00_RUPEE_RED, ITEM00_RUPEE_PURPLE, ITEM00_ARROWS_SMALL,
                                ITEM00_RUPEE_GREEN, -1, -1 };

static Vec3f sUnitVecY = { 0.0f, 1.0f, 0.0f };

// MM's gActorSetupOpaDL / XluDL (segment 8 of the boulder's display list)
static Gfx sSetupOpaDL[] = {
    gsDPSetRenderMode(G_RM_FOG_SHADE_A, G_RM_AA_ZB_OPA_SURF2),
    gsSPEndDisplayList(),
};
static Gfx sSetupXluDL[] = {
    gsDPSetRenderMode(G_RM_FOG_SHADE_A, G_RM_AA_ZB_XLU_SURF2),
    gsSPEndDisplayList(),
};

static s32 NvMmIshi_IsMine(Actor* actor) {
    return (actor != NULL) && (actor->id == NvMmActor_Id(MM_EN_ISHI));
}

/** z_player.c: whether Link's lifting MM's silver boulder (OoT's silver-rock carry). */
s32 NvMmIshi_IsBoulder(Actor* actor) {
    return NvMmIshi_IsMine(actor) && (ENISHI_GET_SIZE_FLAG(actor) == ISHI_SIZE_SILVER_BOULDER);
}

static s32 NvMmIshi_SnapToFloor(NvMmIshi* this, PlayState* play, f32 yOffset) {
    Vec3f pos;
    s32 bgId;

    pos.x = this->actor.world.pos.x;
    pos.y = this->actor.world.pos.y + 30.0f;
    pos.z = this->actor.world.pos.z;
    this->actor.floorHeight =
        BgCheck_EntityRaycastFloor4(&play->colCtx, &this->actor.floorPoly, &bgId, &this->actor, &pos);
    if (this->actor.floorHeight > BGCHECK_Y_MIN) {
        this->actor.world.pos.y = this->actor.floorHeight + yOffset;
        Math_Vec3f_Copy(&this->actor.home.pos, &this->actor.world.pos);
        return true;
    }
    return false;
}

static void NvMmIshi_SpawnDebrisSmallRock(NvMmIshi* this, PlayState* play) {
    Vec3f velocity, pos;
    s32 i;

    for (i = 0; i < ARRAY_COUNT(sSmallRockDebrisScales); i++) {
        pos.x = ((Rand_ZeroOne() - 0.5f) * 8.0f) + this->actor.world.pos.x;
        pos.y = (Rand_ZeroOne() * 5.0f) + this->actor.world.pos.y + 5.0f;
        pos.z = ((Rand_ZeroOne() - 0.5f) * 8.0f) + this->actor.world.pos.z;
        Math_Vec3f_Copy(&velocity, &this->actor.velocity);
        if (this->actor.bgCheckFlags & BGCHECKFLAG_GROUND) {
            velocity.x *= 0.6f;
            velocity.y *= -0.3f;
            velocity.z *= 0.6f;
        } else if (this->actor.bgCheckFlags & BGCHECKFLAG_WALL) {
            velocity.x *= -0.5f;
            velocity.y *= 0.5f;
            velocity.z *= -0.5f;
        }
        velocity.x += (Rand_ZeroOne() - 0.5f) * 11.0f;
        velocity.y += (Rand_ZeroOne() * 7.0f) + 6.0f;
        velocity.z += (Rand_ZeroOne() - 0.5f) * 11.0f;
        EffectSsKakera_Spawn(play, &pos, &velocity, &pos, -420, ((s32)Rand_Next() > 0) ? 65 : 33, 30, 5, 0,
                             sSmallRockDebrisScales[i], 3, 10, 40, KAKERA_COLOR_NONE, OBJECT_GAMEPLAY_FIELD_KEEP,
                             FIELD("gFieldSmallRockOpaDL"));
    }
}

static void NvMmIshi_SpawnDebrisBoulder(NvMmIshi* this, PlayState* play) {
    Vec3f velocity, pos;
    f32 randMagnitude;
    s16 angle = 0x1000;
    s32 i;
    s16 arg5, gravity;

    for (i = 0; i < ARRAY_COUNT(sBoulderDebrisScales); i++) {
        angle += 0x4E20;
        randMagnitude = Rand_ZeroOne() * 10.0f;
        pos.x = (Math_SinS(angle) * randMagnitude) + this->actor.world.pos.x;
        pos.y = (Rand_ZeroOne() * 40.0f) + this->actor.world.pos.y + 5.0f;
        pos.z = (Math_CosS(angle) * randMagnitude) + this->actor.world.pos.z;
        Math_Vec3f_Copy(&velocity, &this->actor.velocity);
        if (this->actor.bgCheckFlags & BGCHECKFLAG_GROUND) {
            velocity.x *= 0.9f;
            velocity.y *= -0.8f;
            velocity.z *= 0.9f;
        } else if (this->actor.bgCheckFlags & BGCHECKFLAG_WALL) {
            velocity.x *= -0.9f;
            velocity.y *= 0.8f;
            velocity.z *= -0.9f;
        }
        randMagnitude = Rand_ZeroOne() * 10.0f;
        velocity.x += randMagnitude * Math_SinS(angle);
        velocity.y += (Rand_ZeroOne() * 4.0f) + (Rand_ZeroOne() * i * 0.7f);
        velocity.z += randMagnitude * Math_CosS(angle);
        if (i == 0) {
            arg5 = 41;
            gravity = -450;
        } else if (i < 4) {
            arg5 = 37;
            gravity = -380;
        } else {
            arg5 = 69;
            gravity = -320;
        }
        EffectSsKakera_Spawn(play, &pos, &velocity, &this->actor.world.pos, gravity, arg5, 30, 5, 0,
                             sBoulderDebrisScales[i], 5, 2, 70, KAKERA_COLOR_WHITE, OBJECT_GAMEPLAY_FIELD_KEEP,
                             FIELD("gFieldSilverBoulderDebrisDL"));
    }
}

static void NvMmIshi_SpawnDebris(NvMmIshi* this, PlayState* play) {
    if (ENISHI_GET_SIZE_FLAG(&this->actor) == ISHI_SIZE_SMALL_ROCK) {
        NvMmIshi_SpawnDebrisSmallRock(this, play);
    } else {
        NvMmIshi_SpawnDebrisBoulder(this, play);
    }
}

static void NvMmIshi_SpawnDust(NvMmIshi* this, PlayState* play) {
    Actor* thisx = &this->actor;
    Vec3f pos;

    Math_Vec3f_Copy(&pos, &thisx->world.pos);
    if (thisx->bgCheckFlags & BGCHECKFLAG_GROUND) {
        pos.x += 2.0f * thisx->velocity.x;
        pos.y -= 2.0f * thisx->velocity.y;
        pos.z += 2.0f * thisx->velocity.z;
    } else if (thisx->bgCheckFlags & BGCHECKFLAG_WALL) {
        pos.x -= 2.0f * thisx->velocity.x;
        pos.y += 2.0f * thisx->velocity.y;
        pos.z -= 2.0f * thisx->velocity.z;
    }
    // MM's func_800BBFB0 is OoT's func_80033480 (the same dust ring)
    if (ENISHI_GET_SIZE_FLAG(thisx) == ISHI_SIZE_SMALL_ROCK) {
        func_80033480(play, &pos, 60.0f, 3, 80, 60, true);
    } else {
        func_80033480(play, &pos, 140.0f, 10, 180, 90, true);
    }
}

static void NvMmIshi_DropItem(NvMmIshi* this, PlayState* play) {
    if ((ENISHI_GET_SIZE_FLAG(&this->actor) == ISHI_SIZE_SMALL_ROCK) &&
        !ENISHI_GET_IGNORE_DROP_TABLE_FLAG(&this->actor)) {
        Item_DropCollectibleRandom(play, NULL, &this->actor.world.pos, ENISHI_GET_DROP_TABLE(&this->actor) * 0x10);
    }
}

static void NvMmIshi_DropCollectable(NvMmIshi* this, PlayState* play) {
    s32 item00 = sIshiItemDrops[ENISHI_GET_COLLECTABLE_ID(&this->actor)];
    Actor* item;
    Vec3f up;
    f32 cosResult, verticalVelMagnitude;
    s16 diff;

    if (item00 < 0) {
        return;
    }
    // OoT has six bits of collectible flag where MM has seven (as mm_actors.item00)
    item = (Actor*)Item_DropCollectible(play, &this->actor.world.pos,
                                        item00 | ((ENISHI_GET_COLLECTABLE_FLAG(&this->actor) & 0x3F) << 8));
    if (item != NULL) {
        Matrix_Push();
        Matrix_RotateY(BINANG_TO_RAD(this->actor.shape.rot.y), MTXMODE_NEW);
        Matrix_RotateX(BINANG_TO_RAD(this->actor.shape.rot.x), MTXMODE_APPLY);
        Matrix_RotateZ(BINANG_TO_RAD(this->actor.shape.rot.z), MTXMODE_APPLY);
        Matrix_MultVec3f(&sUnitVecY, &up);
        cosResult = Math3D_Cos(&up, &sUnitVecY);
        if (cosResult < 0.707f) {
            diff = Math_Atan2S(up.z, up.x) - item->world.rot.y;
            if (ABS(diff) > 0x4000) {
                item->world.rot.y += 0x8000;
            }
            verticalVelMagnitude = cosResult + 0.5f;
            if (verticalVelMagnitude < 0.5f) {
                verticalVelMagnitude = 0.5f;
            }
            item->velocity.y *= verticalVelMagnitude;
        }
        Matrix_Pop();
    }
}

static void NvMmIshi_ApplyGravity(NvMmIshi* this) {
    this->actor.velocity.y += this->actor.gravity;
    if (this->actor.velocity.y < this->actor.minVelocityY) {
        this->actor.velocity.y = this->actor.minVelocityY;
    }
}

static void NvMmIshi_SetVelocity(Vec3f* velocity, f32 scale) {
    scale += ((Rand_ZeroOne() * 0.2f) - 0.1f) * scale;
    velocity->x -= velocity->x * scale;
    velocity->y -= velocity->y * scale;
    velocity->z -= velocity->z * scale;
}

static s32 NvMmIshi_IsUnderwater(NvMmIshi* this, PlayState* play) {
    WaterBox* waterBox;
    f32 waterSurface;

    return WaterBox_GetSurface1(play, &play->colCtx, this->actor.world.pos.x, this->actor.world.pos.z,
                                &waterSurface, &waterBox) &&
           (this->actor.world.pos.y < waterSurface);
}

void NvMmIshi_Draw(Actor* thisx, PlayState* play);

void NvMmIshi_Init(Actor* thisx, PlayState* play) {
    NvMmIshi* this = (NvMmIshi*)thisx;
    s32 rockSize = ENISHI_GET_SIZE_FLAG(thisx);
    s32 ignoreSnapToFloor = ENISHI_GET_LEVITATE_FLAG(thisx);

    if ((rockSize == ISHI_SIZE_SMALL_ROCK) && ignoreSnapToFloor) {
        this->flags |= ISHI_FLAG_CUTSCENE_ROCK;
    }
    // MM's init chains
    if (rockSize == ISHI_SIZE_SMALL_ROCK) {
        thisx->gravity = -1.2f;
        thisx->uncullZoneForward = 1200.0f;
        thisx->uncullZoneScale = 100.0f;
        thisx->uncullZoneDownward = 100.0f;
    } else {
        thisx->gravity = -2.5f;
        thisx->uncullZoneForward = 2000.0f;
        thisx->uncullZoneScale = 250.0f;
        thisx->uncullZoneDownward = 400.0f;
    }
    thisx->minVelocityY = -20.0f;
    if (play->csCtx.state != CS_STATE_IDLE) {
        thisx->uncullZoneForward += 1000.0f;
    }
    if ((thisx->shape.rot.y == 0) && !(this->flags & ISHI_FLAG_CUTSCENE_ROCK)) {
        thisx->shape.rot.y = thisx->world.rot.y = Rand_Next() >> 0x10;
    }
    Actor_SetScale(thisx, sIshiSizes[rockSize]);
    Collider_InitCylinder(play, &this->collider);
    Collider_SetCylinder(play, &this->collider, thisx, &sCylinderInit[rockSize]);
    Collider_UpdateCylinder(thisx, &this->collider);

    if ((rockSize == ISHI_SIZE_SILVER_BOULDER) && Flags_GetSwitch(play, ENISHI_GET_SWITCH_FLAG(thisx))) {
        Actor_Kill(thisx);
        return;
    }
    CollisionCheck_SetInfo(&thisx->colChkInfo, NULL, &sColChkInfoInit);
    if (rockSize == ISHI_SIZE_SILVER_BOULDER) {
        thisx->shape.shadowDraw = ActorShadow_DrawCircle;
        thisx->shape.shadowScale = 2.3f;
    } else {
        thisx->shape.shadowScale = 2.4f;
        thisx->shape.shadowAlpha = 160;
    }
    thisx->shape.yOffset = sIshiShapeYOffsets[rockSize];
    if (!ignoreSnapToFloor && !NvMmIshi_SnapToFloor(this, play, 0.0f)) {
        Actor_Kill(thisx);
        return;
    }
    if (NvMmIshi_IsUnderwater(this, play)) {
        this->flags |= ISHI_FLAG_UNDERWATER;
    }
    // (MM waits for its object here: MM's field keep is always there in Termina)
    thisx->flags &= ~ACTOR_FLAG_UPDATE_CULLING_DISABLED;
    thisx->draw = NvMmIshi_Draw;
    this->actionFunc = NvMmIshi_Idle;
}

void NvMmIshi_Destroy(Actor* thisx, PlayState* play) {
    Collider_DestroyCylinder(play, &((NvMmIshi*)thisx)->collider);
}

static void NvMmIshi_Break(NvMmIshi* this, PlayState* play) {
    s32 rockSize = ENISHI_GET_SIZE_FLAG(&this->actor);

    SoundSource_PlaySfxAtFixedWorldPos(play, &this->actor.world.pos, sBreakSfxDuration[rockSize],
                                       sBreakSfx[rockSize]);
    NvMmIshi_SpawnDebris(this, play);
    NvMmIshi_SpawnDust(this, play);
}

static void NvMmIshi_Idle(NvMmIshi* this, PlayState* play) {
    s32 rockSize = ENISHI_GET_SIZE_FLAG(&this->actor);
    s32 acHit = (this->collider.base.acFlags & AC_HIT) != 0;
    s32 cutsceneRock = this->flags & ISHI_FLAG_CUTSCENE_ROCK;

    if (acHit) {
        this->collider.base.acFlags &= ~AC_HIT;
    }
    if (Actor_HasParent(&this->actor, play)) { // picked up
        this->actionFunc = NvMmIshi_HeldByPlayer;
        this->actor.room = -1;
        this->actor.flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED;
        SoundSource_PlaySfxAtFixedWorldPos(play, &this->actor.world.pos, 20, sPullSfx[rockSize]);
        this->actor.shape.shadowDraw = ActorShadow_DrawCircle;
        return;
    }
    if (acHit && (rockSize == ISHI_SIZE_SMALL_ROCK) &&
        (this->collider.info.acHitInfo->toucher.dmgFlags & ISHI_BREAK_DMG)) {
        if (getenv("NV_LOG") != NULL) {
            printf("NVMM rock: blown up (%04X)\n", (u16)this->actor.params);
            fflush(stdout);
        }
        if (cutsceneRock) {
            // MM queues the rock's cutscene first: none of Termina Field's cliff rocks has one (MM: then
            // gone at once, EnIshi_Kill)
            NvMmIshi_DropCollectable(this, play);
            NvMmIshi_Break(this, play);
            Actor_Kill(&this->actor);
            return;
        }
        NvMmIshi_DropItem(this, play);
        NvMmIshi_Break(this, play);
        Actor_Kill(&this->actor);
        return;
    }
    if (acHit) {
        this->hitTimer = 5;
    }
    if ((this->actor.xzDistToPlayer < 600.0f) || cutsceneRock) {
        if (this->hitTimer > 0) {
            this->hitTimer--;
            this->collider.base.colType = (this->hitTimer == 0) ? sCylinderInit[rockSize].base.colType : COLTYPE_NONE;
        }
        CollisionCheck_SetAC(play, &play->colChkCtx, &this->collider.base);
        CollisionCheck_SetOC(play, &play->colChkCtx, &this->collider.base);
        if ((this->actor.xzDistToPlayer < 90.0f) && !cutsceneRock) {
            if (rockSize == ISHI_SIZE_SILVER_BOULDER) {
                if (NvMmForm_Get() == 1) { // (MM: only Goron Link lifts one)
                    Actor_OfferGetItem(&this->actor, play, GI_NONE, 80.0f, 20.0f);
                }
            } else {
                Actor_OfferGetItem(&this->actor, play, GI_NONE, 50.0f, 10.0f);
            }
        }
    }
}

static void NvMmIshi_SetupThrown(NvMmIshi* this) {
    f32 randomStart;

    this->actor.velocity.x = Math_SinS(this->actor.world.rot.y) * this->actor.speedXZ;
    this->actor.velocity.z = Math_CosS(this->actor.world.rot.y) * this->actor.speedXZ;
    if (!ENISHI_GET_SIZE_FLAG(&this->actor)) {
        randomStart = Rand_ZeroOne() - 0.9f;
        sThrownXRotVel = randomStart * 11000.0f;
        sThrownYRotVel = ((Rand_ZeroOne() - 0.5f) * 3000.0f) * (fabsf(randomStart) + 0.1f);
    } else {
        randomStart = Rand_ZeroOne() - 0.5f;
        sThrownXRotVel = randomStart * 6000.0f;
        sThrownYRotVel = ((Rand_ZeroOne() - 0.5f) * 1200.0f) * (fabsf(randomStart) + 0.5f);
    }
    this->actor.colChkInfo.mass = 200;
    this->thrownTimer = 100;
    this->actionFunc = NvMmIshi_Thrown;
}

static void NvMmIshi_HeldByPlayer(NvMmIshi* this, PlayState* play) {
    Vec3f pos;
    s32 bgId;

    if (Actor_HasNoParent(&this->actor, play)) { // thrown
        this->actor.room = play->roomCtx.curRoom.num;
        if (ENISHI_GET_SIZE_FLAG(&this->actor) == ISHI_SIZE_SILVER_BOULDER) {
            Flags_SetSwitch(play, ENISHI_GET_SWITCH_FLAG(&this->actor));
        }
        NvMmIshi_SetupThrown(this);
        NvMmIshi_ApplyGravity(this);
        NvMmIshi_SetVelocity(&this->actor.velocity, sIshiVelocities[ENISHI_GET_SIZE_FLAG(&this->actor)]);
        Actor_UpdatePos(&this->actor);
        Actor_UpdateBgCheckInfo(play, &this->actor, 7.5f, 35.0f, 0.0f, 0xC5);
    } else {
        pos.x = this->actor.world.pos.x;
        pos.y = this->actor.world.pos.y + 20.0f;
        pos.z = this->actor.world.pos.z;
        this->actor.floorHeight =
            BgCheck_EntityRaycastFloor4(&play->colCtx, &this->actor.floorPoly, &bgId, &this->actor, &pos);
    }
}

static void NvMmIshi_Thrown(NvMmIshi* this, PlayState* play) {
    s32 rockSize = ENISHI_GET_SIZE_FLAG(&this->actor);
    s32 atHit = (this->collider.base.atFlags & AT_HIT) != 0;
    Vec3f pos;
    s16 splashAngle;
    s32 i;

    if (atHit) {
        this->collider.base.atFlags &= ~AT_HIT;
    }
    this->thrownTimer--;
    if ((this->actor.bgCheckFlags & (BGCHECKFLAG_GROUND | BGCHECKFLAG_WALL)) || atHit || (this->thrownTimer <= 0)) {
        NvMmIshi_DropItem(this, play);
        NvMmIshi_SpawnDebris(this, play);
        if (!(this->actor.bgCheckFlags & BGCHECKFLAG_WATER)) {
            SoundSource_PlaySfxAtFixedWorldPos(play, &this->actor.world.pos, sBreakSfxDuration[rockSize],
                                               sBreakSfx[rockSize]);
            NvMmIshi_SpawnDust(this, play);
        }
        if (rockSize == ISHI_SIZE_SILVER_BOULDER) {
            s16 quakeIndex = Quake_Add(GET_ACTIVE_CAM(play), 3);

            Quake_SetSpeed(quakeIndex, 17232);
            Quake_SetQuakeValues(quakeIndex, 3, 0, 0, 0);
            Quake_SetCountdown(quakeIndex, 7);
            Rumble_Request(this->actor.xyzDistToPlayerSq, 255, 20, 150);
        }
        Actor_Kill(&this->actor);
        return;
    }
    if (this->actor.bgCheckFlags & BGCHECKFLAG_WATER_TOUCH) {
        if (rockSize == ISHI_SIZE_SMALL_ROCK) {
            pos.x = this->actor.world.pos.x;
            pos.y = this->actor.world.pos.y + this->actor.yDistToWater;
            pos.z = this->actor.world.pos.z;
            EffectSsGSplash_Spawn(play, &pos, NULL, NULL, 0, 350);
            EffectSsGRipple_Spawn(play, &pos, 150, 650, 0);
        } else {
            pos.y = this->actor.world.pos.y + this->actor.yDistToWater;
            for (splashAngle = 0, i = 0; i < 11; i++, splashAngle += 0x1746) {
                pos.x = this->actor.world.pos.x + (Math_SinS((s32)(Rand_ZeroOne() * 2000.0f) + splashAngle) * 50.0f);
                pos.z = this->actor.world.pos.z + (Math_CosS((s32)(Rand_ZeroOne() * 2000.0f) + splashAngle) * 50.0f);
                EffectSsGSplash_Spawn(play, &pos, NULL, NULL, 0, 350);
            }
            pos.x = this->actor.world.pos.x;
            pos.z = this->actor.world.pos.z;
            EffectSsGRipple_Spawn(play, &pos, 500, 900, 4);
        }
        this->actor.minVelocityY = -6.0f;
        this->actor.velocity.x *= 0.12f;
        this->actor.velocity.y *= 0.4f;
        this->actor.velocity.z *= 0.12f;
        this->actor.gravity *= 0.5f;
        sThrownXRotVel >>= 2;
        sThrownYRotVel >>= 2;
        SoundSource_PlaySfxAtFixedWorldPos(play, &this->actor.world.pos, 40, NA_SE_EV_DIVE_INTO_WATER_L);
        this->actor.bgCheckFlags &= ~BGCHECKFLAG_WATER_TOUCH;
    }
    Math_StepToF(&this->actor.shape.yOffset, 0.0f, 2.0f);
    NvMmIshi_ApplyGravity(this);
    NvMmIshi_SetVelocity(&this->actor.velocity, sIshiVelocities[rockSize]);
    Actor_UpdatePos(&this->actor);
    this->actor.shape.rot.x += sThrownXRotVel;
    this->actor.shape.rot.y += sThrownYRotVel;
    Actor_UpdateBgCheckInfo(play, &this->actor, 7.5f, 35.0f, 0.0f, 0xC5);
    Collider_UpdateCylinder(&this->actor, &this->collider);
    CollisionCheck_SetOC(play, &play->colChkCtx, &this->collider.base);
    CollisionCheck_SetAT(play, &play->colChkCtx, &this->collider.base);
}

void NvMmIshi_Update(Actor* thisx, PlayState* play) {
    NvMmIshi* this = (NvMmIshi*)thisx;

    this->actionFunc(this, play);
}

static void NvMmIshi_DrawSmallRock(NvMmIshi* this, PlayState* play) {
    if ((this->actor.projectedPos.z <= 1200.0f) ||
        ((this->flags & ISHI_FLAG_UNDERWATER) && (this->actor.projectedPos.z < 1300.0f))) {
        Gfx_DrawDListOpa(play, FIELD("gFieldSmallRockOpaDL"));
        return;
    }
    if (this->actor.projectedPos.z < 1300.0f) {
        OPEN_DISPS(play->state.gfxCtx);
        Gfx_SetupDL_25Xlu(play->state.gfxCtx);
        gSPMatrix(POLY_XLU_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
        gDPSetPrimColor(POLY_XLU_DISP++, 0, 0, 255, 255, 255, (s32)((1300.0f - this->actor.projectedPos.z) * 2.55f));
        gSPDisplayList(POLY_XLU_DISP++, FIELD("gFieldSmallRockXluDL"));
        CLOSE_DISPS(play->state.gfxCtx);
    }
}

static void NvMmIshi_DrawBoulder(NvMmIshi* this, PlayState* play) {
    OPEN_DISPS(play->state.gfxCtx);
    if ((this->actor.projectedPos.z <= 2150.0f) ||
        ((this->flags & ISHI_FLAG_UNDERWATER) && (this->actor.projectedPos.z < 2250.0f))) {
        this->actor.shape.shadowAlpha = 160;
        Gfx_SetupDL_25Opa(play->state.gfxCtx);
        gSPSegment(POLY_OPA_DISP++, 0x08, sSetupOpaDL);
        gSPMatrix(POLY_OPA_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
        gDPSetPrimColor(POLY_OPA_DISP++, 0, 0, 255, 255, 255, 255);
        gSPDisplayList(POLY_OPA_DISP++, FIELD("gFieldSilverBoulderDL"));
    } else if (this->actor.projectedPos.z < 2250.0f) {
        f32 alpha = (2250.0f - this->actor.projectedPos.z) * 2.55f;

        this->actor.shape.shadowAlpha = alpha * (160.0f / 255.0f);
        Gfx_SetupDL_25Xlu(play->state.gfxCtx);
        gSPSegment(POLY_XLU_DISP++, 0x08, sSetupXluDL);
        gSPMatrix(POLY_XLU_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
        gDPSetPrimColor(POLY_XLU_DISP++, 0, 0, 255, 255, 255, (s32)alpha);
        gSPDisplayList(POLY_XLU_DISP++, FIELD("gFieldSilverBoulderDL"));
    } else {
        this->actor.shape.shadowAlpha = 0;
    }
    CLOSE_DISPS(play->state.gfxCtx);
}

void NvMmIshi_Draw(Actor* thisx, PlayState* play) {
    NvMmIshi* this = (NvMmIshi*)thisx;

    if (ENISHI_GET_SIZE_FLAG(thisx) == ISHI_SIZE_SMALL_ROCK) {
        NvMmIshi_DrawSmallRock(this, play);
    } else {
        NvMmIshi_DrawBoulder(this, play);
    }
}
