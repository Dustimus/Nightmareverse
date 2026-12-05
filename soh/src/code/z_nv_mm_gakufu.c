/*
 * Nightmareverse: MM's song wall (En_Gakufu, MM id 0x1D6), ported closely (mm/README.md "The field's
 * hidden things"). Termina Field's wall shows eight notes drawn up when it's loaded (MM's
 * AudioOcarina_TerminaWallGenerateNotes: every other time eight random ones, else one of OoT's songs, never
 * holding a song Link could play); played on the ocarina within 600 units, it chimes and drops three
 * rupees by the hour on the ledge below, and the notes are gone until it's loaded again. The Milk Bar's
 * (type 1) shows its notes while a timer set by the show runs.
 * The notes are heard by the shared song listener (z_nv_songs.c, registered in z_nv_mm_songs.c): one
 * of OoT's songs that Link knows is never put up, so playing the wall never sets one off (MM's check
 * against the songs Link has).
 */
#include "global.h"
#include <stdio.h>
#include <stdlib.h>
#include "z_nv_songs.h"
#include "textures/parameter_static/parameter_static.h"
#include "z_nv_mm_csmgr.h"

#define GAKUFU_GET_TYPE(thisx) ((thisx)->params & 0xF)
enum { GAKUFU_TERMINA_FIELD, GAKUFU_MILK_BAR };

u16 NvMmClock_Time(void);

struct NvMmGakufu;
typedef void (*NvMmGakufuActionFunc)(struct NvMmGakufu*, PlayState*);

typedef struct NvMmGakufu {
    Actor actor;
    u8 buttonIndex[8];
    NvMmGakufuActionFunc actionFunc;
    s16 csId; // (MM's actor->csId)
} NvMmGakufu;

const size_t gNvMmGakufuSize = sizeof(NvMmGakufu);

void NvMmGakufu_Draw(Actor* thisx, PlayState* play);
static void NvMmGakufu_WaitForTimer(NvMmGakufu* this, PlayState* play);
static void NvMmGakufu_WaitForSong(NvMmGakufu* this, PlayState* play);

// MM's EVENTINF_31 (Link near the field's wall) and EVENTINF_32 (its notes played)
static s32 sNear;
static s32 sPlayed;
static s32 sClosing; // the ocarina being put away after (as MM's correct song does)

// the wall's song, heard by z_nv_songs.c
static u8 sWallNotes[8];
static s32 sWallCount;
static u8 sOcarinaWallCounter; // (MM's: random notes and OoT's songs by turns)

static s32 NvMmGakufu_Ready(PlayState* play) {
    return sNear && !sPlayed;
}

static void NvMmGakufu_Heard(PlayState* play) {
    sPlayed = true;
    if (getenv("NV_LOG") != NULL) {
        printf("NVSONG the song wall's notes\n");
        fflush(stdout);
    }
}

static NvSongDef sWallSong = {
    "the song wall's notes", sWallNotes, 8 /* (to be registered: drawn up when it loads) */, -1, NvMmGakufu_Ready, NvMmGakufu_Heard, NULL, NULL,
};

const NvSongDef* NvMmGakufu_Song(void) {
    return &sWallSong;
}

/** Whether `notes` holds one of the songs Link could play now (MM's AudioOcarina_TerminaWallValidateNotes,
 * against the songs he has: OoT's he's learned, and the Inverted Song of Time). */
static s32 NvMmGakufu_HoldsASong(const u8* notes, s32 count) {
    static const u8 sQuest[12] = { QUEST_SONG_MINUET, QUEST_SONG_BOLERO,  QUEST_SONG_SERENADE, QUEST_SONG_REQUIEM,
                                   QUEST_SONG_NOCTURNE, QUEST_SONG_PRELUDE, QUEST_SONG_SARIA,    QUEST_SONG_EPONA,
                                   QUEST_SONG_LULLABY,  QUEST_SONG_SUN,     QUEST_SONG_TIME,     QUEST_SONG_STORMS };
    static const u8 sInverted[6] = { OCARINA_BTN_C_DOWN, OCARINA_BTN_A, OCARINA_BTN_C_RIGHT,
                                     OCARINA_BTN_C_DOWN, OCARINA_BTN_A, OCARINA_BTN_C_RIGHT };
    s32 song;
    s32 j;
    s32 k;

    for (song = 0; song <= 12; song++) {
        const u8* buttons;
        s32 n;

        if (song < 12) {
            if (!CHECK_QUEST_ITEM(sQuest[song])) {
                continue;
            }
            buttons = gOcarinaSongButtons[song].buttonsIndex;
            n = gOcarinaSongButtons[song].numButtons;
        } else {
            buttons = sInverted;
            n = ARRAY_COUNT(sInverted);
        }
        for (j = 0; j < (9 - n); j++) {
            for (k = 0; (k < n) && ((k + j) < count) && (buttons[k] == notes[k + j]); k++) {
            }
            if (k == n) {
                return true;
            }
        }
    }
    return false;
}

/** MM's AudioOcarina_TerminaWallGenerateNotes, as buttons. */
static void NvMmGakufu_GenerateNotes(void) {
    // MM's sOoTOcarinaSongNotes: Minuet, Bolero, Serenade, Requiem, Nocturne, Prelude, Saria's Song,
    // Zelda's Lullaby, the Sun's Song (OoT's table's order)
    static const u8 sOoTSongs[9] = { OCARINA_SONG_MINUET,   OCARINA_SONG_BOLERO,  OCARINA_SONG_SERENADE,
                                     OCARINA_SONG_REQUIEM,  OCARINA_SONG_NOCTURNE, OCARINA_SONG_PRELUDE,
                                     OCARINA_SONG_SARIAS,   OCARINA_SONG_LULLABY,  OCARINA_SONG_SUNS };
    s32 i;

    do {
        if (sOcarinaWallCounter++ % 2) {
            for (i = 0; i < 8; i++) {
                sWallNotes[i] = Rand_Next() % 5; // (MM's sButtonToPitchMap: the five buttons)
            }
            sWallCount = 8;
        } else {
            s32 song = sOoTSongs[Rand_Next() % ARRAY_COUNT(sOoTSongs)];

            sWallCount = gOcarinaSongButtons[song].numButtons;
            for (i = 0; i < sWallCount; i++) {
                sWallNotes[i] = gOcarinaSongButtons[song].buttonsIndex[i];
            }
        }
    } while (NvMmGakufu_HoldsASong(sWallNotes, sWallCount));
    sWallSong.count = sWallCount;
}

/** MM's EnGakufu_ProcessNotes. */
static void NvMmGakufu_ProcessNotes(NvMmGakufu* this) {
    s32 i;

    NvMmGakufu_GenerateNotes();
    for (i = 0; i < sWallCount; i++) {
        this->buttonIndex[i] = sWallNotes[i];
    }
    for (; i < ARRAY_COUNT(this->buttonIndex); i++) {
        this->buttonIndex[i] = OCARINA_BTN_INVALID;
    }
    if (getenv("NV_LOG") != NULL) {
        printf("NVMM song wall:");
        for (i = 0; i < sWallCount; i++) {
            printf(" %d", sWallNotes[i]);
        }
        printf("\n");
        fflush(stdout);
    }
}

static s32 NvMmGakufu_IsPlayerInRange(NvMmGakufu* this, PlayState* play) {
    return this->actor.xzDistToPlayer < 600.0f;
}

void NvMmGakufu_Init(Actor* thisx, PlayState* play) {
    NvMmGakufu* this = (NvMmGakufu*)thisx;

    this->csId = NvMmCs_SpawningCsId();
    NvMmGakufu_ProcessNotes(this);
    Actor_SetScale(&this->actor, 1.0f);

    if (GAKUFU_GET_TYPE(&this->actor) == GAKUFU_MILK_BAR) {
        this->actor.draw = NULL;
        this->actionFunc = NvMmGakufu_WaitForTimer;
        return;
    }

    // (MM clears ACTOR_FLAG_UPDATE_DURING_OCARINA here, its ocarina closing itself on the notes: OoT's free
    // play goes on, so the wall stays awake to put it away)
    sNear = NvMmGakufu_IsPlayerInRange(this, play);
    this->actionFunc = NvMmGakufu_WaitForSong;
    sPlayed = false;
    sClosing = false;
}

void NvMmGakufu_Destroy(Actor* thisx, PlayState* play) {
    NvMmGakufu* this = (NvMmGakufu*)thisx;

    if (GAKUFU_GET_TYPE(&this->actor) != GAKUFU_MILK_BAR) {
        sNear = false;
    }
}

/** MM's EnGakufu_DisplayOnTimer (the Milk Bar's: home.rot.x a timer). */
static void NvMmGakufu_DisplayOnTimer(NvMmGakufu* this, PlayState* play) {
    if (this->actor.home.rot.x > 0) {
        this->actor.draw = NvMmGakufu_Draw;
        this->actor.home.rot.x--;
    } else {
        this->actor.draw = NULL;
        this->actor.home.rot.x = 0;
        this->actionFunc = NvMmGakufu_WaitForTimer;
    }
}

static void NvMmGakufu_WaitForTimer(NvMmGakufu* this, PlayState* play) {
    if (this->actor.home.rot.x > 0) {
        NvMmGakufu_ProcessNotes(this);
        this->actionFunc = NvMmGakufu_DisplayOnTimer;
    }
}

static void NvMmGakufu_DoNothing(NvMmGakufu* this, PlayState* play) {
}

/** MM's EnGakufu_GiveReward: three drops by the hour. */
static void NvMmGakufu_GiveReward(NvMmGakufu* this, PlayState* play) {
    static Vec3f sRewardDropsSpawnTerminaFieldPos = { -710.0f, -123.0f, -3528.0f };
    static u8 sRewardDropsIndex[24] = { 3, 12, 6, 12, 9, 12, 0, 12, 3, 12, 6, 12,
                                        3, 12, 6, 12, 3, 12, 6, 12, 9, 12, 6, 12 };
    static u8 sRewardDrops[15] = {
        ITEM00_RUPEE_RED,  ITEM00_RUPEE_RED,   ITEM00_RUPEE_RED,   ITEM00_RUPEE_RED,   ITEM00_RUPEE_GREEN,
        ITEM00_RUPEE_GREEN, ITEM00_RUPEE_BLUE, ITEM00_RUPEE_BLUE,  ITEM00_RUPEE_BLUE,  ITEM00_RUPEE_RED,
        ITEM00_RUPEE_BLUE, ITEM00_RUPEE_BLUE,  ITEM00_RUPEE_GREEN, ITEM00_RUPEE_GREEN, ITEM00_RUPEE_GREEN,
    };
    s32 hour = (NvMmClock_Time() * 24) / 0x10000; // (MM's TIME_TO_HOURS_F(CURRENT_TIME))
    s32 i;

    Sfx_PlaySfxCentered(NA_SE_SY_CORRECT_CHIME);
    for (i = 0; i < 3; i++) {
        Item_DropCollectible(play, &sRewardDropsSpawnTerminaFieldPos, sRewardDrops[i + sRewardDropsIndex[hour % 24]]);
    }
    if (getenv("NV_LOG") != NULL) {
        printf("NVMM song wall: played (hour %d: drops %d)\n", hour, sRewardDropsIndex[hour % 24]);
        fflush(stdout);
    }
    this->actionFunc = NvMmGakufu_DoNothing;
}

static void NvMmGakufu_PlayRewardCutscene(NvMmGakufu* this, PlayState* play) {
    if (this->csId == -1) { // (CS_ID_NONE)
        NvMmGakufu_GiveReward(this, play);
    } else if (NvMmCsMgr_IsNext(this->csId)) {
        NvMmCsMgr_StartWithPlayerCs(this->csId, &this->actor);
        NvMmGakufu_GiveReward(this, play);
    } else {
        NvMmCsMgr_Queue(this->csId);
    }
}

/** The ocarina put away once the wall's notes are played (MM's correct song closes it: OoT's free play
 * goes on, so as B does, z_nv_mm_songs.c's way). True while it's closing. */
static s32 NvMmGakufu_CloseOcarina(PlayState* play) {
    if (play->msgCtx.msgMode != MSGMODE_NONE) {
        if (!sClosing) {
            sClosing = true;
            AudioOcarina_SetInstrument(OCARINA_INSTRUMENT_OFF);
            play->msgCtx.ocarinaMode = OCARINA_MODE_04;
            Message_CloseTextbox(play);
        }
        return true;
    }
    sClosing = false;
    return false;
}

/** MM's EnGakufu_WaitForSong. */
static void NvMmGakufu_WaitForSong(NvMmGakufu* this, PlayState* play) {
    if (sNear) {
        if (sPlayed) {
            if (NvMmGakufu_CloseOcarina(play)) {
                return;
            }
            sNear = false;
            sPlayed = false;
            this->actionFunc = NvMmGakufu_PlayRewardCutscene;
            NvMmGakufu_PlayRewardCutscene(this, play);
            this->actor.draw = NULL;
        } else if (!NvMmGakufu_IsPlayerInRange(this, play)) {
            sNear = false;
        }
    } else if (NvMmGakufu_IsPlayerInRange(this, play)) {
        sNear = true;
    }
}

void NvMmGakufu_Update(Actor* thisx, PlayState* play) {
    NvMmGakufu* this = (NvMmGakufu*)thisx;

    this->actionFunc(this, play);
}

// MM's gGakufuButtonIndexVtx and gGakufuButtonIndexDL (the overlay's own: a 40-unit quad)
static Vtx sButtonVtx[4] = {
    VTX(20, 20, 0, 512, 0, 84, 84, 0, 255),
    VTX(-20, 20, 0, 0, 0, 84, 84, 0, 255),
    VTX(-20, -20, 0, 0, 512, 84, 84, 0, 255),
    VTX(20, -20, 0, 512, 512, 84, 84, 0, 255),
};

static Gfx sButtonDL[] = {
    gsDPPipeSync(),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON),
    // (MM's words: the note's shape from the texture, its color the prim's; two-cycle, see-through)
    gsDPSetCombineLERP(TEXEL0, 0, PRIMITIVE, 0, 0, 0, 0, TEXEL0, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED),
    gsDPSetOtherMode(0x00182CA0, 0x0C184A50),
    gsSPLoadGeometryMode(G_ZBUFFER | G_SHADE | G_SHADING_SMOOTH),
    gsSPVertex(sButtonVtx, 4, 0),
    gsSP2Triangles(0, 1, 2, 0, 0, 2, 3, 0),
    gsSPEndDisplayList(),
};

void NvMmGakufu_Draw(Actor* thisx, PlayState* play) {
    static f32 sOcarinaBtnWallYOffsets[] = { -4.0f, -2.0f, 0.0f, 1.0f, 3.0f };
    static void* sOcarinaBtnWallTextures[] = { gOcarinaBtnIconATex, gOcarinaBtnIconCDownTex, gOcarinaBtnIconCRightTex,
                                               gOcarinaBtnIconCLeftTex, gOcarinaBtnIconCUpTex };
    NvMmGakufu* this = (NvMmGakufu*)thisx;
    s32 i;

    OPEN_DISPS(play->state.gfxCtx);

    gDPPipeSync(POLY_XLU_DISP++);

    for (i = 0; (i < ARRAY_COUNT(this->buttonIndex)) && (this->buttonIndex[i] != OCARINA_BTN_INVALID); i++) {
        Matrix_Push();
        Matrix_Translate(30 * i - 105, sOcarinaBtnWallYOffsets[this->buttonIndex[i]] * 7.5f, 1.0f, MTXMODE_APPLY);
        Matrix_Scale(0.6f, 0.6f, 0.6f, MTXMODE_APPLY);

        gSPMatrix(POLY_XLU_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
        gDPSetTextureLUT(POLY_XLU_DISP++, G_TT_NONE);
        gDPLoadTextureBlock(POLY_XLU_DISP++, sOcarinaBtnWallTextures[this->buttonIndex[i]], G_IM_FMT_IA, G_IM_SIZ_8b,
                            16, 16, 0, G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMIRROR | G_TX_CLAMP, 4, 4, G_TX_NOLOD,
                            G_TX_NOLOD);

        if (this->buttonIndex[i] == OCARINA_BTN_A) {
            gDPSetPrimColor(POLY_XLU_DISP++, 0, 0, 80, 150, 255, 200);
        } else {
            gDPSetPrimColor(POLY_XLU_DISP++, 0, 0, 255, 255, 50, 200);
        }

        gSPDisplayList(POLY_XLU_DISP++, sButtonDL);

        Matrix_Pop();
    }

    CLOSE_DISPS(play->state.gfxCtx);
}
