/*
 * Nightmareverse: MM's Gossip Stones (En_Gs, MM id 0x0EF), ported closely (mm/README.md "The field's
 * hidden things"). Params >> 12 is its kind: 0 Termina's (its text by params & 0x1F), 1 the big one in the
 * Gossip Stone grotto, 2 the grotto's small ones, 3 the field's (MM's 0x20B0 texts). Talked to, it says
 * MM's "Gossip Stone" line, or with the Mask of Truth on (MM's or OoT's) its hint: Termina's about the
 * masks (another once Link has the mask), the field's about Termina. Hit, it wobbles by what hit it
 * (MM's damage table: the sword, a nut or an arrow, a Goron pound, an elemental arrow); a bomb sets it
 * counting down, blazing, and launching into the sky. Epona's Song gives a fairy, the Song of Storms a
 * big one (once each, its switch flag), as OoT's stones do.
 * The grotto's puzzle is in as MM has it (the big stone's Sonata as Deku Link, Goron Lullaby as Goron
 * Link, New Wave Bossa Nova as Zora Link turns all four that color, MM's saved colors; all four the same
 * gives a silver rupee, the first time a piece of heart), waiting on those three songs.
 * Not yet (mm/BACKLOG.md): the Song of Healing's fairy and the grotto's three songs (MM's songs aren't on
 * the ocarina yet); MM's motion blur and the "what time is it" voice word (N64 microphone); the grotto's
 * colors saved (kept until the game closes).
 */
#include "global.h"
#include <stdio.h>
#include <stdlib.h>
#include "nv_mm_sfx.h"
#include "nv_mm_enemy.h"
#include "overlays/actors/ovl_En_Bom/z_en_bom.h"
#include "overlays/actors/ovl_En_Elf/z_en_elf.h"

static Vec3f sNvMmGsOneVec3f = { 1.0f, 1.0f, 1.0f }; // (MM's gOneVec3f)
#define GS(name) ((Gfx*)("__OTR__mm/objects/object_gs/" name))
#define KEEP(name) ((Gfx*)("__OTR__mm/objects/gameplay_keep/" name))
#define NV_MM_TEXT(id) (0xB000 + (id))

s32 NvMmActor_Id(s32 mmId);
s32 NvMmForm_Get(void);
s32 NvMm_CheckWeekEvent(s32 flag);
void NvMm_SetWeekEvent(s32 flag);
s32 NvMmItem_Check(s32 item);
GetItemEntry NvMmGetItem_Entry(s32 mmGi);

#define MM_EN_GS 0x0EF
#define MM_PLAYER_MASK_TRUTH 0x01
#define MM_ITEM_MASK_TRUTH 0x36
#define MM_GI_NONE 0
#define MM_GI_RUPEE_SILVER 0x06
#define MM_GI_HEART_PIECE 0x0C
#define WEEKEVENTREG_77_08 ((77 << 8) | 0x08)
#define WEEKEVENTREG_77_10 ((77 << 8) | 0x10)
#define WEEKEVENTREG_77_20 ((77 << 8) | 0x20)
#define WEEKEVENTREG_RECEIVED_GOSSIP_STONE_GROTTO_HEART_PIECE ((90 << 8) | 0x10)
// MM's forms (NvMmForm_Get): Fierce Deity 0, Goron 1, Zora 2, Deku 3, human 4
#define MM_PLAYER_FORM_GORON 1
#define MM_PLAYER_FORM_ZORA 2
#define MM_PLAYER_FORM_DEKU 3
// MM's songs not yet on Link's ocarina: never matched (MM's OCARINA_SONG_HEALING, _SONATA, _NEW_WAVE,
// _GORON_LULLABY)
#define NV_MM_SONG_HEALING -2
#define NV_MM_SONG_SONATA -3
#define NV_MM_SONG_NEW_WAVE -4
#define NV_MM_SONG_GORON_LULLABY -5

#define ENGS_GET_1F(thisx) ((thisx)->params & 0x1F)
#define ENGS_GET_SWITCH_FLAG(thisx) (((thisx)->params >> 5) & 0x7F)
#define ENGS_GET_F000(thisx) (((thisx)->params >> 0xC) & 0xF)

typedef enum { ENGS_0, ENGS_1, ENGS_2, ENGS_3 } EnGsParam;

struct NvMmGs;
typedef void (*NvMmGsActionFunc)(struct NvMmGs*, PlayState*);

typedef struct NvMmGs {
    Actor actor;
    ColliderCylinder collider;
    NvMmGsActionFunc actionFunc;
    s8 unk_194; // its color (0 gray, 1 green, 2 red, 3 blue)
    u8 unk_195; // its text
    u8 switchFlag;
    s8 unk_197;
    s16 unk_198; // which of the grotto's four (MM's world.rot.z)
    s16 unk_19A; // flags: 1 transformed, 2 blazing, 4 flashing fast, 8 gone, 0x10 launched, 0x100 counting
                 // down, 0x200 talking or listening
    s8 unk_19C;  // the reaction
    u8 unk_19D;  // its step
    Vec3s unk_19E[3];
    Vec3f unk_1B0[2];
    s16 unk_1D4;
    f32 unk_1DC;
    f32 unk_1E0;
    f32 unk_1E4;
    f32 unk_1E8;
    f32 unk_1EC;
    f32 unk_1F0;
    Color_RGB8 unk_1F4;
    Color_RGB8 unk_1F7;
    Color_RGB8 unk_1FA;
    f32 unk_200;
    s32 getItemId;
    u16 unk_210;
    s16 unk_21A;
    s16 quakeY;
    s16 quakeDuration;
    u8 ocarina; // OoT's way of playing for a stone (OoT's En_Gs: the staff out for it)
} NvMmGs;

const size_t gNvMmGsSize = sizeof(NvMmGs);

static u32 sGrottoColors; // MM's saveInfo.unk_EA0: the grotto's four stones' colors, 3 bits each

static void func_80997D14(NvMmGs* this, PlayState* play);
static void func_80997D38(NvMmGs* this, PlayState* play);
static void func_80997E4C(NvMmGs* this, PlayState* play);
static void func_8099807C(NvMmGs* this, PlayState* play);
static void func_809984F4(NvMmGs* this, PlayState* play);
static void func_809985B8(NvMmGs* this, PlayState* play);
static void func_80998704(NvMmGs* this, PlayState* play);
static void func_8099874C(NvMmGs* this, PlayState* play);
static void func_809989B4(NvMmGs* this, PlayState* play);
static void func_809989F4(NvMmGs* this, PlayState* play);
static s32 func_80998A48(NvMmGs* this, PlayState* play);
static s32 func_80998BBC(NvMmGs* this, PlayState* play);
static s32 func_80998D44(NvMmGs* this, PlayState* play);
static s32 func_80998F9C(NvMmGs* this, PlayState* play);
static s32 func_809995A4(NvMmGs* this, PlayState* play);
static void func_80999A8C(NvMmGs* this, PlayState* play);
static void func_80999AC0(NvMmGs* this);

static ColliderCylinderInit sCylinderInit = {
    {
        COLTYPE_METAL,
        AT_NONE,
        AC_ON | AC_HARD | AC_TYPE_PLAYER,
        OC1_ON | OC1_TYPE_ALL,
        OC2_TYPE_2,
        COLSHAPE_CYLINDER,
    },
    {
        ELEMTYPE_UNK0,
        { 0x00000000, 0x00, 0x00 },
        { 0xFFCFFFFF, 0x00, 0x00 }, // (MM's 0xF7CFFFFF: OoT's weapons, read as MM's below)
        TOUCH_NONE | TOUCH_SFX_NORMAL,
        BUMP_ON,
        OCELEM_ON,
    },
    { 21, 48, 0, { 0, 0, 0 } },
};

// MM's damage table: no damage, the effect picks the reaction (15 the sword: a shudder; 14 a nut, an
// arrow, the hookshot, a spin: a twist; 13 a Goron's punch or pound, a bubble: crushed; 12 a bomb: it
// launches; 11 an elemental arrow: a spin)
static const u8 sDamageTable[32] = {
    NV_MM_DMG_ENTRY(0, 0xE), NV_MM_DMG_ENTRY(0, 0xF), NV_MM_DMG_ENTRY(0, 0x0), NV_MM_DMG_ENTRY(0, 0xC),
    NV_MM_DMG_ENTRY(0, 0xE), NV_MM_DMG_ENTRY(0, 0xE), NV_MM_DMG_ENTRY(0, 0x0), NV_MM_DMG_ENTRY(0, 0xE),
    NV_MM_DMG_ENTRY(0, 0xD), NV_MM_DMG_ENTRY(0, 0xF), NV_MM_DMG_ENTRY(0, 0xD), NV_MM_DMG_ENTRY(0, 0xB),
    NV_MM_DMG_ENTRY(0, 0xB), NV_MM_DMG_ENTRY(0, 0xB), NV_MM_DMG_ENTRY(0, 0xE), NV_MM_DMG_ENTRY(0, 0xE),
    NV_MM_DMG_ENTRY(0, 0xD), NV_MM_DMG_ENTRY(0, 0x0), NV_MM_DMG_ENTRY(0, 0x0), NV_MM_DMG_ENTRY(0, 0x0),
    NV_MM_DMG_ENTRY(0, 0x0), NV_MM_DMG_ENTRY(0, 0x0), NV_MM_DMG_ENTRY(0, 0xE), NV_MM_DMG_ENTRY(0, 0xE),
    NV_MM_DMG_ENTRY(0, 0xE), NV_MM_DMG_ENTRY(0, 0xE), NV_MM_DMG_ENTRY(0, 0x0), NV_MM_DMG_ENTRY(0, 0x0),
    NV_MM_DMG_ENTRY(0, 0x0), NV_MM_DMG_ENTRY(0, 0x0), NV_MM_DMG_ENTRY(0, 0x0), NV_MM_DMG_ENTRY(0, 0xC),
};

static void NvMmGs_Log(const char* what) {
    if (getenv("NV_LOG") != NULL) {
        printf("NVMM gossip stone: %s\n", what);
        fflush(stdout);
    }
}

static void NvMmGs_Sfx(NvMmGs* this, u16 sfxId) {
    Audio_PlayActorSound2(&this->actor, sfxId);
}

static s8 func_80997A90(s16 arg0, s16 arg1) {
    if ((arg0 == 0) || ((arg0 != 1) && (arg0 != 2) && (arg0 == 3))) {
        return 0;
    }
    return (sGrottoColors >> (arg1 * 3)) & 7;
}

static void func_80997AFC(s32 idx, Color_RGB8* arg1) {
    static Color_RGB8 D_8099A3F8[] = {
        { 255, 255, 255 },
        { 150, 255, 100 },
        { 255, 80, 40 },
        { 100, 150, 255 },
    };

    *arg1 = D_8099A3F8[idx & 3];
}

static s32 NvMmGs_TruthWorn(PlayState* play) {
    // (MM's Mask of Truth, or OoT's own: the same mask)
    return (NvMmMask_Worn() == MM_PLAYER_MASK_TRUTH) || (Player_GetMask(play) == PLAYER_MASK_TRUTH);
}

static void NvMmGs_FindStones(NvMmGs* this, PlayState* play, void (*fn)(NvMmGs* this, NvMmGs* other, PlayState* play)) {
    Actor* actor = play->actorCtx.actorLists[ACTORCAT_PROP].head;
    s16 id = NvMmActor_Id(MM_EN_GS);

    while (actor != NULL) {
        Actor* next = actor->next;

        if ((actor->id == id) && (actor != &this->actor)) {
            fn(this, (NvMmGs*)actor, play);
        }
        actor = next;
    }
}

void NvMmGs_Init(Actor* thisx, PlayState* play) {
    NvMmGs* this = (NvMmGs*)thisx;

    Actor_SetScale(&this->actor, 0.1f); // (MM's ICHAIN_VEC3F_DIV1000(scale, 100))
    this->unk_198 = this->actor.world.rot.z;
    this->unk_195 = ENGS_GET_1F(thisx);
    this->switchFlag = ENGS_GET_SWITCH_FLAG(thisx);
    this->actor.params = ENGS_GET_F000(thisx);
    this->actor.world.rot.z = 0;
    this->actor.shape.rot.z = 0;
    Collider_InitCylinder(play, &this->collider);
    Collider_SetCylinder(play, &this->collider, &this->actor, &sCylinderInit);
    this->actor.colChkInfo.mass = MASS_IMMOVABLE;
    this->actor.colChkInfo.damageTable = &gNvMmNoDamageTable;
    this->actor.targetMode = 6; // (MM's ATTENTION_RANGE_6)
    this->unk_200 = 1.0f;
    this->unk_194 = func_80997A90(this->actor.params, this->unk_198);

    func_80997AFC(this->unk_194, &this->unk_1FA);
    this->unk_1F4 = this->unk_1FA;
    Math_Vec3f_Copy(&this->unk_1B0[0], &sNvMmGsOneVec3f);
    Math_Vec3f_Copy(&this->unk_1B0[1], &sNvMmGsOneVec3f);
    if (this->actor.params == ENGS_1) {
        Actor_SetScale(&this->actor, 0.15f);
        this->collider.dim.radius *= 1.5f;
        this->collider.dim.height *= 1.5f;
    }
    func_80997D14(this, play);
}

void NvMmGs_Destroy(Actor* thisx, PlayState* play) {
    NvMmGs* this = (NvMmGs*)thisx;

    Collider_DestroyCylinder(play, &this->collider);
}

static void func_80997D14(NvMmGs* this, PlayState* play) {
    this->unk_19A &= ~0x200;
    this->ocarina = 0;
    this->actionFunc = func_80997D38;
}

/** MM's SubS_OfferTalkExchangeFacing: in range, the stone and Link each facing the other within `yawRange`. */
static void NvMmGs_OfferTalkFacing(NvMmGs* this, PlayState* play, f32 range, s16 yawRange) {
    Player* player = GET_PLAYER(play);
    s16 stoneYaw = this->actor.yawTowardsPlayer - this->actor.shape.rot.y;
    s16 playerYaw = (this->actor.yawTowardsPlayer + 0x8000) - player->actor.shape.rot.y;

    if ((ABS(stoneYaw) <= yawRange) && (ABS(playerYaw) <= yawRange)) {
        Actor_OfferTalk(&this->actor, play, range);
    }
}

/** MM's func_80997D38: waiting to be talked to or played for. */
static void func_80997D38(NvMmGs* this, PlayState* play) {
    static f32 D_8099A408[] = { 40.0f, 60.0f, 40.0f, 40.0f };
    Player* player = GET_PLAYER(play);

    if (Message_GetState(&play->msgCtx) == TEXT_STATE_NONE) {
        if (this->actor.xzDistToPlayer <= D_8099A408[this->actor.params]) {
            // (MM picks the text once talked to: OoT shows the actor's textId)
            this->actor.textId = NV_MM_TEXT(NvMmGs_TruthWorn(play) ? 0x20D1 : 0x20D0);
            NvMmGs_OfferTalkFacing(this, play, D_8099A408[this->actor.params], 0x2000);
        }
    }

    // MM's Actor_OfferOcarinaInteraction (100 units): OoT's way, as OoT's own stones
    if ((this->actor.params != ENGS_2) && (this->actor.xzDistToPlayer <= 100.0f)) {
        player->stateFlags2 |= PLAYER_STATE2_NEAR_OCARINA_ACTOR;
    }
}

/** MM's func_80997E4C: its line, then (the Mask of Truth on) its hint. */
static void func_80997E4C(NvMmGs* this, PlayState* play) {
    switch (Message_GetState(&play->msgCtx)) {
        case TEXT_STATE_CHOICE:
        case TEXT_STATE_EVENT:
        case TEXT_STATE_DONE:
            if (Message_ShouldAdvance(play)) {
                if (play->msgCtx.textId == NV_MM_TEXT(0x20D1)) {
                    switch (this->actor.params) {
                        case ENGS_0:
                            this->unk_210 = this->unk_195 + 0x20D3;
                            if (this->unk_210 >= 0x20D4) {
                                s32 temp_v1 = this->unk_210 - 0x20D4;

                                // (another once Link has the mask the hint is about)
                                if ((this->unk_210 < 0x20E8) && NvMmItem_Check(temp_v1 + MM_ITEM_MASK_TRUTH)) {
                                    this->unk_210 = temp_v1 + 0x2103;
                                }
                            }
                            break;

                        case ENGS_3:
                            this->unk_210 = this->unk_195 + 0x20B0;
                            break;

                        case ENGS_1:
                            this->unk_210 = this->unk_195 + 0x20F3;
                            break;

                        case ENGS_2:
                            this->unk_210 = this->unk_195 + 0x20F7;
                            break;

                        default:
                            break;
                    }
                    Message_ContinueTextbox(play, NV_MM_TEXT(this->unk_210));
                    NvMmGs_Log("a hint");
                } else {
                    Message_CloseTextbox(play);
                    func_80997D14(this, play);
                }
            }
            break;

        default:
            break;
    }
}

/** MM's func_8099807C: a song played for it (OoT's staff, as OoT's own stones). */
static void func_8099807C(NvMmGs* this, PlayState* play) {
    Player* player = GET_PLAYER(play);

    if (play->msgCtx.ocarinaMode == OCARINA_MODE_04) {
        s32 song = play->msgCtx.unk_E3F2;
        s32 form = NvMmForm_Get();

        if ((song == OCARINA_SONG_EPONAS) || (song == NV_MM_SONG_HEALING)) {
            if (!Flags_GetSwitch(play, this->switchFlag)) {
                Actor_Spawn(&play->actorCtx, play, ACTOR_EN_ELF, this->actor.world.pos.x,
                            this->actor.world.pos.y + 40.0f, this->actor.world.pos.z, 0, 0, 0, FAIRY_HEAL_TIMED);
                NvMmGs_Sfx(this, NV_MM_SE_EV_BUTTERFRY_TO_FAIRY);
                Flags_SetSwitch(play, this->switchFlag);
                NvMmGs_Log("a fairy");
            }
        } else if (song == OCARINA_SONG_STORMS) {
            if (!Flags_GetSwitch(play, this->switchFlag)) {
                Actor_Spawn(&play->actorCtx, play, ACTOR_EN_ELF, this->actor.world.pos.x,
                            this->actor.world.pos.y + 40.0f, this->actor.world.pos.z, 0, 0, 0, FAIRY_HEAL_BIG);
                NvMmGs_Sfx(this, NV_MM_SE_EV_BUTTERFRY_TO_FAIRY);
                Flags_SetSwitch(play, this->switchFlag);
                NvMmGs_Log("a big fairy");
            }
        } else if ((this->actor.params == ENGS_1) &&
                   (((song == NV_MM_SONG_SONATA) && (form == MM_PLAYER_FORM_DEKU)) ||
                    ((song == NV_MM_SONG_NEW_WAVE) && (form == MM_PLAYER_FORM_ZORA)) ||
                    ((song == NV_MM_SONG_GORON_LULLABY) && (form == MM_PLAYER_FORM_GORON)))) {
            this->unk_194 = (song == NV_MM_SONG_SONATA) ? 1 : (song == NV_MM_SONG_NEW_WAVE) ? 3 : 2;
            this->unk_19C = 5;
            this->unk_19A |= 1;
            func_80999AC0(this);
            func_809984F4(this, play);
            return;
        }
        func_80997D14(this, play);
    } else if (play->msgCtx.msgMode == MSGMODE_NONE) {
        func_80997D14(this, play); // (put away)
    } else if (play->msgCtx.ocarinaMode == OCARINA_MODE_01) {
        player->stateFlags2 |= PLAYER_STATE2_NEAR_OCARINA_ACTOR;
    }
}

static f32 func_80998334(NvMmGs* this, PlayState* play, f32* arg2, f32* arg3, s16* arg4, f32 arg5, f32 arg6,
                         f32 arg7, s32 arg8, s32 arg9) {
    f32 sp2C = Math_SmoothStepToF(arg2, *arg3, arg5, arg6, arg7);

    if (arg9 == 0) {
        sp2C = Math_SmoothStepToF(arg2, *arg3, arg5, arg6, arg7);
        this->unk_1B0[0].x = (sinf(DEG_TO_RAD((*arg4 % arg8) * (1.0f / arg8) * 360.0f)) * *arg2) + 1.0f;
        this->unk_1B0[0].y = 1.0f - (sinf(DEG_TO_RAD((*arg4 % arg8) * (1.0f / arg8) * 360.0f)) * *arg2);
        (*arg4)++;
    }
    return sp2C;
}

static void NvMmGs_SpinWithColor(NvMmGs* this, NvMmGs* other, PlayState* play) {
    if (this->unk_194 == other->unk_194) {
        other->unk_19A |= 1;
        func_80999AC0(other);
        other->unk_19C = 3;
        func_80998704(other, play);
    }
}

/** MM's func_809984F4: the grotto's big stone sung to; the others of that color spin along. */
static void func_809984F4(NvMmGs* this, PlayState* play) {
    NvMmGs_FindStones(this, play, NvMmGs_SpinWithColor);
    Player_SetCsActionWithHaltedActors(play, &this->actor, 1); // (PLAYER_CSACTION_WAIT)
    this->actionFunc = func_809985B8;
}

static void NvMmGs_TakeColor(NvMmGs* this, NvMmGs* other, PlayState* play) {
    if ((other->actor.params == ENGS_2) && (other->unk_198 == this->unk_198)) {
        other->unk_194 = this->unk_194;
        other->unk_200 = 0.0f;
    }
}

static void func_809985B8(NvMmGs* this, PlayState* play) {
    Player* player = GET_PLAYER(play);
    Vec3f sp38;

    // (MM: once its cutscene, csIdList[0], starts: the grotto's cutscene isn't in yet)
    sp38.x = Math_SinS(this->actor.shape.rot.y) * 160.0f;
    sp38.y = 0.0f;
    sp38.z = Math_CosS(this->actor.shape.rot.y) * 160.0f;
    Math_Vec3f_Sum(&player->actor.world.pos, &sp38, &player->actor.world.pos);
    Math_Vec3f_Copy(&player->actor.prevPos, &player->actor.world.pos);
    this->unk_200 = 0.0f;
    sGrottoColors = (sGrottoColors & ~(7 << (this->unk_198 * 3))) | ((this->unk_194 & 7) << (this->unk_198 * 3));
    NvMmGs_FindStones(this, play, NvMmGs_TakeColor);
    func_80998704(this, play);
}

static void func_80998704(NvMmGs* this, PlayState* play) {
    this->unk_19D = 0;
    this->unk_19A &= ~(0x100 | 0x4);
    NvMmGs_Sfx(this, NV_MM_SE_EV_G_STONE_CHANGE_COLOR);
    this->actionFunc = func_8099874C;
}

/** MM's func_8099874C: its reaction; after the grotto's song, the prize if all four are the same. */
static void func_8099874C(NvMmGs* this, PlayState* play) {
    s32 phi_v0 = 0;

    switch (this->unk_19C) {
        case 0:
            phi_v0 = func_80998A48(this, play);
            break;
        case 1:
            phi_v0 = func_80998BBC(this, play);
            break;
        case 2:
            phi_v0 = func_80998D44(this, play);
            break;
        case 3:
        case 5:
            phi_v0 = func_80998F9C(this, play);
            break;
        case 4:
            phi_v0 = func_809995A4(this, play);
            break;
        default:
            break;
    }

    if (phi_v0 == 0) {
        if ((this->unk_19C == 5) && (this->unk_194 != 0)) {
            s32 i;

            Player_SetCsActionWithHaltedActors(play, &this->actor, 7); // (MM: its cutscene stopped)
            phi_v0 = 1;
            for (i = 0; i < 4; i++) {
                if (((sGrottoColors >> (i * 3)) & 7) != (u32)this->unk_194) {
                    phi_v0 = 0;
                }
            }

            if (phi_v0 != 0) {
                static const s32 sColorFlags[4] = { 0, WEEKEVENTREG_77_08, WEEKEVENTREG_77_20, WEEKEVENTREG_77_10 };

                this->getItemId = MM_GI_NONE;
                if (!NvMm_CheckWeekEvent(sColorFlags[this->unk_194 & 3])) {
                    this->getItemId = MM_GI_RUPEE_SILVER;
                    NvMm_SetWeekEvent(sColorFlags[this->unk_194 & 3]);
                }
                if (!NvMm_CheckWeekEvent(WEEKEVENTREG_RECEIVED_GOSSIP_STONE_GROTTO_HEART_PIECE)) {
                    NvMm_SetWeekEvent(WEEKEVENTREG_RECEIVED_GOSSIP_STONE_GROTTO_HEART_PIECE);
                    this->getItemId = MM_GI_HEART_PIECE;
                }
                if (this->getItemId > MM_GI_NONE) {
                    func_809989B4(this, play);
                } else {
                    func_80997D14(this, play);
                }
            } else {
                func_80997D14(this, play);
            }
        } else {
            func_80997D14(this, play);
        }
    }
}

static void func_809989B4(NvMmGs* this, PlayState* play) {
    GiveItemEntryFromActor(&this->actor, play, NvMmGetItem_Entry(this->getItemId), this->actor.xzDistToPlayer,
                           this->actor.yDistToPlayer);
    this->actionFunc = func_809989F4;
}

static void func_809989F4(NvMmGs* this, PlayState* play) {
    if (Actor_HasParent(&this->actor, play)) {
        this->actor.parent = NULL;
        func_80997D14(this, play);
    } else {
        GiveItemEntryFromActor(&this->actor, play, NvMmGetItem_Entry(this->getItemId), this->actor.xzDistToPlayer,
                               this->actor.yDistToPlayer);
    }
}

/** MM's func_80998A48: the sword's shudder (the big stones then chime the hour: MM's 0x20D2). */
static s32 func_80998A48(NvMmGs* this, PlayState* play) {
    s32 sp3C = -1;

    if (this->unk_19D == 0) {
        NvMmGs_Sfx(this, NV_MM_SE_EN_STALKID_ATTACK);
        this->unk_1D4 = 0;
        this->unk_19A |= 1;
        this->quakeY = 5;
        this->quakeDuration = 40;
        this->unk_197++;
        this->unk_197 &= 0xF;
        this->unk_19D = 1;
        this->unk_1DC = 0.5f;
        this->unk_1E0 = 0.0f;
    } else if (this->unk_19D == 1) {
        if (func_80998334(this, play, &this->unk_1DC, &this->unk_1E0, &this->unk_1D4, 0.8f, 0.007f, 0.001f, 7, 0) ==
            0.0f) {
            if ((this->actor.params != ENGS_0) && !Player_InCsMode(play) &&
                (Message_GetState(&play->msgCtx) == TEXT_STATE_NONE)) {
                NvMmGs_Sfx(this, NV_MM_SE_EV_FAIVE_LUPY_COUNT);
                Message_StartTextbox(play, NV_MM_TEXT(0x20D2), NULL);
            }
            this->unk_19A &= ~1;
            sp3C = 0;
        }
    }
    return sp3C;
}

/** MM's func_80998BBC: a nut's or an arrow's twist. */
static s32 func_80998BBC(NvMmGs* this, PlayState* play) {
    s32 sp34 = -1;

    if (this->unk_19D == 0) {
        NvMmGs_Sfx(this, NV_MM_SE_EN_STALKID_ATTACK);
        this->unk_1DC = 0.3f;
        this->unk_1E0 = 0.0f;
        this->unk_1D4 = 0;
        this->unk_19A |= 1;
        this->quakeY = 5;
        this->quakeDuration = 40;
        this->unk_197--;
        this->unk_197 &= 0xF;
        this->unk_19D = 1;
    } else if (this->unk_19D == 1) {
        this->unk_19E[0].z = DEGF_TO_BINANG((this->unk_1D4 % 8) * 0.125f * 360.0f);
        this->unk_19E[1].z = -this->unk_19E[0].z;
        if (func_80998334(this, play, &this->unk_1DC, &this->unk_1E0, &this->unk_1D4, 0.8f, 0.005f, 0.001f, 7, 0) ==
            0.0f) {
            this->unk_19A &= ~1;
            sp34 = 0;
        }
    }
    return sp34;
}

/** MM's func_80998D44: crushed flat a while (a Goron's pound). */
static s32 func_80998D44(NvMmGs* this, PlayState* play) {
    s32 sp3C = -1;
    f32 step;

    if (this->unk_19D == 0) {
        this->unk_1DC = this->unk_1B0[0].y - 1.0f;
        this->unk_1E0 = -0.8f;
        NvMmGs_Sfx(this, NV_MM_SE_EV_G_STONE_CRUSH);
        this->unk_19A |= 1;
        this->quakeY = 40;
        this->quakeDuration = 11;
        this->unk_19D++;
    } else if (this->unk_19D == 1) {
        step = Math_SmoothStepToF(&this->unk_1DC, this->unk_1E0, 1.0f, 0.4f, 0.001f);
        this->unk_1B0[0].y = this->unk_1DC + 1.0f;
        if (step == 0.0f) {
            this->unk_1D4 = 0;
            this->unk_19D++;
        }
    } else if (this->unk_19D == 2) {
        this->unk_1D4++;
        if (this->unk_1D4 >= 100) {
            this->unk_19D++;
            this->unk_1DC = this->unk_1B0[0].y - 1.0f;
            this->unk_1E0 = 0.0f;
        }
    } else if (this->unk_19D == 3) {
        step = Math_SmoothStepToF(&this->unk_1DC, this->unk_1E0, 1.0f, 0.5f, 0.001f);
        this->unk_1B0[0].y = this->unk_1DC + 1.0f;
        if (step == 0.0f) {
            this->unk_1E0 = 0.0f;
            this->unk_1D4 = 0;
            this->quakeY = 10;
            this->quakeDuration = 10;
            this->unk_1DC = 0.5f;
            NvMmGs_Sfx(this, NV_MM_SE_EN_STALKID_ATTACK);
            this->unk_19D += 1;
        }
    } else if ((this->unk_19D == 4) && (func_80998334(this, play, &this->unk_1DC, &this->unk_1E0, &this->unk_1D4, 1.0f,
                                                      0.03f, 0.001f, 5, 0) == 0.0f)) {
        this->unk_19A &= ~1;
        sp3C = 0;
    }
    return sp3C;
}

/** MM's func_80998F9C: the spin (an elemental arrow; the grotto's songs). */
static s32 func_80998F9C(NvMmGs* this, PlayState* play) {
    s32 sp4C = -1;
    f32 sp48;
    f32 sp44;
    f32 sp40;
    s32 phi_v0_2;
    u16 sp3A = this->unk_19E[0].y;

    if (this->unk_19D == 0) {
        this->unk_1DC = 0;
        this->unk_1E0 = 90.0f;
        this->unk_1E4 = 0.1f;
        this->unk_1E8 = 2.0f;
        this->unk_1EC = 0.0f;
        this->unk_19D = 1;
        this->quakeY = 2;
        this->quakeDuration = 40;
    }

    if (this->unk_19D == 1) {
        Math_SmoothStepToF(&this->unk_1E4, this->unk_1E8, 1.0f, 0.1f, 0.001f);
        sp48 = Math_SmoothStepToF(&this->unk_1DC, this->unk_1E0, 1.0f, this->unk_1E4, 0.001f);
        this->unk_19E[0].y += (s32)(this->unk_1DC * (0x8000 / 180.0f)); // (MM's DEG_TO_BINANG_ALT3)
        if (sp48 == 0.0f) {
            this->unk_1D4 = 0;
            this->unk_19D = 2;
        }
    }

    if (this->unk_19D == 2) {
        this->unk_19E[0].y += (s32)(this->unk_1DC * (0x8000 / 180.0f));
        if (this->unk_1D4++ > 40) {
            this->unk_1DC = this->unk_1B0[0].y - 1.0f;
            this->unk_1E0 = 1.5f;
            this->unk_1E4 = this->unk_1B0[1].y - 1.0f;
            this->unk_1E8 = -0.3f;
            NvMmGs_Sfx(this, NV_MM_SE_EV_STONE_GROW_UP);
            this->unk_19D = 3;
        }
    }

    if (this->unk_19D == 3) {
        this->unk_19E[0].y += 0x4000;
        sp48 = Math_SmoothStepToF(&this->unk_1DC, this->unk_1E0, 0.8f, 0.2f, 0.001f);
        Math_SmoothStepToF(&this->unk_1E4, this->unk_1E8, 0.8f, 0.2f, 0.001f);
        this->unk_1B0[0].x = this->unk_1E4 + 1.0f;
        this->unk_1B0[0].y = this->unk_1DC + 1.0f;
        if (sp48 == 0.0f) {
            this->unk_1DC = 2.0f * (f32)(M_PI / 9);
            this->unk_1E0 = (f32)(M_PI / 9);
            this->unk_19D = 4;
        }
    }

    if (this->unk_19D == 4) {
        sp48 = Math_SmoothStepToF(&this->unk_1DC, this->unk_1E0, 0.8f, 16384.0f, 3640.0f);
        this->unk_19E[0].y += (s16)(s32)this->unk_1DC; // (MM's TRUNCF_BINANG)
        if (sp48 == 0.0f) {
            phi_v0_2 = this->unk_19E[0].y;
            if (phi_v0_2 > 0) {
                phi_v0_2 += 0xFFFF0000;
            }
            this->unk_1DC = phi_v0_2;
            this->unk_1E0 = 0;
            this->unk_19D = 5;
        }
    }

    if (this->unk_19D == 5) {
        phi_v0_2 = this->unk_19E[0].y;
        if (phi_v0_2 > 0) {
            phi_v0_2 += 0xFFFF0001;
        }
        this->unk_1DC = phi_v0_2;

        sp48 = Math_SmoothStepToF(&this->unk_1DC, this->unk_1E0, 0.8f, 3640.0f, 0.001f);
        this->unk_19E[0].y = (s32)this->unk_1DC;
        if (sp48 == 0.0f) {
            this->unk_19E[0].y = 0;
            this->unk_1D4 = 0;
            this->unk_1DC = this->unk_1B0[0].y - 1.0f;
            this->unk_1E0 = 0.0f;
            this->unk_1E4 = this->unk_1B0[0].x - 1.0f;
            this->unk_1E8 = 0.0f;
            this->unk_1F0 = 0.0f;
            this->unk_1EC = 0.5f;
            NvMmGs_Sfx(this, NV_MM_SE_EN_STALKID_ATTACK);
            this->quakeY = 20;
            this->quakeDuration = 2;
            this->unk_19D = 6;
        }
    }

    if (this->unk_19D == 6) {
        sp48 = Math_SmoothStepToF(&this->unk_1DC, this->unk_1E0, 0.8f, 0.1f, 0.001f);
        sp44 = Math_SmoothStepToF(&this->unk_1E4, this->unk_1E8, 0.8f, 0.1f, 0.001f);
        sp40 = Math_SmoothStepToF(&this->unk_1EC, this->unk_1F0, 0.8f, 0.02f, 0.001f);
        this->unk_1B0[0].x = this->unk_1E4 + 1.0f;
        this->unk_1B0[0].y = this->unk_1DC + 1.0f;
        this->unk_1B0[0].x += sinf(DEG_TO_RAD((this->unk_1D4 % 10) * 0.1f * 360.0f)) * this->unk_1EC;
        this->unk_1B0[0].y += sinf(DEG_TO_RAD((this->unk_1D4 % 10) * 0.1f * 360.0f)) * this->unk_1EC;
        this->unk_1D4++;
        if ((sp48 == 0.0f) && (sp44 == 0.0f) && (sp40 == 0.0f)) {
            sp4C = 0;
        }
    }

    if ((u16)this->unk_19E[0].y < sp3A) {
        NvMmGs_Sfx(this, NV_MM_SE_EV_STONE_ROLLING);
    }

    return sp4C;
}

/** MM's func_809995A4: a bomb: the countdown, the blaze, the launch; a bomb left where it went. */
static s32 func_809995A4(NvMmGs* this, PlayState* play) {
    static Color_RGB8 sFlashColours[] = {
        { 255, 50, 50 },
        { 50, 50, 255 },
        { 255, 255, 255 },
    };
    static Vec3f sDustAccel = { 0.0f, -0.3f, 0.0f };
    static Color_RGBA8 sDustPrimColor = { 200, 200, 200, 128 };
    static Color_RGBA8 sDustEnvColor = { 100, 100, 100, 0 };
    static Vec3f sBomb2Velocity = { 0.0f, 0.0f, 0.0f };
    static Vec3f sBomb2Accel = { 0.0f, 0.0f, 0.0f };
    s32 sp7C = -1;

    if (this->unk_19D == 0) {
        this->unk_19A |= 0x100;
        this->unk_1D4 = 40;
        this->unk_19D++;
        NvMmGs_Log("a bomb: counting down");
    }

    if (this->unk_19D == 1) {
        if (this->unk_1D4-- == 0) {
            this->unk_1D4 = 80;
            this->unk_19A |= 4;
            this->unk_19D++;
        }
    }

    if (this->unk_19D == 2) {
        this->unk_1D4--;
        this->unk_1FA = sFlashColours[2];
        if (this->unk_1D4 < 80) {
            if ((this->unk_1D4 % 20) < 8) {
                if (this->unk_1D4 < 20) {
                    if ((this->unk_1D4 % 20) == 7) {
                        this->unk_1FA = sFlashColours[0];
                        this->unk_1F4 = this->unk_1FA;
                        Sfx_PlaySfxCentered(NV_MM_SE_SY_WARNING_COUNT_E);
                        this->unk_200 = 0.0f;
                    }
                } else if ((this->unk_1D4 % 20) == 7) {
                    this->unk_1FA = sFlashColours[1];
                    this->unk_1F4 = this->unk_1FA;
                    Sfx_PlaySfxCentered(NV_MM_SE_SY_WARNING_COUNT_N);
                    this->unk_200 = 0.0f;
                }
            }
        }

        if (this->unk_1D4 <= 0) {
            this->unk_19A &= ~4;
            this->quakeY = 3;
            this->quakeDuration = 40;
            this->unk_1D4 = 0;
            this->unk_19D++;
        }
    }

    if (this->unk_19D == 3) {
        u8 i;
        Vec3f sp6C;
        Vec3f sp60;

        for (i = 0; i < 3; i++) {
            sp60.x = Rand_CenteredFloat(15.0f);
            sp60.y = Rand_ZeroFloat(-1.0f);
            sp60.z = Rand_CenteredFloat(15.0f);

            sp6C.x = this->actor.world.pos.x + (2.0f * sp60.x);
            sp6C.y = this->actor.world.pos.y + 7.0f;
            sp6C.z = this->actor.world.pos.z + (2.0f * sp60.z);

            // (MM's func_800B0EB0)
            func_8002836C(play, &sp6C, &sp60, &sDustAccel, &sDustPrimColor, &sDustEnvColor,
                          Rand_ZeroFloat(50.0f) + 200.0f, 40, 15);
        }

        Actor_PlaySfx_Flagged(&this->actor, NV_MM_SE_EV_FIRE_PILLAR - SFX_FLAG);

        if (this->unk_1D4++ >= 40) {
            this->unk_19A |= 0x10;
            this->actor.uncullZoneForward = 12000.0f;
            this->actor.gravity = 0.3f;
            this->unk_1DC = 0.0f;
            this->unk_19D++;
            this->quakeY = 5;
            this->quakeDuration = 20;
            this->unk_19A |= 1;
            this->unk_1E0 = (this->unk_197 >> 2) * 0x444;
            NvMmGs_Log("a bomb: launched");
        }
    }

    if (this->unk_19D == 4) {
        Actor_UpdateBgCheckInfo(play, &this->actor, 20.0f, 20.0f, 60.0f, 1 | 2); // (MM: the walls and the ceiling)
        if (this->actor.bgCheckFlags & (BGCHECKFLAG_WALL | BGCHECKFLAG_CEILING)) {
            Vec3f sp54 = this->actor.world.pos;

            NvMmGs_Sfx(this, NV_MM_SE_IT_BOMB_EXPLOSION);
            EffectSsBomb2_SpawnLayered(play, &sp54, &sBomb2Velocity, &sBomb2Accel, 100, 20);
            this->unk_1D4 = 10;
            this->unk_19A |= 8;
            this->actionFunc = func_80999A8C;
        } else {
            Actor_PlaySfx_Flagged(&this->actor, NV_MM_SE_EV_STONE_LAUNCH - SFX_FLAG);
        }

        Actor_MoveXZGravity(&this->actor);
        Math_SmoothStepToF(&this->unk_1DC, this->unk_1E0, 0.5f, 364.0f, 0.0f);
        this->unk_19E[1].y += (s16)(s32)this->unk_1DC;

        if (this->actor.yDistToPlayer < -12000.0f) { // (MM's playerHeightRel)
            Actor_Spawn(&play->actorCtx, play, ACTOR_EN_BOM, this->actor.world.pos.x, this->actor.world.pos.y,
                        this->actor.world.pos.z, 0, this->actor.world.rot.y, 0, BOMB_BODY);
            Actor_Kill(&this->actor);
            sp7C = 0;
        }
    }

    return sp7C;
}

static void func_80999A8C(NvMmGs* this, PlayState* play) {
    if (this->unk_1D4-- <= 0) {
        Actor_Kill(&this->actor);
    }
}

static void func_80999AC0(NvMmGs* this) {
    s32 i;

    for (i = 0; i < ARRAY_COUNT(this->unk_19E); i++) {
        this->unk_19E[i].x = this->unk_19E[i].y = this->unk_19E[i].z = 0;
    }
    for (i = 0; i < ARRAY_COUNT(this->unk_1B0); i++) {
        this->unk_1B0[i] = sNvMmGsOneVec3f;
    }
}

/** MM's func_80999BC8: hits (by MM's damage table) and its action. */
static void func_80999BC8(NvMmGs* this, PlayState* play) {
    if (this->actor.params == ENGS_1) {
        Actor_SetFocus(&this->actor, 34.5f);
    } else {
        Actor_SetFocus(&this->actor, 23.0f);
    }

    if (this->unk_21A > 0) {
        this->unk_21A--;
    }

    if (!(this->unk_19A & (0x200 | 0x10)) && (this->unk_21A == 0)) {
        if (this->collider.base.acFlags & AC_HIT) {
            this->collider.base.acFlags &= ~AC_HIT;
            NvMmEnemy_TakeDamage(&this->actor, &this->collider.info, sDamageTable);
            this->unk_19D = 0;

            switch (this->actor.colChkInfo.damageEffect) {
                case 15:
                    this->unk_19A |= 1;
                    func_80999AC0(this);
                    this->unk_19C = 0;
                    func_80998704(this, play);
                    this->unk_21A = 5;
                    NvMmGs_Log("hit: a shudder");
                    break;
                case 14:
                    this->unk_19A |= 1;
                    func_80999AC0(this);
                    this->unk_19C = 1;
                    func_80998704(this, play);
                    this->unk_21A = 5;
                    NvMmGs_Log("hit: a twist");
                    break;
                case 13:
                    func_80999AC0(this);
                    this->unk_19C = 2;
                    func_80998704(this, play);
                    this->unk_21A = 5;
                    NvMmGs_Log("hit: crushed");
                    break;
                case 12:
                    this->unk_19A |= 2;
                    func_80999AC0(this);
                    this->unk_19C = 4;
                    func_80998704(this, play);
                    this->unk_21A = 5;
                    break;
                case 11:
                    this->unk_19A |= 1;
                    func_80999AC0(this);
                    this->unk_19C = 3;
                    func_80998704(this, play);
                    this->unk_21A = 5;
                    NvMmGs_Log("hit: a spin");
                    break;
            }
        }

        Collider_UpdateCylinder(&this->actor, &this->collider);
        CollisionCheck_SetAC(play, &play->colChkCtx, &this->collider.base);
        CollisionCheck_SetOC(play, &play->colChkCtx, &this->collider.base);
    } else {
        this->collider.base.acFlags &= ~AC_HIT;
    }

    this->actionFunc(this, play);
}

void NvMmGs_Update(Actor* thisx, PlayState* play) {
    NvMmGs* this = (NvMmGs*)thisx;
    Player* player = GET_PLAYER(play);

    if (Actor_ProcessTalkRequest(&this->actor, play)) {
        this->collider.base.acFlags &= ~AC_HIT;
        this->unk_19A |= 0x200;
        this->actionFunc = func_80997E4C; // (MM's func_80997DEC: its text was picked as offered)
        NvMmGs_Log(NvMmGs_TruthWorn(play) ? "talked to (the Mask of Truth on)" : "talked to");
    } else if ((this->actionFunc == func_80997D38) && (this->actor.params != ENGS_2) &&
               (this->actor.xzDistToPlayer <= 100.0f) && (player->stateFlags2 & PLAYER_STATE2_ATTEMPT_PLAY_FOR_ACTOR)) {
        // (MM's Actor_OcarinaInteractionAccepted: OoT's staff out for it, as OoT's stones)
        this->unk_19A |= 0x200;
        this->collider.base.acFlags &= ~AC_HIT;
        func_8010BD58(play, OCARINA_ACTION_FREE_PLAY);
        this->ocarina = 1;
        this->actionFunc = func_8099807C;
    } else {
        s16 screenPosX;
        s16 screenPosY;

        if ((this->actor.flags & ACTOR_FLAG_INSIDE_CULLING_VOLUME) || (this->unk_19A & 0x100) ||
            (this->unk_19A & 0x200)) {
            func_80999BC8(this, play);
            Actor_GetScreenPos(play, &this->actor, &screenPosX, &screenPosY);
            if ((this->actor.xyzDistToPlayerSq > SQ(400.0f)) || (screenPosX < 0) || (screenPosX > SCREEN_WIDTH) ||
                (screenPosY < 0) || (screenPosY > SCREEN_HEIGHT)) {
                // (MM's motion blur off)
            } else if (this->quakeY > 0) {
                Actor_RequestQuakeAndRumble(&this->actor, play, this->quakeY, this->quakeDuration);
            }
        }

        if (this->unk_200 < 1.0f) {
            if (this->unk_19A & 4) {
                Math_StepToF(&this->unk_200, 1.0f, 0.06f);
            } else {
                Math_StepToF(&this->unk_200, 1.0f, 0.02f);
            }
            func_80997AFC(this->unk_194, &this->unk_1F7);
            this->unk_1FA.r = this->unk_1F4.r + (this->unk_1F7.r - this->unk_1F4.r) * this->unk_200;
            this->unk_1FA.g = this->unk_1F4.g + (this->unk_1F7.g - this->unk_1F4.g) * this->unk_200;
            this->unk_1FA.b = this->unk_1F4.b + (this->unk_1F7.b - this->unk_1F4.b) * this->unk_200;
            if (this->unk_200 >= 1.0f) {
                this->unk_1F4 = this->unk_1FA;
            }
        }

        if (this->quakeY > 0) {
            this->quakeY = 0;
        }
    }
}

void NvMmGs_Draw(Actor* thisx, PlayState* play) {
    NvMmGs* this = (NvMmGs*)thisx;
    u32 frames;

    if (this->unk_19A & 8) {
        return;
    }

    OPEN_DISPS(play->state.gfxCtx);

    frames = play->gameplayFrames;

    Gfx_SetupDL_25Opa(play->state.gfxCtx);
    Matrix_Push();

    if (this->unk_19A & 1) {
        Matrix_RotateY(BINANG_TO_RAD(this->unk_19E[0].y), MTXMODE_APPLY);
        Matrix_RotateX(BINANG_TO_RAD(this->unk_19E[0].x), MTXMODE_APPLY);
        Matrix_RotateZ(BINANG_TO_RAD(this->unk_19E[0].z), MTXMODE_APPLY);
        Matrix_Scale(this->unk_1B0[0].x, this->unk_1B0[0].y, this->unk_1B0[0].z, MTXMODE_APPLY);
        Matrix_RotateY(BINANG_TO_RAD(this->unk_19E[1].y), MTXMODE_APPLY);
        Matrix_RotateX(BINANG_TO_RAD(this->unk_19E[1].x), MTXMODE_APPLY);
        Matrix_RotateZ(BINANG_TO_RAD(this->unk_19E[1].z), MTXMODE_APPLY);
    }

    gSPMatrix(POLY_OPA_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    gSPDisplayList(POLY_OPA_DISP++, GS("gGossipStoneMaterialDL"));
    gDPSetPrimColor(POLY_OPA_DISP++, 0, 0, this->unk_1FA.r, this->unk_1FA.g, this->unk_1FA.b, 255);
    gSPDisplayList(POLY_OPA_DISP++, GS("gGossipStoneDL"));
    gSPDisplayList(POLY_OPA_DISP++, GS("gGossipStoneBottomModelDL"));

    Matrix_Pop();

    if (this->unk_19A & 2) { // blazing
        Gfx_SetupDL_25Xlu(play->state.gfxCtx);
        Matrix_ReplaceRotation(&play->billboardMtxF);
        Matrix_Scale(0.05f, -0.05f, 1.0f, MTXMODE_APPLY);

        gSPMatrix(POLY_XLU_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
        gSPSegment(POLY_XLU_DISP++, 0x08,
                   Gfx_TwoTexScroll(play->state.gfxCtx, 0, 0, 0, 0x20, 0x40, 1, 0, (-frames * 20) & 0x1FF, 0x20,
                                    0x80));
        gDPSetPrimColor(POLY_XLU_DISP++, 0x80, 0x80, 255, 255, 0, 255);
        gDPSetEnvColor(POLY_XLU_DISP++, 255, 0, 0, 0);
        gSPDisplayList(POLY_XLU_DISP++, KEEP("gEffFire1DL"));
    }

    CLOSE_DISPS(play->state.gfxCtx);
}
