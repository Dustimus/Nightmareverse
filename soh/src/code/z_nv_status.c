/*
 * Nightmareverse: RE1's status screen, in the pause menu's map page while Link is in the mansion
 * (re1/README.md, "Items": the dungeon map's place, and the page the pause menu opens on there).
 *
 * RE1's layout in RE1's own pictures (re1/tools/soh_ui.py, from the player's files): the tabs
 * (Map, File, Exit) along the top, the face (the user's Link portrait) and Jill's condition, the equipped weapon, and her 2 x 4
 * slots (z_nv_items.c) with RE1's cursor and counts. A on an item opens RE1's action box: Equip
 * (weapons), Use (the heals, by RE1's rules), Check, Combine (then the second item: RE1's herb
 * mixes). The File tab lists the files read (z_nv_files.c). Drawn flat over the page once it has
 * turned to face the player; the page itself keeps OoT's frame.
 */
#include "global.h"
#include "soh/ResourceManagerHelpers.h"
#include <libultraship/bridge/resourcebridge.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "z_nv_log.h"

#define NV_ST_SLOTS 8
#define NV_ST_COLS 2
#define NV_ST_ICON_W 40
#define NV_ST_ICON_H 30
#define NV_ST_X(i) (198 + ((i) % NV_ST_COLS) * 42) // a slot's corner (screen pixels), RE1's 2 x 4
#define NV_ST_Y(i) (64 + ((i) / NV_ST_COLS) * 31)

s32 NvItems_Slot(s32 i, s32* qty);
const char* NvItems_Name(s32 id);
s32 NvItems_Use(PlayState* play, s32 i);
const char* NvText_Get(s32 kind, s32 i);

/**
 * RE1's refusal for Use on item id (menu_item_use_item: shared message 0x37 + the item's kind,
 * g_ItemImageLookupTable's bounds): "You can't use this alone." for ammo, the chemicals' mixing
 * hint, "You don't need to use this item at the moment." for a heal at full health, else
 * "You can't use it here.". `fallback` without the executable's text.
 */
static const char* NvSt_UseRefusal(s32 id, const char* fallback) {
    static const u8 sBound[10] = { 0x0B, 0x13, 0x14, 0x1B, 0x33, 0x3D, 0x3E, 0x41, 0x4C, 0x4C };
    s32 k = 9;
    const char* t;

    while ((k >= 0) && (id < sBound[k])) {
        k--;
    }
    t = (k >= 0) ? NvText_Get(0, 0x37 + k) : NULL;
    return ((t != NULL) && (t[0] != '\0')) ? t : fallback;
}

s32 NvItems_CheckOpen(s32 i);

/** RE1's description of item id (Check), or NULL. */
static const char* NvSt_Description(s32 id) {
    const char* t = NvText_Get(2, id - 1);

    return ((t != NULL) && (t[0] != '\0')) ? t : NULL;
}
s32 NvItems_Combine(s32 a, s32 b);
s32 NvItems_CombineHerbs(s32 a, s32 b);
s32 NvItems_CombineAfter(void);
s32 NvItems_Combinable(s32 id);

/** RE1's shared message id (0xF2 ...: its exe's text), else the fallback. */
static const char* NvSt_Message(s32 id, const char* fallback) {
    const char* t = NvText_Get(0, id & 0x3F);

    return ((t != NULL) && (t[0] != '\0')) ? t : fallback;
}

// NV_ST_ASK: RE1's herb question (Yes / No); NV_ST_MESSAGE: one of its messages, until A
typedef enum { NV_ST_BROWSE, NV_ST_ACTIONS, NV_ST_COMBINE, NV_ST_FILES, NV_ST_MAP, NV_ST_ASK, NV_ST_MESSAGE } NvStMode;

// after a message (NV_ST_MESSAGE): what comes next
typedef enum { NV_ST_THEN_BROWSE, NV_ST_THEN_COMBINE, NV_ST_THEN_CLOSE } NvStThen;

/** RE1's item icons ("re1/ui/icons", re1/tools/soh_ui.py): "RICN", u16 count, w, h, RGBA5551. */
static const u8* NvSt_Icons(void) {
    static const u8* sIcons;
    static s32 sTried;

    if (!sTried) {
        sTried = true;
        if (ResourceMgr_FileExists("re1/ui/icons")) {
            sIcons = (const u8*)ResourceGetDataByName("re1/ui/icons");
            if ((sIcons != NULL) && (memcmp(sIcons, "RICN", 4) != 0)) {
                sIcons = NULL;
            }
        }
    }
    return sIcons;
}

// each item's icon in ITEM_ALL.PIX: RE1's item record byte 1, less one (MenuData.cpp
// g_ItemMaxQty / g_ItemImageLookupTable: the Pythons share one, so do the grenade launcher's loads)
static const u8 sNvStIconOf[] = {
    255, 0, 1, 2, 3, 3, 4, 5, 5, 5, 6, 7, 8, 9, 10, 11,
    12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27,
    28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43,
    44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59,
    60, 61, 62, 63, 64, 65, 66, 67, 68, 69, 70, 71, 72, 73,
};

/** Item id's icon (GameStart.cpp LoadItemImage), or NULL. */
static const u16* NvSt_Icon(s32 id) {
    const u8* d = NvSt_Icons();
    u16 count;

    s32 k;

    if ((d == NULL) || (id <= 0) || (id >= (s32)ARRAY_COUNT(sNvStIconOf))) {
        return NULL;
    }
    k = sNvStIconOf[id];
    memcpy(&count, d + 4, 2);
    if (k >= count) {
        return NULL;
    }
    return (const u16*)(d + 10 + k * NV_ST_ICON_W * NV_ST_ICON_H * 2);
}

// RE1's status pictures ("re1/ui/status", re1/tools/soh_ui.py STATUS_SPRITES, in this order)
typedef enum {
    NV_SPR_TABS,     // Map, Radio, File, Exit, the blank: 48 x 16 each, one under another
    NV_SPR_TAB_CUR,  // the tab cursor
    NV_SPR_ACTIONS,  // Equip, Use, Check, Combn: 48 x 24 each
    NV_SPR_ACT_CUR,  // the action cursor
    NV_SPR_COND,     // the condition words, 32 x 8 each
    NV_SPR_DIGITS,   // 0-9, 8 x 8 each
    NV_SPR_SLOT_CUR, // the slot cursor
    NV_SPR_SLOT_CUR2,
    NV_SPR_INFINITE,
    NV_SPR_SLOT,     // an item slot's background
    NV_SPR_FACE,     // the face (Link's portrait, or Jill's)
    NV_SPR_MAX
} NvStSprite;

typedef struct {
    u16 w, h;
    const u16* px;
} NvStPic;

static NvStPic sNvStPics[NV_SPR_MAX];

static s32 NvSt_Pics(void) {
    static s32 sState; // 0 untried, 1 loaded, -1 missing

    if (sState == 0) {
        const u8* d;
        u16 count;
        s32 k;
        s32 p = 6;

        sState = -1;
        if (!ResourceMgr_FileExists("re1/ui/status")) {
            return false;
        }
        d = (const u8*)ResourceGetDataByName("re1/ui/status");
        if ((d == NULL) || (memcmp(d, "RSPR", 4) != 0)) {
            return false;
        }
        memcpy(&count, d + 4, 2);
        if (count < NV_SPR_MAX) {
            return false;
        }
        for (k = 0; k < NV_SPR_MAX; k++) {
            memcpy(&sNvStPics[k].w, d + p, 2);
            memcpy(&sNvStPics[k].h, d + p + 2, 2);
            sNvStPics[k].px = (const u16*)(d + p + 4);
            p += 4 + sNvStPics[k].w * sNvStPics[k].h * 2;
        }
        sState = 1;
    }
    return sState > 0;
}

/** Draw rows [row, row + rows) of a picture made of rowH-pixel rows at (x, y), tinted. */
static void NvSt_Pic(Gfx** gfxP, s32 pic, s32 row, s32 rows, s32 rowH, s32 x, s32 y, u8 shade, u8 alpha) {
    Gfx* gfx = *gfxP;
    const NvStPic* sp = &sNvStPics[pic];
    s32 h = (rowH > 0) ? rows * rowH : sp->h;
    const u16* px = sp->px + ((rowH > 0) ? row * rowH * sp->w : 0);

    s32 strip = MAX(1, 4096 / (sp->w * 2)); // rows per load: one texture load holds 4 KB
    s32 r;

    gDPSetPrimColor(gfx++, 0, 0, shade, shade, shade, alpha);
    for (r = 0; r < h; r += strip) {
        s32 n = MIN(strip, h - r);

        gDPLoadTextureBlock(gfx++, px + r * sp->w, G_IM_FMT_RGBA, G_IM_SIZ_16b, sp->w, n, 0,
                            G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK,
                            G_TX_NOLOD, G_TX_NOLOD);
        gSPTextureRectangle(gfx++, x << 2, (y + r) << 2, (x + sp->w) << 2, (y + r + n) << 2, G_TX_RENDERTILE, 0,
                            0, 1 << 10, 1 << 10);
    }
    *gfxP = gfx;
}

/** One row of a picture drawn dw pixels wide (squeezed or stretched across). */
static void NvSt_PicW(Gfx** gfxP, s32 pic, s32 row, s32 rowH, s32 x, s32 y, s32 dw, u8 shade, u8 alpha) {
    Gfx* gfx = *gfxP;
    const NvStPic* sp = &sNvStPics[pic];
    const u16* px = sp->px + row * rowH * sp->w;
    s32 strip = MAX(1, 4096 / (sp->w * 2));
    s32 r;

    gDPSetPrimColor(gfx++, 0, 0, shade, shade, shade, alpha);
    for (r = 0; r < rowH; r += strip) {
        s32 n = MIN(strip, rowH - r);

        gDPLoadTextureBlock(gfx++, px + r * sp->w, G_IM_FMT_RGBA, G_IM_SIZ_16b, sp->w, n, 0,
                            G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK,
                            G_TX_NOLOD, G_TX_NOLOD);
        gSPTextureRectangle(gfx++, x << 2, (y + r) << 2, (x + dw) << 2, (y + r + n) << 2, G_TX_RENDERTILE, 0, 0,
                            (sp->w << 10) / dw, 1 << 10);
    }
    *gfxP = gfx;
}

static void NvSt_Icon16(Gfx** gfxP, const u16* icon, s32 x, s32 y) {
    Gfx* gfx = *gfxP;

    gDPSetPrimColor(gfx++, 0, 0, 255, 255, 255, 255);
    gDPLoadTextureBlock(gfx++, icon, G_IM_FMT_RGBA, G_IM_SIZ_16b, NV_ST_ICON_W, NV_ST_ICON_H, 0,
                        G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD,
                        G_TX_NOLOD);
    gSPTextureRectangle(gfx++, x << 2, y << 2, (x + NV_ST_ICON_W) << 2, (y + NV_ST_ICON_H) << 2, G_TX_RENDERTILE,
                        0, 0, 1 << 10, 1 << 10);
    *gfxP = gfx;
}

/** An item's count in RE1's digits under its icon (display_item_qty: ammo counts, not weapons'). */
static void NvSt_Count(Gfx** gfxP, s32 id, s32 qty, s32 x, s32 y) {
    char buf[4];
    s32 k;

    if ((qty <= 1) && (id > 0x0A)) {
        return;
    }
    snprintf(buf, sizeof(buf), "%d", (int)MIN(qty, 999));
    x += NV_ST_ICON_W - 2 - 8 * (s32)strlen(buf);
    for (k = 0; buf[k] != '\0'; k++) {
        NvSt_Pic(gfxP, NV_SPR_DIGITS, buf[k] - '0', 1, 8, x + k * 8, y + 20, 255, 255);
    }
}

// the page's layout (screen pixels; GfxPrint's text grid is 8), inside the map page's border
#define NV_ST_PANEL_X 36
#define NV_ST_PANEL_Y 60
#define NV_ST_TAB_W 37                  // (RE1's 48-wide tabs, four of them narrowed to fit left of the slots)
#define NV_ST_TAB_X(t) (42 + (t) * (NV_ST_TAB_W + 2))
#define NV_ST_TAB_Y 64
#define NV_ST_FACE_X 42
#define NV_ST_FACE_Y 86
#define NV_ST_EQ_X 42
#define NV_ST_EQ_Y 122
#define NV_ST_ACT_X 140
#define NV_ST_ACT_Y 86

// RE1's tabs in its order (g_MenuTabActions: Map, File, Radio, Exit), and their rows in the tab
// picture (Map, Radio, File, Exit; then the blank plate RE1 shows in the radio's place before she
// has it)
typedef enum { NV_TAB_MAP, NV_TAB_FILE, NV_TAB_RADIO, NV_TAB_EXIT, NV_TAB_COUNT } NvStTab;
static const u8 sNvStTabRow[NV_TAB_COUNT] = { 0, 2, 1, 3 };
#define NV_ST_TAB_RADIO_OFF 4

/** RE1's radio: hers once bank 0 flag 0x7F is up (menu_init: DAT_00ae9f1f, Jill's case). */
static s32 NvSt_HasRadio(void) {
    s32 NvFlags_Test(s32 bank, s32 bit);

    return NvFlags_Test(0, 0x7F);
}

// the item actions, RE1's box: Equip only for what can be equipped (the box then starts at Use)
typedef enum { NV_ACT_EQUIP, NV_ACT_USE, NV_ACT_CHECK, NV_ACT_COMBINE, NV_ACT_COUNT } NvStAction;
static const char* sNvStActions[] = { "Equip", "Use", "Check", "Combine" };

s32 NvItems_Equippable(s32 id);
s32 NvItems_Equipped(void);
s32 NvItems_ToggleEquip(s32 i);
s32 NvItems_EquipTo(s32 i, s32 btn);
s32 NvFiles_Count(void);
void NvFiles_Open(PlayState* play, s32 k);
const char* NvFiles_Name(s32 k);
s32 NvFiles_Reading(void);
s32 NvFiles_Update(Input* input, s32 stickX);
Gfx* NvFiles_Draw(Gfx* gfx);
s32 NvMap_Ready(void);
void NvMap_Open(void);
s32 NvMap_Update(s8 dir, s32 pressA, s32 pressB);
Gfx* NvMap_Draw(Gfx* gfx);

#define NV_ST_TABS_ROW NV_ST_SLOTS // the cursor on the tabs

static s32 sNvStCursor;
static s32 sNvStTab;
static s32 sNvStMode;
static s32 sNvStAction;      // the action box's cursor (an NvStAction)
static s32 sNvStFileTop;     // the files list's first row shown (it scrolls, NV_ST_FILE_ROWS at a time)

#define NV_ST_FILE_ROWS 7 // (the dark panel between the portrait and the grid: 14-pixel rows 15 apart)
#define NV_ST_FILE_X 120
#define NV_ST_FILE_Y 88
static s32 sNvStFirst;       // Combine: the first item's slot
static s32 sNvStThen;        // NV_ST_MESSAGE: an NvStThen
static char sNvStLine[200];  // the message line (RE1's descriptions run to a few lines)
static s8 sNvStHeld;         // the stick's last direction (moves happen on a new push)

/** Whether the pause menu shows RE1's screen: Link is in one of RE1's rooms. */
s32 NvStatus_InMansion(PlayState* play) {
    return NvRe1_IsScene(play->sceneNum);
}

static void NvSt_Rect(Gfx** gfxP, s32 x, s32 y, s32 w, s32 h, u8 r, u8 g, u8 b, u8 a) {
    Gfx* gfx = *gfxP;

    gDPSetPrimColor(gfx++, 0, 0, r, g, b, a);
    gDPFillRectangle(gfx++, x, y, x + w, y + h);
    *gfxP = gfx;
}

void NvSound_Menu(u16 sfx);

static void NvSt_Sfx(u16 sfx) {
    NvSound_Menu(sfx); // RE1's own (z_nv_sound.c)
}

/** One push of the stick or D-pad: 1 left, 2 right, 3 up, 4 down, 0 none. */
static s8 NvSt_Dir(PlayState* play) {
    PauseContext* pauseCtx = &play->pauseCtx;
    Input* input = &play->state.input[0];
    s8 dir = 0;

    if (pauseCtx->stickRelX < -30) {
        dir = 1;
    } else if (pauseCtx->stickRelX > 30) {
        dir = 2;
    } else if (pauseCtx->stickRelY > 30) {
        dir = 3;
    } else if (pauseCtx->stickRelY < -30) {
        dir = 4;
    }
    if (CHECK_BTN_ALL(input->press.button, BTN_DLEFT)) {
        dir = 1, sNvStHeld = 0;
    } else if (CHECK_BTN_ALL(input->press.button, BTN_DRIGHT)) {
        dir = 2, sNvStHeld = 0;
    } else if (CHECK_BTN_ALL(input->press.button, BTN_DUP)) {
        dir = 3, sNvStHeld = 0;
    } else if (CHECK_BTN_ALL(input->press.button, BTN_DDOWN)) {
        dir = 4, sNvStHeld = 0;
    }
    if (dir == sNvStHeld) {
        return 0;
    }
    sNvStHeld = dir;
    return dir;
}

/** The slots, and above them the tabs (only while choosing an item, not a second one). */
static void NvSt_MoveCursor(s8 dir, s32 tabs) {
    s32 c = sNvStCursor;
    s32 t = sNvStTab;

    if (c == NV_ST_TABS_ROW) {
        if ((dir == 1) && (t > 0)) {
            t--;
        } else if ((dir == 2) && (t < NV_TAB_COUNT - 1)) {
            t++;
        } else if (dir == 4) {
            c = 0;
        }
    } else if ((dir == 1) && (c % NV_ST_COLS) > 0) {
        c--;
    } else if ((dir == 2) && (c % NV_ST_COLS) < NV_ST_COLS - 1) {
        c++;
    } else if ((dir == 3) && (c >= NV_ST_COLS)) {
        c -= NV_ST_COLS;
    } else if ((dir == 3) && tabs) {
        c = NV_ST_TABS_ROW;
    } else if ((dir == 4) && (c + NV_ST_COLS < NV_ST_SLOTS)) {
        c += NV_ST_COLS;
    }
    if ((c != sNvStCursor) || (t != sNvStTab)) {
        sNvStCursor = c;
        sNvStTab = t;
        NvSt_Sfx(NA_SE_SY_CURSOR);
    }
}

/** The pause menu closes, as on START (KaleidoScope_Update). */
static void NvSt_ClosePause(PlayState* play) {
    Interface_SetDoAction(play, DO_ACTION_NONE);
    play->pauseCtx.state = 0x12;
    WREG(2) = -6240;
    func_800F64E0(0);
}

static void NvSt_TabAction(PlayState* play) {
    switch (sNvStTab) {
        case NV_TAB_MAP: // RE1's map screen (z_nv_map.c), under the tabs
            if (NvMap_Ready()) {
                NvMap_Open();
                sNvStMode = NV_ST_MAP;
                sNvStLine[0] = '\0';
                NvSt_Sfx(NA_SE_SY_DECIDE);
            } else {
                snprintf(sNvStLine, sizeof(sNvStLine), "No map of this area.");
                NvSt_Sfx(NA_SE_SY_ERROR);
            }
            break;
        case NV_TAB_RADIO: { // menu_tab_radio
            s32 NvFlags_Test(s32 bank, s32 bit);
            void NvScript_SetUsedItem(s32 id);

            if (!NvSt_HasRadio()) { // (dimmed: nothing)
                NvSt_Sfx(NA_SE_SY_ERROR);
            } else if (NvFlags_Test(9, 0x3F)) { // the room lets her call: the radio used, as an item
                NvScript_SetUsedItem(0x4D);
                printf("NVITEM used the radio on the room\n");
                fflush(stdout);
                sNvStLine[0] = '\0';
                NvSt_Sfx(NA_SE_SY_DECIDE);
                NvSt_ClosePause(play);
            } else { // RE1 shows the radio in its viewer: here, what it says of it
                const char* t = NvSt_Description(0x4D);

                snprintf(sNvStLine, sizeof(sNvStLine), "%s", (t != NULL) ? t : "The radio. No one answers.");
                NvSt_Sfx(NA_SE_SY_DECIDE);
            }
            break;
        }
        case NV_TAB_FILE:
            if (NvFiles_Count() == 0) {
                snprintf(sNvStLine, sizeof(sNvStLine), "No files.");
                NvSt_Sfx(NA_SE_SY_ERROR);
            } else {
                sNvStMode = NV_ST_FILES;
                sNvStAction = 0;
                sNvStFileTop = 0;
                sNvStLine[0] = '\0';
                NvSt_Sfx(NA_SE_SY_DECIDE);
            }
            break;
        default:
            sNvStLine[0] = '\0';
            NvSt_Sfx(NA_SE_SY_DECIDE);
            NvSt_ClosePause(play);
            break;
    }
}

static void NvSt_Input(PlayState* play) {
    Input* input = &play->state.input[0];
    s8 dir = NvSt_Dir(play);
    s32 pressA = CHECK_BTN_ALL(input->press.button, BTN_A);
    s32 first;
    s32 qty = 0;
    s32 id;

    switch (sNvStMode) {
        case NV_ST_MAP:
            if (NvMap_Update(dir, pressA, CHECK_BTN_ALL(input->press.button, BTN_B)) < 0) {
                sNvStMode = NV_ST_BROWSE;
            }
            break;
        case NV_ST_BROWSE:
            NvSt_MoveCursor(dir, true);
            if ((sNvStCursor != NV_ST_TABS_ROW) && CHECK_BTN_ANY(input->press.button, BTN_CLEFT | BTN_CDOWN | BTN_CRIGHT)) {
                // a C button on a weapon: equipped onto that button, as OoT's item screen does
                s32 btn = CHECK_BTN_ALL(input->press.button, BTN_CLEFT)   ? 0
                          : CHECK_BTN_ALL(input->press.button, BTN_CDOWN) ? 1
                                                                          : 2;
                static const char* sBtnName[] = { "C-Left", "C-Down", "C-Right" };

                if (NvItems_EquipTo(sNvStCursor, btn)) {
                    snprintf(sNvStLine, sizeof(sNvStLine), "Equipped to %s.", sBtnName[btn]);
                    NvSt_Sfx(NA_SE_SY_DECIDE);
                    printf("NVSTATUS slot %d equipped to %s\n", (int)sNvStCursor, sBtnName[btn]);
                    fflush(stdout);
                } else if (NvItems_Slot(sNvStCursor, NULL) != 0) {
                    snprintf(sNvStLine, sizeof(sNvStLine), "You can't equip that.");
                    NvSt_Sfx(NA_SE_SY_ERROR);
                }
                break;
            }
            if (!pressA) {
                break;
            }
            if (sNvStCursor == NV_ST_TABS_ROW) {
                NvSt_TabAction(play);
            } else if (NvItems_Slot(sNvStCursor, NULL) != 0) {
                sNvStMode = NV_ST_ACTIONS;
                sNvStAction = NvItems_Equippable(NvItems_Slot(sNvStCursor, NULL)) ? NV_ACT_EQUIP : NV_ACT_USE;
                sNvStLine[0] = '\0';
                NvSt_Sfx(NA_SE_SY_DECIDE);
            }
            break;
        case NV_ST_FILES:
            if ((dir == 3) && (sNvStAction > 0)) {
                sNvStAction--;
                NvSt_Sfx(NA_SE_SY_CURSOR);
            } else if ((dir == 4) && (sNvStAction < NvFiles_Count())) {
                sNvStAction++;
                NvSt_Sfx(NA_SE_SY_CURSOR);
            }
            // the list scrolls to keep the cursor in its window (the last row "Back")
            if (sNvStAction < sNvStFileTop) {
                sNvStFileTop = sNvStAction;
            } else if (sNvStAction >= sNvStFileTop + NV_ST_FILE_ROWS) {
                sNvStFileTop = sNvStAction - NV_ST_FILE_ROWS + 1;
            }
            if (!pressA) {
                break;
            }
            if (sNvStAction == NvFiles_Count()) { // Back
                sNvStMode = NV_ST_BROWSE;
                NvSt_Sfx(NA_SE_SY_CURSOR);
            } else {
                NvSt_Sfx(NA_SE_SY_DECIDE);
                NvFiles_Open(play, sNvStAction);
            }
            break;
        case NV_ST_ACTIONS:
            first = NvItems_Equippable(NvItems_Slot(sNvStCursor, NULL)) ? NV_ACT_EQUIP : NV_ACT_USE;
            if ((dir == 3) && (sNvStAction > first)) {
                sNvStAction--;
                NvSt_Sfx(NA_SE_SY_CURSOR);
            } else if ((dir == 4) && (sNvStAction < NV_ACT_COUNT - 1)) {
                sNvStAction++;
                NvSt_Sfx(NA_SE_SY_CURSOR);
            }
            if (!pressA) {
                break;
            }
            id = NvItems_Slot(sNvStCursor, &qty);
            sNvStMode = NV_ST_BROWSE;
            switch (sNvStAction) {
                case NV_ACT_EQUIP:
                    NvItems_ToggleEquip(sNvStCursor);
                    snprintf(sNvStLine, sizeof(sNvStLine), (NvItems_Equipped() == sNvStCursor) ? "Equipped." : "Unequipped.");
                    NvSt_Sfx(NA_SE_SY_DECIDE);
                    break;
                case NV_ACT_USE:
                    switch (NvItems_Use(play, sNvStCursor)) {
                        case 2: // used on the room: back to the game, where the script answers it
                            NvSt_Sfx(NA_SE_SY_DECIDE);
                            NvSt_ClosePause(play);
                            break;
                        case 1:
                            snprintf(sNvStLine, sizeof(sNvStLine), "Used the %s.", NvItems_Name(id));
                            NvSt_Sfx(NA_SE_SY_DECIDE);
                            break;
                        case 0:
                            snprintf(sNvStLine, sizeof(sNvStLine), "%s", NvSt_UseRefusal(id, "It would do nothing now."));
                            NvSt_Sfx(NA_SE_SY_ERROR);
                            break;
                        default:
                            snprintf(sNvStLine, sizeof(sNvStLine), "%s", NvSt_UseRefusal(id, "You can't use it here."));
                            NvSt_Sfx(NA_SE_SY_ERROR);
                            break;
                    }
                    break;
                case NV_ACT_COMBINE: // now the second item
                    sNvStMode = NV_ST_COMBINE;
                    sNvStFirst = sNvStCursor;
                    snprintf(sNvStLine, sizeof(sNvStLine), "Combine with?");
                    NvSt_Sfx(NA_SE_SY_DECIDE);
                    break;
                default: // Check: RE1's description (from its executable), else the name
                    if (NvItems_CheckOpen(sNvStCursor) != 0) { // (a Doom Book: its medal inside)
                        snprintf(sNvStLine, sizeof(sNvStLine), "There's a %s inside the book.",
                                 NvItems_Name(NvItems_Slot(sNvStCursor, NULL)));
                    } else if (NvSt_Description(id) != NULL) {
                        snprintf(sNvStLine, sizeof(sNvStLine), "%s", NvSt_Description(id));
                    } else if (qty > 1) {
                        snprintf(sNvStLine, sizeof(sNvStLine), "%s  x%d", NvItems_Name(id), (int)qty);
                    } else {
                        snprintf(sNvStLine, sizeof(sNvStLine), "%s", NvItems_Name(id));
                    }
                    NvSt_Sfx(NA_SE_SY_DECIDE);
                    break;
            }
            break;
        case NV_ST_COMBINE: // menu_item_move_item's case 2 and menu_item_check_combine (MainMenu.cpp)
            NvSt_MoveCursor(dir, false);
            if (!pressA) {
                break;
            }
            if (sNvStCursor == sNvStFirst) { // the same item again: never mind
                sNvStMode = NV_ST_BROWSE;
                sNvStLine[0] = '\0';
                NvSt_Sfx(NA_SE_SY_CURSOR);
                break;
            }
            if ((NvItems_Slot(sNvStCursor, NULL) == 0) || !NvItems_Combinable(NvItems_Slot(sNvStFirst, NULL))) {
                NvSt_Sfx(NA_SE_SY_ERROR); // (RE1 takes no notice)
                break;
            }
            first = NvItems_Combine(sNvStFirst, sNvStCursor);
            printf("NVITEM combine slot %d with %d: %d\n", (int)sNvStFirst, (int)sNvStCursor, (int)first);
            switch (first) {
                case 1: // the chemicals, outside the drug storehouse
                    snprintf(sNvStLine, sizeof(sNvStLine), "%s", NvSt_Message(0xF2, "Too dangerous to mix here."));
                    sNvStMode = NV_ST_MESSAGE;
                    sNvStThen = NV_ST_THEN_BROWSE;
                    NvSt_Sfx(NA_SE_SY_DECIDE);
                    break;
                case 2: // the herbs: asked first
                    snprintf(sNvStLine, sizeof(sNvStLine), "%s", NvSt_Message(0xF5, "Will you mix the herbs?"));
                    sNvStMode = NV_ST_ASK;
                    sNvStAction = 0;
                    NvSt_Sfx(NA_SE_SY_DECIDE);
                    break;
                case 3: // herbs that don't mix
                    snprintf(sNvStLine, sizeof(sNvStLine), "%s",
                             NvSt_Message(0xF6, "Mixing these does not seem to work."));
                    sNvStMode = NV_ST_MESSAGE;
                    sNvStThen = NV_ST_THEN_COMBINE;
                    NvSt_Sfx(NA_SE_SY_ERROR);
                    break;
                case 4: // done: the first item's slot holds what's made (the slots closed up)
                    sNvStCursor = MIN(sNvStFirst, NV_ST_SLOTS - 1);
                    while ((sNvStCursor > 0) && (NvItems_Slot(sNvStCursor, NULL) == 0)) {
                        sNvStCursor--;
                    }
                    sNvStMode = NV_ST_BROWSE;
                    sNvStLine[0] = '\0';
                    NvSt_Sfx(NA_SE_SY_DECIDE);
                    if (NvItems_CombineAfter() == 2) { // the gas: then the menu closes
                        snprintf(sNvStLine, sizeof(sNvStLine), "%s",
                                 NvSt_Message(0xF3, "The poison gas enveloped."));
                        sNvStMode = NV_ST_MESSAGE;
                        sNvStThen = NV_ST_THEN_CLOSE;
                    } else if (NvItems_CombineAfter() == 3) {
                        snprintf(sNvStLine, sizeof(sNvStLine), "%s",
                                 NvSt_Message(0xF4, "The mixing seems to have failed. It disappeared."));
                        sNvStMode = NV_ST_MESSAGE;
                        sNvStThen = NV_ST_THEN_BROWSE;
                    }
                    break;
                default: // they don't combine: still choosing
                    NvSt_Sfx(NA_SE_SY_ERROR);
                    break;
            }
            break;
        case NV_ST_ASK: // menu_item_apply_combine
            if (((dir == 1) || (dir == 3)) && (sNvStAction != 0)) {
                sNvStAction = 0;
                NvSt_Sfx(NA_SE_SY_CURSOR);
            } else if (((dir == 2) || (dir == 4)) && (sNvStAction != 1)) {
                sNvStAction = 1;
                NvSt_Sfx(NA_SE_SY_CURSOR);
            }
            if (!pressA) {
                break;
            }
            if ((sNvStAction == 0) && NvItems_CombineHerbs(sNvStFirst, sNvStCursor)) {
                sNvStCursor = MIN(sNvStFirst, NV_ST_SLOTS - 1);
                while ((sNvStCursor > 0) && (NvItems_Slot(sNvStCursor, NULL) == 0)) {
                    sNvStCursor--;
                }
                sNvStMode = NV_ST_BROWSE;
                sNvStLine[0] = '\0';
                NvSt_Sfx(NA_SE_SY_DECIDE);
            } else { // no: choosing the second item again
                sNvStMode = NV_ST_COMBINE;
                snprintf(sNvStLine, sizeof(sNvStLine), "Combine with?");
                NvSt_Sfx(NA_SE_SY_CANCEL);
            }
            break;
        case NV_ST_MESSAGE:
            if (!pressA) {
                break;
            }
            NvSt_Sfx(NA_SE_SY_DECIDE);
            if (sNvStThen == NV_ST_THEN_COMBINE) {
                sNvStMode = NV_ST_COMBINE;
                snprintf(sNvStLine, sizeof(sNvStLine), "Combine with?");
            } else {
                sNvStMode = NV_ST_BROWSE;
                sNvStLine[0] = '\0';
                if (sNvStThen == NV_ST_THEN_CLOSE) {
                    NvSt_ClosePause(play);
                }
            }
            break;
    }
}

// the condition sheet's "Poison!" row (RE1 draws it in place of the others while she's poisoned,
// menu_draw_health_bar's case 4). The sheet's rows, 8 px each: Fine 0-1, Good! 2-3, Caution 4-6,
// Danger! 7-8, Poison! 9-10 (the bright one first, the dimmer ones its flashing)
#define NV_ST_COND_POISON 9

/** RE1's condition (menu_draw_health_bar): Link's hearts in quarters, as Jill's health. */
static s32 NvSt_ConditionRow(void) {
    extern u8 gNvRe1Poison;
    s32 cap = MAX(gSaveContext.healthCapacity, 4);
    s32 q = (gSaveContext.health <= 0) ? 0 : (gSaveContext.health - 1) / (cap / 4);

    if (gNvRe1Poison & 0x22) {
        return NV_ST_COND_POISON;
    }
    return (q >= 3) ? 0 : (q >= 1) ? 4 : 7; // Fine, Caution, Danger!
}

/** An item slot: the blue ground, the icon, the count. */
static void NvSt_DrawSlot(Gfx** gfxP, s32 i, s32 x, s32 y) {
    s32 qty = 0;
    s32 id = NvItems_Slot(i, &qty);
    const u16* icon = NvSt_Icon(id);

    NvSt_Pic(gfxP, NV_SPR_SLOT, 0, 0, 0, x, y, 255, 255);
    if (icon != NULL) {
        NvSt_Icon16(gfxP, icon, x, y);
        NvSt_Count(gfxP, id, qty, x, y);
    }
}

/* ---- for the box screen (z_nv_box.c): the same pictures ---- */

/** Item id's RE1 icon (40 x 30, RGBA5551), or NULL (z_nv_weapon.c's C button). */
const u16* NvStatus_IconFor(s32 id) {
    return NvSt_Icon(id);
}

/**
 * Item id's icon as an OoT C-button icon: 32 x 32 RGBA32, RE1's blue ground cut out and the icon
 * scaled to fill it ("re1/ui/cicons", soh_ui.py cicons_blob), or NULL (a mod built before them).
 */
const u32* NvStatus_CIconFor(s32 id) {
    static const u8* sCIcons;
    static s32 sTried;
    u16 count;
    s32 k;

    if (!sTried) {
        sTried = true;
        if (ResourceMgr_FileExists("re1/ui/cicons")) {
            sCIcons = (const u8*)ResourceGetDataByName("re1/ui/cicons");
            if ((sCIcons != NULL) && (memcmp(sCIcons, "RCIC", 4) != 0)) {
                sCIcons = NULL;
            }
        }
    }
    if ((sCIcons == NULL) || (id <= 0) || (id >= (s32)ARRAY_COUNT(sNvStIconOf))) {
        return NULL;
    }
    k = sNvStIconOf[id];
    memcpy(&count, sCIcons + 4, 2);
    if (k >= count) {
        return NULL;
    }
    return (const u32*)(sCIcons + 10 + k * 32 * 32 * 4);
}

/** Whether RE1's status pictures and icons are there. */
s32 NvStatus_PicsReady(void) {
    return NvSt_Pics() && (NvSt_Icons() != NULL);
}

/** The face (Link's portrait, or Jill's) at x, y. */
void NvStatus_DrawFace(Gfx** gfxP, s32 x, s32 y) {
    NvSt_Pic(gfxP, NV_SPR_FACE, 0, 0, 0, x, y, 255, 255);
}

/** An item slot at x, y: RE1's blue ground, and the item's icon and count (id 0: empty). */
void NvStatus_DrawItem(Gfx** gfxP, s32 id, s32 qty, s32 x, s32 y) {
    const u16* icon = NvSt_Icon(id);

    NvSt_Pic(gfxP, NV_SPR_SLOT, 0, 0, 0, x, y, 255, 255);
    if (icon != NULL) {
        NvSt_Icon16(gfxP, icon, x, y);
        NvSt_Count(gfxP, id, qty, x, y);
    }
}

/** Whether B is the status screen's (a file open): not the pause menu's save prompt. */
s32 NvStatus_HoldsB(void) {
    return NvFiles_Reading() || (sNvStMode == NV_ST_MAP); // (B steps back through the map, as RE1's cancel)
}

/**
 * The page's content (z_kaleido_scope_PAL.c, in the map page's place). interactive: the page faces
 * the player and takes input; otherwise (turning past) nothing is drawn over it.
 */
Gfx* NvFont14_Print(Gfx* gfx, s32 x, s32 y, const char* str, s32 max, u8 r, u8 g, u8 b); // z_nv_ending.c
s32 NvFont14_Ready(void);

#define NV_ST_TEXT_X 40
#define NV_ST_TEXT_Y 153  // (under the portrait's square, three of the font's rows to the page's edge)
#define NV_ST_TEXT_COLS 19

/**
 * The message line's text as rows of `cols`: RE1's colour (%r / %w) and box (^) codes left out,
 * broken at the last space that fits; up to `max` rows. How many.
 */
static s32 NvSt_Wrap(const char* src, char rows[][NV_ST_TEXT_COLS + 1], s32 cols, s32 max) {
    char plain[200];
    s32 n = 0;
    s32 row = 0;
    s32 start = 0;

    while ((*src != '\0') && (n < (s32)sizeof(plain) - 1)) {
        if ((src[0] == '%') && (src[1] != '\0')) {
            src += 2;
            continue;
        }
        plain[n++] = (*src == '^') ? ' ' : *src;
        src++;
    }
    plain[n] = '\0';
    while ((plain[start] != '\0') && (row < max)) {
        s32 len = (s32)strlen(plain + start);
        s32 cut = MIN(len, cols);

        if (len > cols) { // (break at the last space that fits)
            s32 k;

            for (k = cols; k > 0; k--) {
                if (plain[start + k] == ' ') {
                    cut = k;
                    break;
                }
            }
        }
        snprintf(rows[row], NV_ST_TEXT_COLS + 1, "%.*s", (int)cut, plain + start);
        start += cut;
        while (plain[start] == ' ') {
            start++;
        }
        row++;
    }
    return row;
}

/**
 * The status screen's words in RE1's 8x14 font (the pictures' screen only): the equipped mark, and
 * the message line under the portrait (the item under the cursor's name, the action chosen, or
 * what just happened, with the herbs' Yes / No), white as RE1's messages.
 */
static Gfx* NvSt_DrawText(Gfx* gfx) {
    char rows[5][NV_ST_TEXT_COLS + 1];
    s32 n = 0;
    s32 step;
    s32 i;

    if ((NvItems_Equipped() >= 0) && (sNvStMode != NV_ST_MAP)) {
        gfx = NvFont14_Print(gfx, NV_ST_X(NvItems_Equipped()) + 31, NV_ST_Y(NvItems_Equipped()), "E", 1, 255, 210,
                             60);
    }
    if (sNvStMode == NV_ST_MAP) {
        return gfx; // (the map has the page)
    }
    if (sNvStMode == NV_ST_FILES) { // the list's window, the cursor's row bright, and a bar when it scrolls
        s32 total = NvFiles_Count() + 1; // (and Back)

        for (i = sNvStFileTop; (i < total) && (i < sNvStFileTop + NV_ST_FILE_ROWS); i++) {
            s32 y = NV_ST_FILE_Y + (i - sNvStFileTop) * 15;
            s32 on = (i == sNvStAction);
            const char* name = (i == total - 1) ? "Back" : NvFiles_Name(i);

            if (on) {
                gfx = NvFont14_Print(gfx, NV_ST_FILE_X - 8, y, ">", 1, 255, 210, 60);
            }
            gfx = NvFont14_Print(gfx, NV_ST_FILE_X, y, name, 9, on ? 255 : 150, on ? 255 : 150, on ? 255 : 160);
        }
        if (total > NV_ST_FILE_ROWS) {
            s32 h = NV_ST_FILE_ROWS * 15;
            s32 th = MAX(h * NV_ST_FILE_ROWS / total, 6);

            NvSt_Rect(&gfx, 189, NV_ST_FILE_Y, 3, h, 60, 60, 75, 255);
            NvSt_Rect(&gfx, 189, NV_ST_FILE_Y + (h - th) * sNvStFileTop / (total - NV_ST_FILE_ROWS), 3, th, 235, 235,
                      245, 255);
        }
    }
    if (sNvStLine[0] != '\0') {
        n = NvSt_Wrap(sNvStLine, rows, NV_ST_TEXT_COLS, (sNvStMode == NV_ST_ASK) ? 3 : 4);
    } else if ((sNvStMode == NV_ST_FILES) && (sNvStAction < NvFiles_Count())) { // its whole name
        n = NvSt_Wrap(NvFiles_Name(sNvStAction), rows, NV_ST_TEXT_COLS, 3);
    } else if (sNvStMode == NV_ST_FILES) {
        n = 0;
    } else if (sNvStMode == NV_ST_ACTIONS) {
        snprintf(rows[n++], NV_ST_TEXT_COLS + 1, "%s", sNvStActions[sNvStAction]);
    } else if ((sNvStCursor < NV_ST_SLOTS) && (NvItems_Slot(sNvStCursor, NULL) != 0)) {
        snprintf(rows[n++], NV_ST_TEXT_COLS + 1, "%s", NvItems_Name(NvItems_Slot(sNvStCursor, NULL)));
    }
    step = ((n + (sNvStMode == NV_ST_ASK)) > 3) ? 11 : 14; // (a fourth row: closer, still on the page)
    for (i = 0; i < n; i++) {
        gfx = NvFont14_Print(gfx, NV_ST_TEXT_X, NV_ST_TEXT_Y + i * step, rows[i], NV_ST_TEXT_COLS, 255, 255, 255);
    }
    if ((sNvStLine[0] != '\0') && (sNvStMode == NV_ST_ASK)) { // the herbs' question: Yes / No
        s32 y = NV_ST_TEXT_Y + n * step;

        gfx = NvFont14_Print(gfx, NV_ST_TEXT_X + 16, y, (sNvStAction == 0) ? ">Yes" : " Yes", 4,
                             (sNvStAction == 0) ? 255 : 130, (sNvStAction == 0) ? 255 : 130,
                             (sNvStAction == 0) ? 255 : 140);
        gfx = NvFont14_Print(gfx, NV_ST_TEXT_X + 64, y, (sNvStAction == 1) ? ">No" : " No", 3,
                             (sNvStAction == 1) ? 255 : 130, (sNvStAction == 1) ? 255 : 130,
                             (sNvStAction == 1) ? 255 : 140);
    }
    return gfx;
}

void NvStatus_Draw(PlayState* play, GraphicsContext* gfxCtx, s32 interactive) {
    PauseContext* pauseCtx = &play->pauseCtx;
    GfxPrint printer;
    s32 font;
    Gfx* gfx;
    s32 pics;
    s32 i;

    if (!interactive || (pauseCtx->state != 6) || (pauseCtx->unk_1E4 != 0) || (getenv("NV_ST_HIDE") != NULL)) {
        return;
    }
    if (NvFiles_Reading()) {
        // a file open: its pages, whole screen, over the rest
        if (pauseCtx->debugState == 0) {
            NvFiles_Update(&play->state.input[0], pauseCtx->stickRelX);
        }
        sNvStHeld = 0;
        OPEN_DISPS(gfxCtx);
        OVERLAY_DISP = NvFiles_Draw(OVERLAY_DISP);
        CLOSE_DISPS(gfxCtx);
        return;
    }
    if (pauseCtx->debugState == 0) {
        NvSt_Input(play);
    }
    pics = NvSt_Pics() && (NvSt_Icons() != NULL);

    OPEN_DISPS(gfxCtx);
    gfx = POLY_OPA_DISP;
    gDPPipeSync(gfx++);
    gDPSetCycleType(gfx++, G_CYC_1CYCLE);
    gDPSetRenderMode(gfx++, G_RM_XLU_SURF, G_RM_XLU_SURF2);
    gDPSetCombineMode(gfx++, G_CC_PRIMITIVE, G_CC_PRIMITIVE);
    gSPClearGeometryMode(gfx++, G_ZBUFFER);
    NvSt_Rect(&gfx, NV_ST_PANEL_X, NV_ST_PANEL_Y, 248, 136, 0, 0, 0, 235);

    if (pics) {
        // RE1's pictures, colour 0 clear (TEXEL0 alpha), tinted by the primitive colour
        gDPPipeSync(gfx++);
        gDPSetCombineLERP(gfx++, TEXEL0, 0, PRIMITIVE, 0, TEXEL0, 0, PRIMITIVE, 0, TEXEL0, 0, PRIMITIVE, 0, TEXEL0,
                          0, PRIMITIVE, 0);
        gDPSetTexturePersp(gfx++, G_TP_NONE);
        gDPSetTextureFilter(gfx++, G_TF_POINT);
        gDPSetTextureLUT(gfx++, G_TT_NONE);
    }
    if (pics) {
        s32 eq = NvItems_Equipped();

        // the tabs, the one under the cursor lit (RE1's red cursor over it, see-through)
        for (i = 0; i < NV_TAB_COUNT; i++) {
            s32 on = (sNvStCursor == NV_ST_TABS_ROW) && (sNvStTab == i);

            s32 row = sNvStTabRow[i];

            if ((i == NV_TAB_RADIO) && !NvSt_HasRadio()) { // (RE1's blank plate, texV 0x40)
                row = (sNvStPics[NV_SPR_TABS].h >= (NV_ST_TAB_RADIO_OFF + 1) * 16) ? NV_ST_TAB_RADIO_OFF : row;
            }
            NvSt_PicW(&gfx, NV_SPR_TABS, row, 16, NV_ST_TAB_X(i), NV_ST_TAB_Y, NV_ST_TAB_W,
                      on ? 255 : ((i == NV_TAB_RADIO) && !NvSt_HasRadio()) ? 90 : 150, 255);
            if (on && (sNvStMode == NV_ST_BROWSE)) {
                NvSt_PicW(&gfx, NV_SPR_TAB_CUR, 0, 16, NV_ST_TAB_X(i), NV_ST_TAB_Y, NV_ST_TAB_W, 255, 90);
            }
        }
        if (sNvStMode == NV_ST_MAP) { // the map under the tabs, in the face's and slots' place
            gfx = NvMap_Draw(gfx);
        } else {
        // the face, the condition, and the equipped weapon
        NvSt_Pic(&gfx, NV_SPR_FACE, 0, 0, 0, NV_ST_FACE_X, NV_ST_FACE_Y, 255, 255);
        NvSt_Pic(&gfx, NV_SPR_COND, NvSt_ConditionRow(), 1, 8, NV_ST_FACE_X + 38, NV_ST_FACE_Y + 11, 255, 255);
        if (eq >= 0) {
            NvSt_DrawSlot(&gfx, eq, NV_ST_EQ_X, NV_ST_EQ_Y);
        } else {
            NvSt_Pic(&gfx, NV_SPR_SLOT, 0, 0, 0, NV_ST_EQ_X, NV_ST_EQ_Y, 255, 255);
        }
        // the slots, the cursor's and (choosing the second item to combine) the first's
        for (i = 0; i < NV_ST_SLOTS; i++) {
            NvSt_DrawSlot(&gfx, i, NV_ST_X(i), NV_ST_Y(i));
        }
        if (((sNvStMode == NV_ST_COMBINE) || (sNvStMode == NV_ST_ASK) ||
             ((sNvStMode == NV_ST_MESSAGE) && (sNvStThen == NV_ST_THEN_COMBINE))) &&
            (sNvStFirst != sNvStCursor)) {
            NvSt_Pic(&gfx, NV_SPR_SLOT_CUR2, 0, 0, 0, NV_ST_X(sNvStFirst), NV_ST_Y(sNvStFirst), 255, 255);
        }
        if (sNvStCursor < NV_ST_SLOTS) {
            NvSt_Pic(&gfx, NV_SPR_SLOT_CUR, 0, 0, 0, NV_ST_X(sNvStCursor), NV_ST_Y(sNvStCursor), 255, 255);
        }
        // the action box beside them
        if (sNvStMode == NV_ST_ACTIONS) {
            s32 first = NvItems_Equippable(NvItems_Slot(sNvStCursor, NULL)) ? NV_ACT_EQUIP : NV_ACT_USE;

            NvSt_Pic(&gfx, NV_SPR_ACTIONS, first, NV_ACT_COUNT - first, 24, NV_ST_ACT_X, NV_ST_ACT_Y, 255, 255);
            NvSt_Pic(&gfx, NV_SPR_ACT_CUR, 0, 0, 0, NV_ST_ACT_X, NV_ST_ACT_Y + (sNvStAction - first) * 24, 255,
                     255);
        }
        }
    }
    gDPPipeSync(gfx++);

    GfxPrint_Init(&printer);
    GfxPrint_Open(&printer, gfx);
    if (!pics) {
        // without RE1's pictures (an older re1.o2r): the names as text
        for (i = 0; i < NV_ST_SLOTS; i++) {
            s32 qty = 0;
            s32 id = NvItems_Slot(i, &qty);

            GfxPrint_SetPos(&printer, NV_ST_X(i) / 8 - 2, NV_ST_Y(i) / 8 + 1);
            GfxPrint_SetColor(&printer, (i == sNvStCursor) ? 255 : 200, (i == sNvStCursor) ? 210 : 200, 120, 255);
            GfxPrint_Printf(&printer, "%.6s", (id == 0) ? "-" : NvItems_Name(id));
        }
    }
    font = pics && NvFont14_Ready(); // RE1's 8x14 font where the mod has it (z_nv_ending.c), else GfxPrint's
    if ((sNvStMode == NV_ST_FILES) && !font) {
        // the files read so far, and Back (the list's window; NvSt_DrawText's with the font)
        for (i = sNvStFileTop; (i <= NvFiles_Count()) && (i < sNvStFileTop + NV_ST_FILE_ROWS); i++) {
            GfxPrint_SetPos(&printer, 15, 11 + 2 * (i - sNvStFileTop));
            GfxPrint_SetColor(&printer, (i == sNvStAction) ? 255 : 150, (i == sNvStAction) ? 210 : 150,
                              (i == sNvStAction) ? 60 : 160, 255);
            GfxPrint_Printf(&printer, "%c%.20s", (i == sNvStAction) ? '>' : ' ',
                            (i == NvFiles_Count()) ? "Back" : NvFiles_Name(i));
        }
    }
    if (!font) {
        if (pics && (NvItems_Equipped() >= 0) && (sNvStMode != NV_ST_MAP)) {
            GfxPrint_SetColor(&printer, 255, 210, 60, 255);
            GfxPrint_SetPos(&printer, (NV_ST_X(NvItems_Equipped()) + 32) / 8, NV_ST_Y(NvItems_Equipped()) / 8);
            GfxPrint_Printf(&printer, "E");
        }
        // the message line: the item under the cursor's name, or what just happened
        GfxPrint_SetPos(&printer, 5, 20);
        if (sNvStMode == NV_ST_MAP) {
            // (the map has the page)
        } else if (sNvStLine[0] != '\0') {
            // word-wrapped to 19 columns, up to four lines; RE1's colour (%r / %w) and box (^) codes
            // are left out here
            char plain[200];
            const char* src = sNvStLine;
            s32 n = 0;
            s32 row = 0;
            s32 start = 0;

            while ((*src != '\0') && (n < (s32)sizeof(plain) - 1)) {
                if ((src[0] == '%') && (src[1] != '\0')) {
                    src += 2;
                    continue;
                }
                plain[n++] = (*src == '^') ? ' ' : *src;
                src++;
            }
            plain[n] = '\0';
            GfxPrint_SetColor(&printer, 200, 160, 40, 255);
            while ((plain[start] != '\0') && (row < 4)) {
                s32 len = (s32)strlen(plain + start);
                s32 cut = MIN(len, 19);

                if (len > 19) { // (break at the last space that fits)
                    s32 k;

                    for (k = 19; k > 0; k--) {
                        if (plain[start + k] == ' ') {
                            cut = k;
                            break;
                        }
                    }
                }
                GfxPrint_SetPos(&printer, 5, 20 + row);
                GfxPrint_Printf(&printer, "%.*s", (int)cut, plain + start);
                start += cut;
                while (plain[start] == ' ') {
                    start++;
                }
                row++;
            }
            if (sNvStMode == NV_ST_ASK) { // the herbs' question: Yes / No
                GfxPrint_SetPos(&printer, 7, 20 + MIN(row, 3) + 1);
                GfxPrint_SetColor(&printer, (sNvStAction == 0) ? 255 : 150, (sNvStAction == 0) ? 210 : 150,
                                  (sNvStAction == 0) ? 60 : 160, 255);
                GfxPrint_Printf(&printer, "%cYes", (sNvStAction == 0) ? '>' : ' ');
                GfxPrint_SetPos(&printer, 13, 20 + MIN(row, 3) + 1);
                GfxPrint_SetColor(&printer, (sNvStAction == 1) ? 255 : 150, (sNvStAction == 1) ? 210 : 150,
                                  (sNvStAction == 1) ? 60 : 160, 255);
                GfxPrint_Printf(&printer, "%cNo", (sNvStAction == 1) ? '>' : ' ');
            }
        } else if (sNvStMode == NV_ST_ACTIONS) {
            GfxPrint_SetColor(&printer, 230, 230, 230, 255);
            GfxPrint_Printf(&printer, "%s", sNvStActions[sNvStAction]);
        } else if ((sNvStCursor < NV_ST_SLOTS) && (NvItems_Slot(sNvStCursor, NULL) != 0)) {
            GfxPrint_SetColor(&printer, 230, 230, 230, 255);
            GfxPrint_Printf(&printer, "%.19s", NvItems_Name(NvItems_Slot(sNvStCursor, NULL)));
        }
    }
    gfx = GfxPrint_Close(&printer);
    GfxPrint_Destroy(&printer);
    if (font) {
        gfx = NvSt_DrawText(gfx);
    }
    POLY_OPA_DISP = gfx;
    CLOSE_DISPS(gfxCtx);
}

/** As the pause menu opens in the mansion: open on this page (the map page's place). */
void NvStatus_OnPause(PlayState* play) {
    sNvStMode = NV_ST_BROWSE;
    sNvStLine[0] = '\0';
}
