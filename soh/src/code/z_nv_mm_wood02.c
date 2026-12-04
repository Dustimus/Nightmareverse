/*
 * Nightmareverse: MM's trees and bushes (En_Wood02, MM id 0x041), ported closely (mm/README.md "The field's
 * scenery"). It is OoT's own actor carried over (the same types, spawners and falling leaves), drawn with
 * MM's object_wood02. A tree Link rolls into (OoT's z_player.c bonk, which asks NvMmWood02_IsTree) or hits
 * shakes, drops its leaves and, once, its item: params' high byte a collectible flag, home rot z the drop
 * (negative: MM's random-drop row; positive: MM's item index). Bushes drop theirs when Link (or Epona)
 * runs through.
 * Not yet (mm/BACKLOG.md): the special tree's Tree Monkey (MM's En_Ani, the Clock Town tree's guy:
 * not ported).
 */
#include "global.h"
#include <stdio.h>
#include <stdlib.h>
#include "nv_mm_sfx.h"
#include "nv_mm_enemy.h"

#define WOOD(name) ((Gfx*)("__OTR__mm/objects/object_wood02/" name))

s32 NvMmActor_Id(s32 mmId);

#define MM_EN_WOOD02 0x041
#define ENWOOD02_GET_FF00(thisx) (((thisx)->params >> 8) & 0xFF)

typedef enum {
    WOOD_TREE_CONICAL_LARGE,
    WOOD_TREE_CONICAL_MEDIUM,
    WOOD_TREE_CONICAL_SMALL,
    WOOD_TREE_CONICAL_SPAWNER,
    WOOD_TREE_CONICAL_SPAWNED,
    WOOD_TREE_OVAL_GREEN,
    WOOD_TREE_OVAL_YELLOW_SPAWNER,
    WOOD_TREE_OVAL_YELLOW_SPAWNED,
    WOOD_TREE_OVAL_GREEN_SPAWNER,
    WOOD_TREE_OVAL_GREEN_SPAWNED,
    WOOD_TREE_KAKARIKO_ADULT,
    WOOD_BUSH_GREEN_SMALL,
    WOOD_BUSH_GREEN_LARGE,
    WOOD_BUSH_GREEN_SMALL_SPAWNER,
    WOOD_BUSH_GREEN_SMALL_SPAWNED,
    WOOD_BUSH_GREEN_LARGE_SPAWNER,
    WOOD_BUSH_GREEN_LARGE_SPAWNED,
    WOOD_BUSH_BLACK_SMALL,
    WOOD_BUSH_BLACK_LARGE,
    WOOD_BUSH_BLACK_SMALL_SPAWNER,
    WOOD_BUSH_BLACK_SMALL_SPAWNED,
    WOOD_BUSH_BLACK_LARGE_SPAWNER,
    WOOD_BUSH_BLACK_LARGE_SPAWNED,
    WOOD_LEAF_GREEN,
    WOOD_LEAF_YELLOW,
    WOOD_TREE_SPECIAL = 0x1A
} WoodType;

enum { WOOD_SPAWN_NORMAL, WOOD_SPAWN_SPAWNED, WOOD_SPAWN_SPAWNER };

enum {
    WOOD_DRAW_TREE_CONICAL,
    WOOD_DRAW_TREE_OVAL,
    WOOD_DRAW_TREE_KAKARIKO_ADULT,
    WOOD_DRAW_BUSH_GREEN,
    WOOD_DRAW_4, // black bushes and green leaves
    WOOD_DRAW_LEAF_YELLOW
};

typedef struct NvMmWood02 {
    Actor actor;
    s16 unk_144; // collectible flag (-1: none)
    s16 unk_146; // wobble timer
    s16 unk_148; // the drop
    u8 unk_14A[5];
    u8 spawnType;
    u8 drawType;
    u8 unk_151;
    ColliderCylinder collider;
} NvMmWood02;

const size_t gNvMmWood02Size = sizeof(NvMmWood02);

void NvMmWood02_Draw(Actor* thisx, PlayState* play);

static f32 sWood02SpawnCos;
static f32 sWood02SpawnSin;

static ColliderCylinderInit sCylinderInit = {
    { COLTYPE_TREE, AT_NONE, AC_ON | AC_HARD | AC_TYPE_PLAYER, OC1_ON | OC1_TYPE_ALL, OC2_TYPE_1, COLSHAPE_CYLINDER },
    { ELEMTYPE_UNK5, { 0x00000000, 0x00, 0x00 }, { 0x0100020A, 0x00, 0x00 }, TOUCH_NONE | TOUCH_SFX_NORMAL, BUMP_ON,
      OCELEM_ON },
    { 18, 60, 0, { 0, 0, 0 } },
};

static f32 sWood02SpawnDistance[] = { 707.0f, 525.0f, 510.0f, 500.0f, 566.0f, 141.0f };
static s16 sWood02SpawnAngle[] = { 0x1FFF, 0x4C9E, 0x77F5, (s16)0xA5C9, -0x293D, (s16)0xA000 };

static InitChainEntry sInitChain[] = {
    ICHAIN_F32(targetArrowOffset, 5600, ICHAIN_STOP),
};

static Gfx* sOpaDLs[] = {
    WOOD("object_wood02_DL_0078D0"), WOOD("object_wood02_DL_007CA0"), WOOD("object_wood02_DL_008160"),
    WOOD("object_wood02_DL_000090"), WOOD("object_wood02_DL_000340"), WOOD("object_wood02_DL_000340"),
    WOOD("object_wood02_DL_000700"),
};

static Gfx* sXluDLs[] = {
    WOOD("object_wood02_DL_007968"), WOOD("object_wood02_DL_007D38"), WOOD("object_wood02_DL_0080D0"), NULL, NULL,
    NULL, WOOD("object_wood02_DL_007AD0"), WOOD("object_wood02_DL_007E20"), WOOD("object_wood02_DL_009340"),
    WOOD("object_wood02_DL_000160"), WOOD("object_wood02_DL_000440"), WOOD("object_wood02_DL_000700"),
};

// MM's D_801AE194 (func_800A8150: the drop by index) as OoT's ITEM00s; -1 where OoT has no such drop
static const s16 sMmDropItems[32] = {
    -1, ITEM00_RUPEE_GREEN, ITEM00_RUPEE_BLUE, -1, ITEM00_RUPEE_RED, ITEM00_RUPEE_PURPLE, -1,
    ITEM00_RUPEE_ORANGE, // (MM's huge rupee: 200)
    -1, -1, // (compass, mushroom cloud)
    ITEM00_HEART, -1,    // (recovery heart; 3 hearts)
    ITEM00_HEART_PIECE, ITEM00_HEART_CONTAINER, ITEM00_MAGIC_SMALL, ITEM00_MAGIC_LARGE, ITEM00_FLEXIBLE,
    -1, -1, ITEM00_NUTS, // (big fairy; -; 10 nuts)
    -1, ITEM00_BOMBS_A, -1, -1, -1, ITEM00_STICK, -1, -1, -1, -1, ITEM00_ARROWS_MEDIUM, ITEM00_ARROWS_LARGE,
};

/** z_player.c's bonk: whether Link rolled into one of MM's trees (it then sets home.rot.y, as for OoT's). */
s32 NvMmWood02_IsTree(Actor* actor) {
    return (actor != NULL) && (actor->id == NvMmActor_Id(MM_EN_WOOD02));
}

static s32 NvMmWood02_SpawnZoneCheck(NvMmWood02* this, PlayState* play, Vec3f* pos) {
    f32 invW;

    SkinMatrix_Vec3fMtxFMultXYZW(&play->viewProjectionMtxF, pos, &this->actor.projectedPos, &this->actor.projectedW);

    if (this->actor.projectedW == 0.0f) {
        invW = 1000.0f;
    } else {
        invW = fabsf(1.0f / this->actor.projectedW);
    }

    return (-this->actor.uncullZoneScale < this->actor.projectedPos.z) &&
           (this->actor.projectedPos.z < (this->actor.uncullZoneForward + this->actor.uncullZoneScale)) &&
           (((fabsf(this->actor.projectedPos.x) - this->actor.uncullZoneScale) * invW) < 1.0f) &&
           (((this->actor.projectedPos.y + this->actor.uncullZoneDownward) * invW) > -1.0f) &&
           (((this->actor.projectedPos.y - this->actor.uncullZoneScale) * invW) < 1.0f);
}

/** MM's EnWood02_SpawnOffspring: a group's other trees or bushes, made only near enough to be seen. */
static void NvMmWood02_SpawnOffspring(NvMmWood02* this, PlayState* play) {
    NvMmWood02* child;
    s32 extraRot;
    Vec3f childPos;
    s32 rotZ;
    s32 i;
    s16 childParams;

    for (i = 4; i >= 0; i--) {
        extraRot = 0;
        if (!(this->unk_14A[i] & 0x7F)) {
            if (this->actor.params == WOOD_BUSH_GREEN_LARGE_SPAWNER) {
                extraRot = 0x4000;
            }

            sWood02SpawnCos = Math_CosS(sWood02SpawnAngle[i] + this->actor.world.rot.y + extraRot);
            sWood02SpawnSin = Math_SinS(sWood02SpawnAngle[i] + this->actor.world.rot.y + extraRot);

            childPos.x = (sWood02SpawnDistance[i] * sWood02SpawnSin) + this->actor.home.pos.x;
            childPos.y = this->actor.home.pos.y;
            childPos.z = (sWood02SpawnDistance[i] * sWood02SpawnCos) + this->actor.home.pos.z;

            if (NvMmWood02_SpawnZoneCheck(this, play, &childPos)) {
                rotZ = (this->unk_14A[i] & 0x80) ? 0 : this->actor.home.rot.z;

                childParams = ((this->unk_144 << 8) & 0xFF00) | (this->actor.params + 1);
                child = (NvMmWood02*)Actor_SpawnAsChild(&play->actorCtx, &this->actor, play,
                                                        NvMmActor_Id(MM_EN_WOOD02), childPos.x, childPos.y,
                                                        childPos.z, this->actor.world.rot.x, sWood02SpawnAngle[i],
                                                        rotZ, childParams);
                if (child != NULL) {
                    child->unk_14A[0] = i;
                    this->unk_14A[i] |= 1;
                    child->actor.projectedPos = this->actor.projectedPos;
                } else {
                    this->unk_14A[i] &= 0x80;
                }
            }
        }
    }
}

void NvMmWood02_Init(Actor* thisx, PlayState* play) {
    s16 spawnType = 0;
    f32 actorScale = 1.0f;
    NvMmWood02* this = (NvMmWood02*)thisx;
    CollisionPoly* outPoly;
    s32 bgId;
    f32 floorY;
    s16 extraRot;

    this->actor.world.rot.z = 0;
    this->unk_144 = ENWOOD02_GET_FF00(&this->actor);
    this->unk_146 = -1;
    this->actor.shape.rot.z = this->actor.world.rot.z;

    if (this->unk_144 & 0x80) {
        this->unk_144 = -1;
    }

    this->actor.params &= 0xFF;
    this->unk_148 = this->actor.home.rot.z;

    Actor_ProcessInitChain(&this->actor, sInitChain);

    if ((this->actor.params < WOOD_BUSH_GREEN_SMALL) || (this->actor.params == WOOD_TREE_SPECIAL)) {
        ColliderCylinderInit init = sCylinderInit;

        init.info.bumper.dmgFlags = NvMmEnemy_OotDmgFlags(init.info.bumper.dmgFlags); // (MM's mask, OoT's weapons)
        Collider_InitCylinder(play, &this->collider);
        Collider_SetCylinder(play, &this->collider, &this->actor, &init);
    }

    // MM: the special tree (by day, its flag not set) has the Tree Monkey up it (En_Ani: not ported)
    this->actor.child = NULL;
    this->unk_151 = 0;

    switch (this->actor.params) {
        case WOOD_BUSH_GREEN_LARGE_SPAWNER:
        case WOOD_BUSH_BLACK_LARGE_SPAWNER:
            spawnType = 1;
            // fallthrough
        case WOOD_BUSH_GREEN_LARGE_SPAWNED:
        case WOOD_BUSH_BLACK_LARGE_SPAWNED:
            spawnType++;
            // fallthrough
        case WOOD_TREE_CONICAL_LARGE:
        case WOOD_BUSH_GREEN_LARGE:
        case WOOD_BUSH_BLACK_LARGE:
        case WOOD_TREE_SPECIAL:
            actorScale = 1.5f;
            this->actor.uncullZoneForward = 4000.0f;
            this->actor.uncullZoneScale = 2000.0f;
            this->actor.uncullZoneDownward = 2400.0f;
            break;

        case WOOD_TREE_CONICAL_SPAWNER:
        case WOOD_TREE_OVAL_YELLOW_SPAWNER:
        case WOOD_TREE_OVAL_GREEN_SPAWNER:
        case WOOD_BUSH_GREEN_SMALL_SPAWNER:
        case WOOD_BUSH_BLACK_SMALL_SPAWNER:
            spawnType = 1;
            // fallthrough
        case WOOD_TREE_CONICAL_SPAWNED:
        case WOOD_TREE_OVAL_YELLOW_SPAWNED:
        case WOOD_TREE_OVAL_GREEN_SPAWNED:
        case WOOD_BUSH_GREEN_SMALL_SPAWNED:
        case WOOD_BUSH_BLACK_SMALL_SPAWNED:
            spawnType++;
            // fallthrough
        case WOOD_TREE_CONICAL_MEDIUM:
        case WOOD_TREE_OVAL_GREEN:
        case WOOD_TREE_KAKARIKO_ADULT:
        case WOOD_BUSH_GREEN_SMALL:
        case WOOD_BUSH_BLACK_SMALL:
            this->actor.uncullZoneForward = 4000.0f;
            this->actor.uncullZoneScale = 800.0f;
            this->actor.uncullZoneDownward = 1800.0f;
            break;

        case WOOD_TREE_CONICAL_SMALL:
            actorScale = 0.6f;
            this->actor.uncullZoneForward = 4000.0f;
            this->actor.uncullZoneScale = 400.0f;
            this->actor.uncullZoneDownward = 1000.0f;
            break;

        case WOOD_LEAF_GREEN:
        case WOOD_LEAF_YELLOW:
            this->unk_14A[0] = 75;
            actorScale = 0.02f;
            this->actor.velocity.x = Rand_CenteredFloat(6.0f);
            this->actor.velocity.z = Rand_CenteredFloat(6.0f);
            this->actor.velocity.y = (Rand_ZeroOne() * 1.25f) + -3.1f;
            break;

        default:
            break;
    }

    if (this->actor.params < WOOD_TREE_OVAL_GREEN) {
        this->drawType = WOOD_DRAW_TREE_CONICAL;
    } else if (this->actor.params < WOOD_TREE_KAKARIKO_ADULT) {
        this->drawType = WOOD_DRAW_TREE_OVAL;
    } else if (this->actor.params < WOOD_BUSH_GREEN_SMALL) {
        this->drawType = WOOD_DRAW_TREE_KAKARIKO_ADULT;
    } else if (this->actor.params < WOOD_BUSH_BLACK_SMALL) {
        this->drawType = WOOD_DRAW_BUSH_GREEN;
    } else if (this->actor.params < WOOD_LEAF_YELLOW) {
        this->drawType = WOOD_DRAW_4;
    } else if (this->actor.params == WOOD_TREE_SPECIAL) {
        this->drawType = WOOD_DRAW_TREE_CONICAL;
    } else {
        this->drawType = WOOD_DRAW_LEAF_YELLOW;
    }

    Actor_SetScale(&this->actor, actorScale);
    this->spawnType = spawnType;

    if (spawnType != WOOD_SPAWN_NORMAL) {
        extraRot = 0;
        if (this->actor.params == WOOD_BUSH_GREEN_LARGE_SPAWNER) {
            extraRot = 0x4000;
        }

        if (spawnType == WOOD_SPAWN_SPAWNER) {
            NvMmWood02_SpawnOffspring(this, play);
            sWood02SpawnCos = Math_CosS(sWood02SpawnAngle[5] + this->actor.world.rot.y + extraRot);
            sWood02SpawnSin = Math_SinS(sWood02SpawnAngle[5] + this->actor.world.rot.y + extraRot);
            this->actor.world.pos.x += sWood02SpawnSin * sWood02SpawnDistance[5];
            this->actor.world.pos.z += sWood02SpawnCos * sWood02SpawnDistance[5];
        } else {
            this->actor.flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED;
            this->unk_151 = 2;
        }

        // Snap to floor, or remove if over void
        this->actor.world.pos.y += 200.0f;
        floorY = BgCheck_EntityRaycastFloor4(&play->colCtx, &outPoly, &bgId, &this->actor, &this->actor.world.pos);

        if (floorY > BGCHECK_Y_MIN) {
            this->actor.world.pos.y = floorY;
        } else {
            Actor_Kill(&this->actor);
            return;
        }
    }

    ActorShape_Init(&this->actor.shape, 0.0f, NULL, 0.0f);
    this->actor.home.rot.y = 0;
    this->actor.colChkInfo.mass = MASS_IMMOVABLE;
    this->actor.draw = NvMmWood02_Draw;
}

void NvMmWood02_Destroy(Actor* thisx, PlayState* play) {
    NvMmWood02* this = (NvMmWood02*)thisx;

    if ((this->actor.params < WOOD_BUSH_GREEN_SMALL) || (this->actor.params == WOOD_TREE_SPECIAL)) {
        Collider_DestroyCylinder(play, &this->collider);
    }
}

/** MM's func_808C4458: the tree's or bush's drop, once. */
static void NvMmWood02_Drop(NvMmWood02* this, PlayState* play, Vec3f* pos, u16 fromBush) {
    s32 item;

    if (this->unk_148 != 0) {
        if ((this->unk_144 == -1) || !Flags_GetCollectible(play, this->unk_144)) {
            if ((this->unk_148 < 0) && (this->unk_148 >= -0x10)) {
                NvMmEnemy_DropRandom(play, &this->actor, pos,
                                     ((-1 - this->unk_148) * 0x10) | ((fromBush & 1) ? 0x8000 : 0));
            } else if (this->unk_148 > 0) {
                item = ((this->unk_148 - 1) < 32) ? sMmDropItems[this->unk_148 - 1] : -1;
                if (item >= 0) {
                    if (this->unk_144 == -1) {
                        Item_DropCollectible(play, pos, item);
                    } else {
                        Item_DropCollectible(play, pos, ((this->unk_144 & 0x3F) << 8) | item);
                    }
                }
            }
        }
        this->unk_148 = 0;
    }
}

void NvMmWood02_Update(Actor* thisx, PlayState* play) {
    NvMmWood02* this = (NvMmWood02*)thisx;
    f32 wobbleAmplitude;

    // Despawn extra trees in a group if out of range
    if ((this->spawnType == WOOD_SPAWN_SPAWNED) && (thisx->parent != NULL)) {
        if (!(thisx->flags & ACTOR_FLAG_INSIDE_CULLING_VOLUME) && (this->unk_151 != 2)) {
            s32 index = this->unk_14A[0];

            ((NvMmWood02*)thisx->parent)->unk_14A[index] = (this->unk_148 == 0) ? 0x80 : 0;

            Actor_Kill(thisx);
            return;
        }
        this->unk_151 = 0;
    } else if (this->spawnType == WOOD_SPAWN_SPAWNER) {
        NvMmWood02_SpawnOffspring(this, play);
    }

    if ((thisx->params < WOOD_BUSH_GREEN_SMALL) || (thisx->params == WOOD_TREE_SPECIAL)) {
        if (this->collider.base.acFlags & AC_HIT) {
            this->collider.base.acFlags &= ~AC_HIT;
            Audio_PlayActorSound2(thisx, NV_MM_SE_IT_REFLECTION_WOOD);
        }

        if (thisx->home.rot.y != 0) {
            Vec3f dropsSpawnPt = thisx->world.pos;

            dropsSpawnPt.y += 200.0f;

            NvMmWood02_Drop(this, play, &dropsSpawnPt, 0);

            // Spawn falling leaves
            if (this->unk_146 >= -1) {
                s32 i;
                s32 leavesParams = WOOD_LEAF_GREEN;

                if ((thisx->params == WOOD_TREE_OVAL_YELLOW_SPAWNER) ||
                    (thisx->params == WOOD_TREE_OVAL_YELLOW_SPAWNED)) {
                    leavesParams = WOOD_LEAF_YELLOW;
                }
                Audio_PlayActorSound2(thisx, NV_MM_SE_EV_TREE_SWING);
                if (getenv("NV_LOG") != NULL) {
                    printf("NVMM tree: shaken (%.0f %.0f %.0f)\n", thisx->world.pos.x, thisx->world.pos.y,
                           thisx->world.pos.z);
                    fflush(stdout);
                }

                for (i = 3; i >= 0; i--) {
                    Actor_Spawn(&play->actorCtx, play, NvMmActor_Id(MM_EN_WOOD02), dropsSpawnPt.x, dropsSpawnPt.y,
                                dropsSpawnPt.z, 0, Rand_CenteredFloat(0xFFFF), 0, leavesParams);
                }
            }

            if ((thisx->params == WOOD_TREE_SPECIAL) && (this->unk_144 != -1)) {
                Flags_SetCollectible(play, this->unk_144);
                this->unk_144 = -1;
            }
            this->unk_146 = -0x15;
            thisx->home.rot.y = 0;
        }

        if (thisx->xzDistToPlayer < 600.0f) {
            Collider_UpdateCylinder(thisx, &this->collider);
            CollisionCheck_SetAC(play, &play->colChkCtx, &this->collider.base);
            CollisionCheck_SetOC(play, &play->colChkCtx, &this->collider.base);
        }
    } else if ((thisx->params < WOOD_LEAF_GREEN) || (thisx->params == WOOD_TREE_SPECIAL)) { // not leaves
        Player* player = GET_PLAYER(play);

        if ((this->unk_146 >= -1) &&
            (((player->rideActor == NULL) && (sqrtf(thisx->xyzDistToPlayerSq) < 20.0f) && (player->linearVelocity != 0.0f)) ||
             ((player->rideActor != NULL) && (sqrtf(thisx->xyzDistToPlayerSq) < 60.0f) &&
              (player->rideActor->speedXZ != 0.0f)))) {
            NvMmWood02_Drop(this, play, &thisx->world.pos, 1);
            this->unk_146 = -0x15;
            Audio_PlayActorSound2(thisx, NV_MM_SE_EV_TREE_SWING);
        }
    } else { // Leaves
        this->unk_146++;
        Math_ApproachF(&thisx->velocity.x, 0.0f, 1.0f, 5.0f * 0.01f);
        Math_ApproachF(&thisx->velocity.z, 0.0f, 1.0f, 5.0f * 0.01f);
        Actor_UpdatePos(thisx);
        thisx->shape.rot.z = Math_SinS(this->unk_146 * 0xBB8) * 16384.0f;
        this->unk_14A[0]--;
        if (this->unk_14A[0] == 0) {
            Actor_Kill(thisx);
        }
    }

    // Wobble from impact
    if (this->unk_146 < -1) {
        this->unk_146++;
        wobbleAmplitude = Math_SinS((this->unk_146 ^ 0xFFFF) * 0x3332) * 250.0f;
        thisx->shape.rot.x = Math_CosS(thisx->yawTowardsPlayer - thisx->shape.rot.y) * wobbleAmplitude;
        thisx->shape.rot.z = Math_SinS(thisx->yawTowardsPlayer - thisx->shape.rot.y) * wobbleAmplitude;
    }
}

void NvMmWood02_Draw(Actor* thisx, PlayState* play) {
    NvMmWood02* this = (NvMmWood02*)thisx;
    GraphicsContext* gfxCtx = play->state.gfxCtx;
    u8 red;
    u8 green;
    u8 blue;

    OPEN_DISPS(gfxCtx);

    if ((thisx->params == WOOD_TREE_OVAL_GREEN_SPAWNER) || (thisx->params == WOOD_TREE_OVAL_GREEN_SPAWNED) ||
        (thisx->params == WOOD_TREE_OVAL_GREEN) || (thisx->params == WOOD_LEAF_GREEN)) {
        red = 50;
        green = 170;
        blue = 70;
    } else if ((thisx->params == WOOD_TREE_OVAL_YELLOW_SPAWNER) || (thisx->params == WOOD_TREE_OVAL_YELLOW_SPAWNED) ||
               (thisx->params == WOOD_LEAF_YELLOW)) {
        red = 180;
        green = 155;
        blue = 0;
    } else {
        red = green = blue = 255;
    }

    Gfx_SetupDL_25Xlu(gfxCtx);

    if ((thisx->params == WOOD_LEAF_GREEN) || (thisx->params == WOOD_LEAF_YELLOW)) {
        Gfx_SetupDL_25Opa(gfxCtx);

        gDPSetPrimColor(POLY_OPA_DISP++, 0, 0, red, green, blue, 127);

        Gfx_DrawDListOpa(play, WOOD("object_wood02_DL_000700"));
    } else if (sXluDLs[this->drawType & 0xF] != NULL) {
        Gfx_DrawDListOpa(play, sOpaDLs[this->drawType & 0xF]);

        gDPSetEnvColor(POLY_XLU_DISP++, red, green, blue, 0);
        gSPMatrix(POLY_XLU_DISP++, MATRIX_NEWMTX(gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
        gSPDisplayList(POLY_XLU_DISP++, sXluDLs[this->drawType & 0xF]);
    } else {
        Gfx_SetupDL_25Xlu(gfxCtx);

        gSPMatrix(POLY_XLU_DISP++, MATRIX_NEWMTX(gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
        gSPDisplayList(POLY_XLU_DISP++, sOpaDLs[this->drawType & 0xF]);
    }

    CLOSE_DISPS(gfxCtx);
}
