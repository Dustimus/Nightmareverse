/*
 * Nightmareverse: MM's Takkuri (En_Thiefbird, MM id 0x291), ported closely (mm/README.md "MM's enemies"):
 * MM's model and animations (object_thiefbird), flying about its spot until Link comes within 300 units
 * (not with the Stone Mask or on Epona), then swooping at him for up to 300 frames. A peck that lands
 * knocks his rupees, 5 bombs and 10 arrows out onto the ground, and it then flies down to snatch them up
 * (killed, it drops them all and a 200-rupee); or, half the time once he has a quiver, it takes a bottle
 * (empty or a potion) or his Kokiri Sword (or MM's Great Fairy's Sword) and flies off with it to the
 * field's escape point (params 1's spot) where it's gone. While it carries one it can't be killed, and
 * each hit knocks out green rupees. A stolen item is saved as MM's stolenItems; the Song of Time gives it
 * back (MM's Sram_SaveEndOfCycle), and while one is out the Takkuri doesn't come back.
 * Not yet (mm/BACKLOG.md): the Curiosity Shop selling it back; Razor and Gilded Swords (none yet);
 * MM's light rays on light arrows; Tatl's hint; the gate guards' lines about a stolen sword.
 */
#include "global.h"
#include <stdio.h>
#include <stdlib.h>
#include "nv_mm_sfx.h"
#include "nv_mm_enemy.h"

#define TB(name) ("__OTR__mm/objects/object_thiefbird/" name)
#define NV_MM_TEXT(id) (0xB000 + (id))

s32 NvMmForm_Get(void);
s32 NvMmItem_Has(s32 item);
void NvMmItem_Remove(s32 item);
u8* NvMmItem_Array(void);

#define MM_FORM_HUMAN 4
#define MM_ITEM_SWORD_GREAT_FAIRY 0x10
#define MM_ITEM_BOTTLE 0x12
#define MM_ITEM_SWORD_KOKIRI 0x4D
#define MM_STOLEN_ITEM_NONE 0

#define TAKKURI_LIMB_NONE 0
#define TAKKURI_LIMB_BODY 1
#define TAKKURI_LIMB_LEFT_WING_BASE 2
#define TAKKURI_LIMB_LEFT_WING_MIDDLE 3
#define TAKKURI_LIMB_LEFT_WING_TIP 4
#define TAKKURI_LIMB_RIGHT_WING_BASE 5
#define TAKKURI_LIMB_RIGHT_WING_MIDDLE 6
#define TAKKURI_LIMB_RIGHT_WING_TIP 7
#define TAKKURI_LIMB_NECK 8
#define TAKKURI_LIMB_HEAD 9
#define TAKKURI_LIMB_RIGHT_EAR 10
#define TAKKURI_LIMB_LEFT_EAR 11
#define TAKKURI_LIMB_LOWER_BEAK 12
#define TAKKURI_LIMB_EYES 13
#define TAKKURI_LIMB_LEGS 14
#define TAKKURI_LIMB_FEET 15
#define TAKKURI_LIMB_STOLEN_ITEM 16
#define TAKKURI_LIMB_MAX 17

#define EN_THIEFBIRD_BODYPART_3 3
#define EN_THIEFBIRD_BODYPART_5 5
#define EN_THIEFBIRD_BODYPART_9 9
#define EN_THIEFBIRD_BODYPART_MAX 11
#define BODYPART_NONE -1

// MM's stolenItems (its first item in the top byte, its second below): MM item ids (NvMmSave.cpp "cycle")
static u32 sStolenItems;
#define STOLEN_ITEM_1 ((sStolenItems & 0xFF000000) >> 0x18)
#define STOLEN_ITEM_2 ((sStolenItems & 0x00FF0000) >> 0x10)
#define SET_STOLEN_ITEM_1(itemId) (sStolenItems = (sStolenItems & ~0xFF000000) | (((itemId) & 0xFF) << 0x18))
#define SET_STOLEN_ITEM_2(itemId) (sStolenItems = (sStolenItems & ~0x00FF0000) | (((itemId) & 0xFF) << 0x10))

typedef struct {
    Vec3f pos;
    Vec3f vel;
    f32 scale;
    s16 timer;
    s16 yaw;
    s16 roll;
    s16 life;
} NvMmThiefbirdFeather; // MM's EnThiefbirdUnkStruct

struct NvMmThiefbird;
typedef void (*NvMmThiefbirdFunc)(struct NvMmThiefbird*, PlayState*);

typedef struct NvMmThiefbird {
    Actor actor;
    SkelAnime skelAnime;
    NvMmThiefbirdFunc actionFunc;
    u8 drawDmgEffType;
    s16 unk_18E; // timer
    s16 unk_190; // pitch target
    s16 unk_192; // yaw target
    s16 unk_194; // neck roll
    s16 unk_196[6]; // what it picked up, per kind (sDropItems)
    Vec3s jointTable[TAKKURI_LIMB_MAX];
    Vec3s morphTable[TAKKURI_LIMB_MAX];
    ColliderJntSph collider;
    ColliderJntSphElement colliderElements[3];
    Vec3f bodyPartsPos[EN_THIEFBIRD_BODYPART_MAX];
    f32 drawDmgEffAlpha;
    f32 drawDmgEffScale;
    f32 drawDmgEffFrozenSteamScale;
    f32 unk_3E0; // dodge
    Gfx* unk_3E4; // an ear's display list (drawn billboarded)
    const char* unk_3E8; // the stolen item's display list
    EnItem00* unk_3EC; // the drop it's after
    NvMmThiefbirdFeather feathers[40];
} NvMmThiefbird;

const size_t gNvMmThiefbirdSize = sizeof(NvMmThiefbird);

void NvMmThiefbird_Draw(Actor* thisx, PlayState* play);
static void NvMmThiefbird_SetupFly(NvMmThiefbird* this);
static void NvMmThiefbird_Fly(NvMmThiefbird* this, PlayState* play);
static void NvMmThiefbird_SetupAttack(NvMmThiefbird* this);
static void NvMmThiefbird_Attack(NvMmThiefbird* this, PlayState* play);
static void NvMmThiefbird_Dying(NvMmThiefbird* this, PlayState* play);
static void NvMmThiefbird_SetupFall(NvMmThiefbird* this);
static void NvMmThiefbird_Fall(NvMmThiefbird* this, PlayState* play);
static void NvMmThiefbird_Damaged(NvMmThiefbird* this, PlayState* play);
static void NvMmThiefbird_SetupBounced(NvMmThiefbird* this);
static void NvMmThiefbird_Bounced(NvMmThiefbird* this, PlayState* play);
static void NvMmThiefbird_SetupFlee(NvMmThiefbird* this);
static void NvMmThiefbird_Flee(NvMmThiefbird* this, PlayState* play);
static void NvMmThiefbird_SetupEscaped(NvMmThiefbird* this);
static void NvMmThiefbird_Escaped(NvMmThiefbird* this, PlayState* play);
static void NvMmThiefbird_SetupCollect(NvMmThiefbird* this);
static void NvMmThiefbird_Collect(NvMmThiefbird* this, PlayState* play);

static AnimationHeader* const sDeathAnim = (AnimationHeader*)TB("gTakkuriDeathAnim");
static AnimationHeader* const sFlyWithItemAnim = (AnimationHeader*)TB("gTakkuriFlyWithItemAnim");
static AnimationHeader* const sFlyAnim = (AnimationHeader*)TB("gTakkuriFlyAnim");
static AnimationHeader* const sAttackAnim = (AnimationHeader*)TB("gTakkuriAttackAnim");

static const char* const sStolenBottleDL = TB("gTakkuriStolenBottleDL");
static const char* const sStolenGreatFairysSwordDL = TB("gTakkuriStolenGreatFairysSwordDL");
static const char* const sStolenSwordDLs[] = {
    TB("gTakkuriStolenKokiriSwordDL"),
    TB("gTakkuriStolenRazorSwordDL"),
    TB("gTakkuriStolenGildedSwordDL"),
};

static Vec3f sZeroVec = { 0.0f, 0.0f, 0.0f };

static void NvMmThiefbird_Log(NvMmThiefbird* this, const char* what) {
    if (getenv("NV_LOG") != NULL) {
        printf("NVMM takkuri: %s (%.0f %.0f %.0f)\n", what, this->actor.world.pos.x, this->actor.world.pos.y,
               this->actor.world.pos.z);
        fflush(stdout);
    }
}

static ColliderJntSphElementInit sJntSphElementsInit[3] = {
    { { ELEMTYPE_UNK0, { 0xF7CFFFFF, 0x00, 0x00 }, { 0xF7CFFFFF, 0x00, 0x00 }, TOUCH_NONE | TOUCH_SFX_NORMAL, BUMP_ON,
        OCELEM_ON },
      { 1, { { 0, 0, 0 }, 24 }, 100 } },
    { { ELEMTYPE_UNK0, { 0xF7CFFFFF, 0x00, 0x00 }, { 0xF7CFFFFF, 0x00, 0x00 }, TOUCH_NONE | TOUCH_SFX_NORMAL, BUMP_ON,
        OCELEM_ON },
      { 9, { { 900, -600, 0 }, 20 }, 100 } },
    { { ELEMTYPE_UNK0, { 0xF7CFFFFF, 0x00, 0x04 }, { 0xF7CFFFFF, 0x00, 0x00 }, TOUCH_ON | TOUCH_SFX_HARD, BUMP_ON,
        OCELEM_ON },
      { 12, { { 1200, 0, 0 }, 9 }, 100 } },
};

static ColliderJntSphInit sJntSphInit = {
    { COLTYPE_HIT3, AT_ON | AT_TYPE_ENEMY, AC_ON | AC_TYPE_PLAYER, OC1_ON | OC1_TYPE_ALL, OC2_TYPE_1,
      COLSHAPE_JNTSPH },
    ARRAY_COUNT(sJntSphElementsInit),
    sJntSphElementsInit,
};

static CollisionCheckInfoInit sColChkInfoInit = { 24, 15, 30, 30 };

static const u8 sDamageTable[32] = {
    /* Deku Nut       */ NV_MM_DMG_ENTRY(0, 0x1),
    /* Deku Stick     */ NV_MM_DMG_ENTRY(1, 0x0),
    /* Horse trample  */ NV_MM_DMG_ENTRY(1, 0x0),
    /* Explosives     */ NV_MM_DMG_ENTRY(1, 0x0),
    /* Zora boomerang */ NV_MM_DMG_ENTRY(1, 0x0),
    /* Normal arrow   */ NV_MM_DMG_ENTRY(1, 0x0),
    /* UNK_DMG_0x06   */ NV_MM_DMG_ENTRY(0, 0x0),
    /* Hookshot       */ NV_MM_DMG_ENTRY(1, 0x0),
    /* Goron punch    */ NV_MM_DMG_ENTRY(1, 0x0),
    /* Sword          */ NV_MM_DMG_ENTRY(1, 0x0),
    /* Goron pound    */ NV_MM_DMG_ENTRY(1, 0x0),
    /* Fire arrow     */ NV_MM_DMG_ENTRY(2, 0x2),
    /* Ice arrow      */ NV_MM_DMG_ENTRY(2, 0x3),
    /* Light arrow    */ NV_MM_DMG_ENTRY(2, 0x4),
    /* Goron spikes   */ NV_MM_DMG_ENTRY(1, 0x0),
    /* Deku spin      */ NV_MM_DMG_ENTRY(1, 0x0),
    /* Deku bubble    */ NV_MM_DMG_ENTRY(1, 0x0),
    /* Deku launch    */ NV_MM_DMG_ENTRY(2, 0x0),
    /* UNK_DMG_0x12   */ NV_MM_DMG_ENTRY(0, 0x1),
    /* Zora barrier   */ NV_MM_DMG_ENTRY(0, 0x5),
    /* Normal shield  */ NV_MM_DMG_ENTRY(0, 0x0),
    /* Light ray      */ NV_MM_DMG_ENTRY(0, 0x0),
    /* Thrown object  */ NV_MM_DMG_ENTRY(1, 0x0),
    /* Zora punch     */ NV_MM_DMG_ENTRY(1, 0x0),
    /* Spin attack    */ NV_MM_DMG_ENTRY(1, 0x0),
    /* Sword beam     */ NV_MM_DMG_ENTRY(0, 0x0),
    /* Normal Roll    */ NV_MM_DMG_ENTRY(0, 0x0),
    /* UNK_DMG_0x1B   */ NV_MM_DMG_ENTRY(0, 0x0),
    /* UNK_DMG_0x1C   */ NV_MM_DMG_ENTRY(0, 0x0),
    /* Unblockable    */ NV_MM_DMG_ENTRY(0, 0x0),
    /* UNK_DMG_0x1E   */ NV_MM_DMG_ENTRY(0, 0x0),
    /* Powder Keg     */ NV_MM_DMG_ENTRY(1, 0x0),
};

// MM's D_80C13664 (ITEM00_ARROWS_10, ITEM00_BOMBS_B, the rupees): OoT's drops
static s16 sDropItems[] = {
    ITEM00_ARROWS_MEDIUM, ITEM00_BOMBS_B, ITEM00_RUPEE_GREEN, ITEM00_RUPEE_BLUE, ITEM00_RUPEE_RED, ITEM00_RUPEE_PURPLE,
};

static InitChainEntry sInitChain[] = {
    ICHAIN_F32(uncullZoneForward, 3000, ICHAIN_CONTINUE),
    ICHAIN_F32(uncullZoneScale, 1000, ICHAIN_CONTINUE),
    ICHAIN_F32(targetArrowOffset, 500, ICHAIN_STOP),
};

static Vec3f sEscapePos;      // MM's D_80C13920: params 1's spot, where it flies off with a stolen item
static s32 sHasEscapePos;     // MM's D_80C1392C

/** NvMmSave.cpp: MM's stolenItems ("cycle"). */
u32* NvMmThiefbird_StolenItems(void) {
    return &sStolenItems;
}

/** The Song of Time (z_nv_mm_scene.c): MM's Sram_SaveEndOfCycle gives back what Takkuri stole. */
void NvMmThiefbird_NewCycle(void) {
    s32 n;
    s32 i;
    s32 j;
    u32 items[2] = { STOLEN_ITEM_1, STOLEN_ITEM_2 };

    for (n = 0; n < 2; n++) {
        if (items[n] == MM_ITEM_SWORD_KOKIRI) { // (OoT's Kokiri Sword: owned again, on B if he has none)
            gSaveContext.inventory.equipment |= OWNED_EQUIP_FLAG(EQUIP_TYPE_SWORD, EQUIP_INV_SWORD_KOKIRI);
            if (CUR_EQUIP_VALUE(EQUIP_TYPE_SWORD) == EQUIP_VALUE_SWORD_NONE) {
                Inventory_ChangeEquipment(EQUIP_TYPE_SWORD, EQUIP_VALUE_SWORD_KOKIRI);
                gSaveContext.equips.buttonItems[0] = ITEM_SWORD_KOKIRI;
                gSaveContext.infTable[29] = 0; // (OoT's swordless flag)
            }
        } else if (items[n] == MM_ITEM_SWORD_GREAT_FAIRY) {
            NvMmItem_Array()[MM_ITEM_SWORD_GREAT_FAIRY] = 1;
        } else if (items[n] == MM_ITEM_BOTTLE) {
            for (i = SLOT_BOTTLE_1, j = 0; j < 4; i++, j++) {
                if (gSaveContext.inventory.items[i] == ITEM_NONE) {
                    gSaveContext.inventory.items[i] = ITEM_BOTTLE;
                    break;
                }
            }
        }
    }
    sStolenItems = 0;
}

void NvMmThiefbird_NewGame(void) {
    sStolenItems = 0;
}

void NvMmThiefbird_Init(Actor* thisx, PlayState* play) {
    NvMmThiefbird* this = (NvMmThiefbird*)thisx;
    s32 i;
    ColliderJntSphElementDim* dim;

    Actor_ProcessInitChain(&this->actor, sInitChain);
    SkelAnime_InitFlex(play, &this->skelAnime, (FlexSkeletonHeader*)TB("gTakkuriSkel"), sFlyAnim, this->jointTable,
                       this->morphTable, TAKKURI_LIMB_MAX);
    Collider_InitJntSph(play, &this->collider);
    Collider_SetJntSph(play, &this->collider, &this->actor, &sJntSphInit, this->colliderElements);

    for (i = 0; i < ARRAY_COUNT(this->colliderElements); i++) {
        dim = &this->collider.elements[i].dim;
        dim->worldSphere.radius = dim->modelSphere.radius;
        dim->worldSphere.center.x = this->actor.world.pos.x;
        dim->worldSphere.center.y = this->actor.world.pos.y;
        dim->worldSphere.center.z = this->actor.world.pos.z;
    }

    CollisionCheck_SetInfo(&this->actor.colChkInfo, &gNvMmNoDamageTable, &sColChkInfoInit);
    ActorShape_Init(&this->actor.shape, 1500.0f, ActorShadow_DrawCircle, 35.0f);
    this->actor.draw = NvMmThiefbird_Draw;
    if (this->actor.params == 1) {
        sHasEscapePos = true;
        Math_Vec3f_Copy(&sEscapePos, &this->actor.world.pos);
        Actor_Kill(&this->actor);
        return;
    }

    if (STOLEN_ITEM_1 != MM_STOLEN_ITEM_NONE) {
        Actor_Kill(&this->actor);
        return;
    }

    NvMmThiefbird_SetupFly(this);
}

void NvMmThiefbird_Destroy(Actor* thisx, PlayState* play) {
    NvMmThiefbird* this = (NvMmThiefbird*)thisx;

    Collider_DestroyJntSph(play, &this->collider);
}

/** MM's func_80C10984: feathers puffing out. */
static void NvMmThiefbird_SpawnFeathers(NvMmThiefbird* this, s32 count) {
    s32 i;
    NvMmThiefbirdFeather* ptr = &this->feathers[0];

    for (i = 0; i < ARRAY_COUNT(this->feathers); i++, ptr++) {
        if (ptr->life == 0) {
            ptr->life = (s32)Rand_ZeroFloat(20.0f) + 40;
            ptr->pos.x = Rand_CenteredFloat(30.0f) + this->actor.focus.pos.x;
            ptr->pos.y = Rand_CenteredFloat(30.0f) + this->actor.focus.pos.y;
            ptr->pos.z = Rand_CenteredFloat(30.0f) + this->actor.focus.pos.z;
            ptr->vel.x = Rand_CenteredFloat(5.0f);
            ptr->vel.y = Rand_ZeroOne() + 2.0f;
            ptr->vel.z = Rand_CenteredFloat(5.0f);
            ptr->timer = Rand_ZeroFloat(1000.0f);
            ptr->scale = (Rand_ZeroFloat(20.0f) + 40.0f) * 0.0001f;
            ptr->yaw = (s32)Rand_Next() >> 0x10;
            count--;
            if (count == 0) {
                break;
            }
        }
    }
}

/** MM's func_80C10B0C: takes a bottle or a sword (MM's own rules), false when he has neither. */
static s32 NvMmThiefbird_StealItem(NvMmThiefbird* this, PlayState* play) {
    s32 isItemFound = false;
    s32 sword = 0;
    s32 slotId;
    s32 itemId1;
    s16 itemId2 = 0;

    for (slotId = SLOT_BOTTLE_1; slotId <= SLOT_BOTTLE_4; slotId++) { // (OoT's four bottles)
        if ((gSaveContext.inventory.items[slotId] >= ITEM_BOTTLE) &&
            (gSaveContext.inventory.items[slotId] <= ITEM_POTION_BLUE)) {
            isItemFound = true;
            itemId2 = gSaveContext.inventory.items[slotId];
            break;
        }
    }

    if (NvMmForm_Get() == MM_FORM_HUMAN) {
        // MM's sword equip value (Kokiri 1, Razor 2, Gilded 3): OoT's Kokiri Sword is the one young Link has
        sword = (CUR_EQUIP_VALUE(EQUIP_TYPE_SWORD) == EQUIP_VALUE_SWORD_KOKIRI) ? 1 : 0;
        if (NvMmItem_Has(MM_ITEM_SWORD_GREAT_FAIRY)) {
            sword += 4;
        }
    }

    if (isItemFound && (sword != 0)) {
        if (Rand_ZeroOne() < 0.6f) {
            isItemFound = false;
        } else {
            sword = 0;
        }
    }

    if (isItemFound) {
        Inventory_DeleteItem(itemId2, slotId);
        this->unk_3E8 = sStolenBottleDL;
        if (Message_GetState(&play->msgCtx) == TEXT_STATE_NONE) {
            Message_StartTextbox(play, NV_MM_TEXT(0xF4), NULL);
        }
        itemId1 = MM_ITEM_BOTTLE;
        NvMmThiefbird_Log(this, "steals a bottle");
    } else if (sword != 0) {
        if (sword >= 5) {
            if (Rand_ZeroOne() < 0.5f) {
                sword -= 4;
            } else {
                sword = 4;
            }
        }

        itemId1 = sword + (MM_ITEM_SWORD_KOKIRI - 1);
        if (sword == 4) {
            NvMmItem_Remove(MM_ITEM_SWORD_GREAT_FAIRY);
            this->unk_3E8 = sStolenGreatFairysSwordDL;
            itemId1 = MM_ITEM_SWORD_GREAT_FAIRY;
            NvMmThiefbird_Log(this, "steals the Great Fairy's Sword");
        } else {
            Inventory_DeleteEquipment(play, EQUIP_TYPE_SWORD); // (B empties, the sword's no longer owned)
            this->unk_3E8 = sStolenSwordDLs[sword - 1];
            NvMmThiefbird_Log(this, "steals the Kokiri Sword");
        }

        if (Message_GetState(&play->msgCtx) == TEXT_STATE_NONE) {
            Message_StartTextbox(play, NV_MM_TEXT(0xF5), NULL);
        }
    } else {
        return false;
    }

    if (STOLEN_ITEM_1 == MM_STOLEN_ITEM_NONE) {
        SET_STOLEN_ITEM_1(itemId1);
    } else {
        SET_STOLEN_ITEM_2(itemId1);
    }

    return true;
}

/** MM's func_80C10DE8: puts count of item into the ring of 8 drop spots, every fifth spot round. */
static void NvMmThiefbird_PlaceDrops(s32 items[], s32 count, s32 item) {
    s32 i;
    s32 idx = 0;

    for (i = 0; i < count; i++) {
        s32 j = 0;

        while (items[idx] != -1) {
            idx = (idx + 5) % 8;
            if (j == 8) {
                break;
            }
            j++;
        }

        items[idx] = item;
        idx = (idx + 5) % 8;
    }
}

/** MM's func_80C10E98: knocks Link's bombs, arrows and rupees out around him; false when he has none. */
static s32 NvMmThiefbird_KnockOutItems(PlayState* play) {
    Player* player = GET_PLAYER(play);
    s32 purple;
    s32 tmp;
    s32 bombs;
    s32 arrows;
    s32 green;
    s16 yaw = 0;
    s32 red;
    s32 rupees;
    s32 blue;
    s32 i;
    s32 dropItem00Ids[8];
    s32 slots;

    for (i = 0; i < ARRAY_COUNT(dropItem00Ids); i++) {
        dropItem00Ids[i] = -1; // ITEM00_NO_DROP
    }

    if (AMMO(ITEM_BOMB) >= 5) {
        bombs = 1;
        dropItem00Ids[1] = ITEM00_BOMBS_B;
    } else {
        bombs = 0;
    }

    if (AMMO(ITEM_BOW) >= 10) {
        arrows = 1;
        dropItem00Ids[5] = ITEM00_ARROWS_MEDIUM;
    } else {
        arrows = 0;
    }

    rupees = (gSaveContext.rupees / 4) * 3;
    purple = rupees / 50;
    slots = (-bombs - arrows);
    slots += 8;
    if (slots < purple) {
        purple = slots;
    }
    tmp = purple;

    for (i = 0; i < tmp; i++) {
        if (Rand_ZeroOne() < 0.5f) {
            purple--;
        }
    }

    i = slots - purple;
    rupees -= purple * 50;

    NvMmThiefbird_PlaceDrops(dropItem00Ids, purple, ITEM00_RUPEE_PURPLE);
    red = rupees / 20;
    if (i < red) {
        red = i;
    }
    i -= red;
    rupees -= red * 20;

    NvMmThiefbird_PlaceDrops(dropItem00Ids, red, ITEM00_RUPEE_RED);
    blue = rupees / 5;
    if (i < blue) {
        blue = i;
    }
    i -= blue;
    rupees -= blue * 5;

    NvMmThiefbird_PlaceDrops(dropItem00Ids, blue, ITEM00_RUPEE_BLUE);
    green = (i < rupees) ? i : rupees;

    NvMmThiefbird_PlaceDrops(dropItem00Ids, green, ITEM00_RUPEE_GREEN);
    if ((bombs + arrows + purple + red + blue + green) == 0) {
        return false;
    } else {
        Vec3f pos;

        for (i = 0; i < ARRAY_COUNT(dropItem00Ids); i++) {
            pos.x = (Math_SinS(yaw) * 40.0f) + player->actor.world.pos.x;
            pos.y = player->actor.world.pos.y + 20.0f;
            pos.z = (Math_CosS(yaw) * 40.0f) + player->actor.world.pos.z;
            if (dropItem00Ids[i] != -1) {
                EnItem00* item = Item_DropCollectible(play, &pos, dropItem00Ids[i]);

                if (item != NULL) {
                    item->actor.velocity.y = Rand_ZeroFloat(3.0f) + 6.0f;
                    item->actor.speedXZ = Rand_ZeroFloat(3.0f) + 3.0f;
                    item->actor.world.rot.y = yaw;
                }
                yaw += (s16)(0x10000 / (bombs + arrows + purple + red + blue + green));
            }
        }
    }

    AMMO(ITEM_BOMB) -= bombs * 5;
    AMMO(ITEM_BOW) -= arrows * 10;
    Rupees_ChangeBy(-((purple * 50) + (red * 20) + (blue * 5) + green));
    if (getenv("NV_LOG") != NULL) {
        printf("NVMM takkuri: knocks out %d bombs, %d arrows, %d rupees\n", bombs * 5, arrows * 10,
               (purple * 50) + (red * 20) + (blue * 5) + green);
        fflush(stdout);
    }
    return true;
}

/** MM's func_80C11338: the nearest of the drops it takes, still out and not under Link. */
static void NvMmThiefbird_FindDrop(NvMmThiefbird* this, PlayState* play) {
    Player* player = GET_PLAYER(play);
    Actor* actor = play->actorCtx.actorLists[ACTORCAT_MISC].head;
    f32 nearest = 5000.0f;
    s32 i;
    f32 dist;

    this->unk_3EC = NULL;

    for (; actor != NULL; actor = actor->next) {
        EnItem00* item = (EnItem00*)actor;

        if ((actor->id != ACTOR_EN_ITEM00) || (item->unk_15A <= 0)) {
            continue;
        }
        if (Actor_WorldDistXZToActor(&player->actor, actor) > 10.0f) {
            for (i = 0; i < ARRAY_COUNT(sDropItems); i++) {
                if (actor->params == sDropItems[i]) {
                    break;
                }
            }

            if (i != ARRAY_COUNT(sDropItems)) {
                dist = Actor_WorldDistXYZToActor(&this->actor, actor);
                if (dist < nearest) {
                    this->unk_3EC = item;
                    nearest = dist;
                }
            }
        }
    }
}

static void NvMmThiefbird_Freeze(NvMmThiefbird* this) {
    this->drawDmgEffType = NV_MM_DMGEFF_FROZEN_NO_SFX;
    this->drawDmgEffScale = 0.5f;
    this->drawDmgEffFrozenSteamScale = 0.75f;
    this->drawDmgEffAlpha = 1.0f;
    this->actor.flags &= ~ACTOR_FLAG_HOOKSHOT_PULLS_ACTOR;
    Actor_SetColorFilter(&this->actor, 0x4000, 255, 0, 80);
}

static void NvMmThiefbird_Thaw(NvMmThiefbird* this, PlayState* play) {
    if (this->drawDmgEffType == NV_MM_DMGEFF_FROZEN_NO_SFX) {
        this->drawDmgEffType = NV_MM_DMGEFF_FIRE;
        this->drawDmgEffAlpha = 0.0f;
        NvMmEnemy_SpawnIceEffects(play, &this->actor, this->bodyPartsPos, EN_THIEFBIRD_BODYPART_MAX, 2, 0.2f, 0.2f);
        this->actor.flags |= ACTOR_FLAG_HOOKSHOT_PULLS_ACTOR;
    }
}

static void NvMmThiefbird_SetupFly(NvMmThiefbird* this) {
    Animation_MorphToLoop(&this->skelAnime, sFlyAnim, -4.0f);
    this->unk_18E = 60;
    this->collider.base.acFlags |= AC_ON;
    this->actionFunc = NvMmThiefbird_Fly;
}

static void NvMmThiefbird_Fly(NvMmThiefbird* this, PlayState* play) {
    Player* player = GET_PLAYER(play);
    s32 onAnimFirstFrame;

    SkelAnime_Update(&this->skelAnime);
    onAnimFirstFrame = Animation_OnFrame(&this->skelAnime, 0.0f);
    this->actor.speedXZ = (Rand_ZeroOne() * 1.5f) + 3.0f;

    if (this->actor.bgCheckFlags & BGCHECKFLAG_WALL) {
        this->unk_192 = this->actor.wallYaw;
    } else if (Actor_WorldDistXZToPoint(&this->actor, &this->actor.home.pos) > 300.0f) {
        this->unk_192 = Actor_WorldYawTowardPoint(&this->actor, &this->actor.home.pos);
    }

    if (!Math_SmoothStepToS(&this->actor.shape.rot.y, this->unk_192, 5, 0x300, 0x10) && onAnimFirstFrame &&
        (Rand_ZeroOne() < 0.1f)) {
        s16 yaw = Actor_WorldYawTowardPoint(&this->actor, &this->actor.home.pos) - this->actor.shape.rot.y;

        if (yaw > 0) {
            this->unk_192 += Rand_S16Offset(4096, 4096);
        } else {
            this->unk_192 -= Rand_S16Offset(4096, 4096);
        }
        Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_THIEFBIRD_VOICE);
    }

    if ((this->actor.yDistToWater > -40.0f) || (this->actor.bgCheckFlags & BGCHECKFLAG_GROUND)) {
        this->unk_190 = -4096;
    } else if (this->actor.world.pos.y < (this->actor.home.pos.y - 75.0f)) {
        this->unk_190 = -Rand_S16Offset(2048, 2048);
    } else if ((this->actor.home.pos.y + 75.0f) < this->actor.world.pos.y) {
        this->unk_190 = Rand_S16Offset(2048, 2048);
    }

    if (!Math_SmoothStepToS(&this->actor.shape.rot.x, this->unk_190, 10, 0x100, 8) && onAnimFirstFrame &&
        (Rand_ZeroOne() < 0.1f)) {
        if (this->actor.home.pos.y < this->actor.world.pos.y) {
            this->unk_190 -= Rand_S16Offset(0x400, 0x400);
        } else {
            this->unk_190 += Rand_S16Offset(0x400, 0x400);
        }

        this->unk_190 = CLAMP(this->unk_190, -4096, 4096);
    }

    if (this->unk_18E != 0) {
        this->unk_18E--;
    }

    if ((this->unk_18E == 0) && (this->actor.xzDistToPlayer < 300.0f) &&
        !(player->stateFlags1 & PLAYER_STATE1_ON_HORSE) && (NvMmMask_Worn() != MM_PLAYER_MASK_STONE) &&
        (this->actor.yDistToWater < -40.0f)) {
        NvMmThiefbird_SetupAttack(this);
    }
}

static void NvMmThiefbird_SetupAttack(NvMmThiefbird* this) {
    Animation_MorphToLoop(&this->skelAnime, sAttackAnim, -10.0f);
    this->unk_18E = 300;
    this->actionFunc = NvMmThiefbird_Attack;
    this->actor.speedXZ = 5.0f;
    NvMmThiefbird_Log(this, "swoops at Link");
}

static void NvMmThiefbird_Attack(NvMmThiefbird* this, PlayState* play) {
    Player* player = GET_PLAYER(play);
    s16 pitch;

    SkelAnime_Update(&this->skelAnime);
    if (Animation_OnFrame(&this->skelAnime, 1.0f)) {
        Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_KAICHO_FLUTTER);
    }

    if (this->unk_18E != 0) {
        this->unk_18E--;
    }

    pitch = Actor_WorldPitchTowardActor(&this->actor, &player->actor);
    pitch = CLAMP(pitch, -0x2800, 0x2800);
    Math_SmoothStepToS(&this->actor.shape.rot.x, pitch, 4, 0x800, 0x80);
    if (this->actor.bgCheckFlags & BGCHECKFLAG_WALL) {
        Math_SmoothStepToS(&this->actor.shape.rot.y, this->actor.wallYaw, 6, 0x1000, 0x100);
    } else if (Actor_IsFacingPlayer(&this->actor, 0x3C00) || (this->actor.xzDistToPlayer > 120.0f)) {
        s16 rot = (s16)(this->actor.yawTowardsPlayer - player->actor.shape.rot.y) + 0x8000;

        if (rot > 0x4000) {
            rot = this->actor.yawTowardsPlayer + 0x3000;
        } else if (rot < -0x4000) {
            rot = this->actor.yawTowardsPlayer - 0x3000;
        } else {
            rot = this->actor.yawTowardsPlayer;
        }
        Math_SmoothStepToS(&this->actor.shape.rot.y, rot, 4, 0x1000, 0x100);
    }

    if ((this->unk_18E == 0) || (player->stateFlags1 & PLAYER_STATE1_ON_HORSE) ||
        (NvMmMask_Worn() == MM_PLAYER_MASK_STONE) || (this->collider.base.atFlags & AT_HIT) ||
        (this->actor.bgCheckFlags & BGCHECKFLAG_GROUND) || (this->actor.yDistToWater > -40.0f)) {
        if (this->collider.base.atFlags & AT_HIT) {
            this->collider.base.atFlags &= ~AT_HIT;
            Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_THIEFBIRD_VOICE);
            if (!(this->collider.base.atFlags & AT_BOUNCED)) {
                NvMmThiefbird_Log(this, "pecks Link");
                if (sHasEscapePos && (CUR_UPG_VALUE(UPG_QUIVER) != 0) &&
                    ((STOLEN_ITEM_1 == MM_STOLEN_ITEM_NONE) || (STOLEN_ITEM_2 == MM_STOLEN_ITEM_NONE)) &&
                    (Rand_ZeroOne() < 0.5f) && NvMmThiefbird_StealItem(this, play)) {
                    NvMmThiefbird_SetupFlee(this);
                } else if (NvMmThiefbird_KnockOutItems(play)) {
                    NvMmThiefbird_FindDrop(this, play);
                    NvMmThiefbird_SetupCollect(this);
                } else {
                    NvMmThiefbird_SetupFly(this);
                }
            } else {
                NvMmThiefbird_Log(this, "bounced off the shield");
                NvMmThiefbird_SetupBounced(this);
            }
        } else {
            NvMmThiefbird_SetupFly(this);
        }
    }
}

static void NvMmThiefbird_SetupDying(NvMmThiefbird* this) {
    this->actor.speedXZ = 0.0f;
    this->actor.velocity.y = 0.0f;
    Animation_PlayOnce(&this->skelAnime, sDeathAnim);
    this->actor.bgCheckFlags &= ~BGCHECKFLAG_GROUND;
    this->actor.shape.rot.x = 0;
    this->unk_18E = 40;
    this->actor.velocity.y = 0.0f;
    Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_THIEFBIRD_DEAD);
    Actor_SetColorFilter(&this->actor, 0x4000, 255, 0, 40);
    this->collider.base.acFlags &= ~AC_ON;
    this->actor.flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED;
    this->unk_192 = 0x1C00;
    this->actionFunc = NvMmThiefbird_Dying;
    NvMmThiefbird_Log(this, "dying");
}

static void NvMmThiefbird_Dying(NvMmThiefbird* this, PlayState* play) {
    this->actor.colorFilterTimer = 40;
    if (this->unk_18E != 0) {
        this->unk_18E--;
    }

    if (this->drawDmgEffType == NV_MM_DMGEFF_FROZEN_NO_SFX) {
        if (this->unk_18E >= 38) {
            return;
        }
        NvMmThiefbird_Thaw(this, play);
        this->actor.speedXZ = 4.0f;
    }

    if (this->unk_18E < 20) {
        Math_ScaledStepToS(&this->unk_192, 0, 0x200);
    }

    this->actor.shape.rot.y += this->unk_192;
    if (this->unk_18E == 0) {
        NvMmThiefbird_SetupFall(this);
    }
}

static void NvMmThiefbird_SetupFall(NvMmThiefbird* this) {
    this->actor.flags &= ~ACTOR_FLAG_ATTENTION_ENABLED;
    this->actionFunc = NvMmThiefbird_Fall;
    this->actor.gravity = -0.5f;
}

static void NvMmThiefbird_Fall(NvMmThiefbird* this, PlayState* play) {
    s32 i;
    s32 j;

    if (Math_ScaledStepToS(&this->actor.shape.rot.x, -0x8000, 0x800)) {
        Math_ScaledStepToS(&this->unk_192, 0x1C00, 0x200);
        this->actor.shape.rot.y += this->unk_192;
    }

    if ((this->actor.bgCheckFlags & BGCHECKFLAG_GROUND) || (this->actor.floorHeight == BGCHECK_Y_MIN)) {
        for (i = 0; i < EN_THIEFBIRD_BODYPART_MAX; i++) {
            NvMmEnemy_SpawnDeathSmoke(play, &this->bodyPartsPos[i], &sZeroVec, &sZeroVec, 0x8C, 0, 0);
        }

        SoundSource_PlaySfxAtFixedWorldPos(play, &this->actor.world.pos, 11, NV_MM_SE_EN_EXTINCT);
        Item_DropCollectible(play, &this->actor.world.pos, ITEM00_RUPEE_ORANGE); // (MM's huge rupee: 200)

        for (i = 0; i < ARRAY_COUNT(sDropItems); i++) {
            for (j = 0; j < this->unk_196[i]; j++) {
                Item_DropCollectible(play, &this->actor.world.pos, sDropItems[i]);
            }
        }

        NvMmThiefbird_Log(this, "dead");
        Actor_Kill(&this->actor);
    }
}

static void NvMmThiefbird_SetupDamaged(NvMmThiefbird* this, PlayState* play) {
    Animation_MorphToLoop(&this->skelAnime, sFlyWithItemAnim, -4.0f);
    NvMmThiefbird_SpawnFeathers(this, 15);
    if (this->actor.colChkInfo.damageEffect != 3) {
        this->actor.speedXZ = 4.0f;
    } else {
        this->actor.speedXZ = 0.0f;
    }

    if (this->actor.colChkInfo.damageEffect == 5) {
        Actor_SetColorFilter(&this->actor, 0, 255, 0, 40);
        Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_COMMON_FREEZE);
    } else if (this->actor.colChkInfo.damageEffect == 1) {
        Actor_SetColorFilter(&this->actor, 0, 255, 0, 40);
        Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_COMMON_FREEZE);
    } else {
        Actor_SetColorFilter(&this->actor, 0x4000, 255, 0, 40);
        Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_THIEFBIRD_DAMAGE);
    }

    this->collider.base.acFlags &= ~AC_ON;
    if (this->unk_3E8 == NULL) {
        this->unk_190 = -0x1000;
        this->unk_192 = this->actor.yawTowardsPlayer + 0x8000;
    } else {
        this->unk_190 = Actor_WorldPitchTowardPoint(&this->actor, &sEscapePos);
    }

    this->unk_18E = 40;

    if (Rand_ZeroOne() < 0.9f) {
        Item_DropCollectible(play, &this->actor.focus.pos, ITEM00_RUPEE_GREEN);
    }

    if (Rand_ZeroOne() < 0.6f) {
        Item_DropCollectible(play, &this->actor.focus.pos, ITEM00_RUPEE_GREEN);
    }

    if (Rand_ZeroOne() < 0.3f) {
        Item_DropCollectible(play, &this->actor.focus.pos, ITEM00_RUPEE_GREEN);
    }
    this->actionFunc = NvMmThiefbird_Damaged;
    NvMmThiefbird_Log(this, "hit");
}

static void NvMmThiefbird_Damaged(NvMmThiefbird* this, PlayState* play) {
    f32 roll;

    if (this->unk_18E != 0) {
        this->unk_18E--;
    }

    if (this->drawDmgEffType == NV_MM_DMGEFF_FROZEN_NO_SFX) {
        if (this->unk_18E >= 38) {
            return;
        }
        NvMmThiefbird_Thaw(this, play);
        this->actor.speedXZ = 4.0f;
    }

    SkelAnime_Update(&this->skelAnime);
    if (this->actor.bgCheckFlags & BGCHECKFLAG_WALL) {
        this->unk_192 = this->actor.wallYaw;
    } else if (this->unk_3E8 == NULL) {
        this->unk_192 = this->actor.yawTowardsPlayer + 0x8000;
    } else {
        this->unk_192 = Actor_WorldYawTowardPoint(&this->actor, &sEscapePos);
        this->unk_190 = Actor_WorldPitchTowardPoint(&this->actor, &sEscapePos);
    }

    Math_SmoothStepToS(&this->actor.shape.rot.y, this->unk_192, 6, 0x1000, 0x100);
    Math_SmoothStepToS(&this->actor.shape.rot.x, this->unk_190, 5, 0x100, 0x10);
    roll = (this->unk_18E * 153.6f) + 0x800;
    this->actor.shape.rot.z = Math_SinS(this->unk_18E * 0x1999) * roll;
    if (this->unk_18E == 0) {
        if (this->unk_3E8 != NULL) {
            NvMmThiefbird_SetupFlee(this);
        } else if (this->unk_3EC != NULL) {
            NvMmThiefbird_SetupCollect(this);
        } else {
            NvMmThiefbird_SetupFly(this);
        }
    }
}

static void NvMmThiefbird_SetupBounced(NvMmThiefbird* this) {
    Animation_MorphToLoop(&this->skelAnime, sFlyWithItemAnim, -4.0f);
    NvMmThiefbird_SpawnFeathers(this, 15);
    this->unk_190 = -0x1000;
    this->unk_192 = this->actor.yawTowardsPlayer + 0x8000;
    this->unk_18E = 40;
    this->actionFunc = NvMmThiefbird_Bounced;
}

static void NvMmThiefbird_Bounced(NvMmThiefbird* this, PlayState* play) {
    if (this->unk_18E != 0) {
        this->unk_18E--;
    }

    SkelAnime_Update(&this->skelAnime);
    if (this->actor.bgCheckFlags & BGCHECKFLAG_WALL) {
        this->unk_192 = this->actor.wallYaw;
    } else {
        this->unk_192 = this->actor.yawTowardsPlayer + 0x8000;
    }

    Math_SmoothStepToS(&this->actor.shape.rot.y, this->unk_192, 6, 0x1000, 0x100);
    Math_SmoothStepToS(&this->actor.shape.rot.x, this->unk_190, 5, 0x100, 0x10);

    if (this->unk_18E == 0) {
        NvMmThiefbird_SetupFly(this);
    }
}

static void NvMmThiefbird_SetupFlee(NvMmThiefbird* this) {
    Animation_Change(&this->skelAnime, sFlyWithItemAnim, 2.0f, 0.0f, 0.0f, ANIMMODE_LOOP, -4.0f);
    this->actor.flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED;
    this->collider.base.acFlags |= AC_ON;
    this->actionFunc = NvMmThiefbird_Flee;
    this->actor.speedXZ = 12.0f;
    NvMmThiefbird_Log(this, "flies off with it");
}

static void NvMmThiefbird_Flee(NvMmThiefbird* this, PlayState* play) {
    Actor* projectile;
    s16 pitchDiff;

    SkelAnime_Update(&this->skelAnime);

    if (this->actor.bgCheckFlags & BGCHECKFLAG_WALL) {
        this->unk_192 = this->actor.wallYaw;
    } else {
        this->unk_192 = Actor_WorldYawTowardPoint(&this->actor, &sEscapePos);
    }

    Math_SmoothStepToS(&this->actor.shape.rot.y, this->unk_192, 6, 0x1000, 0x100);
    Math_SmoothStepToS(&this->actor.shape.rot.x, Actor_WorldPitchTowardPoint(&this->actor, &sEscapePos), 6, 0x1000,
                       0x100);

    // MM's func_800BC270 (arrows, the hookshot and the like flying its way): OoT's own
    projectile = Actor_GetProjectileActor(play, &this->actor, 80.0f);
    if (projectile != NULL) {
        pitchDiff = projectile->world.rot.x - Actor_WorldPitchTowardPoint(projectile, &this->actor.focus.pos);
        if (ABS(pitchDiff) < 0x1800) {
            if (pitchDiff > 0) {
                this->unk_3E0 = 25.0f;
            } else {
                this->unk_3E0 = -25.0f;
            }
        }
    }

    if (!Math_StepToF(&this->unk_3E0, 0.0f, 5.0f)) {
        this->actor.world.pos.x +=
            this->unk_3E0 * Math_SinS(this->actor.shape.rot.x) * Math_SinS(this->actor.shape.rot.y);
        this->actor.world.pos.y += this->unk_3E0 * Math_CosS(this->actor.shape.rot.x);
        this->actor.world.pos.x += // (MM's own: x twice)
            this->unk_3E0 * Math_SinS(this->actor.shape.rot.x) * Math_CosS(this->actor.shape.rot.y);
    }

    if (Actor_WorldDistXYZToPoint(&this->actor, &sEscapePos) < 1000.0f) {
        NvMmThiefbird_SetupEscaped(this);
    }
}

static void NvMmThiefbird_SetupEscaped(NvMmThiefbird* this) {
    this->actor.flags &= ~ACTOR_FLAG_ATTENTION_ENABLED;
    this->collider.base.acFlags &= ~AC_ON;
    this->actionFunc = NvMmThiefbird_Escaped;
}

static void NvMmThiefbird_Escaped(NvMmThiefbird* this, PlayState* play) {
    SkelAnime_Update(&this->skelAnime);
    Math_ApproachS(&this->actor.shape.rot.x, 0x3000, 6, 0x1000);
    if (this->actor.yDistToPlayer > 100.0f) {
        NvMmThiefbird_Log(this, "gone with it");
        Actor_Kill(&this->actor);
    }
}

static void NvMmThiefbird_SetupCollect(NvMmThiefbird* this) {
    Animation_MorphToLoop(&this->skelAnime, sFlyAnim, -4.0f);
    Animation_Change(&this->skelAnime, sFlyAnim, 1.0f, 0.0f, 0.0f, ANIMMODE_LOOP_INTERP, -4.0f);
    this->unk_190 = 0;
    this->collider.base.acFlags |= AC_ON;
    this->actor.flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED;
    this->actionFunc = NvMmThiefbird_Collect;
    this->actor.speedXZ = 4.0f;
    this->skelAnime.playSpeed = 3.0f;
}

static void NvMmThiefbird_Collect(NvMmThiefbird* this, PlayState* play) {
    Player* player = GET_PLAYER(play);
    s16 pitch;
    f32 dist;

    SkelAnime_Update(&this->skelAnime);
    if ((this->unk_3EC != NULL) && ((this->unk_3EC->actor.update == NULL) || (this->unk_3EC->unk_15A == 0) ||
                                    (Actor_WorldDistXZToActor(&player->actor, &this->unk_3EC->actor) <= 10.0f))) {
        this->unk_3EC = NULL;
    }

    if (this->unk_190 == -0x3800) {
        if (Math_ScaledStepToS(&this->unk_194, this->unk_190, 0xE00)) {
            this->unk_190 = 0;
        }
    } else {
        Math_ScaledStepToS(&this->unk_194, 0, 0x200);
    }

    if (this->unk_3EC == NULL) {
        NvMmThiefbird_FindDrop(this, play);
    }

    if (this->unk_3EC != NULL) {
        if (this->actor.bgCheckFlags & BGCHECKFLAG_WALL) {
            Math_SmoothStepToS(&this->actor.shape.rot.y, this->actor.wallYaw, 3, 0x2000, 0x100);
        } else {
            Math_SmoothStepToS(&this->actor.shape.rot.y, Actor_WorldYawTowardActor(&this->actor, &this->unk_3EC->actor),
                               3, 0x2000, 0x100);
        }
        pitch = Math_Vec3f_Pitch(&this->bodyPartsPos[EN_THIEFBIRD_BODYPART_9], &this->unk_3EC->actor.world.pos);
        pitch = CLAMP(pitch, -0x3000, 0x3000);
        Math_SmoothStepToS(&this->actor.shape.rot.x, pitch, 4, 0x800, 0x80);
        dist = Actor_WorldDistXYZToPoint(&this->unk_3EC->actor, &this->bodyPartsPos[EN_THIEFBIRD_BODYPART_9]);
        this->actor.speedXZ = (0.02f * dist) + 2.0f;
        this->actor.speedXZ = CLAMP_MAX(this->actor.speedXZ, 4.0f);
        if ((this->unk_3EC->actor.speedXZ <= 0.0f) && (dist < 40.0f)) {
            s32 i;

            this->unk_3EC->unk_15A = 0; // (MM's unk152: the drop vanishes)
            for (i = 0; i < ARRAY_COUNT(sDropItems); i++) {
                if (this->unk_3EC->actor.params == sDropItems[i]) {
                    this->unk_196[i]++;
                    break;
                }
            }
            this->unk_3EC = NULL;
            this->unk_194 = 0x100;
            this->unk_190 = -0x3800;
            NvMmThiefbird_Log(this, "snatches up a drop");
        }
    } else {
        this->actor.speedXZ = 4.0f;
        if (this->actor.bgCheckFlags & BGCHECKFLAG_WALL) {
            Math_SmoothStepToS(&this->actor.shape.rot.y, this->actor.wallYaw, 6, 0x1000, 0x100);
        } else {
            Math_SmoothStepToS(&this->actor.shape.rot.y, this->actor.yawTowardsPlayer + 0x8000, 6, 0x1000, 0x100);
        }

        Math_SmoothStepToS(&this->actor.shape.rot.x, -0x800, 4, 0x800, 0x80);
        if (this->unk_194 == 0) {
            this->actor.flags &= ~ACTOR_FLAG_UPDATE_CULLING_DISABLED;
            NvMmThiefbird_SetupFly(this);
        }
    }
}

static void NvMmThiefbird_UpdateDamage(NvMmThiefbird* this, PlayState* play) {
    s32 i;

    if (this->collider.base.acFlags & AC_HIT) {
        ColliderJntSphElement* hit = NULL;

        this->collider.base.acFlags &= ~AC_HIT;
        for (i = 0; i < ARRAY_COUNT(this->colliderElements); i++) {
            if (this->collider.elements[i].info.bumperFlags & BUMP_HIT) {
                hit = &this->collider.elements[i];
                break;
            }
        }
        if ((hit == NULL) || !NvMmEnemy_TakeDamage(&this->actor, &hit->info, sDamageTable)) {
            return; // MM leaves a hit its table ignores alone
        }
        this->collider.base.atFlags &= ~AT_HIT;
        NvMmEnemy_SetDropFlag(&this->actor, &this->collider.elements[0].info);
        NvMmThiefbird_Thaw(this, play);
        this->unk_194 = 0;

        if (this->actor.colChkInfo.damageEffect == 3) {
            NvMmThiefbird_Freeze(this);
        } else if (this->actor.colChkInfo.damageEffect == 4) {
            this->drawDmgEffType = NV_MM_DMGEFF_LIGHT_ORBS;
            this->drawDmgEffScale = 0.5f;
            this->drawDmgEffAlpha = 4.0f;
            // MM: En_Clear_Tag's large light rays at the hit (mm/BACKLOG.md)
        } else if (this->actor.colChkInfo.damageEffect == 2) {
            this->drawDmgEffType = NV_MM_DMGEFF_FIRE;
            this->drawDmgEffScale = 0.5f;
            this->drawDmgEffAlpha = 4.0f;
        } else if (this->actor.colChkInfo.damageEffect == 5) {
            this->drawDmgEffType = NV_MM_DMGEFF_ELECTRIC_SPARKS_SMALL;
            this->drawDmgEffScale = 0.5f;
            this->drawDmgEffAlpha = 2.0f;
        }

        if (this->unk_3E8 != NULL) {
            this->actor.colChkInfo.damage = 0;
        }

        if (!Actor_ApplyDamage(&this->actor)) {
            this->actor.colChkInfo.health = 0;
            Enemy_StartFinishingBlow(play, &this->actor);
            NvMmThiefbird_SpawnFeathers(this, 40);
            NvMmThiefbird_SetupDying(this);
        } else {
            NvMmThiefbird_SetupDamaged(this, play);
        }
    }
}

/** MM's func_80C12D00: the feathers drift down, swaying. */
static void NvMmThiefbird_UpdateFeathers(NvMmThiefbird* this) {
    static Vec3f sFeatherAccel = { 0.0f, -0.15f, 0.0f };
    s32 i;
    f32 dir;
    NvMmThiefbirdFeather* ptr = &this->feathers[0];

    for (i = 0; i < ARRAY_COUNT(this->feathers); i++, ptr++) {
        if (ptr->life != 0) {
            ptr->life--;
            Math_Vec3f_Sum(&ptr->pos, &ptr->vel, &ptr->pos);
            Math_Vec3f_Sum(&ptr->vel, &sFeatherAccel, &ptr->vel);
            ptr->timer++;
            Math_StepToF(&ptr->vel.x, 0.0f, 0.05f);
            Math_StepToF(&ptr->vel.z, 0.0f, 0.05f);
            if (ptr->vel.y < -0.5f) {
                ptr->vel.y = -0.5f;
            }

            dir = ((i % 2) != 0) ? -1.0f : 1.0f;

            ptr->roll = Math_SinS(ptr->timer * 0x7D0) * 0x2000;
            ptr->yaw += (s16)(s32)(0x666 * fabsf(Math_SinS(ptr->timer * 0xBB8)) * dir);
        }
    }
}

void NvMmThiefbird_Update(Actor* thisx, PlayState* play) {
    NvMmThiefbird* this = (NvMmThiefbird*)thisx;

    NvMmThiefbird_UpdateDamage(this, play);
    this->actionFunc(this, play);
    this->actor.world.rot.y = this->actor.shape.rot.y;
    this->actor.world.rot.x = -this->actor.shape.rot.x;
    if (this->actor.colChkInfo.health != 0) {
        Actor_MoveXYZ(&this->actor);
    } else {
        Actor_MoveXZGravity(&this->actor);
    }

    Actor_UpdateBgCheckInfo(play, &this->actor, 25.0f, 25.0f, 50.0f, 1 | 2 | 4);
    if (this->actionFunc == NvMmThiefbird_Attack) {
        CollisionCheck_SetAT(play, &play->colChkCtx, &this->collider.base);
    }

    if (this->collider.base.acFlags & AC_ON) {
        CollisionCheck_SetAC(play, &play->colChkCtx, &this->collider.base);
    }

    CollisionCheck_SetOC(play, &play->colChkCtx, &this->collider.base);
    if (this->drawDmgEffAlpha > 0.0f) {
        if (this->drawDmgEffType != NV_MM_DMGEFF_FROZEN_NO_SFX) {
            Math_StepToF(&this->drawDmgEffAlpha, 0.0f, 0.05f);
            this->drawDmgEffScale = (this->drawDmgEffAlpha + 1.0f) * 0.25f;
            this->drawDmgEffScale = CLAMP_MAX(this->drawDmgEffScale, 0.5f);
        } else if (!Math_StepToF(&this->drawDmgEffFrozenSteamScale, 0.5f, 0.0125f)) {
            Actor_PlaySfx_Flagged(&this->actor, NV_MM_SE_EV_ICE_FREEZE - SFX_FLAG);
        }
    }

    NvMmThiefbird_UpdateFeathers(this);

    if (((this->skelAnime.animation == sFlyAnim) && Animation_OnFrame(&this->skelAnime, 13.0f)) ||
        ((this->skelAnime.animation == sFlyWithItemAnim) && Animation_OnFrame(&this->skelAnime, 1.0f))) {
        Audio_PlayActorSound2(&this->actor, NV_MM_SE_EN_KAICHO_FLUTTER);
    }
}

static s32 NvMmThiefbird_OverrideLimbDraw(PlayState* play, s32 limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot,
                                          void* thisx) {
    NvMmThiefbird* this = (NvMmThiefbird*)thisx;

    if ((limbIndex == TAKKURI_LIMB_RIGHT_EAR) || (limbIndex == TAKKURI_LIMB_LEFT_EAR)) {
        this->unk_3E4 = *dList;
        *dList = NULL;
    } else if (limbIndex == TAKKURI_LIMB_STOLEN_ITEM) {
        *dList = NULL;
    } else if (limbIndex == TAKKURI_LIMB_NECK) {
        rot->z += this->unk_194;
    }

    return false;
}

static s8 sLimbToBodyParts[TAKKURI_LIMB_MAX] = {
    BODYPART_NONE, // TAKKURI_LIMB_NONE
    0,             // TAKKURI_LIMB_BODY
    BODYPART_NONE, // TAKKURI_LIMB_LEFT_WING_BASE
    1,             // TAKKURI_LIMB_LEFT_WING_MIDDLE
    3,             // TAKKURI_LIMB_LEFT_WING_TIP
    BODYPART_NONE, // TAKKURI_LIMB_RIGHT_WING_BASE
    2,             // TAKKURI_LIMB_RIGHT_WING_MIDDLE
    5,             // TAKKURI_LIMB_RIGHT_WING_TIP
    BODYPART_NONE, // TAKKURI_LIMB_NECK
    BODYPART_NONE, // TAKKURI_LIMB_HEAD
    7,             // TAKKURI_LIMB_RIGHT_EAR
    8,             // TAKKURI_LIMB_LEFT_EAR
    9,             // TAKKURI_LIMB_LOWER_BEAK
    BODYPART_NONE, // TAKKURI_LIMB_EYES
    BODYPART_NONE, // TAKKURI_LIMB_LEGS
    10,            // TAKKURI_LIMB_FEET
    BODYPART_NONE, // TAKKURI_LIMB_STOLEN_ITEM
};

static void NvMmThiefbird_PostLimbDraw(PlayState* play, s32 limbIndex, Gfx** dList, Vec3s* rot, void* thisx) {
    NvMmThiefbird* this = (NvMmThiefbird*)thisx;
    s8 bodyPartIndex;

    Collider_UpdateSpheres(limbIndex, &this->collider);
    if ((limbIndex == TAKKURI_LIMB_RIGHT_EAR) || (limbIndex == TAKKURI_LIMB_LEFT_EAR)) {
        OPEN_DISPS(play->state.gfxCtx);

        Matrix_ReplaceRotation(&play->billboardMtxF);
        gSPMatrix(POLY_OPA_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
        gSPDisplayList(POLY_OPA_DISP++, this->unk_3E4);

        CLOSE_DISPS(play->state.gfxCtx);
    } else if (limbIndex == TAKKURI_LIMB_STOLEN_ITEM) {
        if (this->unk_3E8 != NULL) {
            OPEN_DISPS(play->state.gfxCtx);

            if (this->unk_3E8 == sStolenBottleDL) {
                gSPMatrix(POLY_XLU_DISP++, MATRIX_NEWMTX(play->state.gfxCtx),
                          G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
                gSPDisplayList(POLY_XLU_DISP++, this->unk_3E8);
            } else {
                gSPMatrix(POLY_OPA_DISP++, MATRIX_NEWMTX(play->state.gfxCtx),
                          G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
                gSPDisplayList(POLY_OPA_DISP++, this->unk_3E8);
            }

            CLOSE_DISPS(play->state.gfxCtx);
        }
    }

    bodyPartIndex = sLimbToBodyParts[limbIndex];
    if (bodyPartIndex != BODYPART_NONE) {
        if (bodyPartIndex == EN_THIEFBIRD_BODYPART_9) {
            Vec3f beak = { 1000.0f, 0.0f, 0.0f };

            Matrix_MultVec3f(&beak, &this->bodyPartsPos[bodyPartIndex]);
        } else {
            Matrix_MultVec3f(&sZeroVec, &this->bodyPartsPos[bodyPartIndex]);
            if ((bodyPartIndex == EN_THIEFBIRD_BODYPART_3) || (bodyPartIndex == EN_THIEFBIRD_BODYPART_5)) {
                Vec3f tip = { 2000.0f, 0.0f, 0.0f };

                Matrix_MultVec3f(&tip, &this->bodyPartsPos[bodyPartIndex + 1]);
            }
        }
    }
}

/** MM's func_80C13354: the feathers. */
static void NvMmThiefbird_DrawFeathers(NvMmThiefbird* this, PlayState* play) {
    s32 i;
    NvMmThiefbirdFeather* ptr = &this->feathers[0];

    OPEN_DISPS(play->state.gfxCtx);

    Gfx_SetupDL_25Opa(play->state.gfxCtx);
    gSPDisplayList(POLY_OPA_DISP++, TB("gTakkuriFeatherMaterialDL"));

    for (i = 0; i < ARRAY_COUNT(this->feathers); i++, ptr++) {
        if (ptr->life != 0) {
            Matrix_Translate(ptr->pos.x, ptr->pos.y, ptr->pos.z, MTXMODE_NEW);
            Matrix_ReplaceRotation(&play->billboardMtxF);
            Matrix_RotateY(BINANG_TO_RAD(ptr->yaw), MTXMODE_APPLY);
            Matrix_RotateZ(BINANG_TO_RAD(ptr->roll), MTXMODE_APPLY);
            Matrix_Translate(0.0f, -10.0f, 0.0f, MTXMODE_APPLY);
            Matrix_Scale(ptr->scale, ptr->scale, 1.0f, MTXMODE_APPLY);

            gSPMatrix(POLY_OPA_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
            gSPDisplayList(POLY_OPA_DISP++, TB("gTakkuriFeatherModelDL"));
        }
    }

    CLOSE_DISPS(play->state.gfxCtx);
}

void NvMmThiefbird_Draw(Actor* thisx, PlayState* play) {
    NvMmThiefbird* this = (NvMmThiefbird*)thisx;

    Gfx_SetupDL_25Opa(play->state.gfxCtx);
    SkelAnime_DrawFlexOpa(play, this->skelAnime.skeleton, this->skelAnime.jointTable, this->skelAnime.dListCount,
                          NvMmThiefbird_OverrideLimbDraw, NvMmThiefbird_PostLimbDraw, this);
    NvMmThiefbird_DrawFeathers(this, play);
    NvMmEnemy_DrawDamageEffects(play, &this->actor, this->bodyPartsPos, EN_THIEFBIRD_BODYPART_MAX,
                                this->drawDmgEffScale, this->drawDmgEffFrozenSteamScale, this->drawDmgEffAlpha,
                                this->drawDmgEffType);
    this->actor.focus.pos.x = this->collider.elements[1].dim.worldSphere.center.x;
    this->actor.focus.pos.y = this->collider.elements[1].dim.worldSphere.center.y;
    this->actor.focus.pos.z = this->collider.elements[1].dim.worldSphere.center.z;
}
