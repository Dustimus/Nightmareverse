// Nightmareverse: actors ported from Majora's Mask, registered with SoH's ActorDB on first use (as
// NvActors.cpp does for RE1's). Termina's rooms name them by a marker id, 0x7000 + MM's own actor id
// (mm/tools/mm_actors.py); z_nv_mm_halfday.c swaps the marker for the registered id when the room's
// actors spawn.
#include <unordered_map>
#include "soh/ActorDB.h"
#include "soh/Enhancements/game-interactor/GameInteractor.h"

extern "C" {
#include "z64.h"

void NvMmTokeidai_Init(Actor* thisx, PlayState* play);
void NvMmTokeidai_Destroy(Actor* thisx, PlayState* play);
void NvMmTokeidai_Update(Actor* thisx, PlayState* play);
extern const size_t gNvMmTokeidaiSize;
void NvMmHanabi_Init(Actor* thisx, PlayState* play);
void NvMmHanabi_Destroy(Actor* thisx, PlayState* play);
void NvMmHanabi_Update(Actor* thisx, PlayState* play);
extern const size_t gNvMmHanabiSize;
void NvMmFall_Init(Actor* thisx, PlayState* play);
void NvMmFall_Destroy(Actor* thisx, PlayState* play);
void NvMmFall_Update(Actor* thisx, PlayState* play);
extern const size_t gNvMmFallSize;
void NvMmDaiku_Init(Actor* thisx, PlayState* play);
void NvMmDaiku_Destroy(Actor* thisx, PlayState* play);
void NvMmDaiku_Update(Actor* thisx, PlayState* play);
void NvMmDaiku_Draw(Actor* thisx, PlayState* play);
extern const size_t gNvMmDaikuSize;
void NvMmStopheishi_Init(Actor* thisx, PlayState* play);
void NvMmStopheishi_Destroy(Actor* thisx, PlayState* play);
void NvMmStopheishi_Update(Actor* thisx, PlayState* play);
void NvMmStopheishi_Draw(Actor* thisx, PlayState* play);
extern const size_t gNvMmStopheishiSize;
void NvMmBombers_Init(Actor* thisx, PlayState* play);
void NvMmBombers_Destroy(Actor* thisx, PlayState* play);
void NvMmBombers_Update(Actor* thisx, PlayState* play);
void NvMmBombers_Draw(Actor* thisx, PlayState* play);
extern const size_t gNvMmBombersSize;
void NvMmEntotu_Init(Actor* thisx, PlayState* play);
void NvMmEntotu_Destroy(Actor* thisx, PlayState* play);
void NvMmEntotu_Update(Actor* thisx, PlayState* play);
extern const size_t gNvMmEntotuSize;
void NvMmKibako_Init(Actor* thisx, PlayState* play);
void NvMmKibako_Destroy(Actor* thisx, PlayState* play);
void NvMmKibako_Update(Actor* thisx, PlayState* play);
extern const size_t gNvMmKibakoSize;
void NvMmEntotu_Draw(Actor* thisx, PlayState* play);
void NvMmSyokudai_Init(Actor* thisx, PlayState* play);
void NvMmSyokudai_Destroy(Actor* thisx, PlayState* play);
void NvMmSyokudai_Update(Actor* thisx, PlayState* play);
void NvMmSyokudai_Draw(Actor* thisx, PlayState* play);
extern const size_t gNvMmSyokudaiSize;
void NvMmTsubo_Init(Actor* thisx, PlayState* play);
void NvMmTsubo_Destroy(Actor* thisx, PlayState* play);
void NvMmTsubo_Update(Actor* thisx, PlayState* play);
extern const size_t gNvMmTsuboSize;
void NvMmDoor_Init(Actor* thisx, PlayState* play);
void NvMmDoor_Destroy(Actor* thisx, PlayState* play);
void NvMmDoor_Update(Actor* thisx, PlayState* play);
void NvMmDoor_Draw(Actor* thisx, PlayState* play);
extern const size_t gNvMmDoorSize;
void NvMmPm_Init(Actor* thisx, PlayState* play);
void NvMmPm_Destroy(Actor* thisx, PlayState* play);
void NvMmPm_Update(Actor* thisx, PlayState* play);
void NvMmPm_Draw(Actor* thisx, PlayState* play);
extern const size_t gNvMmPmSize;
void NvMmPst_Init(Actor* thisx, PlayState* play);
void NvMmPst_Destroy(Actor* thisx, PlayState* play);
void NvMmPst_Update(Actor* thisx, PlayState* play);
void NvMmPst_Draw(Actor* thisx, PlayState* play);
extern const size_t gNvMmPstSize;
void NvMmAn_Init(Actor* thisx, PlayState* play);
void NvMmAn_Destroy(Actor* thisx, PlayState* play);
void NvMmAn_Update(Actor* thisx, PlayState* play);
void NvMmAn_Draw(Actor* thisx, PlayState* play);
extern const size_t gNvMmAnSize;
void NvMmAh_Init(Actor* thisx, PlayState* play);
void NvMmAh_Destroy(Actor* thisx, PlayState* play);
void NvMmAh_Update(Actor* thisx, PlayState* play);
void NvMmAh_Draw(Actor* thisx, PlayState* play);
extern const size_t gNvMmAhSize;
void NvMmLight_Init(Actor* thisx, PlayState* play);
void NvMmLight_Destroy(Actor* thisx, PlayState* play);
void NvMmLight_Update(Actor* thisx, PlayState* play);
void NvMmLight_Draw(Actor* thisx, PlayState* play);
extern const size_t gNvMmLightSize;
void NvMmYado_Init(Actor* thisx, PlayState* play);
void NvMmYado_Destroy(Actor* thisx, PlayState* play);
void NvMmYado_Update(Actor* thisx, PlayState* play);
void NvMmYado_Draw(Actor* thisx, PlayState* play);
extern const size_t gNvMmYadoSize;
void NvMmHariko_Init(Actor* thisx, PlayState* play);
void NvMmHariko_Destroy(Actor* thisx, PlayState* play);
void NvMmHariko_Update(Actor* thisx, PlayState* play);
void NvMmHariko_Draw(Actor* thisx, PlayState* play);
extern const size_t gNvMmHarikoSize;
#define NV_MM_SCENERY(Name) \
    void NvMm##Name##_Init(Actor* thisx, PlayState* play); \
    void NvMm##Name##_Destroy(Actor* thisx, PlayState* play); \
    void NvMm##Name##_Update(Actor* thisx, PlayState* play); \
    void NvMm##Name##_Draw(Actor* thisx, PlayState* play); \
    extern const size_t gNvMm##Name##Size;
NV_MM_SCENERY(Turret)
NV_MM_SCENERY(Tree)
NV_MM_SCENERY(MarketStep)
NV_MM_SCENERY(Kinoko)
NV_MM_SCENERY(Kusa)
NV_MM_SCENERY(Kanban)
NV_MM_SCENERY(Warpstone)
NV_MM_SCENERY(HitTag)
NV_MM_SCENERY(CtGear)
NV_MM_SCENERY(CtRot)
NV_MM_SCENERY(Tobira)
NV_MM_SCENERY(Step)
NV_MM_SCENERY(Guruguru)
NV_MM_SCENERY(Rz)
NV_MM_SCENERY(Ja)
NV_MM_SCENERY(Cha)
NV_MM_SCENERY(Bell)
NV_MM_SCENERY(Drs)
NV_MM_SCENERY(Muto)
NV_MM_SCENERY(Bombers2)
NV_MM_SCENERY(Ginko)
NV_MM_SCENERY(Dg)
NV_MM_SCENERY(Bombal)
NV_MM_SCENERY(Bomjima)
NV_MM_SCENERY(Bomjimb)
NV_MM_SCENERY(BomBowl)
NV_MM_SCENERY(Baba)
NV_MM_SCENERY(Suttari)
NV_MM_SCENERY(Ana)
NV_MM_SCENERY(Torch)
NV_MM_SCENERY(GrassUnit)
NV_MM_SCENERY(Grass)
NV_MM_SCENERY(Ishi)
NV_MM_SCENERY(Bombiwa)
NV_MM_SCENERY(Wood02)
NV_MM_SCENERY(Mure2)
NV_MM_SCENERY(Umajump)
NV_MM_SCENERY(IcePoly)
NV_MM_SCENERY(Bigicicle)
NV_MM_SCENERY(Breakwall)
NV_MM_SCENERY(Bean)
NV_MM_SCENERY(Swprize)
NV_MM_SCENERY(InvisRuppe)
NV_MM_SCENERY(Gs)
NV_MM_SCENERY(Gakufu)
NV_MM_SCENERY(Comb)
NV_MM_SCENERY(Bee)
NV_MM_SCENERY(Cow)
NV_MM_SCENERY(Ms)
NV_MM_SCENERY(Kibako2)
NV_MM_SCENERY(Sw)
NV_MM_SCENERY(St)
NV_MM_SCENERY(Karebaba)
NV_MM_SCENERY(Mkk)
NV_MM_SCENERY(Ruppecrow)
NV_MM_SCENERY(AObj)
NV_MM_SCENERY(Yb)
NV_MM_SCENERY(ElfMsg2)
NV_MM_SCENERY(ElfMsg6)
NV_MM_SCENERY(ObjSound)
NV_MM_SCENERY(NeoReeba)
NV_MM_SCENERY(Slime)
NV_MM_SCENERY(Snowman)
NV_MM_SCENERY(Bb)
NV_MM_SCENERY(Dekubaba)
NV_MM_SCENERY(Dodongo)
NV_MM_SCENERY(Rat)
NV_MM_SCENERY(Bat)
NV_MM_SCENERY(Thiefbird)
NV_MM_SCENERY(GrassCarry)
NV_MM_SCENERY(Kujiya)
NV_MM_SCENERY(Recepgirl)
NV_MM_SCENERY(Mm2)
NV_MM_SCENERY(Takaraya)
NV_MM_SCENERY(TakarayaWall)
NV_MM_SCENERY(KendoJs)
NV_MM_SCENERY(Maruta)
NV_MM_SCENERY(Dt)
NV_MM_SCENERY(Baisen)
NV_MM_SCENERY(Heishi)
void NvMmEtcetera_Init(Actor* thisx, PlayState* play);
void NvMmEtcetera_Destroy(Actor* thisx, PlayState* play);
void NvMmEtcetera_Update(Actor* thisx, PlayState* play);
void NvMmEtcetera_Draw(Actor* thisx, PlayState* play);
extern const size_t gNvMmEtceteraSize;
void NvMmBubble_Init(Actor* thisx, PlayState* play);
void NvMmBubble_Destroy(Actor* thisx, PlayState* play);
void NvMmBubble_Update(Actor* thisx, PlayState* play);
void NvMmBubble_Draw(Actor* thisx, PlayState* play);
extern const size_t gNvMmBubbleSize;
void NvMmBeam_Init(Actor* thisx, PlayState* play);
void NvMmBeam_Destroy(Actor* thisx, PlayState* play);
void NvMmBeam_Update(Actor* thisx, PlayState* play);
void NvMmBeam_Draw(Actor* thisx, PlayState* play);
extern const size_t gNvMmBeamSize;
void NvMmTalk_Init(Actor* thisx, PlayState* play);
void NvMmTalk_Destroy(Actor* thisx, PlayState* play);
void NvMmTalk_Update(Actor* thisx, PlayState* play);
extern const size_t gNvMmTalkSize;
void NvMmIg_Init(Actor* thisx, PlayState* play);
void NvMmIg_Destroy(Actor* thisx, PlayState* play);
void NvMmIg_Update(Actor* thisx, PlayState* play);
void NvMmIg_Draw(Actor* thisx, PlayState* play);
extern const size_t gNvMmIgSize;
void NvMmNb_Init(Actor* thisx, PlayState* play);
void NvMmNb_Destroy(Actor* thisx, PlayState* play);
void NvMmNb_Update(Actor* thisx, PlayState* play);
void NvMmNb_Draw(Actor* thisx, PlayState* play);
extern const size_t gNvMmNbSize;
}

struct NvMmActorDef {
    const char* name;
    const char* desc;
    int category;
    u32 flags;
    const size_t* size;
    ActorFunc init, destroy, update;
    ActorFunc draw = nullptr;
};

// by MM's actor id
static const std::unordered_map<int, NvMmActorDef> sNvMmActors = {
    { 0x19C,
      { "Mm_Obj_Tokeidai", "MM: the clock tower and wall clocks", ACTORCAT_BG, 0, &gNvMmTokeidaiSize,
        NvMmTokeidai_Init, NvMmTokeidai_Destroy, NvMmTokeidai_Update } },
    { 0x1EB,
      { "Mm_En_Hanabi", "MM: fireworks", ACTORCAT_ITEMACTION,
        ACTOR_FLAG_UPDATE_CULLING_DISABLED | ACTOR_FLAG_DRAW_CULLING_DISABLED, &gNvMmHanabiSize, NvMmHanabi_Init,
        NvMmHanabi_Destroy, NvMmHanabi_Update } },
    { 0x17C,
      { "Mm_En_Fall", "MM: the moon", ACTORCAT_ITEMACTION,
        ACTOR_FLAG_UPDATE_CULLING_DISABLED | ACTOR_FLAG_DRAW_CULLING_DISABLED, &gNvMmFallSize, NvMmFall_Init,
        NvMmFall_Destroy, NvMmFall_Update } },
    { 0x09C,
      { "Mm_En_Daiku", "MM: a carpenter", ACTORCAT_NPC, ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_FRIENDLY,
        &gNvMmDaikuSize, NvMmDaiku_Init, NvMmDaiku_Destroy, NvMmDaiku_Update, NvMmDaiku_Draw } },
    { 0x1C7,
      { "Mm_En_Stop_heishi", "MM: a gate guard in Clock Town", ACTORCAT_NPC,
        ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_FRIENDLY, &gNvMmStopheishiSize, NvMmStopheishi_Init,
        NvMmStopheishi_Destroy, NvMmStopheishi_Update, NvMmStopheishi_Draw } },
    { 0x280,
      { "Mm_En_Bombers", "MM: a Bomber (the blue-hatted kids)", ACTORCAT_NPC,
        ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_FRIENDLY, &gNvMmBombersSize, NvMmBombers_Init, NvMmBombers_Destroy,
        NvMmBombers_Update, NvMmBombers_Draw } },
    { 0x281,
      { "Mm_En_Bombers2", "MM: the Bombers' hideout guard", ACTORCAT_NPC,
        ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_FRIENDLY, &gNvMmBombers2Size, NvMmBombers2_Init,
        NvMmBombers2_Destroy, NvMmBombers2_Update, NvMmBombers2_Draw } },
    { 0x177,
      { "Mm_En_Ginko_Man", "MM: the bank teller", ACTORCAT_NPC, ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_FRIENDLY,
        &gNvMmGinkoSize, NvMmGinko_Init, NvMmGinko_Destroy, NvMmGinko_Update, NvMmGinko_Draw } },
    { 0x0E2,
      { "Mm_En_Dg", "MM: a dog", ACTORCAT_NPC,
        ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_FRIENDLY | ACTOR_FLAG_UPDATE_CULLING_DISABLED, &gNvMmDgSize,
        NvMmDg_Init, NvMmDg_Destroy, NvMmDg_Update, NvMmDg_Draw } },
    { 0x282,
      { "Mm_En_Bombal", "MM: the Majora balloon", ACTORCAT_PROP, ACTOR_FLAG_UPDATE_CULLING_DISABLED, &gNvMmBombalSize,
        NvMmBombal_Init, NvMmBombal_Destroy, NvMmBombal_Update, NvMmBombal_Draw } },
    { 0x27E,
      { "Mm_En_Bomjima", "MM: Jim, the Bombers' leader", ACTORCAT_NPC,
        ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_FRIENDLY | ACTOR_FLAG_UPDATE_CULLING_DISABLED, &gNvMmBomjimaSize,
        NvMmBomjima_Init, NvMmBomjima_Destroy, NvMmBomjima_Update, NvMmBomjima_Draw } },
    { 0x27F,
      { "Mm_En_Bomjimb", "MM: a Bomber hiding (the game)", ACTORCAT_NPC,
        ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_FRIENDLY | ACTOR_FLAG_UPDATE_CULLING_DISABLED, &gNvMmBomjimbSize,
        NvMmBomjimb_Init, NvMmBomjimb_Destroy, NvMmBomjimb_Update, NvMmBomjimb_Draw } },
    { 0x11C,
      { "Mm_En_Bom_Bowl_Man", "MM: the Bombers lined up (the notebook)", ACTORCAT_NPC,
        ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_FRIENDLY | ACTOR_FLAG_UPDATE_CULLING_DISABLED, &gNvMmBomBowlSize,
        NvMmBomBowl_Init, NvMmBomBowl_Destroy, NvMmBomBowl_Update, NvMmBomBowl_Draw } },
    { 0x236,
      { "Mm_En_Baba", "MM: the Bomb Shop lady", ACTORCAT_NPC,
        ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_FRIENDLY | ACTOR_FLAG_UPDATE_CULLING_DISABLED, &gNvMmBabaSize,
        NvMmBaba_Init, NvMmBaba_Destroy, NvMmBaba_Update, NvMmBaba_Draw } },
    { 0x237,
      { "Mm_En_Suttari", "MM: Sakon", ACTORCAT_NPC,
        ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_FRIENDLY | ACTOR_FLAG_UPDATE_CULLING_DISABLED, &gNvMmSuttariSize,
        NvMmSuttari_Init, NvMmSuttari_Destroy, NvMmSuttari_Update, NvMmSuttari_Draw } },
    { 0x239,
      { "Mm_En_Kujiya", "MM: the Lottery Shop", ACTORCAT_NPC, ACTOR_FLAG_FRIENDLY, &gNvMmKujiyaSize, NvMmKujiya_Init,
        NvMmKujiya_Destroy, NvMmKujiya_Update, NvMmKujiya_Draw } },
    { 0x290,
      { "Mm_En_Recepgirl", "MM: the Mayor's receptionist", ACTORCAT_NPC,
        ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_FRIENDLY, &gNvMmRecepgirlSize, NvMmRecepgirl_Init,
        NvMmRecepgirl_Destroy, NvMmRecepgirl_Update, NvMmRecepgirl_Draw } },
    { 0x0FE,
      { "Mm_En_Mm2", "MM: the Postman's letter", ACTORCAT_ITEMACTION, ACTOR_FLAG_UPDATE_CULLING_DISABLED,
        &gNvMmMm2Size, NvMmMm2_Init, NvMmMm2_Destroy, NvMmMm2_Update, NvMmMm2_Draw } },
    { 0x1C1,
      { "Mm_En_Takaraya", "MM: the Treasure Chest Shop gal", ACTORCAT_NPC,
        ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_FRIENDLY | ACTOR_FLAG_UPDATE_CULLING_DISABLED |
            ACTOR_FLAG_DRAW_CULLING_DISABLED,
        &gNvMmTakarayaSize, NvMmTakaraya_Init, NvMmTakaraya_Destroy, NvMmTakaraya_Update, NvMmTakaraya_Draw } },
    { 0x1BB,
      { "Mm_Obj_Takaraya_Wall", "MM: the Treasure Chest Shop's board", ACTORCAT_BG,
        ACTOR_FLAG_UPDATE_CULLING_DISABLED | ACTOR_FLAG_DRAW_CULLING_DISABLED, &gNvMmTakarayaWallSize,
        NvMmTakarayaWall_Init, NvMmTakarayaWall_Destroy, NvMmTakarayaWall_Update, NvMmTakarayaWall_Draw } },
    { 0x1EF,
      { "Mm_En_Kendo_Js", "MM: the swordsman", ACTORCAT_NPC,
        ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_FRIENDLY | ACTOR_FLAG_UPDATE_CULLING_DISABLED, &gNvMmKendoJsSize,
        NvMmKendoJs_Init, NvMmKendoJs_Destroy, NvMmKendoJs_Update, NvMmKendoJs_Draw } },
    { 0x1F8,
      { "Mm_En_Maruta", "MM: a practice log", ACTORCAT_PROP,
        ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_UPDATE_CULLING_DISABLED, &gNvMmMarutaSize, NvMmMaruta_Init,
        NvMmMaruta_Destroy, NvMmMaruta_Update, NvMmMaruta_Draw } },
    { 0x26F,
      { "Mm_En_Dt", "MM: Mayor Dotour", ACTORCAT_NPC, ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_FRIENDLY, &gNvMmDtSize,
        NvMmDt_Init, NvMmDt_Destroy, NvMmDt_Update, NvMmDt_Draw } },
    { 0x26C,
      { "Mm_En_Baisen", "MM: Viscen", ACTORCAT_NPC, ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_FRIENDLY, &gNvMmBaisenSize,
        NvMmBaisen_Init, NvMmBaisen_Destroy, NvMmBaisen_Update, NvMmBaisen_Draw } },
    { 0x26D,
      { "Mm_En_Heishi", "MM: a soldier at the meeting", ACTORCAT_NPC, ACTOR_FLAG_FRIENDLY, &gNvMmHeishiSize,
        NvMmHeishi_Init, NvMmHeishi_Destroy, NvMmHeishi_Update, NvMmHeishi_Draw } },
    { 0x14D,
      { "Mm_Obj_Entotu", "MM: a Clock Town chimney", ACTORCAT_PROP,
        ACTOR_FLAG_UPDATE_CULLING_DISABLED | ACTOR_FLAG_DRAW_CULLING_DISABLED, &gNvMmEntotuSize, NvMmEntotu_Init,
        NvMmEntotu_Destroy, NvMmEntotu_Update, NvMmEntotu_Draw } },
    { 0x0E4,
      { "Mm_Obj_Comb", "MM: a beehive", ACTORCAT_PROP, 0, &gNvMmCombSize, NvMmComb_Init, NvMmComb_Destroy,
        NvMmComb_Update, NvMmComb_Draw } },
    { 0x204,
      { "Mm_En_Bee", "MM: a Giant Bee", ACTORCAT_ENEMY, ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_HOSTILE,
        &gNvMmBeeSize, NvMmBee_Init, NvMmBee_Destroy, NvMmBee_Update, NvMmBee_Draw } },
    { 0x0F3,
      { "Mm_En_Cow", "MM: a cow", ACTORCAT_NPC, ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_FRIENDLY, &gNvMmCowSize,
        NvMmCow_Init, NvMmCow_Destroy, NvMmCow_Update, NvMmCow_Draw } },
    { 0x0A5,
      { "Mm_En_Ms", "MM: the bean seller", ACTORCAT_NPC, ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_FRIENDLY, &gNvMmMsSize,
        NvMmMs_Init, NvMmMs_Destroy, NvMmMs_Update, NvMmMs_Draw } },
    { 0x0E5,
      { "Mm_Obj_Kibako2", "MM: a large crate", ACTORCAT_BG, 0, &gNvMmKibako2Size, NvMmKibako2_Init,
        NvMmKibako2_Destroy, NvMmKibako2_Update, NvMmKibako2_Draw } },
    { 0x050,
      { "Mm_En_Sw", "MM: a Skullwalltula or Gold Skulltula", ACTORCAT_NPC,
        ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_HOSTILE, &gNvMmSwSize, NvMmSw_Init, NvMmSw_Destroy, NvMmSw_Update,
        NvMmSw_Draw } },
    { 0x024,
      { "Mm_En_St", "MM: a big Skulltula", ACTORCAT_ENEMY,
        ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_HOSTILE | ACTOR_FLAG_UPDATE_CULLING_DISABLED |
            ACTOR_FLAG_DRAW_CULLING_DISABLED | ACTOR_FLAG_CAN_ATTACH_TO_ARROW | ACTOR_FLAG_SFX_FOR_PLAYER_BODY_HIT,
        &gNvMmStSize, NvMmSt_Init, NvMmSt_Destroy, NvMmSt_Update, NvMmSt_Draw } },
    { 0x066,
      { "Mm_En_Karebaba", "MM: a Wilted Deku Baba or Mini Baba", ACTORCAT_ENEMY,
        ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_HOSTILE, &gNvMmKarebabaSize, NvMmKarebaba_Init,
        NvMmKarebaba_Destroy, NvMmKarebaba_Update, NvMmKarebaba_Draw } },
    { 0x164,
      { "Mm_En_Mkk", "MM: a Boe", ACTORCAT_ENEMY, ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_HOSTILE, &gNvMmMkkSize,
        NvMmMkk_Init, NvMmMkk_Destroy, NvMmMkk_Update, NvMmMkk_Draw } },
    { 0x081,
      { "Mm_Obj_Kibako", "MM: a small crate", ACTORCAT_PROP,
        ACTOR_FLAG_UPDATE_CULLING_DISABLED | ACTOR_FLAG_CAN_PRESS_SWITCHES, &gNvMmKibakoSize, NvMmKibako_Init,
        NvMmKibako_Destroy, NvMmKibako_Update, NULL } },
    { 0x039,
      { "Mm_Obj_Syokudai", "MM: a torch", ACTORCAT_PROP,
        ACTOR_FLAG_UPDATE_CULLING_DISABLED | ACTOR_FLAG_HOOKSHOT_PULLS_PLAYER, &gNvMmSyokudaiSize, NvMmSyokudai_Init,
        NvMmSyokudai_Destroy, NvMmSyokudai_Update, NvMmSyokudai_Draw } },
    { 0x082,
      { "Mm_Obj_Tsubo", "MM: a pot", ACTORCAT_PROP,
        ACTOR_FLAG_UPDATE_CULLING_DISABLED | ACTOR_FLAG_THROW_ONLY | ACTOR_FLAG_CAN_PRESS_SWITCHES, &gNvMmTsuboSize,
        NvMmTsubo_Init, NvMmTsubo_Destroy, NvMmTsubo_Update, NULL } },
    { 0x005,
      { "Mm_En_Door", "MM: a wooden door", ACTORCAT_DOOR, ACTOR_FLAG_UPDATE_CULLING_DISABLED, &gNvMmDoorSize,
        NvMmDoor_Init, NvMmDoor_Destroy, NvMmDoor_Update, NvMmDoor_Draw } },
    { 0x1D5,
      { "Mm_En_Pm", "MM: the Postman", ACTORCAT_NPC,
        ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_FRIENDLY | ACTOR_FLAG_UPDATE_CULLING_DISABLED |
            ACTOR_FLAG_DRAW_CULLING_DISABLED,
        &gNvMmPmSize, NvMmPm_Init, NvMmPm_Destroy, NvMmPm_Update, NvMmPm_Draw } },
    { 0x1F2,
      { "Mm_En_Pst", "MM: a mailbox", ACTORCAT_PROP, ACTOR_FLAG_ATTENTION_ENABLED, &gNvMmPstSize, NvMmPst_Init,
        NvMmPst_Destroy, NvMmPst_Update, NvMmPst_Draw } },
    { 0x202,
      { "Mm_En_An", "MM: Anju", ACTORCAT_NPC,
        ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_FRIENDLY | ACTOR_FLAG_UPDATE_CULLING_DISABLED |
            ACTOR_FLAG_DRAW_CULLING_DISABLED,
        &gNvMmAnSize, NvMmAn_Init, NvMmAn_Destroy, NvMmAn_Update, NvMmAn_Draw } },
    { 0x253,
      { "Mm_En_Ah", "MM: Anju's mother", ACTORCAT_NPC,
        ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_FRIENDLY | ACTOR_FLAG_UPDATE_CULLING_DISABLED |
            ACTOR_FLAG_DRAW_CULLING_DISABLED,
        &gNvMmAhSize, NvMmAh_Init, NvMmAh_Destroy, NvMmAh_Update, NvMmAh_Draw } },
    { 0x243,
      { "Mm_En_Nb", "MM: Anju's grandmother", ACTORCAT_NPC,
        ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_FRIENDLY | ACTOR_FLAG_UPDATE_CULLING_DISABLED |
            ACTOR_FLAG_DRAW_CULLING_DISABLED,
        &gNvMmNbSize, NvMmNb_Init, NvMmNb_Destroy, NvMmNb_Update, NvMmNb_Draw } },
    { 0x276,
      { "Mm_En_Ig", "MM: the Goron at the inn", ACTORCAT_NPC,
        ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_FRIENDLY | ACTOR_FLAG_UPDATE_CULLING_DISABLED |
            ACTOR_FLAG_DRAW_CULLING_DISABLED,
        &gNvMmIgSize, NvMmIg_Init, NvMmIg_Destroy, NvMmIg_Update, NvMmIg_Draw } },
    { 0x004,
      { "Mm_En_Light", "MM: a flame or lamp", ACTORCAT_ITEMACTION, ACTOR_FLAG_UPDATE_CULLING_DISABLED | ACTOR_FLAG_DRAW_CULLING_DISABLED, &gNvMmLightSize, NvMmLight_Init,
        NvMmLight_Destroy, NvMmLight_Update, NvMmLight_Draw } },
    { 0x294,
      { "Mm_Obj_Yado", "MM: the inn's upstairs window", ACTORCAT_BG, ACTOR_FLAG_UPDATE_CULLING_DISABLED | ACTOR_FLAG_DRAW_CULLING_DISABLED, &gNvMmYadoSize, NvMmYado_Init,
        NvMmYado_Destroy, NvMmYado_Update, NvMmYado_Draw } },
    { 0x20A,
      { "Mm_Obj_Hariko", "MM: the bobblehead cow toy", ACTORCAT_PROP, 0, &gNvMmHarikoSize, NvMmHariko_Init,
        NvMmHariko_Destroy, NvMmHariko_Update, NvMmHariko_Draw } },
    { 0x221,
      { "Mm_Obj_Tokei_Turret", "MM: a carnival platform or flags", ACTORCAT_BG, 0, &gNvMmTurretSize, NvMmTurret_Init,
        NvMmTurret_Destroy, NvMmTurret_Update, NvMmTurret_Draw } },
    { 0x229,
      { "Mm_Obj_Tree", "MM: a branching tree", ACTORCAT_PROP, 0, &gNvMmTreeSize, NvMmTree_Init, NvMmTree_Destroy,
        NvMmTree_Update, NvMmTree_Draw } },
    { 0x1CC,
      { "Mm_Bg_Market_Step", "MM: West Clock Town's market stalls", ACTORCAT_BG,
        ACTOR_FLAG_UPDATE_CULLING_DISABLED | ACTOR_FLAG_DRAW_CULLING_DISABLED, &gNvMmMarketStepSize,
        NvMmMarketStep_Init, NvMmMarketStep_Destroy, NvMmMarketStep_Update, NvMmMarketStep_Draw } },
    { 0x23B,
      { "Mm_Obj_Kinoko", "MM: a magic mushroom", ACTORCAT_ITEMACTION, ACTOR_FLAG_UPDATE_CULLING_DISABLED, &gNvMmKinokoSize, NvMmKinoko_Init,
        NvMmKinoko_Destroy, NvMmKinoko_Update, NULL } },
    { 0x090,
      { "Mm_En_Kusa", "MM: grass or a bush", ACTORCAT_PROP, ACTOR_FLAG_THROW_ONLY, &gNvMmKusaSize, NvMmKusa_Init,
        NvMmKusa_Destroy, NvMmKusa_Update, NULL } },
    { 0x0A8,
      { "Mm_En_Kanban", "MM: a square signpost", ACTORCAT_PROP,
        ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_FRIENDLY | ACTOR_FLAG_UPDATE_CULLING_DISABLED, &gNvMmKanbanSize,
        NvMmKanban_Init, NvMmKanban_Destroy, NvMmKanban_Update, NvMmKanban_Draw } },
    { 0x223,
      { "Mm_Obj_Warpstone", "MM: an owl statue", ACTORCAT_ITEMACTION, ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_FRIENDLY,
        &gNvMmWarpstoneSize, NvMmWarpstone_Init, NvMmWarpstone_Destroy, NvMmWarpstone_Update, NvMmWarpstone_Draw } },
    { 0x055,
      { "Mm_Door_Ana", "MM: a grotto hole", ACTORCAT_ITEMACTION, ACTOR_FLAG_UPDATE_DURING_OCARINA, &gNvMmAnaSize,
        NvMmAna_Init, NvMmAna_Destroy, NvMmAna_Update, NvMmAna_Draw } },
    { 0x0CE,
      { "Mm_En_Torch", "MM: a grotto's chest", ACTORCAT_ITEMACTION, 0, &gNvMmTorchSize, NvMmTorch_Init,
        NvMmTorch_Destroy, NvMmTorch_Update, NULL } },
    { 0x03E,
      { "Mm_En_Bb", "MM: a Blue Bubble", ACTORCAT_ENEMY,
        ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_HOSTILE | ACTOR_FLAG_HOOKSHOT_PULLS_ACTOR, &gNvMmBbSize,
        NvMmBb_Init, NvMmBb_Destroy, NvMmBb_Update, NULL } },
    { 0x033,
      { "Mm_En_Dekubaba", "MM: a Deku Baba", ACTORCAT_ENEMY,
        ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_HOSTILE | ACTOR_FLAG_HOOKSHOT_PULLS_PLAYER, &gNvMmDekubabaSize,
        NvMmDekubaba_Init, NvMmDekubaba_Destroy, NvMmDekubaba_Update, NULL } },
    { 0x00B,
      { "Mm_En_Dodongo", "MM: a Dodongo", ACTORCAT_ENEMY,
        ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_HOSTILE | ACTOR_FLAG_HOOKSHOT_PULLS_PLAYER, &gNvMmDodongoSize,
        NvMmDodongo_Init, NvMmDodongo_Destroy, NvMmDodongo_Update, NULL } },
    { 0x16F,
      { "Mm_En_Rat", "MM: a Real Bombchu", ACTORCAT_ENEMY,
        ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_HOSTILE | ACTOR_FLAG_HOOKSHOT_PULLS_ACTOR, &gNvMmRatSize,
        NvMmRat_Init, NvMmRat_Destroy, NvMmRat_Update, NULL } },
    { 0x15B,
      { "Mm_En_Bat", "MM: a Bad Bat", ACTORCAT_ENEMY,
        ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_HOSTILE | ACTOR_FLAG_IGNORE_QUAKE | ACTOR_FLAG_CAN_ATTACH_TO_ARROW,
        &gNvMmBatSize, NvMmBat_Init, NvMmBat_Destroy, NvMmBat_Update, NULL } },
    { 0x291,
      { "Mm_En_Thiefbird", "MM: a Takkuri", ACTORCAT_ENEMY,
        ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_HOSTILE | ACTOR_FLAG_HOOKSHOT_PULLS_ACTOR | ACTOR_FLAG_IGNORE_QUAKE,
        &gNvMmThiefbirdSize, NvMmThiefbird_Init, NvMmThiefbird_Destroy, NvMmThiefbird_Update, NULL } },
    { 0x1E6,
      { "Mm_En_Snowman", "MM: an Eeno (or its snowball)", ACTORCAT_ENEMY,
        ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_HOSTILE, &gNvMmSnowmanSize, NvMmSnowman_Init, NvMmSnowman_Destroy,
        NvMmSnowman_Update, NULL } },
    { 0x14A,
      { "Mm_En_Slime", "MM: a Chuchu", ACTORCAT_ENEMY,
        ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_HOSTILE | ACTOR_FLAG_UPDATE_CULLING_DISABLED |
            ACTOR_FLAG_HOOKSHOT_PULLS_ACTOR,
        &gNvMmSlimeSize, NvMmSlime_Init, NvMmSlime_Destroy, NvMmSlime_Update, NULL } },
    { 0x216,
      { "Mm_En_Neo_Reeba", "MM: a Leever", ACTORCAT_ENEMY,
        ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_HOSTILE | ACTOR_FLAG_HOOKSHOT_PULLS_ACTOR, &gNvMmNeoReebaSize,
        NvMmNeoReeba_Init, NvMmNeoReeba_Destroy, NvMmNeoReeba_Update, NULL } },
    { 0x0B0,
      { "Mm_En_Ishi", "MM: a rock or a silver boulder", ACTORCAT_PROP,
        ACTOR_FLAG_UPDATE_CULLING_DISABLED | ACTOR_FLAG_THROW_ONLY, &gNvMmIshiSize, NvMmIshi_Init, NvMmIshi_Destroy,
        NvMmIshi_Update, NULL } },
    { 0x092,
      { "Mm_Obj_Bombiwa", "MM: a bombable boulder", ACTORCAT_PROP, 0, &gNvMmBombiwaSize, NvMmBombiwa_Init,
        NvMmBombiwa_Destroy, NvMmBombiwa_Update, NULL } },
    { 0x041,
      { "Mm_En_Wood02", "MM: a tree or bush", ACTORCAT_PROP, 0, &gNvMmWood02Size, NvMmWood02_Init, NvMmWood02_Destroy,
        NvMmWood02_Update, NULL } },
    { 0x0B3,
      { "Mm_Obj_Mure2", "MM: a circle of rocks or bushes", ACTORCAT_PROP, 0, &gNvMmMure2Size, NvMmMure2_Init,
        NvMmMure2_Destroy, NvMmMure2_Update, NULL } },
    { 0x07C,
      { "Mm_Bg_Umajump", "MM: a horse-jumping fence", ACTORCAT_PROP, 0, &gNvMmUmajumpSize, NvMmUmajump_Init,
        NvMmUmajump_Destroy, NvMmUmajump_Update, NULL } },
    { 0x08E,
      { "Mm_Obj_Ice_Poly", "MM: a block of meltable ice", ACTORCAT_ITEMACTION, ACTOR_FLAG_UPDATE_CULLING_DISABLED,
        &gNvMmIcePolySize, NvMmIcePoly_Init, NvMmIcePoly_Destroy, NvMmIcePoly_Update, NULL } },
    { 0x1C8,
      { "Mm_Obj_Bigicicle", "MM: a big icicle", ACTORCAT_PROP, 0, &gNvMmBigicicleSize, NvMmBigicicle_Init,
        NvMmBigicicle_Destroy, NvMmBigicicle_Update, NULL } },
    { 0x036,
      { "Mm_Bg_Breakwall", "MM: a piece of scenery (mountains, the Post Office's)", ACTORCAT_ITEMACTION,
        ACTOR_FLAG_UPDATE_CULLING_DISABLED | ACTOR_FLAG_DRAW_CULLING_DISABLED, &gNvMmBreakwallSize,
        NvMmBreakwall_Init, NvMmBreakwall_Destroy, NvMmBreakwall_Update, NULL } },
    { 0x091,
      { "Mm_Obj_Bean", "MM: soft soil or its bean lift", ACTORCAT_BG, 0, &gNvMmBeanSize, NvMmBean_Init,
        NvMmBean_Destroy, NvMmBean_Update, NULL } },
    { 0x2AE,
      { "Mm_Obj_Swprize", "MM: soft soil's prize", ACTORCAT_PROP, ACTOR_FLAG_UPDATE_CULLING_DISABLED,
        &gNvMmSwprizeSize, NvMmSwprize_Init, NvMmSwprize_Destroy, NvMmSwprize_Update, NULL } },
    { 0x2AF,
      { "Mm_En_Invisible_Ruppe", "MM: an invisible rupee", ACTORCAT_NPC, 0, &gNvMmInvisRuppeSize,
        NvMmInvisRuppe_Init, NvMmInvisRuppe_Destroy, NvMmInvisRuppe_Update, NULL } },
    { 0x0EF,
      { "Mm_En_Gs", "MM: a Gossip Stone", ACTORCAT_PROP,
        ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_FRIENDLY | ACTOR_FLAG_UPDATE_CULLING_DISABLED |
            ACTOR_FLAG_UPDATE_DURING_OCARINA,
        &gNvMmGsSize, NvMmGs_Init, NvMmGs_Destroy, NvMmGs_Update, NvMmGs_Draw } },
    { 0x1D6,
      { "Mm_En_Gakufu", "MM: the song wall's notes", ACTORCAT_ITEMACTION,
        ACTOR_FLAG_UPDATE_CULLING_DISABLED | ACTOR_FLAG_UPDATE_DURING_OCARINA, &gNvMmGakufuSize, NvMmGakufu_Init,
        NvMmGakufu_Destroy, NvMmGakufu_Update, NvMmGakufu_Draw } },
    { 0x266,
      { "Mm_En_Ruppecrow", "MM: the Guay circling town", ACTORCAT_ENEMY,
        ACTOR_FLAG_UPDATE_CULLING_DISABLED | ACTOR_FLAG_DRAW_CULLING_DISABLED | ACTOR_FLAG_CAN_ATTACH_TO_ARROW,
        &gNvMmRuppecrowSize, NvMmRuppecrow_Init, NvMmRuppecrow_Destroy, NvMmRuppecrow_Update, NvMmRuppecrow_Draw } },
    { 0x026,
      { "Mm_En_A_Obj", "MM: a signpost (oblong or arrow)", ACTORCAT_PROP, ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_FRIENDLY,
        &gNvMmAObjSize, NvMmAObj_Init, NvMmAObj_Destroy, NvMmAObj_Update, NvMmAObj_Draw } },
    { 0x27A,
      { "Mm_En_Yb", "MM: Kamaro, the dancing ghost", ACTORCAT_NPC,
        ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_FRIENDLY | ACTOR_FLAG_UPDATE_CULLING_DISABLED |
            ACTOR_FLAG_UPDATE_DURING_OCARINA,
        &gNvMmYbSize, NvMmYb_Init, NvMmYb_Destroy, NvMmYb_Update, NvMmYb_Draw } },
    { 0x0C6,
      { "Mm_Elf_Msg2", "MM: a spot to ask Tatl about", ACTORCAT_BG, ACTOR_FLAG_UPDATE_CULLING_DISABLED,
        &gNvMmElfMsg2Size, NvMmElfMsg2_Init, NvMmElfMsg2_Destroy, NvMmElfMsg2_Update, NULL } },
    { 0x232,
      { "Mm_Elf_Msg6", "MM: Tatl's hint (walked into)", ACTORCAT_ITEMACTION, ACTOR_FLAG_UPDATE_CULLING_DISABLED,
        &gNvMmElfMsg6Size, NvMmElfMsg6_Init, NvMmElfMsg6_Destroy, NvMmElfMsg6_Update, NULL } },
    { 0x0F0,
      { "Mm_Obj_Sound", "MM: a sound source (rivers, fountains, ...)", ACTORCAT_ITEMACTION,
        ACTOR_FLAG_UPDATE_CULLING_DISABLED | ACTOR_FLAG_DRAW_CULLING_DISABLED, &gNvMmObjSoundSize, NvMmObjSound_Init,
        NvMmObjSound_Destroy, NvMmObjSound_Update, NULL } },
    { 0x10D,
      { "Mm_Obj_Grass_Unit", "MM: a patch of field grass", ACTORCAT_BG, 0, &gNvMmGrassUnitSize, NvMmGrassUnit_Init,
        NvMmGrassUnit_Destroy, NvMmGrassUnit_Update, NULL } },
    { 0x10B,
      { "Mm_Obj_Grass", "MM: the field grass", ACTORCAT_PROP,
        ACTOR_FLAG_UPDATE_CULLING_DISABLED | ACTOR_FLAG_DRAW_CULLING_DISABLED, &gNvMmGrassSize, NvMmGrass_Init,
        NvMmGrass_Destroy, NvMmGrass_Update, NvMmGrass_Draw } },
    { 0x10C,
      { "Mm_Obj_Grass_Carry", "MM: field grass carried", ACTORCAT_PROP,
        ACTOR_FLAG_UPDATE_CULLING_DISABLED | ACTOR_FLAG_DRAW_CULLING_DISABLED | ACTOR_FLAG_THROW_ONLY,
        &gNvMmGrassCarrySize, NvMmGrassCarry_Init, NvMmGrassCarry_Destroy, NvMmGrassCarry_Update, NULL } },
    { 0x265,
      { "Mm_En_Hit_Tag", "MM: hidden rupees", ACTORCAT_ITEMACTION, ACTOR_FLAG_UPDATE_CULLING_DISABLED, &gNvMmHitTagSize,
        NvMmHitTag_Init, NvMmHitTag_Destroy, NvMmHitTag_Update, NULL } },
    { 0x1B6,
      { "Mm_Bg_Ctower_Gear", "MM: the clock tower's cogs", ACTORCAT_PROP, ACTOR_FLAG_UPDATE_CULLING_DISABLED | ACTOR_FLAG_DRAW_CULLING_DISABLED,
        &gNvMmCtGearSize, NvMmCtGear_Init, NvMmCtGear_Destroy, NvMmCtGear_Update, NvMmCtGear_Draw } },
    { 0x061,
      { "Mm_Bg_Ctower_Rot", "MM: the twisting corridor", ACTORCAT_BG, ACTOR_FLAG_UPDATE_CULLING_DISABLED | ACTOR_FLAG_DRAW_CULLING_DISABLED, &gNvMmCtRotSize,
        NvMmCtRot_Init, NvMmCtRot_Destroy, NvMmCtRot_Update, NvMmCtRot_Draw } },
    { 0x1A2,
      { "Mm_Obj_Tokei_Tobira", "MM: the clock tower's doors", ACTORCAT_BG, 0, &gNvMmTobiraSize, NvMmTobira_Init,
        NvMmTobira_Destroy, NvMmTobira_Update, NvMmTobira_Draw } },
    { 0x1B8,
      { "Mm_Obj_Tokei_Step", "MM: the clock tower's steps", ACTORCAT_BG, ACTOR_FLAG_UPDATE_CULLING_DISABLED,
        &gNvMmStepSize, NvMmStep_Init, NvMmStep_Destroy, NvMmStep_Update, NvMmStep_Draw } },
    { 0x248,
      { "Mm_En_Guruguru", "MM: Guru-Guru", ACTORCAT_NPC,
        ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_FRIENDLY | ACTOR_FLAG_UPDATE_CULLING_DISABLED, &gNvMmGuruguruSize,
        NvMmGuruguru_Init, NvMmGuruguru_Destroy, NvMmGuruguru_Update, NvMmGuruguru_Draw } },
    { 0x27B,
      { "Mm_En_Rz", "MM: a Rosa sister", ACTORCAT_NPC, ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_FRIENDLY, &gNvMmRzSize,
        NvMmRz_Init, NvMmRz_Destroy, NvMmRz_Update, NvMmRz_Draw } },
    { 0x244,
      { "Mm_En_Ja", "MM: a juggler", ACTORCAT_NPC,
        ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_FRIENDLY | ACTOR_FLAG_UPDATE_CULLING_DISABLED, &gNvMmJaSize,
        NvMmJa_Init, NvMmJa_Destroy, NvMmJa_Update, NvMmJa_Draw } },
    { 0x270,
      { "Mm_En_Cha", "MM: the Laundry Pool's bell", ACTORCAT_PROP, 0, &gNvMmChaSize, NvMmCha_Init, NvMmCha_Destroy,
        NvMmCha_Update, NvMmCha_Draw } },
    { 0x14E,
      { "Mm_Obj_Bell", "MM: East Clock Town's big bell", ACTORCAT_PROP,
        ACTOR_FLAG_UPDATE_CULLING_DISABLED | ACTOR_FLAG_DRAW_CULLING_DISABLED, &gNvMmBellSize, NvMmBell_Init,
        NvMmBell_Destroy, NvMmBell_Update, NvMmBell_Draw } },
    { 0x2A1,
      { "Mm_En_Drs", "MM: the wedding dress's mannequin", ACTORCAT_PROP, 0, &gNvMmDrsSize, NvMmDrs_Init,
        NvMmDrs_Destroy, NvMmDrs_Update, NvMmDrs_Draw } },
    { 0x26B,
      { "Mm_En_Muto", "MM: Mutoh", ACTORCAT_NPC, ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_FRIENDLY, &gNvMmMutoSize,
        NvMmMuto_Init, NvMmMuto_Destroy, NvMmMuto_Update, NvMmMuto_Draw } },
    { 0x183,
      { "Mm_Obj_Etcetera", "MM: a Deku flower", ACTORCAT_BG, ACTOR_FLAG_UPDATE_CULLING_DISABLED, &gNvMmEtceteraSize,
        NvMmEtcetera_Init, NvMmEtcetera_Destroy, NvMmEtcetera_Update, NvMmEtcetera_Draw } },
    { 0x00F, // (MM's En_Arrow: here only its Deku bubble, spawned by Deku Link, never by a room)
      { "Mm_En_Arrow_Bubble", "MM: Deku Link's bubble", ACTORCAT_ITEMACTION, ACTOR_FLAG_UPDATE_CULLING_DISABLED, &gNvMmBubbleSize,
        NvMmBubble_Init, NvMmBubble_Destroy, NvMmBubble_Update, NvMmBubble_Draw } },
    { 0x035, // (MM's En_M_Thunder: here only the Fierce Deity's sword beam, spawned by him)
      { "Mm_En_M_Thunder_Beam", "MM: the Fierce Deity's sword beam", ACTORCAT_ITEMACTION, ACTOR_FLAG_UPDATE_CULLING_DISABLED | ACTOR_FLAG_DRAW_CULLING_DISABLED,
        &gNvMmBeamSize, NvMmBeam_Init, NvMmBeam_Destroy, NvMmBeam_Update, NvMmBeam_Draw } },
    { 0x261,
      { "Mm_En_Talk", "MM: something to read or check", ACTORCAT_ITEMACTION, ACTOR_FLAG_ATTENTION_ENABLED, &gNvMmTalkSize, NvMmTalk_Init,
        NvMmTalk_Destroy, NvMmTalk_Update, NULL } },
};

/** The SoH actor id for one of MM's actor ids, or -1 if it isn't ported. */
extern "C" s32 NvMmActor_Id(s32 mmId) {
    static std::unordered_map<int, int> ids;
    auto it = ids.find(mmId);

    if (it != ids.end()) {
        return it->second;
    }
    auto def = sNvMmActors.find(mmId);
    if (def == sNvMmActors.end()) {
        return -1;
    }
    ActorDBInit entry;
    entry.name = def->second.name;
    entry.desc = def->second.desc;
    entry.category = def->second.category;
    entry.flags = def->second.flags;
    entry.objectId = OBJECT_GAMEPLAY_KEEP; // (MM's models are drawn by path: no object slot needed)
    entry.instanceSize = *def->second.size;
    entry.init = def->second.init;
    entry.destroy = def->second.destroy;
    entry.update = def->second.update;
    entry.draw = def->second.draw; // (or none: the actor sets its own in init)
    int id = ActorDB::Instance->AddEntry(entry).entry.id;
    ids[mmId] = id;
    return id;
}

/** A scene's transition actor (its doors) as SoH's: MM's ported ones are written 0x1000 + MM's id
 * in Termina's scenes (mm_actors.py doors()); anything else is as it was. Called from
 * Actor_SpawnTransitionActors (z_actor.c). */
extern "C" s16 NvMmActor_TransitionId(PlayState* play, s16 id) {
    if ((id & 0x1000) && NvMm_IsScene(play->sceneNum)) {
        s32 soh = NvMmActor_Id(id & 0xFFF);

        return (soh >= 0) ? soh : id;
    }
    return id;
}

// Termina's young Link is MM's model (z_nv_mm_link.c): its tables set on each scene's start, before
// Link is made.
#include "soh/ShipInit.hpp"
extern "C" void NvMmLink_SceneInit(s16 sceneNum);

static void NvMmLink_Register() {
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnSceneInit>(
        [](int16_t sceneNum) { NvMmLink_SceneInit(sceneNum); });
}

static RegisterShipInitFunc sNvMmLinkInit(NvMmLink_Register);
