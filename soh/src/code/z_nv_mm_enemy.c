/*
 * Nightmareverse: what MM's enemies share (mm/README.md "MM's enemies"), MM's own code where OoT's
 * differs:
 * - **Damage** (MM's CollisionCheck_ApplyDamage): MM multiplies the weapon's own damage by a factor its
 *   damage table picks (none, x1, x2, x0.5, x0.25, x3, x4); OoT takes the table's number as the damage.
 *   An MM enemy keeps MM's table (32 entries, MM's damage types) and gives OoT's collision an empty one
 *   (gNvMmNoDamageTable), then NvMmEnemy_TakeDamage works the hit out MM's way: OoT's weapon's damage
 *   type read as MM's nearest (below), its damage times MM's factor, MM's effect.
 * - **The damage effects drawn on them** (MM's Actor_DrawDamageEffects: fire, ice and its steam, light
 *   orbs, electric sparks), with MM's models from MM's gameplay_keep, and MM's Actor_SpawnIceEffects.
 */
#include "global.h"
#include <stdio.h>
#include <stdlib.h>
#include "nv_mm_sfx.h"
#include "nv_mm_enemy.h"

MtxF* Matrix_GetCurrent(void); // (sys_matrix.c; no header has it: an implicit int truncates the pointer)
#define KEEP(name) ("__OTR__mm/objects/gameplay_keep/" name)

/** OoT's collision's: nothing, so the hit's worked out MM's way (NvMmEnemy_TakeDamage). */
DamageTable gNvMmNoDamageTable = { { 0 } };

/*
 * OoT's damage type (its bit in the weapon's dmgFlags) as MM's: the same where both have it; OoT's
 * slingshot and its unused arrows as MM's arrow, its three swords' slashes and jump slashes as MM's
 * sword (the weapon's own damage tells them apart, as in MM), the hammer as the Goron's pound, Din's
 * Fire, the ice and light magic as the elemental arrows, the spin attacks as MM's spin.
 */
static const u8 sOotToMmDmg[32] = {
    0,  // deku nut
    1,  // deku stick
    5,  // slingshot: normal arrow
    3,  // explosive
    4,  // boomerang: MM's (the Zora's) boomerang
    5,  // normal arrow
    10, // hammer swing: Goron pound
    7,  // hookshot
    9,  // Kokiri sword
    9,  // Master Sword
    9,  // Giant's Knife
    11, // fire arrow
    12, // ice arrow
    13, // light arrow
    5,  // (unused arrows)
    5,  //
    5,  //
    11, // Din's Fire: fire arrow
    12, // ice magic: ice arrow
    13, // light magic: light arrow
    20, // shield
    21, // mirror ray: light ray
    24, // spin attacks
    24, //
    24, //
    9,  // jump slashes: sword
    9,  //
    9,  //
    28, // (unknown)
    29, // unblockable
    10, // hammer jump: Goron pound
    30, // (unknown)
};

static const f32 sDamageMultipliers[] = {
    0.0f, 1.0f, 2.0f, 0.5f, 0.25f, 3.0f, 4.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
};

s32 NvMmEnemy_MmDamageType(u32 ootDmgFlags) {
    s32 i;

    for (i = 0; i < 32; i++, ootDmgFlags >>= 1) {
        if (ootDmgFlags == 1) {
            return sOotToMmDmg[i];
        }
    }
    return 31;
}

u32 NvMmEnemy_OotDmgFlags(u32 mmDmgFlags) {
    u32 ootFlags = 0;
    s32 i;

    for (i = 0; i < 32; i++) {
        if ((mmDmgFlags >> NvMmEnemy_MmDamageType(1u << i)) & 1) {
            ootFlags |= 1u << i;
        }
    }
    return ootFlags;
}

s32 NvMmEnemy_TakeDamage(Actor* actor, ColliderInfo* elem, const u8* mmTable) {
    ColliderInfo* atElem = elem->acHitInfo;
    f32 damage, finalDamage = 0.0f;
    u8 entry;

    actor->colChkInfo.damage = 0;
    actor->colChkInfo.damageEffect = 0;
    if (atElem == NULL) {
        return false;
    }
    entry = mmTable[NvMmEnemy_MmDamageType(atElem->toucher.dmgFlags)];
    damage = atElem->toucher.damage * sDamageMultipliers[entry & 0xF];
    if (atElem->toucher.damage != 0) {
        if (damage < 1.0f) {
            if ((entry >> 4) == 0) {
                return false;
            }
        } else {
            finalDamage = damage - elem->bumper.defense;
            if ((finalDamage < 1.0f) && ((entry >> 4) == 0)) {
                return false;
            }
        }
    }
    actor->colChkInfo.damageEffect = (entry >> 4) & 0xF;
    actor->colChkInfo.damage = (finalDamage > 0.0f) ? (u8)finalDamage : 0;
    if (getenv("NV_LOG") != NULL) {
        printf("NVMM enemy hit: id %X oot dmg %08X x%d -> mm type %d, damage %d effect %d\n", actor->id,
               atElem->toucher.dmgFlags, atElem->toucher.damage, NvMmEnemy_MmDamageType(atElem->toucher.dmgFlags),
               actor->colChkInfo.damage, actor->colChkInfo.damageEffect);
        fflush(stdout);
    }
    return true;
}

static const char* sElectricSparkTextures[] = {
    KEEP("gElectricSpark1Tex"),
    KEEP("gElectricSpark2Tex"),
    KEEP("gElectricSpark3Tex"),
    KEEP("gElectricSpark4Tex"),
};

/** MM's Actor_DrawDamageEffects (MM's KREG/sREG tuning registers are 0 in MM's game: left out). */
void NvMmEnemy_DrawDamageEffects(PlayState* play, Actor* actor, Vec3f bodyPartsPos[], s16 bodyPartsCount,
                                 f32 effectScale, f32 frozenSteamScale, f32 effectAlpha, u8 type) {
    s32 twoTexScrollParam;
    s16 i;
    MtxF* currentMatrix;
    f32 alpha, frozenScale, lightOrbsScale, sparksScale, steamScale, effectAlphaScaled;
    Vec3f* start = bodyPartsPos;
    u32 gameplayFrames = play->gameplayFrames;

    if (effectAlpha <= 0.001f) {
        return;
    }
    currentMatrix = Matrix_GetCurrent();
    if ((actor != NULL) && (effectAlpha > 0.05f) && (play->gameOverCtx.state == GAMEOVER_INACTIVE)) {
        if (type == NV_MM_DMGEFF_FIRE) {
            Audio_PlayActorSound2(actor, NV_MM_SE_EV_BURN_OUT - SFX_FLAG);
        } else if (type == NV_MM_DMGEFF_BLUE_FIRE) {
            Audio_PlayActorSound2(actor, NV_MM_SE_EN_COMMON_EXTINCT_LEV - SFX_FLAG);
        } else if (type == NV_MM_DMGEFF_FROZEN_SFX) {
            Audio_PlayActorSound2(actor, NV_MM_SE_EV_ICE_FREEZE - SFX_FLAG);
        } else if ((type == NV_MM_DMGEFF_LIGHT_ORBS) || (type == NV_MM_DMGEFF_BLUE_LIGHT_ORBS)) {
            Audio_PlayActorSound2(actor, NV_MM_SE_EN_COMMON_DEADLIGHT - SFX_FLAG);
        }
    }

    OPEN_DISPS(play->state.gfxCtx);
    Gfx_SetupDL_25Xlu(play->state.gfxCtx);

    switch (type) {
        case NV_MM_DMGEFF_FROZEN_NO_SFX:
        case NV_MM_DMGEFF_FROZEN_SFX: {
            Vec3f lightDir;

            frozenScale = 2.3f * effectScale;
            steamScale = 0.035f * frozenSteamScale;
            lightDir.x = play->envCtx.dirLight1.params.dir.x;
            lightDir.y = play->envCtx.dirLight1.params.dir.y;
            lightDir.z = play->envCtx.dirLight1.params.dir.z;
            func_8002EB44(bodyPartsPos, &play->view.eye, &lightDir, play->state.gfxCtx); // MM's func_800BCC68
            gSPSegment(POLY_XLU_DISP++, 0x08,
                       Gfx_TwoTexScroll(play->state.gfxCtx, 0, 0, gameplayFrames & 0xFF, 32, 16, 1, 0,
                                        (gameplayFrames * 2) & 0xFF, 64, 32));
            gDPSetPrimColor(POLY_XLU_DISP++, 0, 0x80, 170, 255, 255, 255);
            gSPDisplayList(POLY_XLU_DISP++, (Gfx*)KEEP("gEffIceFragment2MaterialDL"));
            effectAlphaScaled = effectAlpha * 255.0f;
            for (i = 0; i < bodyPartsCount; i++, bodyPartsPos++) {
                alpha = effectAlphaScaled - (30.0f * (i & 3));
                if (effectAlphaScaled < (30.0f * (i & 3))) {
                    alpha = 0.0f;
                }
                if (alpha > 255.0f) {
                    alpha = 255.0f;
                }
                gDPSetEnvColor(POLY_XLU_DISP++, 200, 200, 255, (u8)alpha);
                Matrix_Translate(bodyPartsPos->x, bodyPartsPos->y, bodyPartsPos->z, MTXMODE_NEW);
                Matrix_Scale(frozenScale, frozenScale, frozenScale, MTXMODE_APPLY);
                if (i & 1) {
                    Matrix_RotateY(M_PI, MTXMODE_APPLY);
                }
                if (i & 2) {
                    Matrix_RotateZ(M_PI, MTXMODE_APPLY);
                }
                gSPMatrix(POLY_XLU_DISP++, MATRIX_NEWMTX(play->state.gfxCtx),
                          G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
                gSPDisplayList(POLY_XLU_DISP++, (Gfx*)KEEP("gEffIceFragment2ModelDL"));
            }
            bodyPartsPos = start;
            gDPSetColorDither(POLY_XLU_DISP++, G_CD_BAYER);
            gDPSetAlphaDither(POLY_XLU_DISP++, G_AD_PATTERN);
            gSPDisplayList(POLY_XLU_DISP++, (Gfx*)KEEP("gFrozenSteamMaterialDL"));
            alpha = effectAlpha * 100.0f;
            if (alpha > 100.0f) {
                alpha = 100.0f;
            }
            gDPSetPrimColor(POLY_XLU_DISP++, 0, 0, 195, 225, 235, (u8)alpha);
            for (i = 0; i < bodyPartsCount; i++, bodyPartsPos++) {
                twoTexScrollParam = (i * 3) + gameplayFrames;
                gSPSegment(POLY_XLU_DISP++, 0x08,
                           Gfx_TwoTexScroll(play->state.gfxCtx, 0, twoTexScrollParam * 3, twoTexScrollParam * -12, 32,
                                            64, 1, 0, 0, 32, 32));
                Matrix_Translate(bodyPartsPos->x, bodyPartsPos->y, bodyPartsPos->z, MTXMODE_NEW);
                Matrix_ReplaceRotation(&play->billboardMtxF);
                Matrix_Scale(steamScale, steamScale, 1.0f, MTXMODE_APPLY);
                gSPMatrix(POLY_XLU_DISP++, MATRIX_NEWMTX(play->state.gfxCtx),
                          G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
                gSPDisplayList(POLY_XLU_DISP++, (Gfx*)KEEP("gFrozenSteamModelDL"));
            }
            break;
        }

        case NV_MM_DMGEFF_FIRE:
        case NV_MM_DMGEFF_BLUE_FIRE:
            if (type == NV_MM_DMGEFF_FIRE) {
                gDPSetEnvColor(POLY_XLU_DISP++, 255, 10, 0, 0);
            } else {
                gDPSetEnvColor(POLY_XLU_DISP++, 0, 255, 255, 0);
                type = 255; // (MM: the blue's primitive)
            }
            Matrix_Put(&play->billboardMtxF);
            Matrix_Scale((effectScale * 0.005f) * 1.35f, (effectScale * 0.005f), (effectScale * 0.005f) * 1.35f,
                         MTXMODE_APPLY);
            effectAlphaScaled = effectAlpha * 255.0f;
            for (i = 0; i < bodyPartsCount; i++, bodyPartsPos++) {
                alpha = effectAlphaScaled - 30.0f * (i & 3);
                if (effectAlphaScaled < (30.0f * (i & 3))) {
                    alpha = 0.0f;
                }
                if (alpha > 255.0f) {
                    alpha = 255.0f;
                }
                gDPSetPrimColor(POLY_XLU_DISP++, 0x80, 0x80, 255, 255, type, (u8)alpha);
                gSPSegment(POLY_XLU_DISP++, 0x08,
                           Gfx_TwoTexScroll(play->state.gfxCtx, 0, 0, 0, 32, 64, 1, 0,
                                            ((i * 10 + gameplayFrames) * -20) & 0x1FF, 32, 128));
                Matrix_RotateY(M_PI, MTXMODE_APPLY);
                currentMatrix->xw = bodyPartsPos->x;
                currentMatrix->yw = bodyPartsPos->y;
                currentMatrix->zw = bodyPartsPos->z;
                gSPMatrix(POLY_XLU_DISP++, MATRIX_NEWMTX(play->state.gfxCtx),
                          G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
                gSPDisplayList(POLY_XLU_DISP++, (Gfx*)KEEP("gEffFire1DL"));
            }
            break;

        case NV_MM_DMGEFF_LIGHT_ORBS:
        case NV_MM_DMGEFF_BLUE_LIGHT_ORBS:
            lightOrbsScale = 4.0f * effectScale;
            gSPDisplayList(POLY_XLU_DISP++, (Gfx*)KEEP("gLightOrbMaterial1DL"));
            alpha = effectAlpha * 255.0f;
            if (alpha > 255.0f) {
                alpha = 255.0f;
            }
            if (type == NV_MM_DMGEFF_BLUE_LIGHT_ORBS) {
                gDPSetPrimColor(POLY_XLU_DISP++, 0, 0, 255, 255, 255, (u8)alpha);
                gDPSetEnvColor(POLY_XLU_DISP++, 0, 255, 255, 128);
            } else {
                gDPSetPrimColor(POLY_XLU_DISP++, 0, 0, 255, 255, 200, (u8)alpha);
                gDPSetEnvColor(POLY_XLU_DISP++, 255, 255, 100, 128);
            }
            Matrix_Put(&play->billboardMtxF);
            Matrix_Scale(lightOrbsScale, lightOrbsScale, 1.0f, MTXMODE_APPLY);
            for (i = 0; i < bodyPartsCount; i++, bodyPartsPos++) {
                Matrix_RotateZ(Rand_CenteredFloat(2 * M_PI), MTXMODE_APPLY);
                currentMatrix->xw = bodyPartsPos->x;
                currentMatrix->yw = bodyPartsPos->y;
                currentMatrix->zw = bodyPartsPos->z;
                gSPMatrix(POLY_XLU_DISP++, MATRIX_NEWMTX(play->state.gfxCtx),
                          G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
                gSPDisplayList(POLY_XLU_DISP++, (Gfx*)KEEP("gLightOrbModelDL"));
            }
            break;

        case NV_MM_DMGEFF_ELECTRIC_SPARKS_SMALL:
        case NV_MM_DMGEFF_ELECTRIC_SPARKS_MEDIUM:
        case NV_MM_DMGEFF_ELECTRIC_SPARKS_LARGE:
            if (type == NV_MM_DMGEFF_ELECTRIC_SPARKS_SMALL) {
                sparksScale = 1.0f * effectScale;
            } else if (type == NV_MM_DMGEFF_ELECTRIC_SPARKS_MEDIUM) {
                sparksScale = 1.5f * effectScale;
            } else {
                sparksScale = 2.0f * effectScale;
            }
            gSPSegment(POLY_XLU_DISP++, 0x08, SEGMENTED_TO_VIRTUAL(sElectricSparkTextures[play->gameplayFrames % 4]));
            gSPDisplayList(POLY_XLU_DISP++, (Gfx*)KEEP("gElectricSparkMaterialDL"));
            gDPSetPrimColor(POLY_XLU_DISP++, 0, 0, 255, 255, 150, 255);
            gDPSetEnvColor(POLY_XLU_DISP++, 255, 255, 0, 0);
            Matrix_Put(&play->billboardMtxF);
            Matrix_Scale(sparksScale, sparksScale, sparksScale, MTXMODE_APPLY);
            for (i = 0; i < bodyPartsCount; i++, bodyPartsPos++) {
                s32 k;

                for (k = 0; k < 2; k++) { // (two sparks each)
                    Matrix_RotateX(Rand_ZeroFloat(2 * M_PI), MTXMODE_APPLY);
                    Matrix_RotateZ(Rand_ZeroFloat(2 * M_PI), MTXMODE_APPLY);
                    currentMatrix->xw = Rand_CenteredFloat(30.0f) + bodyPartsPos->x;
                    currentMatrix->yw = Rand_CenteredFloat(30.0f) + bodyPartsPos->y;
                    currentMatrix->zw = Rand_CenteredFloat(30.0f) + bodyPartsPos->z;
                    gSPMatrix(POLY_XLU_DISP++, MATRIX_NEWMTX(play->state.gfxCtx),
                              G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
                    gSPDisplayList(POLY_XLU_DISP++, (Gfx*)KEEP("gElectricSparkModelDL"));
                }
            }
            break;
    }
    CLOSE_DISPS(play->state.gfxCtx);
}

/** MM's Actor_SpawnIceEffects. */
void NvMmEnemy_SpawnIceEffects(PlayState* play, Actor* actor, Vec3f bodyPartsPos[], s32 bodyPartsCount,
                               s32 effectsPerBodyPart, f32 scale, f32 scaleRange) {
    static Color_RGBA8 sPrimColor = { 170, 255, 255, 255 };
    static Color_RGBA8 sEnvColor = { 200, 200, 255, 255 };
    static Vec3f sAccel = { 0.0f, -1.0f, 0.0f };
    Vec3f velocity;
    s16 randomYaw, yaw;
    s32 i, j;

    SoundSource_PlaySfxAtFixedWorldPos(play, &actor->world.pos, 30, NV_MM_SE_EV_ICE_BROKEN);
    for (i = 0; i < bodyPartsCount; i++) {
        yaw = Actor_WorldYawTowardPoint(actor, bodyPartsPos);
        for (j = 0; j < effectsPerBodyPart; j++) {
            randomYaw = ((s32)Rand_Next() >> 0x13) + yaw;
            velocity.z = Rand_ZeroFloat(5.0f);
            velocity.x = Math_SinS(randomYaw) * velocity.z;
            velocity.y = Rand_ZeroFloat(4.0f) + 8.0f;
            velocity.z *= Math_CosS(randomYaw);
            EffectSsEnIce_Spawn(play, bodyPartsPos, Rand_ZeroFloat(scaleRange) + scale, &velocity, &sAccel,
                                &sPrimColor, &sEnvColor, 30);
        }
        bodyPartsPos++;
    }
}

/** MM's func_800B3030: the death smoke (EffectSsDeadDb) in one of four colours. */
void NvMmEnemy_SpawnDeathSmoke(PlayState* play, Vec3f* pos, Vec3f* velocity, Vec3f* accel, s16 scale, s16 scaleStep,
                               s32 colorIndex) {
    static Color_RGB8 sEnvColors[] = { { 255, 0, 0 }, { 0, 255, 0 }, { 0, 0, 255 }, { 150, 150, 150 } };

    EffectSsDeadDb_Spawn(play, pos, velocity, accel, scale, scaleStep, 255, 255, 255, 255, sEnvColors[colorIndex].r,
                         sEnvColors[colorIndex].g, sEnvColors[colorIndex].b, 1, 9, true);
}

/** MM's func_800BE504 / func_800BE568: knocked back along an arrow's (or a Deku bubble's) flight, else away
 *  from the hitter. */
void NvMmEnemy_KnockbackYawFrom(Actor* actor, Actor* ac, ColliderInfo* elem) {
    s32 mmType;

    if ((ac == NULL) || (elem->acHitInfo == NULL)) {
        actor->world.rot.y = actor->yawTowardsPlayer + 0x8000;
        return;
    }
    mmType = NvMmEnemy_MmDamageType(elem->acHitInfo->toucher.dmgFlags);
    if ((mmType == 5) || (mmType == 11) || (mmType == 12) || (mmType == 13) || (mmType == 16)) {
        actor->world.rot.y = ac->shape.rot.y;
    } else {
        actor->world.rot.y = Actor_WorldYawTowardActor(ac, actor);
    }
}

void NvMmEnemy_KnockbackYaw(Actor* actor, ColliderCylinder* cyl) {
    NvMmEnemy_KnockbackYawFrom(actor, cyl->base.ac, &cyl->info);
}

/** MM's Actor_SetDropFlag: what the finishing arrow turns the drop into (fire 1, ice 2, light 0x20). */
void NvMmEnemy_SetDropFlag(Actor* actor, ColliderInfo* elem) {
    ColliderInfo* hit = elem->acHitInfo;
    s32 mmType = (hit != NULL) ? NvMmEnemy_MmDamageType(hit->toucher.dmgFlags) : -1;

    actor->dropFlag = (mmType == 11) ? 1 : (mmType == 12) ? 2 : (mmType == 13) ? 0x20 : 0;
}

/*
 * MM's Item_DropCollectibleRandom with MM's table index: OoT's table rows 0x00-0xE0 stand in for MM's
 * (as the ports have used them); MM's row 0x100 (OoT has none: a green rupee, two hearts, a small magic
 * jar, MM's "mask" drop (arrows for Link as himself), eleven nothings) rolled here.
 */
void NvMmEnemy_DropRandom(PlayState* play, Actor* actor, Vec3f* pos, s16 mmParams) {
    static const s16 sRow16[16] = {
        ITEM00_RUPEE_GREEN, ITEM00_HEART, ITEM00_HEART, ITEM00_MAGIC_SMALL, ITEM00_ARROWS_SMALL, -1, -1, -1,
        -1,                 -1,           -1,           -1,                 -1,                  -1, -1, -1,
    };
    s16 item;

    if (((mmParams & 0x1F0) <= 0xE0) || ((actor != NULL) && (actor->dropFlag != 0))) {
        // (OoT's drop flags do the same as MM's)
        Item_DropCollectibleRandom(play, actor, pos, (mmParams & 0x1F0) <= 0xE0 ? mmParams : 0x10);
        return;
    }
    item = sRow16[(s32)(Rand_ZeroOne() * 16.0f) & 0xF];
    if (item >= 0) {
        Item_DropCollectible(play, pos, item);
    }
}
