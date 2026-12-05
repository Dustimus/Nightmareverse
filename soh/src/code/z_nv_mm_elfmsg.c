/*
 * Nightmareverse: Tatl's hints (Elf_Msg2, MM id 0x0C6; Elf_Msg6, MM id 0x232), ported closely
 * (mm/README.md "The field's other actors"). OoT's Navi stands in for Tatl, as she does in Termina.
 * - Elf_Msg2: a spot Tatl can be asked about with C-Up once it's targeted (its text 0x200 + params & 0xFF),
 *   gone once its switch flag (or the one in its rot.y) is set; with a cutscene, it plays while she talks.
 * - Elf_Msg6: a box Link walks into (100 units wide and high a scale step): by type, Tatl's reminders of
 *   the next boss (0), a cutscene played once (1), the clock tower's (2), the Zora's (3), and her other
 *   hints (4, 5 and 6: the field's own four, about Romani Ranch, gone once Link knows Epona's Song).
 * Tatl's text ids go through OoT's Navi, whose s16 can't hold MM's (0xB000 + id): they're handed over as
 * 0x7000 | id and turned back into MM's by NvMm_NaviTextId (z_player.c's one-line hook). MM's hints are all
 * 0x2XX, which neither game forces: Navi calls out and C-Up hears them.
 */
#include "global.h"
#include <stdio.h>
#include <stdlib.h>
#include "overlays/actors/ovl_En_Elf/z_en_elf.h"
#include "z_nv_mm_csmgr.h"

#define NV_MM_TEXT(id) (0xB000 + (id))
#define NV_MM_NAVI_TEXT(id) (0x7000 | ((id) & 0xFFF))

s32 NvMm_CheckWeekEvent(s32 flag);
void NvMm_SetWeekEvent(s32 flag);
s32 NvMmItem_Check(s32 item);
s32 NvMmItem_HasQuest(s32 quest);

#define MM_WE(byte, bit) (((byte) << 8) | (bit))
#define MM_ITEM_OCARINA_OF_TIME 0x00
#define MM_ITEM_HOOKSHOT 0x0F
#define MM_ITEM_MASK_DEKU 0x32
#define MM_ITEM_MASK_ZORA 0x34
#define MM_QUEST_REMAINS_ODOLWA 0
#define MM_QUEST_REMAINS_GOHT 1
#define MM_QUEST_REMAINS_GYORG 2
#define MM_QUEST_REMAINS_TWINMOLD 3
#define MM_QUEST_SONG_EPONA 0xE

/** The MM text Navi is to say: an id handed over by Tatl's hints (0x7000 | MM's id), else OoT's own. */
u16 NvMm_NaviTextId(s32 id) {
    if ((id & 0xF000) == 0x7000) {
        return NV_MM_TEXT(id & 0xFFF);
    }
    return id;
}

static void NvMmElfMsg_Log(const char* who, s32 textId) {
    if (getenv("NV_LOG") != NULL) {
        printf("NVMM Tatl's hint: %s (text 0x%X)\n", who, textId);
        fflush(stdout);
    }
}

static s32 NvMmElfMsg_SwitchSet(PlayState* play, s32 flag) {
    return (flag >= 0) && (flag < 0x7F) && Flags_GetSwitch(play, flag);
}

static void NvMmElfMsg_SetSwitch(PlayState* play, s32 flag) {
    if ((flag >= 0) && (flag < 0x7F)) {
        Flags_SetSwitch(play, flag);
    }
}

/* ---------------------------------------------------------------------------------------------- */
/* Elf_Msg2                                                                                        */

#define ELFMSG2_GET_SWITCH_FLAG(thisx) (((thisx)->params >> 8) & 0x7F)
#define ELFMSG2_GET_FF(thisx) ((thisx)->params & 0xFF)

struct NvMmElfMsg2;
typedef void (*NvMmElfMsg2ActionFunc)(struct NvMmElfMsg2*, PlayState*);

typedef struct NvMmElfMsg2 {
    Actor actor;
    NvMmElfMsg2ActionFunc actionFunc;
    s16 csId; // (MM's actor->csId)
    u16 mmTextId;
} NvMmElfMsg2;

const size_t gNvMmElfMsg2Size = sizeof(NvMmElfMsg2);

static void func_8096EF98(NvMmElfMsg2* this, PlayState* play);
static void func_8096EFD0(NvMmElfMsg2* this, PlayState* play);

/** MM's func_8096EC4C: gone with what it's tied to. */
static s32 func_8096EC4C(NvMmElfMsg2* this, PlayState* play) {
    if ((this->actor.home.rot.y > 0) && (this->actor.home.rot.y <= 0x80) &&
        NvMmElfMsg_SwitchSet(play, this->actor.home.rot.y - 1)) {
        NvMmElfMsg_SetSwitch(play, ELFMSG2_GET_SWITCH_FLAG(&this->actor));
        Actor_Kill(&this->actor);
        return true;
    }
    if (this->actor.home.rot.y == 129) {
        if (Flags_GetClear(play, this->actor.room)) {
            NvMmElfMsg_SetSwitch(play, ELFMSG2_GET_SWITCH_FLAG(&this->actor));
            Actor_Kill(&this->actor);
            return true;
        }
    }
    if (ELFMSG2_GET_SWITCH_FLAG(&this->actor) == 0x7F) {
        return false;
    }
    if (NvMmElfMsg_SwitchSet(play, ELFMSG2_GET_SWITCH_FLAG(&this->actor))) {
        Actor_Kill(&this->actor);
        return true;
    }
    return false;
}

static void NvMmElfMsg2_Ready(NvMmElfMsg2* this) {
    this->actionFunc = func_8096EF98;
    this->actor.flags |= (ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_TALK_WITH_C_UP);
    this->mmTextId = ELFMSG2_GET_FF(&this->actor) + 0x200;
    this->actor.textId = NV_MM_TEXT(this->mmTextId);
}

void NvMmElfMsg2_Init(Actor* thisx, PlayState* play) {
    NvMmElfMsg2* this = (NvMmElfMsg2*)thisx;

    this->csId = NvMmCs_SpawningCsId();
    if (!func_8096EC4C(this, play)) {
        if ((this->actor.home.rot.x > 0) && (this->actor.home.rot.x < 8)) {
            this->actor.targetMode = this->actor.home.rot.x - 1; // (MM's attentionRangeType)
        }
        Actor_SetScale(&this->actor, 0.2f);
        this->actor.uncullZoneForward = 1000.0f; // (MM's cullingVolumeDistance)
        if (this->actor.home.rot.y < 0) {
            this->actionFunc = func_8096EFD0;
        } else {
            NvMmElfMsg2_Ready(this);
        }
        this->actor.shape.rot.x = this->actor.shape.rot.y = this->actor.shape.rot.z = 0;
        NvMmElfMsg_Log("a spot to ask about", this->mmTextId);
    }
}

void NvMmElfMsg2_Destroy(Actor* thisx, PlayState* play) {
}

static void func_8096EE64(NvMmElfMsg2* this, PlayState* play) {
    if (Actor_TextboxIsClosing(&this->actor, play)) {
        if ((this->csId != -1) && (NvMmCsMgr_GetCurrentCsId() == this->csId)) {
            NvMmCsMgr_Stop(this->csId);
        }
        if (this->actor.home.rot.z != 1) {
            Actor_Kill(&this->actor);
            NvMmElfMsg_SetSwitch(play, ELFMSG2_GET_SWITCH_FLAG(&this->actor));
            return;
        }
        this->actionFunc = func_8096EF98;
    } else if ((this->csId != -1) && (NvMmCsMgr_GetCurrentCsId() != this->csId)) {
        if (NvMmCsMgr_IsNext(this->csId)) {
            NvMmCsMgr_Start(this->csId, &this->actor);
        } else {
            NvMmCsMgr_Queue(this->csId);
        }
    }
}

static void func_8096EF98(NvMmElfMsg2* this, PlayState* play) {
    if (Actor_ProcessTalkRequest(&this->actor, play)) {
        NvMmElfMsg_Log("asked about", this->mmTextId);
        this->actionFunc = func_8096EE64;
    }
}

static void func_8096EFD0(NvMmElfMsg2* this, PlayState* play) {
    if ((this->actor.home.rot.y < 0) && (this->actor.home.rot.y >= -0x80) &&
        NvMmElfMsg_SwitchSet(play, -this->actor.home.rot.y - 1)) {
        NvMmElfMsg2_Ready(this);
    }
}

void NvMmElfMsg2_Update(Actor* thisx, PlayState* play) {
    NvMmElfMsg2* this = (NvMmElfMsg2*)thisx;

    if (!func_8096EC4C(this, play)) {
        this->actionFunc(this, play);
    }
}

/* ---------------------------------------------------------------------------------------------- */
/* Elf_Msg6                                                                                        */

#define ELFMSG6_GET_F(thisx) ((thisx)->params & 0xF)
#define ELFMSG6_GET_F0(thisx) (((thisx)->params & 0xF0) >> 4)
#define ELFMSG6_SWITCH_FLAG(thisx) (((thisx)->params & 0xFE00) >> 9)

struct NvMmElfMsg6;
typedef void (*NvMmElfMsg6ActionFunc)(struct NvMmElfMsg6*, PlayState*);

typedef struct NvMmElfMsg6 {
    Actor actor;
    NvMmElfMsg6ActionFunc actionFunc;
    s16 csId; // (MM's actor->csId)
    u16 mmTextId; // (MM's actor.textId: OoT's holds MM's as 0xB000 + id)
} NvMmElfMsg6;

const size_t gNvMmElfMsg6Size = sizeof(NvMmElfMsg6);

static void func_80BA1CF8(NvMmElfMsg6* this, PlayState* play);
static void func_80BA1E30(NvMmElfMsg6* this, PlayState* play);
static void func_80BA1F80(NvMmElfMsg6* this, PlayState* play);
static void func_80BA2038(NvMmElfMsg6* this, PlayState* play);
static void func_80BA2048(NvMmElfMsg6* this, PlayState* play);
static void func_80BA215C(NvMmElfMsg6* this, PlayState* play);
static void func_80BA21C4(NvMmElfMsg6* this, PlayState* play);

static void NvMmElfMsg6_SetText(NvMmElfMsg6* this, u16 mmTextId) {
    this->mmTextId = mmTextId;
    this->actor.textId = NV_MM_TEXT(mmTextId);
}

/** MM's func_80BA15A0: a boss's remains not yet remarked on. */
static s32 func_80BA15A0(void) {
    if (NvMmItem_HasQuest(MM_QUEST_REMAINS_ODOLWA) && !NvMm_CheckWeekEvent(MM_WE(87, 0x10))) {
        return true;
    }
    if (NvMmItem_HasQuest(MM_QUEST_REMAINS_GOHT) && !NvMm_CheckWeekEvent(MM_WE(87, 0x20))) {
        return true;
    }
    if (NvMmItem_HasQuest(MM_QUEST_REMAINS_GYORG) && !NvMm_CheckWeekEvent(MM_WE(87, 0x40))) {
        return true;
    }
    if (NvMmItem_HasQuest(MM_QUEST_REMAINS_TWINMOLD) && !NvMm_CheckWeekEvent(MM_WE(87, 0x80))) {
        return true;
    }
    return false;
}

static void func_80BA165C(void) {
    if (NvMmItem_HasQuest(MM_QUEST_REMAINS_ODOLWA)) {
        NvMm_SetWeekEvent(MM_WE(87, 0x10));
    }
    if (NvMmItem_HasQuest(MM_QUEST_REMAINS_GOHT)) {
        NvMm_SetWeekEvent(MM_WE(87, 0x20));
    }
    if (NvMmItem_HasQuest(MM_QUEST_REMAINS_GYORG)) {
        NvMm_SetWeekEvent(MM_WE(87, 0x40));
    }
    if (NvMmItem_HasQuest(MM_QUEST_REMAINS_TWINMOLD)) {
        NvMm_SetWeekEvent(MM_WE(87, 0x80));
    }
}

/** MM's func_80BA16F4: the reminder for where Link's at (true: none). */
static s32 func_80BA16F4(NvMmElfMsg6* this, PlayState* play) {
    if (!NvMm_CheckWeekEvent(MM_WE(31, 0x04)) && NvMmItem_Check(MM_ITEM_MASK_DEKU)) {
        NvMmElfMsg6_SetText(this, 0x216);
        return false;
    }
    if (!func_80BA15A0()) {
        return true;
    }
    if (!NvMmItem_HasQuest(MM_QUEST_REMAINS_ODOLWA)) {
        NvMmElfMsg6_SetText(this, 0x256);
        return false;
    }
    if (!NvMmItem_HasQuest(MM_QUEST_REMAINS_GOHT)) {
        NvMmElfMsg6_SetText(this, NvMm_CheckWeekEvent(MM_WE(31, 0x01)) ? 0x257 : 0x231);
        return false;
    }
    if (!NvMmItem_HasQuest(MM_QUEST_REMAINS_GYORG)) {
        NvMmElfMsg6_SetText(this, NvMm_CheckWeekEvent(MM_WE(31, 0x02)) ? 0x258 : 0x232);
        return false;
    }
    if (!NvMmItem_HasQuest(MM_QUEST_REMAINS_TWINMOLD)) {
        NvMmElfMsg6_SetText(this, NvMm_CheckWeekEvent(MM_WE(80, 0x04)) ? 0x259 : 0x233);
        return false;
    }
    return true;
}

void NvMmElfMsg6_Init(Actor* thisx, PlayState* play) {
    NvMmElfMsg6* this = (NvMmElfMsg6*)thisx;
    s32 switchFlag = ELFMSG6_SWITCH_FLAG(&this->actor);

    this->csId = NvMmCs_SpawningCsId();
    Actor_SetScale(&this->actor, 1.0f);
    this->actor.uncullZoneForward = 1000.0f; // (MM's cullingVolumeDistance)
    if (ABS(this->actor.home.rot.x) == 0) {
        this->actor.scale.z = 0.4f;
        this->actor.scale.x = 0.4f;
    } else {
        this->actor.scale.x = this->actor.scale.z = ABS(this->actor.home.rot.x) * 0.04f;
    }
    if (this->actor.home.rot.z == 0) {
        this->actor.scale.y = 0.4f;
    } else {
        this->actor.scale.y = this->actor.home.rot.z * 0.04f;
    }
    this->actor.shape.rot.x = this->actor.shape.rot.y = this->actor.shape.rot.z = 0;

    switch (ELFMSG6_GET_F(&this->actor)) {
        case 0:
            this->actionFunc = func_80BA1E30;
            if (func_80BA16F4(this, play)) {
                Actor_Kill(&this->actor);
                return;
            }
            break;

        case 1:
            this->actionFunc = func_80BA1F80;
            if ((this->csId == -1) || ((switchFlag != 0x7F) && NvMmElfMsg_SwitchSet(play, switchFlag))) {
                Actor_Kill(&this->actor);
                return;
            }
            switch (ELFMSG6_GET_F0(&this->actor)) {
                case 0:
                    if (!NvMmItem_Check(MM_ITEM_HOOKSHOT)) {
                        Actor_Kill(&this->actor);
                        return;
                    }
                    break;
                case 1:
                    if (NvMm_CheckWeekEvent(MM_WE(83, 0x02))) {
                        Actor_Kill(&this->actor);
                        return;
                    }
                    break;
            }
            break;

        case 2:
            if (NvMmItem_Check(MM_ITEM_OCARINA_OF_TIME)) {
                Actor_Kill(&this->actor);
                return;
            }
            if (NvMm_CheckWeekEvent(MM_WE(8, 0x40))) { // (WEEKEVENTREG_CLOCK_TOWER_OPENED)
                if (NvMm_CheckWeekEvent(MM_WE(88, 0x20))) {
                    Actor_Kill(&this->actor);
                    return;
                }
                NvMmElfMsg6_SetText(this, 0x25B);
            } else {
                if (!NvMm_CheckWeekEvent(MM_WE(74, 0x20)) || NvMm_CheckWeekEvent(MM_WE(79, 0x10))) {
                    Actor_Kill(&this->actor);
                    return;
                }
                NvMmElfMsg6_SetText(this, 0x224);
            }
            this->actionFunc = func_80BA1CF8;
            break;

        case 3:
            if (((switchFlag != 0x7F) && NvMmElfMsg_SwitchSet(play, switchFlag)) ||
                NvMm_CheckWeekEvent(MM_WE(88, 0x10)) || NvMm_CheckWeekEvent(MM_WE(91, 0x01)) ||
                NvMmItem_Check(MM_ITEM_MASK_ZORA)) {
                Actor_Kill(&this->actor);
                return;
            }
            this->actionFunc = func_80BA2048;
            NvMmElfMsg6_SetText(this, 0x24D);
            break;

        case 4:
            this->actionFunc = func_80BA215C;
            NvMmElfMsg6_SetText(this, 0x255);
            break;

        case 5:
            this->actionFunc = func_80BA21C4;
            NvMmElfMsg6_SetText(this, 0x25E);
            break;

        case 6:
            this->actionFunc = func_80BA21C4;
            NvMmElfMsg6_SetText(this, 0x25F);
            break;

        default:
            this->actionFunc = func_80BA2038;
            break;
    }
    if (getenv("NV_LOG") != NULL) {
        printf("NVMM Tatl's hint: a box (type %d, text 0x%X, %.0f wide, %.0f high)\n", ELFMSG6_GET_F(&this->actor),
               this->mmTextId, 100.0f * this->actor.scale.x, 100.0f * this->actor.scale.y);
        fflush(stdout);
    }
}

void NvMmElfMsg6_Destroy(Actor* thisx, PlayState* play) {
}

/** MM's func_80BA1C00: Link in its box. */
static s32 func_80BA1C00(NvMmElfMsg6* this) {
    return (this->actor.xzDistToPlayer < (100.0f * this->actor.scale.x)) &&
           ((this->actor.yDistToPlayer >= 0.0f) && (this->actor.yDistToPlayer < (100.0f * this->actor.scale.y)));
}

/** MM's player->tatlTextId and Tatl's elfMsg: Navi's (OoT's naviTextId, every frame it's wanted). MM's
 * negative ids (its "said at once" form) are 0x2XX here, which neither game says at once: as positive. */
static void NvMmElfMsg6_CallTatl(NvMmElfMsg6* this, PlayState* play, s32 mmTextId) {
    Player* player = GET_PLAYER(play);
    EnElf* navi = (EnElf*)player->naviActor;

    if (navi == NULL) {
        return;
    }
    player->naviTextId = NV_MM_NAVI_TEXT(ABS(mmTextId));
    navi->elfMsg = (ElfMsg*)&this->actor;
}

static void func_80BA1C88(NvMmElfMsg6* this, PlayState* play, s16 arg2) {
    NvMmElfMsg6_CallTatl(this, play, arg2);
}

static s32 NvMmElfMsg6_Heard(NvMmElfMsg6* this, PlayState* play) {
    if (Actor_ProcessTalkRequest(&this->actor, play)) {
        NvMmElfMsg_Log("Tatl says", this->mmTextId);
        return true;
    }
    return false;
}

static void func_80BA1CF8(NvMmElfMsg6* this, PlayState* play) {
    Player* player = GET_PLAYER(play);

    if (player->naviActor == NULL) {
        return;
    }
    if (NvMmElfMsg6_Heard(this, play)) {
        switch (this->mmTextId) {
            case 0x224:
                NvMm_SetWeekEvent(MM_WE(79, 0x10));
                break;
            case 0x25B:
                NvMm_SetWeekEvent(MM_WE(88, 0x20));
                break;
        }
        Actor_Kill(&this->actor);
        return;
    }
    if ((this->mmTextId == 0x224) && NvMm_CheckWeekEvent(MM_WE(8, 0x40))) {
        NvMmElfMsg6_SetText(this, 0x25B);
    } else if (func_80BA1C00(this) && (player->actor.speedXZ > 1.0f)) {
        NvMmElfMsg6_CallTatl(this, play, -this->mmTextId);
    }
}

static void func_80BA1E30(NvMmElfMsg6* this, PlayState* play) {
    Player* player = GET_PLAYER(play);

    if (player->naviActor == NULL) {
        return;
    }
    if (NvMmElfMsg6_Heard(this, play)) {
        switch (this->mmTextId) {
            case 0x216:
                NvMm_SetWeekEvent(MM_WE(31, 0x04));
                break;
            case 0x231:
                NvMm_SetWeekEvent(MM_WE(31, 0x01));
                break;
            case 0x232:
                NvMm_SetWeekEvent(MM_WE(31, 0x02));
                break;
            case 0x233:
                NvMm_SetWeekEvent(MM_WE(80, 0x04));
                break;
        }
        func_80BA165C();
        Actor_Kill(&this->actor);
        return;
    }
    if (func_80BA1C00(this) && (player->actor.speedXZ > 1.0f)) {
        NvMmElfMsg6_CallTatl(this, play, -this->mmTextId);
    }
}

/** Type 1: its cutscene, played once Link walks in. */
static void func_80BA1F80(NvMmElfMsg6* this, PlayState* play) {
    if ((ELFMSG6_GET_F0(&this->actor) == 1) && NvMm_CheckWeekEvent(MM_WE(83, 0x02))) {
        Actor_Kill(&this->actor);
        return;
    }
    if (func_80BA1C00(this)) {
        if (NvMmCsMgr_IsNext(this->csId)) {
            NvMmCsMgr_StartWithPlayerCs(this->csId, NULL);
            NvMmElfMsg_SetSwitch(play, ELFMSG6_SWITCH_FLAG(&this->actor));
            NvMmElfMsg_Log("a cutscene", this->csId);
            Actor_Kill(&this->actor);
            return;
        }
        NvMmCsMgr_Queue(this->csId);
    }
}

static void func_80BA2038(NvMmElfMsg6* this, PlayState* play) {
}

static void func_80BA2048(NvMmElfMsg6* this, PlayState* play) {
    if (NvMmElfMsg6_Heard(this, play)) {
        // (MM: Tatl's unk_264 |= 0x20, her flying back to Link; OoT's Navi does so herself)
        NvMmElfMsg_SetSwitch(play, ELFMSG6_SWITCH_FLAG(&this->actor));
        Actor_Kill(&this->actor);
        return;
    }
    if (((ELFMSG6_SWITCH_FLAG(&this->actor) != 0x7F) && NvMmElfMsg_SwitchSet(play, ELFMSG6_SWITCH_FLAG(&this->actor))) ||
        NvMm_CheckWeekEvent(MM_WE(88, 0x10)) || NvMm_CheckWeekEvent(MM_WE(91, 0x01)) ||
        NvMmItem_Check(MM_ITEM_MASK_ZORA)) {
        Actor_Kill(&this->actor);
        return;
    }
    if (func_80BA1C00(this)) {
        func_80BA1C88(this, play, 0x24D);
    }
}

static void func_80BA215C(NvMmElfMsg6* this, PlayState* play) {
    if (NvMmElfMsg6_Heard(this, play)) {
        Actor_Kill(&this->actor);
        return;
    }
    if (func_80BA1C00(this)) {
        func_80BA1C88(this, play, -this->mmTextId);
    }
}

static void func_80BA21C4(NvMmElfMsg6* this, PlayState* play) {
    if (NvMmElfMsg6_Heard(this, play)) {
        NvMmElfMsg_SetSwitch(play, ELFMSG6_SWITCH_FLAG(&this->actor));
        Actor_Kill(&this->actor);
        return;
    }
    if (((ELFMSG6_SWITCH_FLAG(&this->actor) != 0x7F) && NvMmElfMsg_SwitchSet(play, ELFMSG6_SWITCH_FLAG(&this->actor))) ||
        NvMmItem_HasQuest(MM_QUEST_SONG_EPONA)) {
        Actor_Kill(&this->actor);
        return;
    }
    if (func_80BA1C00(this)) {
        func_80BA1C88(this, play, this->mmTextId);
    }
}

void NvMmElfMsg6_Update(Actor* thisx, PlayState* play) {
    NvMmElfMsg6* this = (NvMmElfMsg6*)thisx;

    this->actionFunc(this, play);
}
