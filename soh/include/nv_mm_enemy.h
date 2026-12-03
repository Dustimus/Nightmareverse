#ifndef NV_MM_ENEMY_H
#define NV_MM_ENEMY_H

/* Nightmareverse: what MM's enemies share (soh/src/code/z_nv_mm_enemy.c). */

#include "z64.h"

// MM's ACTOR_DRAW_DMGEFF_*
#define NV_MM_DMGEFF_FIRE 0
#define NV_MM_DMGEFF_BLUE_FIRE 1
#define NV_MM_DMGEFF_FROZEN_NO_SFX 10
#define NV_MM_DMGEFF_FROZEN_SFX 11
#define NV_MM_DMGEFF_LIGHT_ORBS 20
#define NV_MM_DMGEFF_BLUE_LIGHT_ORBS 21
#define NV_MM_DMGEFF_ELECTRIC_SPARKS_SMALL 30
#define NV_MM_DMGEFF_ELECTRIC_SPARKS_MEDIUM 31
#define NV_MM_DMGEFF_ELECTRIC_SPARKS_LARGE 32

// MM's DMG_ENTRY: MM's damage factor index (0 none, 1 x1, 2 x2, 3 x0.5, 4 x0.25, 5 x3, 6 x4) and effect
#define NV_MM_DMG_ENTRY(damage, effect) ((u8)((((effect) & 0xF) << 4) | ((damage) & 0xF)))

#define MM_PLAYER_MASK_STONE 0x10

extern DamageTable gNvMmNoDamageTable;

s32 NvMmEnemy_MmDamageType(u32 ootDmgFlags);
/** MM's damage-type mask (a bumper's or MM's 0xDB0B3 sort) as OoT's dmgFlags: OoT's weapons read as MM's types. */
u32 NvMmEnemy_OotDmgFlags(u32 mmDmgFlags);
/** On an AC hit: colChkInfo.damage and .damageEffect as MM works them out, from MM's table. */
s32 NvMmEnemy_TakeDamage(Actor* actor, ColliderInfo* elem, const u8* mmTable);
void NvMmEnemy_DrawDamageEffects(PlayState* play, Actor* actor, Vec3f bodyPartsPos[], s16 bodyPartsCount,
                                 f32 effectScale, f32 frozenSteamScale, f32 effectAlpha, u8 type);
void NvMmEnemy_SpawnIceEffects(PlayState* play, Actor* actor, Vec3f bodyPartsPos[], s32 bodyPartsCount,
                               s32 effectsPerBodyPart, f32 scale, f32 scaleRange);
void NvMmEnemy_SpawnDeathSmoke(PlayState* play, Vec3f* pos, Vec3f* velocity, Vec3f* accel, s16 scale, s16 scaleStep,
                               s32 colorIndex);
void NvMmEnemy_KnockbackYawFrom(Actor* actor, Actor* ac, ColliderInfo* elem);
void NvMmEnemy_KnockbackYaw(Actor* actor, ColliderCylinder* cyl);
void NvMmEnemy_SetDropFlag(Actor* actor, ColliderInfo* elem);
/** MM's Item_DropCollectibleRandom with MM's table index (OoT's rows, MM's row 0x100 rolled here). */
void NvMmEnemy_DropRandom(PlayState* play, Actor* actor, Vec3f* pos, s16 mmParams);
s32 NvMmMask_Worn(void);

#endif
