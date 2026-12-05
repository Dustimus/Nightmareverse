/*
 * Nightmareverse: Majora's Mask's audio in Termina (mm/README.md "MM's audio").
 *
 * MM's sequences, soundfonts and samples come from the player's own ROM (mm/tools/mm_audio.py, under
 * "mm/audio/"); NvMmAudio_Register (audio_load.c, one hook, as SoH's own audio is listed) adds them to
 * SoH's font and sequence maps after OoT's and any custom ones, each MM sequence's fonts renumbered
 * to where MM's fonts landed.
 *
 * Sound effects: the audio engine plays one effects set at a time (one sequence on the effects
 * player, its font, and each sound's parameters). In Termina it's MM's (NvMmAudio_SceneStart, as
 * each scene starts): MM's sequence 0 in place of OoT's on the effects player (Audio_StartSequence,
 * one hook), MM's per-sound parameters (gSoundParams, the generated z_nv_mm_sfxtables.c), and every
 * sound id OoT's code asks for turned into MM's by name (NvMmAudio_SfxId, at the effects entry
 * points in code_800F7260.c): Link's steps, voice, sword, the menus, all MM's own. An OoT sound MM
 * hasn't got is left silent there. The ported actors ask for MM's own sounds by MM's ids
 * (nv_mm_sfx.h: NV_MM_SE_xxx, 0x8000 | MM's id).
 *
 * MM's engine has a few script commands OoT's hasn't, and gives one a different meaning (0xBD);
 * NvMmAudio_ChannelCmd / _SeqCmd / _LayerCmd (audio_seqplayer.c, hooks) do MM's for MM's sequences
 * only. MM's channel state block (0xA0-0xA3) isn't given to the script, as MM itself allows (OoT's
 * effects code sets each channel's pitch, volume and pan directly); its sample start position (0xBD)
 * and its game callbacks (0xBE) are left out. Effects bank sizes: MM's enemy bank has 736 sounds, so
 * the index is 10 bits (SFX_INDEX, 0x3FF: OoT's ids never set that bit), and the effects script's
 * port 5 carries the high bits MM's way (NvMmAudio_SfxIo5).
 */
#include "global.h"
#include "soh/ResourceManagerHelpers.h"
#include <libultraship/bridge/resourcebridge.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern char** sequenceMap;
extern size_t sequenceMapSize;
extern char** fontMap;
extern size_t fontMapSize;
extern SoundParams* gSoundParams[7];
extern SoundParams* gNvMmSoundParams[7];
extern const u16 gNvMmSfxFromOoT[][2];
extern const s32 gNvMmSfxFromOoTCount;

#define MM_FONTS 64
#define MM_SEQS 128

static s32 sMmFont[MM_FONTS]; // MM's font index -> ours (-1 none)
static s32 sMmSeq[MM_SEQS];   // MM's sequence id -> ours (-1 none)
static s32 sMmSeqFirst = -1;
static s32 sMmSeqLast = -1;
static s32 sRegistered;
static s32 sActive; // Termina's effects are MM's
static SoundParams* sOoTParams[7];
static u16 sSfxMap[7][0x200]; // OoT's sound (bank, index) -> MM's id, 0 none

static s32 NvMmAudio_Index(const char* path) { // "mm/audio/fonts/12_Font" -> 12
    const char* base = strrchr(path, '/');

    base = (base != NULL) ? base + 1 : path;
    return ((*base >= '0') && (*base <= '9')) ? atoi(base) : -1;
}

/** At audio start-up (audio_load.c, after OoT's and the custom audio): MM's fonts and sequences. */
void NvMmAudio_Register(void) {
    int nFonts = 0;
    int nSeqs = 0;
    char** fonts = ResourceMgr_ListFiles("mm/audio/fonts/*", &nFonts);
    char** seqs = ResourceMgr_ListFiles("mm/audio/sequences/*", &nSeqs);
    size_t base;
    s32 i;

    for (i = 0; i < MM_FONTS; i++) {
        sMmFont[i] = -1;
    }
    for (i = 0; i < MM_SEQS; i++) {
        sMmSeq[i] = -1;
    }
    if (getenv("NV_MM_NOAUDIO") != NULL) { // dev: OoT's audio in Termina too (for comparing)
        return;
    }
    if ((fonts == NULL) || (nFonts == 0) || (seqs == NULL) || (nSeqs == 0)) {
        if (getenv("NV_LOG") != NULL) {
            printf("NVMM audio: none in mm.o2r (%d fonts, %d sequences)\n", nFonts, nSeqs);
            fflush(stdout);
        }
        return; // (no MM audio in mm.o2r)
    }

    // the fonts, after the others (as SoH's custom fonts)
    base = fontMapSize;
    fontMap = realloc(fontMap, (base + nFonts) * sizeof(char*));
    gAudioContext.fontLoadStatus = realloc(gAudioContext.fontLoadStatus, base + nFonts);
    for (i = 0; i < nFonts; i++) {
        s32 mm = NvMmAudio_Index(fonts[i]);
        SoundFont* sf = ResourceMgr_LoadAudioSoundFontByName(fonts[i]);

        fontMap[base + i] = strdup(fonts[i]);
        gAudioContext.fontLoadStatus[base + i] = 0;
        if (sf != NULL) {
            sf->fntIndex = base + i;
        }
        if ((mm >= 0) && (mm < MM_FONTS)) {
            sMmFont[mm] = base + i;
        }
    }
    fontMapSize = base + nFonts;

    // the sequences, after every id in use (the map has sequenceMapSize + 0xF slots)
    base = sequenceMapSize + 0xF;
    sequenceMap = realloc(sequenceMap, (base + MM_SEQS) * sizeof(char*));
    gAudioContext.seqLoadStatus = realloc(gAudioContext.seqLoadStatus, base + MM_SEQS);
    for (i = 0; i < MM_SEQS; i++) {
        sequenceMap[base + i] = NULL;
        gAudioContext.seqLoadStatus[base + i] = 5;
    }
    for (i = 0; i < nSeqs; i++) {
        SequenceData* sd = ResourceMgr_LoadSeqPtrByName(seqs[i]);
        s32 mm;
        s32 f;

        if (sd == NULL) {
            continue;
        }
        mm = sd->seqNumber; // (MM's id, as Torch wrote it)
        if ((mm < 0) || (mm >= MM_SEQS)) {
            continue;
        }
        for (f = 0; f < sd->numFonts; f++) { // MM's font numbers to where MM's fonts are
            if ((sd->fonts[f] < MM_FONTS) && (sMmFont[sd->fonts[f]] >= 0)) {
                sd->fonts[f] = sMmFont[sd->fonts[f]];
            }
        }
        sd->seqNumber = base + mm;
        sequenceMap[base + mm] = strdup(seqs[i]);
        sMmSeq[mm] = base + mm;
    }
    sequenceMapSize = base + MM_SEQS - 0xF;
    sMmSeqFirst = base;
    sMmSeqLast = base + MM_SEQS - 1;

    for (i = 0; i < nFonts; i++) {
        free(fonts[i]);
    }
    free(fonts);
    for (i = 0; i < nSeqs; i++) {
        free(seqs[i]);
    }
    free(seqs);

    for (i = 0; i < gNvMmSfxFromOoTCount; i++) { // OoT's sounds to MM's
        u16 oot = gNvMmSfxFromOoT[i][0];

        sSfxMap[SFX_BANK_SHIFT(oot) & 7][oot & 0x1FF] = gNvMmSfxFromOoT[i][1];
    }
    for (i = 0; i < 7; i++) {
        sOoTParams[i] = gSoundParams[i];
    }
    sRegistered = (sMmSeq[0] >= 0);
    if (getenv("NV_LOG") != NULL) {
        printf("NVMM audio: %d fonts, %d sequences (from %d), effects sequence %d\n", nFonts, nSeqs, (int)sMmSeqFirst,
               (int)sMmSeq[0]);
        fflush(stdout);
    }
}

/** Our sequence number for MM's sequence `mmSeqId` (-1 if it isn't there). */
s32 NvMmAudio_Seq(s32 mmSeqId) {
    return ((mmSeqId >= 0) && (mmSeqId < MM_SEQS)) ? sMmSeq[mmSeqId] : -1;
}

s32 NvMmAudio_IsMmSeq(u16 seqId) {
    return (sMmSeqFirst >= 0) && (seqId >= sMmSeqFirst) && (seqId <= sMmSeqLast);
}

s32 NvMmAudio_Active(void) {
    return sActive;
}

#define NV_MM_SEQ_SLOT 0xEE // the id OoT's code sees for an MM sequence (Audio_StartSequence's ids are u8)
static s32 sSlotSeq[4] = { -1, -1, -1, -1 }; // the MM sequence (ours) each player's slot stands for

/**
 * Audio_StartSequence (one hook): in Termina, the effects player's sequence 0 is MM's, and the slot
 * id (NV_MM_SEQ_SLOT) the MM sequence asked for on that player.
 */
u16 NvMmAudio_ResolveSeq(u8 playerIdx, u8 seqId, u16 resolvedSeqId) {
    if (sActive && (playerIdx == SEQ_PLAYER_SFX) && (resolvedSeqId == 0)) {
        return sMmSeq[0];
    }
    if ((seqId == NV_MM_SEQ_SLOT) && (playerIdx < 4) && (sSlotSeq[playerIdx] >= 0)) {
        return sSlotSeq[playerIdx];
    }
    return resolvedSeqId;
}

/**
 * Plays MM's sequence `mmSeqId` on a player (fade-in in frames), its ports 0 and 4 set first when
 * given (>= 0), as MM's Audio_PlaySequenceWithSeqPlayerIO sets them before the start.
 */
static void NvMmAudio_PlaySeqIO(u8 playerIdx, s32 mmSeqId, u16 fadeIn, s32 port0, s32 port4) {
    s32 seq = NvMmAudio_Seq(mmSeqId);

    if ((seq < 0) || (playerIdx >= 4)) {
        return;
    }
    if (port0 >= 0) { // (seqcmd 7: a player's io port)
        Audio_QueueSeqCmd(0x70000000 | ((u8)playerIdx << 24) | (0 << 16) | (u8)port0);
    }
    if (port4 >= 0) {
        Audio_QueueSeqCmd(0x70000000 | ((u8)playerIdx << 24) | (4 << 16) | (u8)port4);
    }
    sSlotSeq[playerIdx] = seq;
    Audio_StartSequence(playerIdx, NV_MM_SEQ_SLOT, 0, fadeIn);
}

void NvMmAudio_PlaySeq(u8 playerIdx, s32 mmSeqId, u16 fadeIn, s32 port4) {
    NvMmAudio_PlaySeqIO(playerIdx, mmSeqId, fadeIn, 0, port4); // (port 0 cleared: not the morning's)
}

// MM's sSeqFlags, by MM's sequence id (zeldaret/mm, code_8019AF00.c)
#define MM_SEQ_FLAG_FANFARE (1 << 1)
#define MM_SEQ_FLAG_FANFARE_KAMARO (1 << 2)
#define MM_SEQ_FLAG_NO_AMBIENCE (1 << 7)
static const u8 sMmSeqFlags[MM_SEQS] = {
    0x03, 0x01, 0x01, 0x08, 0x00, 0x00, 0x01, 0x01, 0x02, 0x02, 0x00, 0x00, 0x01, 0x00, 0x02, 0x00, 0x01, 0x01, 0x00,
    0x01, 0x00, 0x00, 0x00, 0x00, 0x40, 0x10, 0x00, 0x08, 0x01, 0x00, 0x00, 0x20, 0x02, 0x00, 0x02, 0x02, 0x02, 0x08,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x40, 0x00, 0x00, 0x00, 0x00, 0x02, 0x02, 0x02, 0x02, 0x10, 0x02, 0x08,
    0x02, 0x00, 0x01, 0x11, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x20, 0x02, 0x20, 0x02, 0x02, 0x02, 0x02, 0x02,
    0x02, 0x02, 0x02, 0x02, 0x00, 0x02, 0x02, 0x02, 0x02, 0x08, 0x00, 0x00, 0x02, 0x02, 0x00, 0x02, 0x02, 0x02, 0x02,
    0x02, 0x00, 0x02, 0x02, 0x02, 0x02, 0x01, 0x01, 0x02, 0x02, 0x00, 0x00, 0x00, 0x02, 0x02, 0x02, 0x01, 0x00, 0x04,
    0x00, 0x02, 0x00, 0x00, 0x00, 0x02, 0x02, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};

// MM's sAmbienceData (zeldaret/mm, code_8019AF00.c): per ambience id, the channels started, those
// started muted, and (channel, port, value) triples ending 0xFF
typedef struct {
    u16 initChannelMask;
    u16 initMuteChannelMask;
    u8 channelProperties[3 * 33 + 1];
} NvMmAmbienceData;
static const NvMmAmbienceData sMmAmbienceData[20] = {
    { 0xC0FF, 0xC0FE, { 0, 2, 0,  0, 3, 0,   1, 2, 9,   1, 3, 64, 1, 4, 0,  1, 5, 32,  2, 2, 4,   2, 3, 0,  2,  4, 1,
                        2, 5, 16, 3, 2, 10,  3, 3, 112, 3, 4, 1,  3, 5, 48, 4, 2, 3,   4, 3, 127, 4, 4, 0,  4,  5, 16,
                        5, 2, 0,  5, 3, 127, 5, 4, 1,   5, 5, 16, 6, 2, 1,  6, 3, 127, 6, 4, 3,   6, 5, 16, 255 } },
    { 0xC0FF, 0xC0FE, { 0, 2, 0,  0, 3, 0,   1, 2, 4,   1, 3, 64, 1, 4, 0,  1, 5, 32,  2, 2, 16,  2, 3, 0,  2,  4, 1,
                        2, 5, 16, 3, 2, 12,  3, 3, 112, 3, 4, 0,  3, 5, 48, 4, 2, 15,  4, 3, 127, 4, 4, 1,  4,  5, 16,
                        5, 2, 6,  5, 3, 127, 5, 4, 1,   5, 5, 16, 6, 2, 1,  6, 3, 127, 6, 4, 3,   6, 5, 16, 255 } },
    { 0xC0FF, 0xC0FE, { 0, 2, 0,  0, 3, 0,  1, 2, 4,  1, 3, 64, 1, 4, 0,  1, 5, 48,  2, 2, 10,  2, 3, 0,  2,  4, 1,
                        2, 5, 16, 3, 2, 4,  3, 3, 48, 3, 4, 1,  3, 5, 32, 4, 2, 3,   4, 3, 127, 4, 4, 0,  4,  5, 16,
                        5, 2, 1,  5, 3, 64, 5, 4, 1,  5, 5, 0,  6, 2, 4,  6, 3, 127, 6, 4, 0,   6, 5, 63, 255 } },
    { 0xC0FF, 0xC0FE, { 0, 2, 0,  0, 3, 0,   1, 2, 9,  1, 3, 64, 1, 4, 0,  1, 5, 32,  2, 2, 4,  2, 3, 64, 2,  4, 0,
                        2, 5, 48, 3, 2, 10,  3, 3, 32, 3, 4, 1,  3, 5, 32, 4, 2, 14,  4, 3, 64, 4, 4, 1,  4,  5, 16,
                        5, 2, 0,  5, 3, 127, 5, 4, 1,  5, 5, 16, 6, 2, 1,  6, 3, 127, 6, 4, 3,  6, 5, 16, 255 } },
    { 0xC0FF, 0xC0FE, { 0, 2, 0,  0, 3, 0,  1, 2, 4,   1, 3, 64, 1, 4, 0,   1,  5, 32, 2,  2, 2,
                        2, 3, 64, 2, 4, 1,  2, 5, 16,  3, 2, 12, 3, 3, 112, 3,  4, 1,  3,  5, 48,
                        4, 2, 13, 4, 3, 64, 4, 4, 1,   4, 5, 16, 5, 2, 1,   5,  3, 64, 5,  4, 1,
                        5, 5, 16, 6, 2, 2,  6, 3, 112, 6, 4, 0,  6, 5, 48,  14, 4, 63, 255 } },
    { 0xC0FF, 0xC0FE, { 0, 2, 0,  0, 3, 0,   1, 2, 9,   1, 3, 64, 1, 4, 0,  1, 5, 32,  2, 2, 4,   2, 3, 0,  2,  4, 1,
                        2, 5, 16, 3, 2, 10,  3, 3, 112, 3, 4, 1,  3, 5, 48, 4, 2, 13,  4, 3, 127, 4, 4, 0,  4,  5, 63,
                        5, 2, 0,  5, 3, 127, 5, 4, 1,   5, 5, 16, 6, 2, 1,  6, 3, 127, 6, 4, 3,   6, 5, 16, 255 } },
    { 0xC0FF, 0xC0FE, { 0, 2, 0,  0, 3, 0,   1, 2, 11, 1, 3, 112, 1, 4, 0,  1, 5, 48,  2, 2, 15, 2, 3, 112, 2,  4, 0,
                        2, 5, 63, 3, 2, 11,  3, 3, 48, 3, 4, 1,   3, 5, 16, 4, 2, 14,  4, 3, 48, 4, 4, 1,   4,  5, 16,
                        5, 2, 11, 5, 3, 127, 5, 4, 0,  5, 5, 32,  6, 2, 2,  6, 3, 127, 6, 4, 0,  6, 5, 48,  255 } },
    { 0xC001, 0xC000, { 0, 2, 0, 0, 3, 0, 255 } },
    { 0xC003, 0xC000, { 0, 2, 0, 0, 3, 0, 1, 2, 1, 1, 3, 127, 1, 4, 3, 1, 5, 16, 255 } },
    { 0xC00F, 0xC000, { 0, 2,   0, 0, 3, 0, 1, 2,  16, 1, 3,  0, 1, 4,   2, 1, 5, 16, 2, 2,  12, 2,
                        3, 112, 2, 4, 0, 2, 5, 48, 3,  2, 15, 3, 3, 127, 3, 4, 1, 3,  5, 16, 255 } },
    { 0xC081, 0xC000, { 0, 2, 1, 0, 3, 8, 7, 2, 11, 7, 3, 112, 7, 4, 2, 7, 5, 32, 255 } },
    { 0xC00F, 0xC000, { 0, 2,   3, 0, 3, 8, 1, 2,  1, 1, 3, 127, 1, 4,   3, 1, 5, 16, 2, 2,  0,  2,
                        3, 127, 2, 4, 2, 2, 5, 16, 3, 2, 6, 3,   3, 127, 3, 4, 1, 3,  5, 16, 255 } },
    { 0xC007, 0xC000, { 0, 2, 0, 1, 2, 0, 1, 3, 127, 1, 4, 1, 1, 5, 16, 2, 2, 1, 2, 3, 127, 2, 4, 3, 2, 5, 16, 255 } },
    { 0xC003, 0xC000, { 0, 2, 0, 0, 3, 0, 1, 2, 4, 1, 3, 0, 1, 4, 1, 1, 5, 16, 255 } },
    { 0xC003, 0xC000, { 0, 2, 0, 0, 3, 0, 1, 2, 4, 1, 3, 0, 1, 4, 1, 1, 5, 16, 255 } },
    { 0xC003, 0xC000, { 0, 2, 0, 0, 3, 0, 1, 2, 4, 1, 3, 0, 1, 4, 1, 1, 5, 16, 255 } },
    { 0xC003, 0xC000, { 0, 2, 0, 0, 3, 0, 1, 2, 4, 1, 3, 0, 1, 4, 1, 1, 5, 16, 255 } },
    { 0xC003, 0xC000, { 0, 2, 0, 0, 3, 0, 1, 2, 4, 1, 3, 0, 1, 4, 1, 1, 5, 16, 255 } },
    { 0xC000, 0xC000, { 0, 2, 0, 255 } },
    { 0xC003, 0xC000, { 0, 2, 0, 0, 3, 0, 1, 2, 4, 1, 3, 0, 1, 4, 1, 1, 5, 16, 255 } },
};

#define MM_SEQ_AMBIENCE 0x01
#define MM_AMB_CH_CRITTER_0 1

static void NvMmAudio_SetChannelIO(u8 playerIdx, u8 channel, u8 port, u8 value) { // (seqcmd 8)
    Audio_QueueSeqCmd(0x80000000 | ((u32)playerIdx << 24) | ((u32)port << 16) | ((u32)channel << 8) | value);
}

/** MM's Audio_SetAmbienceChannelIO: channels (first << 4 | last), a port, a value. */
static void NvMmAudio_SetAmbienceChannelIO(u8 range, u8 port, u8 value) {
    u8 first = (range >> 4) ? (range >> 4) : (range & 0xF);
    u8 i;

    for (i = first; i <= (range & 0xF); i++) {
        NvMmAudio_SetChannelIO(SEQ_PLAYER_BGM_MAIN, i, port, value);
    }
}

#define MM_AMB_CH_RAIN 14
#define MM_AMB_CH_LIGHTNING 15

/**
 * MM's Audio_PlayAmbience: MM's ambience sequence with the scene's ambience set up. MM has it on a
 * player of its own (its fifth); it plays only while the scene's music doesn't, so here it's on the
 * main player, as OoT's nature ambience.
 */
static void NvMmAudio_PlayAmbienceOn(u8 playerIdx, u8 ambienceId) {
    const NvMmAmbienceData* d = &sMmAmbienceData[ambienceId];
    s32 i;

    // MM's Audio_StartAmbience: ports 0 (1) and 4/5 (the channels), the sequence, the channels on
    NvMmAudio_PlaySeqIO(playerIdx, MM_SEQ_AMBIENCE, 0, 1, d->initChannelMask >> 8);
    Audio_QueueSeqCmd(0x70000000 | ((u32)playerIdx << 24) | (5 << 16) | (u8)(d->initChannelMask & 0xFF));
    for (i = 0; i < 16; i++) {
        if (!(d->initMuteChannelMask & (1 << i)) && (d->initChannelMask & (1 << i))) {
            NvMmAudio_SetChannelIO(playerIdx, i, 1, 1);
        }
    }
    for (i = 0; (i < (s32)sizeof(d->channelProperties) - 2) && (d->channelProperties[i] != 0xFF); i += 3) {
        NvMmAudio_SetChannelIO(playerIdx, d->channelProperties[i], d->channelProperties[i + 1],
                               d->channelProperties[i + 2]);
    }
    NvMmAudio_SetChannelIO(playerIdx, 13, 7, 0); // (the sound mode: stereo)
}

static void NvMmAudio_PlayAmbience(u8 ambienceId) {
    NvMmAudio_PlayAmbienceOn(SEQ_PLAYER_BGM_MAIN, ambienceId);
}

/**
 * MM's critters by the hour (z_kankyo.c's TIMESEQ_*_CRITTERS): from 17:10 the evening's (critter 0),
 * from 19:00 the night's (1-3), from 5:00 the morning's (4, 5).
 */
static s32 NvMmAudio_CritterPhase(u16 t) {
    if ((t > 0xB71C) && (t < 0xCAAA)) { // 17:10-19:00
        return 0;
    }
    return ((t >= 0xCAAA) || (t < 0x3555)) ? 1 : 2; // (19:00 = 0xCAAA, 5:00 = 0x3555)
}

static void NvMmAudio_SetCritters(s32 phase) {
    switch (phase) {
        case 0:
            NvMmAudio_SetAmbienceChannelIO(MM_AMB_CH_CRITTER_0, 1, 1);
            break;
        case 1:
            NvMmAudio_SetAmbienceChannelIO(MM_AMB_CH_CRITTER_0, 1, 0);
            NvMmAudio_SetAmbienceChannelIO((2 << 4) | 4, 1, 1);
            break;
        default:
            NvMmAudio_SetAmbienceChannelIO((2 << 4) | 4, 1, 0);
            NvMmAudio_SetAmbienceChannelIO((5 << 4) | 6, 1, 1);
            break;
    }
}

#define MM_SEQ_FINAL_HOURS_ID 0x57
static s32 sPlaying = -1; // the MM sequence on the main player (-1 none; -2 to start anew; -3 a script's)

/** MM's sequence player for an MM sequence (MM's Audio_PlaySequenceInCutscene): fanfare, sub or main. */
static u8 NvMmAudio_PlayerFor(s32 mmSeqId) {
    u8 f = ((mmSeqId >= 0) && (mmSeqId < MM_SEQS)) ? sMmSeqFlags[mmSeqId] : 0;

    if (f & (MM_SEQ_FLAG_FANFARE | MM_SEQ_FLAG_FANFARE_KAMARO)) {
        return SEQ_PLAYER_FANFARE;
    }
    return (f & MM_SEQ_FLAG_NO_AMBIENCE) ? SEQ_PLAYER_BGM_SUB : SEQ_PLAYER_BGM_MAIN;
}

/** A script's music (z_nv_mm_cutscene.c): MM's Audio_PlaySequenceInCutscene. */
void NvMmAudio_CsStartSeq(s32 mmSeqId) {
    u8 player = NvMmAudio_PlayerFor(mmSeqId);

    NvMmAudio_PlaySeq(player, mmSeqId, 0, -1);
    if (player == SEQ_PLAYER_BGM_MAIN) {
        sPlaying = -3; // (the scene's music to start again after)
    }
    if (getenv("NV_LOG") != NULL) {
        printf("NVMM script music: %02X on player %d\n", (int)mmSeqId, player);
        fflush(stdout);
    }
}

/** MM's Audio_PlayFanfare, for the ported actors: MM's sequence `mmSeqId` on the fanfare player. */
void NvMmAudio_PlayFanfare(s32 mmSeqId) {
    NvMmAudio_PlaySeq(SEQ_PLAYER_FANFARE, mmSeqId, 0, -1);
}

/** MM's Audio_StopSequenceInCutscene. */
void NvMmAudio_CsStopSeq(s32 mmSeqId) {
    Audio_QueueSeqCmd(0x100000FF | ((u8)NvMmAudio_PlayerFor(mmSeqId) << 24));
}

/** MM's CutsceneCmd_FadeOutSequence: the fanfare player or the main one. */
void NvMmAudio_CsFadeOutSeq(s32 fanfare, u8 frames) {
    Audio_QueueSeqCmd(0x100000FF | ((u8)(fanfare ? SEQ_PLAYER_FANFARE : SEQ_PLAYER_BGM_MAIN) << 24) | (frames << 16));
}

/* ---------------------------------------------------------------------------------------------- */
/* MM's music at a place (MM's Audio_PlaySequenceAtPos, Audio_UpdateSequenceAtPos, StartSubBgmAtPos) */

static Vec3f sAtPosPos;
static f32 sAtPosMaxDist;
static s32 sAtPosSeq = -1; // the MM sequence asked for (-1 none)
static s32 sAtPosTimer;    // frames it's still wanted (the actor asks each frame)
static s32 sAtPosPlaying = -1;

/**
 * An actor's music where it is (each frame it's wanted; `projectedPos` its projectedPos): on the sub
 * player, louder the nearer (out to `maxDist`), the main music ducking under it; stopped once it's
 * no longer asked for. Not over Final Hours (MM).
 */
void NvMmAudio_PlaySeqAtPos(u8 playerIdx, Vec3f* projectedPos, s32 mmSeqId, f32 maxDist) {
    if ((projectedPos == NULL) || (sPlaying == MM_SEQ_FINAL_HOURS_ID)) {
        return;
    }
    sAtPosPos = *projectedPos;
    sAtPosMaxDist = maxDist;
    sAtPosSeq = mmSeqId;
    sAtPosTimer = 2;
}

static void NvMmAudio_StopAtPos(void) {
    Audio_QueueSeqCmd(0x100000FF | (SEQ_PLAYER_BGM_SUB << 24) | (20 << 16));
    Audio_SetVolScale(SEQ_PLAYER_BGM_MAIN, 3, 0x7F, 10);
    sAtPosPlaying = -1;
}

static void NvMmAudio_UpdateAtPos(void) {
    f32 dist;
    f32 minDist = 200.0f;
    f32 rel;

    if (sAtPosTimer > 0) {
        sAtPosTimer--;
    }
    if ((sAtPosTimer == 0) || (sAtPosSeq < 0)) {
        if (sAtPosPlaying >= 0) {
            NvMmAudio_StopAtPos();
        }
        return;
    }
    // MM's SEQ_SCREEN_WEIGHTED_DIST
    dist = sqrtf(SQ(sAtPosPos.z) + (SQ(sAtPosPos.x) / 4.0f) + (SQ(sAtPosPos.y) / 6.0f));
    if (dist > sAtPosMaxDist) {
        if (sAtPosPlaying >= 0) {
            NvMmAudio_StopAtPos();
        }
        return;
    }
    if (sAtPosPlaying != sAtPosSeq) {
        NvMmAudio_PlaySeq(SEQ_PLAYER_BGM_SUB, sAtPosSeq, 1, -1);
        sAtPosPlaying = sAtPosSeq;
        if (getenv("NV_LOG") != NULL) {
            printf("NVMM music: sequence 0x%X where an actor is\n", sAtPosSeq);
            fflush(stdout);
        }
    }
    rel = (dist < minDist) ? 0.0f : ((dist - minDist) / (sAtPosMaxDist - minDist)); // 0 near, 1 at the edge
    Audio_SetVolScale(SEQ_PLAYER_BGM_SUB, 0, (u8)((1.0f - rel) * 127.0f), 10);
    Audio_SetVolScale(SEQ_PLAYER_BGM_MAIN, 3, (u8)(rel * 127.0f), 10); // (the main music under it)
}

/* ---------------------------------------------------------------------------------------------- */
/* MM's music in Termina (MM's Environment_PlaySceneSequence, Environment_UpdateTimeBasedSequence)  */

#define MM_SEQ_CLOCK_TOWN_MAIN 0x1D
#define MM_SEQ_FINAL_HOURS 0x57 // (MM_SEQ_FINAL_HOURS_ID, above)
#define MM_SEQ_NO_MUSIC 0x7F
#define MM_AMBIENCE_ALWAYS_MUSIC 0x13

static s32 sSceneSeq = -1; // the scene's MM sequence (-1 none)
static s32 sSceneAmb;      // its ambience id (0x13: its music at all hours)
// sPlaying: the MM sequence we have on the main player (-1 none; -2 to start anew; -3 a script's;
// 0x100 | id the ambience)
static s32 sPlayingDay;
static s32 sCritterPhase = -1; // the critters set (NvMmAudio_CritterPhase; -1 to set)
static s32 sEveningQuiet;      // the day's music has faded for the evening: the ambience from 18:00
static PlayState* sMusicPlay;
static s16 sMusicScene = -1;
static u32 sStormRooms;     // the scene's rooms the storm reaches (a bit each: mm_scene.py's storm_rooms)
static s32 sStormWanted;    // the storm's sounds asked for (z_nv_mm_weather.c)
static s32 sStormHost = -1; // the player they're on (-1 none): main with the ambience, else the sub

u32 NvMmAudio_StormRooms(void) {
    return sStormRooms;
}

/** The storm's rain and thunder (MM's Environment_Play/StopStormNatureAmbience). */
void NvMmAudio_SetStorm(s32 on) {
    sStormWanted = on;
}

/** A lightning strike's thunder (MM: Environment_UpdateLightningStrike's lightning channel, port 0). */
void NvMmAudio_Thunder(void) {
    if (sStormHost >= 0) {
        NvMmAudio_SetChannelIO(sStormHost, MM_AMB_CH_LIGHTNING, 0, 0);
    }
}

static void NvMmAudio_StormOff(void) {
    if (sStormHost == SEQ_PLAYER_BGM_SUB) {
        Audio_QueueSeqCmd(0x100000FF | (SEQ_PLAYER_BGM_SUB << 24) | (20 << 16));
    } else if (sStormHost >= 0) {
        NvMmAudio_SetChannelIO(sStormHost, MM_AMB_CH_RAIN, 1, 0);
        NvMmAudio_SetChannelIO(sStormHost, MM_AMB_CH_LIGHTNING, 1, 0);
    }
    sStormHost = -1;
}

/**
 * The storm's sounds: MM has the ambience on a player of its own, beside the music. Here, on the main
 * player when that's the ambience already, else MM's ambience started on the sub player (the scene's,
 * or 0x07 where it has music at all hours or Final Hours plays), and its rain and lightning on.
 */
static void NvMmAudio_UpdateStorm(void) {
    s32 host;

    if (sPlaying == -2) {
        return; // (the scene's music about to start)
    }
    host = (sPlaying >= 0x100) ? SEQ_PLAYER_BGM_MAIN : SEQ_PLAYER_BGM_SUB;
    if (!sStormWanted) {
        if (sStormHost >= 0) {
            NvMmAudio_StormOff();
        }
        return;
    }
    if (host == sStormHost) {
        return;
    }
    if (sStormHost >= 0) {
        NvMmAudio_StormOff();
    }
    if (host == SEQ_PLAYER_BGM_SUB) {
        u8 amb =
            ((sSceneAmb >= ARRAY_COUNT(sMmAmbienceData)) || (sPlaying == MM_SEQ_FINAL_HOURS_ID)) ? 0x07 : sSceneAmb;

        sAtPosPlaying = -1;
        Audio_SetVolScale(SEQ_PLAYER_BGM_SUB, 0, 0x7F, 1);
        NvMmAudio_PlayAmbienceOn(SEQ_PLAYER_BGM_SUB, amb);
    }
    NvMmAudio_SetChannelIO(host, MM_AMB_CH_RAIN, 1, 1);
    NvMmAudio_SetChannelIO(host, MM_AMB_CH_LIGHTNING, 1, 1);
    sStormHost = host;
    if (getenv("NV_LOG") != NULL) {
        printf("NVMM storm sounds on player %d\n", (int)host);
        fflush(stdout);
    }
}

static void NvMmMusic_Load(PlayState* play) {
    s32 NvMmLayer_ResolvePath(char* out, size_t size, const char* prefix, const char* suffix, const char* marker);
    const char* file;
    char prefix[200];
    char path[256];
    const u8* data;

    sSceneSeq = -1;
    sSceneAmb = 0;
    if ((play->loadedScene == NULL) || ((file = play->loadedScene->sceneFile.fileName) == NULL)) {
        return;
    }
    snprintf(prefix, sizeof(prefix), "scenes/shared/%s/%s", file, file);
    NvMmLayer_ResolvePath(path, sizeof(path), prefix, "sound", "spawns");
    if (!ResourceMgr_FileExists(path) || ((data = (const u8*)ResourceGetDataByName(path)) == NULL) ||
        (memcmp(data, "MSND", 4) != 0)) {
        return;
    }
    sSceneAmb = data[5];
    sSceneSeq = ((data[6] == 0) || (data[6] == MM_SEQ_NO_MUSIC)) ? -1 : data[6]; // (0: a shop's, its keeper's)
    sStormRooms = 0;
    if (ResourceGetSizeByName(path) >= 12) {
        memcpy(&sStormRooms, data + 8, 4);
    }
}

/** Dev (NV_LOG_AMB): a player's sequence, channels, notes and ports. */
static void NvMmAudio_LogPlayer(s32 pl) {
    SequencePlayer* sp = &gAudioContext.seqPlayers[pl];
    s32 i;
    s32 on = 0;
    s32 notes = 0;

    for (i = 0; i < 16; i++) {
        on |= (sp->channels[i]->enabled ? 1 : 0) << i;
    }
    for (i = 0; i < gAudioContext.numNotes; i++) {
        SequenceLayer* l = gAudioContext.notes[i].playbackState.parentLayer;

        if ((l != NULL) && (l != NO_LAYER) && (l->channel != NULL) && (l->channel->seqPlayer == sp) && l->enabled) {
            notes++;
        }
    }
    printf("NVMM player %d: seq %d enabled %d channels %04X notes %d io %d %d %d\n", (int)pl, sp->seqId, sp->enabled, on,
           notes, sp->soundScriptIO[0], sp->soundScriptIO[4], sp->soundScriptIO[5]);
    fflush(stdout);
}

/**
 * Each frame in Termina (z_nv_mm.c): MM's music for the place and the hour. The final hours (the
 * third day from midnight) Final Hours; else the scene's sequence by day (6:00 to 17:10), or at all
 * hours for scenes whose ambience is 0x13 (indoors), its port 4 the day (Clock Town's sequence
 * plays that day's theme); otherwise the scene's ambience (MM's Environment_PlaySceneSequence and
 * Environment_UpdateTimeBasedSequence): after the day's music fades at 17:10, from 18:00, its critters
 * by the hour. Ambience 0x13 none. Left alone while a script runs.
 */
void NvMmMusic_Update(PlayState* play) {
    s32 NvMmClock_Day(void);
    u16 NvMmClock_Time(void);
    u8 NvMmCutscene_IsPlaying(PlayState * play);
    s32 NvMmLayer_Get(void);
    s32 day = NvMmClock_Day();
    u16 t = NvMmClock_Time();
    s32 want = -1;
    s32 dayMinusOne = ((day - 1) >= 0 && (day - 1) < 3) ? (day - 1) : 0;

    if (!sRegistered || (getenv("NV_MM_NOMUSIC") != NULL)) {
        return;
    }
    NvMmAudio_UpdateAtPos();
    NvMmAudio_UpdateStorm();
    if ((sMusicPlay != play) || (sMusicScene != play->sceneNum)) {
        sAtPosSeq = -1;
        sAtPosPlaying = -1;
        sMusicPlay = play;
        sMusicScene = play->sceneNum;
        sStormRooms = 0;
        NvMmMusic_Load(play);
        if (sStormHost >= 0) {
            NvMmAudio_StormOff();
        }
        sPlaying = -2; // (to start anew: the scene change stopped the main player)
        sEveningQuiet = false;
    }
    if ((getenv("NV_LOG_AMB") != NULL) && ((play->gameplayFrames % 60) == 0)) { // dev: main and sub players
        NvMmAudio_LogPlayer(SEQ_PLAYER_BGM_MAIN);
        NvMmAudio_LogPlayer(SEQ_PLAYER_BGM_SUB);
    }
    if (NvMmCutscene_IsPlaying(play) || (play->transitionTrigger != TRANS_TRIGGER_OFF) ||
        (play->transitionMode != TRANS_MODE_OFF)) {
        return;
    }
    if ((day == 3) && (t < 0x4000) && (NvMmLayer_Get() == 0)) { // MM: CURRENT_TIME < 6:00 on day 3
        want = MM_SEQ_FINAL_HOURS;
        dayMinusOne = 2;
    } else if (sSceneSeq >= 0) {
        // MM's day window: 6:00 (0x4000) to 17:10 (CLOCK_TIME(17, 10) = 0xB71C)
        if ((sSceneAmb == MM_AMBIENCE_ALWAYS_MUSIC) || ((t >= 0x4000) && (t <= 0xB71C))) {
            want = sSceneSeq;
        } else if ((sPlaying >= 0) && (sPlaying < 0x100) && (t < 0xC000)) {
            want = -1; // (the day's music fading: the night's ambience from 18:00, MM's TIMESEQ_NIGHT_BEGIN_SFX)
            sEveningQuiet = true;
        } else if (!sEveningQuiet || (t >= 0xC000) || (t < 0x4000)) {
            want = 0x100 | sSceneAmb;
        }
    } else {
        want = 0x100 | sSceneAmb; // (no music: the ambience at all hours)
    }
    if ((want >= 0x100) && ((want & 0xFF) >= ARRAY_COUNT(sMmAmbienceData))) {
        want = -1; // (0x13 or none: quiet)
    }
    if ((want >= 0) && (want != sPlaying)) {
        sEveningQuiet = false;
    }
    if ((want >= 0x100) && (want == sPlaying)) {
        s32 phase = NvMmAudio_CritterPhase(t);

        if (phase != sCritterPhase) {
            NvMmAudio_SetCritters(phase);
            sCritterPhase = phase;
        }
        return;
    }
    if ((want == sPlaying) && ((want < 0) || (dayMinusOne == sPlayingDay))) {
        return;
    }
    if ((want >= 0) && (want == sSceneSeq) && (t >= 0x4000) && (t < 0x4038) && (sPlaying != want)) {
        // the day just begun (6:00-6:05): MM's Audio_PlayMorningSceneSequence, port 0 = 1 (Clock Town's
        // sequence opens with the morning theme)
        NvMmAudio_PlaySeqIO(SEQ_PLAYER_BGM_MAIN, want, 0, 1, dayMinusOne);
    } else if (want >= 0x100) {
        NvMmAudio_PlayAmbience(want & 0xFF);
        sCritterPhase = -1; // (set next frame, as MM's state machine)
        if (sStormHost >= 0) {
            NvMmAudio_StormOff(); // (on again on the new one, below)
        }
    } else if (want < 0) {
        if (sPlaying >= 0) {
            Audio_QueueSeqCmd(0x100000FF | (SEQ_PLAYER_BGM_MAIN << 24) | (240 << 16)); // (fade out, as MM at 17:10)
        }
    } else {
        NvMmAudio_PlaySeq(SEQ_PLAYER_BGM_MAIN, want, 0, dayMinusOne);
    }
    if (getenv("NV_LOG") != NULL) {
        printf("NVMM music: %s%02X (day %d, audio frame %u)\n", (want >= 0x100) ? "ambience " : "",
               (want >= 0) ? (want & 0xFF) : 0xFF, (int)dayMinusOne + 1, (unsigned)gAudioContext.totalTaskCnt);
        fflush(stdout);
    }
    sPlaying = want;
    sPlayingDay = dayMinusOne;
}

/**
 * The effects entry points (code_800F7260.c): the id to play. In Termina, OoT's turned into MM's by
 * name (0: MM hasn't got it), MM's own (0x8000 | id) as they are; elsewhere OoT's as they are, MM's
 * none.
 */
static u16 NvMmAudio_SfxIdImpl(u16 sfxId);

u16 NvMmAudio_SfxId(u16 sfxId) {
    u16 out = NvMmAudio_SfxIdImpl(sfxId);
    static u16 sSeen[256];
    static s32 sSeenCount;
    static s32 sLog = -1;
    s32 i;

    if (sLog < 0) {
        sLog = (getenv("NV_LOG_SFX") != NULL);
    }
    if (sLog && sActive) { // dev: each sound asked for in Termina once, and what it became
        for (i = 0; (i < sSeenCount) && (sSeen[i] != sfxId); i++) {}
        if ((i == sSeenCount) && (sSeenCount < 256)) {
            sSeen[sSeenCount++] = sfxId;
            printf("NVMM sfx %04X -> %04X\n", sfxId, out);
            fflush(stdout);
        }
    }
    return out;
}

static u16 NvMmAudio_SfxIdImpl(u16 sfxId) {
    if (sfxId & 0x8000) { // MM's own
        return sActive ? (sfxId & 0x7FFF) : 0;
    }
    if (!sActive) {
        return sfxId;
    }
    {
        u16 mm = sSfxMap[SFX_BANK_SHIFT(sfxId) & 7][sfxId & 0x1FF];

        return mm ? (mm | (sfxId & 0x400)) : 0;
    }
}

/**
 * The effects script's port 5 in Termina, MM's way (MM's AudioSfx_ChooseActiveSfx): 0 OoT's way
 * (not in Termina), 1 write *io5, 2 write nothing (MM writes none for that bank).
 */
s32 NvMmAudio_SfxIo5(u8 bankId, u16 sfxId, u16 sfxParams, u8 freshness, s8* io5) {
    static const u8 sIsLarge[7] = { true, false, true, true, false, false, true };
    static const u8 sWrite[7] = { true, true, true, true, true, false, true };
    u8 v;

    if (!sActive) {
        return 0;
    }
    v = sIsLarge[bankId] ? (u8)(((sfxId & 0x300) >> 7) + ((sfxId & 0xFF) >> 7)) : 0;
    if ((sfxParams & (1 << 8)) && (freshness == 0x80)) { // MM's SFX_FLAG_8
        v += 0x80;
    }
    *io5 = (s8)v;
    return sWrite[bankId] ? 1 : 2;
}

/**
 * As each scene starts (z_nv_mm_layer.c): Termina's effects are MM's, elsewhere OoT's. On a change,
 * the effects stopped, the parameters swapped and the effects player started anew on the set's
 * sequence 0.
 */
void NvMmAudio_SceneStart(PlayState* play) {
    // (called before the scene spawns: the scene the entrance leads to)
    s32 want = sRegistered && NvMm_IsScene(gEntranceTable[gSaveContext.entranceIndex + gSaveContext.sceneLayer].scene);
    s32 i;

    if (want == sActive) {
        return;
    }
    Audio_ResetSounds();
    sActive = want;
    for (i = 0; i < 7; i++) {
        gSoundParams[i] = want ? gNvMmSoundParams[i] : sOoTParams[i];
    }
    Audio_StartSequence(SEQ_PLAYER_SFX, 0, 0x70, 1);
    if (getenv("NV_LOG") != NULL) {
        printf("NVMM audio: %s's effects\n", want ? "MM" : "OoT");
        fflush(stdout);
    }
}

/* ---------------------------------------------------------------------------------------------- */
/* MM's script commands (zeldaret/mm, seqplayer.c), for MM's sequences                              */

static s32 NvMmAudio_ChannelIndex(SequencePlayer* seqPlayer, SequenceChannel* channel) {
    s32 i;

    for (i = 0; i < 16; i++) {
        if (seqPlayer->channels[i] == channel) {
            return i;
        }
    }
    return 0;
}

/** A channel command (audio_seqplayer.c): MM's 0xA0-0xAF, 0xBD and 0xBE for MM's sequences. */
s32 NvMmAudio_ChannelCmd(SequencePlayer* seqPlayer, SequenceChannel* channel, SeqScriptState* st, u8 cmd) {
    if (!NvMmAudio_IsMmSeq(seqPlayer->seqId) || (cmd < 0xA0) || ((cmd >= 0xB0) && (cmd != 0xBD) && (cmd != 0xBE))) {
        return false;
    }
    switch (cmd) {
        case 0xA0: // read/write the channel's state block: not given (MM: left as it is)
        case 0xA2:
            AudioSeq_ScriptReadS16(st);
            break;
        case 0xA1:
        case 0xA3:
            break;
        case 0xA4: // surround effect: none here
            AudioSeq_ScriptReadU8(st);
            break;
        case 0xA5:
            st->value += NvMmAudio_ChannelIndex(seqPlayer, channel);
            break;
        case 0xA6: {
            u8 add = AudioSeq_ScriptReadU8(st);
            u16 off = (u16)AudioSeq_ScriptReadS16(st);

            seqPlayer->seqData[off + NvMmAudio_ChannelIndex(seqPlayer, channel)] = (u8)st->value + add;
            break;
        }
        case 0xA7: {
            u8 arg = AudioSeq_ScriptReadU8(st);
            u8 sign = st->value & 0x80;
            u8 v = (arg & 0x80) ? ((u8)st->value >> (arg & 0xF)) : ((u8)st->value << (arg & 0xF));

            if (arg & 0x40) {
                v &= (u8)~0x80;
                v |= sign;
            }
            st->value = v;
            break;
        }
        case 0xA8: { // random range large (OoT's 0xBD)
            u16 range = (u16)AudioSeq_ScriptReadS16(st);
            u16 add = (u16)AudioSeq_ScriptReadS16(st);
            u32 r = Audio_NextRandom();
            u16 v = (range == 0) ? (r & 0xFFFF) : (r % range);

            v += add;
            channel->unk_22 = ((((v / 0x100) + 0x80) & 0xFF) << 8) | (v % 0x100);
            break;
        }
        case 0xBD: // the sample's start position: not here
            AudioSeq_ScriptReadS16(st);
            break;
        case 0xBE: // a game callback (MM's AudioSfx_SetFreqAndStereoBits...): OoT's code sets those itself
            AudioSeq_ScriptReadU8(st);
            break;
        default: // 0xA9-0xAF: none
            break;
    }
    return true;
}

/**
 * A sequence command (audio_seqplayer.c), for MM's sequences: MM's 0xC2 (a jump by table) and 0xC3
 * (channels muted), and 0xC4 (start a sequence: MM's id, to where MM's sequence is; Clock Town's
 * sequence starts the day's theme so). 2: the player was given another sequence (stop here).
 */
s32 NvMmAudio_SeqCmd(SequencePlayer* seqPlayer, SeqScriptState* st, u8 cmd) {
    s16 off;

    if (!NvMmAudio_IsMmSeq(seqPlayer->seqId) || (cmd < 0xC2) || (cmd > 0xC4)) {
        return false;
    }
    if (cmd == 0xC4) {
        u8 player = AudioSeq_ScriptReadU8(st);
        u8 mm = AudioSeq_ScriptReadU8(st);
        s32 seq = NvMmAudio_Seq(mm);

        if (player == 0xFF) {
            player = seqPlayer->playerIdx;
        }
        if (getenv("NV_LOG") != NULL) {
            printf("NVMM sequence %d starts MM's %02X (%d) on player %d (audio frame %u)\n", seqPlayer->seqId, mm,
                   (int)seq, player, (unsigned)gAudioContext.totalTaskCnt);
            fflush(stdout);
        }
        if (seq >= 0) {
            AudioLoad_SyncInitSeqPlayer(player, seq, 0);
        }
        return (player == (u8)seqPlayer->playerIdx) ? 2 : 1;
    }
    off = AudioSeq_ScriptReadS16(st);
    if (st->value != -1) {
        u8* d = seqPlayer->seqData + (u32)(off + st->value * 2);
        u16 t = (d[0] << 8) | d[1];

        if (cmd == 0xC2) {
            st->pc = &seqPlayer->seqData[t];
        } else { // (OoT's channels have no mute flag of their own: their mute behaviour stands)
        }
    }
    return true;
}

/** A layer command (audio_seqplayer.c): MM's 0xF0 and 0xF1 (surround effects: none here). */
s32 NvMmAudio_LayerCmd(SequencePlayer* seqPlayer, SeqScriptState* st, u8 cmd) {
    if (!NvMmAudio_IsMmSeq(seqPlayer->seqId) || ((cmd != 0xF0) && (cmd != 0xF1))) {
        return false;
    }
    if (cmd == 0xF0) {
        AudioSeq_ScriptReadS16(st);
    } else {
        AudioSeq_ScriptReadU8(st);
    }
    return true;
}
