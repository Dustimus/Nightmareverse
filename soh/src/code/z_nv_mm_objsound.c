/*
 * Nightmareverse: MM's sound sources (Obj_Sound, MM id 0x0F0), ported closely (mm/README.md "The field's
 * other actors"): by type, one of MM's environmental sounds (gAudioEnvironmentalSfx: rivers, waves,
 * fountains, the cows under the field, ...) looped where it stands (0), or as heard from a fixed spot (2);
 * a sequence played round it (1: MM's Audio_PlayObjSoundBgm, here the shared music-at-a-place,
 * z_nv_mm_audio.c, out to MM's 600 units; MM's per-channel fading and the Observatory's own handling
 * aren't); the minigame fanfare (3) isn't in (MM's EVENTINF_35/41 minigames aren't).
 */
#include "global.h"
#include "nv_mm_sfx.h"

#define OBJ_SOUND_GET_TYPE(thisx) (((thisx)->params >> 8) & 0xFF)
#define OBJ_SOUND_GET_SFX_TYPE(thisx) (((thisx)->params >> 7) & 1)
#define OBJ_SOUND_ID_MASK 0x7F

enum { OBJ_SOUND_TYPE_SFX, OBJ_SOUND_TYPE_BGM, OBJ_SOUND_TYPE_FIXED_SFX, OBJ_SOUND_TYPE_FANFARE };

typedef struct NvMmObjSound {
    Actor actor;
    s8 unk_144;
    u8 soundType;
    u8 sfxType;
} NvMmObjSound;

const size_t gNvMmObjSoundSize = sizeof(NvMmObjSound);

void NvMmAudio_PlaySeqAtPos(u8 playerIdx, Vec3f* projectedPos, s32 mmSeqId, f32 maxDist);

// MM's gAudioEnvironmentalSfx (code_8019AF00.c)
static const u16 sEnvironmentalSfx[] = {
    NV_MM_SE_EV_RIVER_STREAM - SFX_FLAG,   NV_MM_SE_EV_WAVE - SFX_FLAG,
    NV_MM_SE_EV_WATER_WALL_BIG - SFX_FLAG, NV_MM_SE_EV_WATER_WALL - SFX_FLAG,
    NV_MM_SE_EV_MAGMA_LEVEL - SFX_FLAG,    NV_MM_SE_EV_MAGMA_LEVEL_M - SFX_FLAG,
    NV_MM_SE_EV_MAGMA_LEVEL_L - SFX_FLAG,  NV_MM_SE_EV_TORCH - SFX_FLAG,
    NV_MM_SE_EV_FOUNTAIN - SFX_FLAG,       NV_MM_SE_EV_DRAIN - SFX_FLAG,
    NV_MM_SE_EV_CROWD - SFX_FLAG,          NV_MM_SE_EV_WATER_CONVECTION - SFX_FLAG,
    NV_MM_SE_EV_GORON_CHEER - SFX_FLAG,    NV_MM_SE_EV_WATER_WALL_BIG_SILENT - SFX_FLAG,
    NV_MM_SE_EV_WATER_BUBBLE - SFX_FLAG,   NV_MM_SE_EV_COW_CRY_LV - SFX_FLAG,
    NV_MM_SE_EV_MAKE_TURRET - SFX_FLAG,    NV_MM_SE_EV_BOILED_WATER_S - SFX_FLAG,
    NV_MM_SE_EV_BOILED_WATER_L - SFX_FLAG, NV_MM_SE_EV_WAVE_S - SFX_FLAG,
    NV_MM_SE_EV_WAVE_S - SFX_FLAG,         NV_MM_SE_EV_WAVE_S - SFX_FLAG,
};

void NvMmObjSound_Init(Actor* thisx, PlayState* play) {
    NvMmObjSound* this = (NvMmObjSound*)thisx;

    this->unk_144 = false;
    this->soundType = OBJ_SOUND_GET_TYPE(&this->actor);
    this->sfxType = OBJ_SOUND_GET_SFX_TYPE(&this->actor);
    this->actor.params &= OBJ_SOUND_ID_MASK;
    if (((this->soundType == OBJ_SOUND_TYPE_SFX) || (this->soundType == OBJ_SOUND_TYPE_FIXED_SFX)) &&
        (this->actor.params >= ARRAY_COUNT(sEnvironmentalSfx))) {
        Actor_Kill(&this->actor);
    }
}

void NvMmObjSound_Destroy(Actor* thisx, PlayState* play) {
}

void NvMmObjSound_Update(Actor* thisx, PlayState* play) {
    NvMmObjSound* this = (NvMmObjSound*)thisx;

    if (this->soundType == OBJ_SOUND_TYPE_SFX) {
        if (this->sfxType != 0) {
            Actor_PlaySfx_Flagged(&this->actor, sEnvironmentalSfx[this->actor.params]);
        } else {
            Actor_PlaySfx_FlaggedCentered2(&this->actor, sEnvironmentalSfx[this->actor.params]);
        }
    } else if (this->unk_144) {
        if (this->soundType == OBJ_SOUND_TYPE_BGM) {
            NvMmAudio_PlaySeqAtPos(SEQ_PLAYER_BGM_MAIN, &this->actor.projectedPos, this->actor.params, 600.0f);
        } else if (this->soundType == OBJ_SOUND_TYPE_FIXED_SFX) {
            Sfx_PlaySfxAtPos(&this->actor.projectedPos, sEnvironmentalSfx[this->actor.params]);
        }
    } else {
        this->unk_144 = true;
    }
}

void NvMmObjSound_Draw(Actor* thisx, PlayState* play) {
}
