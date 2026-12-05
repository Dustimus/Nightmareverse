"""MM's object files (models, textures) through Torch, for the actors ported from MM.

An object's entry points are its display lists, at fixed offsets in the file (named as the MM
decomp names them, which is what the ported actors draw). From them, mm2torch.Walker finds the
vertices, textures and palettes, as for the rooms. Torch exports everything under
mm/objects/<object>/<symbol>. SoH draws a display list straight from its path, so an actor can
draw MM's models without loading the object into a slot.

The table below holds only names and offsets (no data); the files come from the player's ROM.
"""

import os
import struct

import mm_scene
import yaz0
from mm2torch import Assets, Walker, yml_assets

OBJECTS = {
    # object: (its index in the US 1.0 file table, {"dl": {symbol: offset}, "skel": {symbol: offset}
    #          (flex, standard limbs; their limbs are found from them), "skel_normal": the same for a
    #          plain (not flex) skeleton, "anim": {symbol: offset},
    #          "tex": {symbol: (offset, format, width, height[, tlut offset])}, "vtx": {symbol: (offset, count)}})
    # (an actor's own data, in its overlay file, comes the same way: segment 6 is just where the file goes)
    "object_obj_tokeidai": (886, {"dl": {  # the clock tower and the wall clocks (Obj_Tokeidai)
        "gClockTowerTerminaFieldWallsDL": 0x9A08,
        "gClockTowerSpotlightDL": 0xB0C0,
        "gClockTowerCounterweightDL": 0xB208,
        "gClockTowerExteriorGearDL": 0xBA78,
        "gClockTowerClockCenterAndHandDL": 0xBEE8,
        "gClockTowerSunAndMoonPanelDL": 0xC368,
        "gClockTowerMinuteRingDL": 0xCF28,
        "gClockTowerUnusedTowerWallDL": 0xD388,
        "gClockTowerEmptyDL": 0xD8E0,
        "gClockTowerStaircaseToRooftopDL": 0xD8E8,
        "gClockTowerClockFaceDL": 0xE818,
        "gWallClockClockFaceDL": 0xF518,
    }}),
    "object_lodmoon": (1020, {"dl": {  # the far, low-detail moon (En_Fall)
        "gLodmoonEyesDL": 0x10E0,
        "gLodmoonMoonDL": 0x1158,
    }}),
    "object_fall": (882, {"dl": {  # the full moon, and the crash's pieces (En_Fall)
        "gMoonDL": 0x77F0,
    }}),
    "object_cs": (798, {  # the Bombers (En_Bombers): eyes and numbers set by the actor (segments 8, 9)
        "skel": {"gBomberSkel": 0xF82C},
        "anim": {"gBomberIdleAnim": 0x64B8, "gBomberTalkHandsOnHipsAnim": 0x53F4, "gBomberWalkAnim": 0x1007C,
                 "gBomberSurpriseAnim": 0x349C, "gBomberHideUnderBoxAnim": 0x4960, "gBomberDazedAnim": 0x5128,
                 "gBomberSitAnim": 0x4C1C, "gBomberHoldCuccoAnim": 0x1A1C, "gBomberTurnAroundAnim": 0x3EE4,
                 "gBomberShowNumberAnim": 0x478C, "gBomberTalkShowingNumberAnim": 0x433C,
                 "gBomberTauntAnim": 0x60E8, "gBomberJumpAnim": 0x1708, "gBomberArmSwipeAnim": 0x5DC4,
                 "gBomberSaluteAnim": 0x26B0, "gBomberRunAnim": 0x36B0, "gBomberLookAroundAnim": 0x31C4,
                 # (the Bombers' game: Jim, the kids chased)
                 "gBomberHandsOnHipsAnim": 0xFAF4, "gBomberTalkNormalAnim": 0x57C8, "gBomberBlowgunAnim": 0x2044,
                 "gBomberClimbAnim": 0x2930, "gBomberCaughtAnim": 0x10B68},
        "tex": {"gBomberEyeOpenTex": (0xC520, "RGBA16", 32, 32), "gBomberEyeHalfTex": (0xCD20, "RGBA16", 32, 32),
                "gBomberEyeClosedTex": (0xD520, "RGBA16", 32, 32),
                "gBomberNumber1Tex": (0xE620, "I8", 32, 32), "gBomberNumber2Tex": (0xEA20, "I8", 32, 32),
                "gBomberNumber3Tex": (0xEE20, "I8", 32, 32), "gBomberNumber4Tex": (0xDD20, "I8", 32, 32),
                "gBomberNumber5Tex": (0xF220, "I8", 32, 32), "gBomberWhiteShirtBackTex": (0xE220, "I8", 32, 32)},
    }),
    "object_sdn": (926, {  # the soldiers (En_Stop_heishi, and others)
        "skel": {"gSoldierSkel": 0xD640},
        "anim": {"gSoldierLookDownAnim": 0x4AC0, "gSoldierComeUpHereAnim": 0x5320,
                 "gSoldierStandHandOnHipAnim": 0x6C18, "gSoldierWaveAnim": 0x3BFC, "gSoldierStandAndLookDownAnim": 0xDC7C,
                 "object_sdn_Anim_0057BC": 0x57BC, "object_sdn_Anim_005D28": 0x5D28,
                 "object_sdn_Anim_0064C0": 0x64C0, "gSoldierStandWithHandOnChestAnim": 0xA54},
    }),
    "object_f53_obj": (861, {"dl": {  # Clock Town's chimneys and their smoke (Obj_Entotu)
        "object_f53_obj_DL_000158": 0x158,
        "object_f53_obj_DL_001C00": 0x1C00,  # the smoke: its vertices are the actor's (segment 9)
    }}),
    "ovl_Obj_Entotu": (299, {  # the chimney actor's own data: the smoke's seven vertices
        "vtx": {"ovl_Obj_Entotu_Vtx_000D10": (0xD10, 7)},
    }),
    "object_tokei_turret": (991, {"dl": {  # South Clock Town's carnival platforms and flags (Obj_Tokei_Turret)
        "gClockTownTurretPlatformBaseDL": 0x2508, "gClockTownTurretPlatformTopDL": 0x2A88,
        "gClockTownFlagsDL": 0x3038},
        "col": {"gClockTownTurretBaseCol": 0x26A0, "gClockTownTurretPlatformCol": 0x2D80}}),
    "object_tree": (999, {"dl": {  # the single branching tree, North Clock Town (Obj_Tree)
        "gTreeBodyDL": 0x680, "gTreeLeavesDL": 0x7C8},
        "col": {"gTreeTopCol": 0x1B2C}}),
    "object_market_obj": (920, {"dl": {  # West Clock Town's market stalls, day and night (Bg_Market_Step)
        "gWestClockTownMarketDayDL": 0x1F050, "gWestClockTownMarketNightDL": 0x18DA0,
        "gWestClockTownMarketBankAdvertisementsAndDoorDayDL": 0x1EF10,
        "gWestClockTownMarketBankAdvertisementsAndDoorNightDL": 0x18C60}}),
    "object_fu": (790, {  # Guru-Guru (En_Guruguru): his eyes and mouth set by the actor (segments 8, 9)
        "skel": {"gGuruGuruSkel": 0x6C90},
        "anim": {"gGuruGuruPlayStillAnim": 0xB04, "gGuruGuruPlayAndMoveHeadAnim": 0x57C},
        "tex": {"gGuruGuruEyeClosedTex": (0x5F20, "CI8", 32, 32, 0x4E60), "gGuruGuruEyeAngryTex": (0x6320, "CI8", 32, 32, 0x4E60),
                "gGuruGuruMouthOpenTex": (0x6720, "CI8", 32, 16, 0x4E60), "gGuruGuruMouthAngryTex": (0x6920, "CI8", 32, 16, 0x4E60)}}),
    "object_rz": (1062, {  # the Rosa sisters (En_Rz): eyes in segment 9, their colours an animated material
        "skel": {"object_rz_Skel_00D8D8": 0xD8D8},
        "anim": {"gRosaSistersApplaudingAnim": 0x59C, "gRosaSistersOnKneesAnim": 0xDE8, "gRosaSistersDancingAnim": 0x28D4,
                 "gRosaSistersSittingAnim": 0x3098, "gRosaSistersStandingAnim": 0x3A20, "gRosaSistersThinkingAnim": 0x457C,
                 "gRosaSistersWalkingAnim": 0x5390, "gRosaSistersWalkingWhileThinkingAnim": 0x5E50},
        "tex": {f"object_rz_Tex_{o:06X}": (o, "CI8", 32, 32, 0xB650) for o in (0xBC50, 0xC190, 0xC590, 0xC990, 0xCD90)},
        "matanim": {"object_rz_Matanimheader_00D768": 0xD768}}),
    "object_boj": (769, {  # the jugglers (En_Ja) and the bank teller (En_Ginko_Man): colours in segments 8 and 9, eyes in segment 10
        "skel": {"object_boj_Skel_00C240": 0xC240},
        "anim": {f"object_boj_Anim_{o:06X}": o for o in (0x2734, 0x33B0, 0x4078, 0x5CE4,  # the jugglers
                                                          0x08C0, 0x43F0, 0x4F40, 0x0AC4, 0x4A7C,  # the bank's
                                                          0x071C, 0x128F4, 0x11F84, 0x12E84, 0x1139C)},  # Sakon's
        "dl": {"object_boj_DL_00BA30": 0xBA30, "object_boj_DL_00BCC8": 0xBCC8,
               "object_boj_DL_00B1D8": 0xB1D8,  # (the bank teller's head)
               "object_boj_DL_00AF90": 0xAF90, "gBombShopBagDL": 0x13380},  # (Sakon's head, the stolen bag)
        "tex": {f"object_boj_Tex_{o:06X}": (o, "CI8", 16, 16, 0x5DB0) for o in (0x62B0, 0x63B0, 0x64B0)}}),
    "object_cha": (1048, {"dl": {  # the Laundry Pool's bell (En_Cha): frame, bell
        "object_cha_DL_000710": 0x710, "object_cha_DL_000958": 0x958}}),
    "object_f52_obj": (860, {"dl": {  # East Clock Town's big bell (Obj_Bell): post, bell, base, shadow, hook, designs
        "object_f52_obj_DL_000570": 0x570, "object_f52_obj_DL_000698": 0x698, "object_f52_obj_DL_0007A8": 0x7A8,
        "object_f52_obj_DL_000840": 0x840, "object_f52_obj_DL_0008D0": 0x8D0, "object_f52_obj_DL_000960": 0x960},
        "col": {"object_f52_obj_Colheader_001BA8": 0x1BA8}}),
    "object_drs": (1096, {  # the wedding dress's mannequin, Anju's room (En_Drs)
        "skel": {"gWeddingDressMannequinSkel": 0x5A78},
        "anim": {"gWeddingDressMannequinIdleAnim": 0x1C}}),
    "object_msmo": (1097, {"dl": {"gMoonMaskDL": 0xE70}}),  # the Moon Mask, on the mannequin
    "object_toryo": (778, {  # Mutoh, the carpenters' boss (En_Muto)
        "skel": {"object_toryo_Skel_007150": 0x7150},
        "anim": {"object_toryo_Anim_000E50": 0xE50}}),
    "object_dog": (817, {  # MM's dogs (En_Dg)
        "skel": {"gDogSkel": 0x80F0},
        "anim": {"gDogBarkAnim": 0x998, "gDogJumpAnim": 0x1560, "gDogJumpAttackAnim": 0x17C0, "gDogRunAnim": 0x1BD8,
                 "gDogSitAnim": 0x1FB0, "gDogWalkAnim": 0x21C8}}),
    "object_fusen": (1111, {"dl": {  # the Majora balloon Jim shoots at (En_Bombal)
        "gMajoraBalloonDL": 0xA00, "gMajoraBalloonKnotDL": 0xD78}}),
    "object_bba": (767, {  # the Bomb Shop lady (En_Baba): her eye set by the actor (segment 8)
        "skel": {"gBombShopLadySkel": 0x5EF0},
        "anim": {"gBombShopLadySwayAnim": 0x4910, "gBombShopLadyKnockedOverAnim": 0x5154,
                 "gBombShopLadyLyingDownAnim": 0x58B8, "gBombShopLadyIdleHoldingBagAnim": 0x5DC4,
                 "gBombShopLadyIdleAnim": 0x6550, "gBombShopLadyWalkingHoldingBagAnim": 0x6B10},
        "tex": {"gBombShopLadyEyeTex": (0x92A0, "RGBA16", 32, 32)}}),
    "object_kujiya": (1078, {  # the Lottery Shop's booth (En_Kujiya)
        "dl": {"gLotteryShopCylinderDL": 0x2A80, "gLotteryShopBackSignDL": 0x3030, "gLotteryShopOpenBoxDL": 0x3248,
               "gLotteryShopScrollingEffectsDL": 0x3358, "gLotteryShopRedRupeesDL": 0x34A8,
               "gLotteryShopGreenRupeesDL": 0x35B8, "gLotteryShopBlueRupeesDL": 0x36B0,
               "gLotteryShopTargetArrowAndSignDL": 0x37C0, "gLotteryShopScrollingArrowDL": 0x3C80,
               "gLotteryShopMaskDL": 0x3D58},
        "matanim": {"gLotteryShopTexAnim": 0x6198}}),
    "object_bg": (811, {  # the Mayor's receptionist (En_Recepgirl): her eyes set by the actor (segment 8)
        "skel": {"object_bg_Skel_011B60": 0x11B60, "gTreasureChestShopGalSkel": 0x8FC8},  # (and the Treasure Chest Shop gal)
        "anim": {f"object_bg_Anim_{o:06X}": o for o in (0x000968, 0x001384, 0x009890, 0x00A280, 0x00AD98)},
        "tex": {"gTreasureChestShopGalEyeOpenUpTex": (0x6F58, "CI8", 32, 32, 0x68D8),
                "gTreasureChestShopGalEyeHalfUpTex": (0x7358, "CI8", 32, 32, 0x68D8),
                "gTreasureChestShopGalEyeClosedTex": (0x7758, "CI8", 32, 32, 0x68D8),
                "gTreasureChestShopGalEyeOpenDownTex": (0x7B58, "CI8", 32, 32, 0x68D8),
                "gTreasureChestShopGalEyeHalfDownTex": (0x7F58, "CI8", 32, 32, 0x68D8),
                "object_bg_Tex_00F8F0": (0xF8F0, "CI8", 32, 32, 0xF6F0),
                "object_bg_Tex_00FCF0": (0xFCF0, "CI8", 32, 32, 0xF6F0),
                "object_bg_Tex_0100F0": (0x100F0, "CI8", 32, 32, 0xF6F0)},
    }),
    "object_takaraya_objects": (924, {"dl": {  # the Treasure Chest Shop's walls (Obj_Takaraya_Wall)
        "gTreasureChestShopWallBlackDL": 0xB70, "gTreasureChestShopWallWhiteDL": 0xD60}}),
    "object_js": (797, {  # the swordsman (En_Kendo_Js)
        "skel": {"gSwordmasterSkel": 0x6990},
        "anim": {"gSwordmasterFlailingAnim": 0x16C, "gSwordmasterStopFlailingAnim": 0x3DC,
                 "gSwordmasterCoweringAnim": 0xAD4, "gSwordmasterDefaultAnim": 0xF4C}}),
    "object_dt": (1046, {  # Mayor Dotour (En_Dt): eyes and brows set by the actor (segments 8, 9)
        "skel": {"object_dt_Skel_00B0CC": 0xB0CC},
        "anim": {"gDotourDistressAnim": 0x5A4, "gDotourShockAnim": 0x854, "gDotourUprightAnim": 0xBE0,
                 "gDotourTapDeskAnim": 0xDA8, "gDotourWaitAnim": 0x112C, "gDotourSitUpAnim": 0xB500},
        "tex": {"gDotourEyeShockTex": (0x7350, "CI8", 32, 32, 0x6C50), "gDotourEyeOpenTex": (0x9590, "CI8", 32, 32, 0x6C50),
                "gDotourEyeClosedTex": (0x9F90, "CI8", 32, 32, 0x6C50),
                "gDotourEyeLookDownTex": (0xA790, "CI8", 32, 32, 0x6C50),
                "gDotourEyeSquintTex": (0xAB90, "CI8", 32, 32, 0x6C50),
                "gDotourEyebrowHighTex": (0x7750, "CI8", 16, 16, 0x6E50),
                "gDotourEyebrowMidTex": (0xA390, "CI8", 16, 16, 0x6E50),
                "gDotourEyebrowLowTex": (0xA490, "CI8", 16, 16, 0x6E50)},
    }),
    "object_bai": (1052, {  # Viscen (En_Baisen)
        "skel": {"object_bai_Skel_007908": 0x7908},
        "anim": {"object_bai_Anim_0008B4": 0x8B4, "object_bai_Anim_0011C0": 0x11C0, "object_bai_Anim_008198": 0x8198}}),
    "object_maruta": (953, {"dl": {  # the Swordsman's School's practice logs (En_Maruta)
        "gPracticeLogBottomLeftBigChunkDL": 0x2220, "gPracticeLogBottomRightBigChunkDL": 0x23D0,
        "gPracticeLogBottomLeftCornerChunkDL": 0x2568, "gPracticeLogBottomRightCornerChunkDL": 0x2660,
        "gPracticeLogTopLeftCornerChunkDL": 0x2758, "gPracticeLogTopRightCornerChunkDL": 0x2850,
        "gPracticeLogTopLeftBigChunkDL": 0x2948, "gPracticeLogTopRightBigChunkDL": 0x2AE0,
        "gPracticeLogWholeDL": 0x2EC0}}),
    "ovl_En_Mm2": (235, {  # the Postman's letter (En_Mm2): its model is the actor's own data
        "tex": {"sEnMm2EnvelopeTex": (0x240, "I8", 32, 32), "sEnMm2LetterTex": (0x640, "RGBA16", 16, 16)},
        "vtx": {"sEnMm21Vtx": (0x840, 10), "sEnMm22Vtx": (0x8E0, 12)},
    }),
    "object_ctower_rot": (718, {"dl": {  # inside the clock tower: cogs, water wheel, the twisting corridor, stone doors
        "gClockTowerCeilingCogDL": 0x10828, "gClockTowerCenterCogDL": 0x17018, "gClockTowerWaterWheelDL": 0x18118,
        "gClockTowerCorridorDL": 0x12DA0, "gClockTowerCorridorFoliageDL": 0x129D0,
        "gClockTowerStoneDoorMainDL": 0x17220, "gClockTowerStoneDoorDL": 0x174E0},
        "col": {"gClockTowerWaterWheelCol": 0x18588, "gClockTowerCorridorCol": 0x142E8,
                "gClockTowerStoneDoorMainCol": 0x17410, "gClockTowerStoneDoorCol": 0x17650}}),
    "object_tokei_tobira": (895, {"dl": {  # the clock tower's swinging doors (Obj_Tokei_Tobira)
        "object_tokei_tobira_DL_001108": 0x1108, "object_tokei_tobira_DL_0013E8": 0x13E8},
        "col": {"object_tokei_tobira_Colheader_0012B0": 0x12B0, "object_tokei_tobira_Colheader_001590": 0x1590}}),
    "object_tokei_step": (908, {"dl": {"gClocktowerPanelDL": 0x88},  # the tower's front, the last night's steps
        "col": {"gClocktowerPanelCol": 0x968}}),
    "object_sek": (863, {"deps": ["gameplay_keep"], "dl": {  # the owl statue, closed and open (Obj_Warpstone)
        "gOwlStatueClosedDL": 0x1D0, "gOwlStatueOpenedDL": 0x3770}}),
    "object_kanban": (787, {"deps": ["gameplay_keep"], "dl": {  # the square signpost and its cut pieces (En_Kanban)
        "gSignMaterialDL": 0xC30, "gSignUpperSideLeftModelDL": 0xCB0, "gSignLeftSideUpperModelDL": 0xDB8,
        "gSignLeftSideLowerModelDL": 0xE78, "gSignRightSideUpperModelDL": 0xF38, "gSignRightSideLowerModelDL": 0xFF8,
        "gSignLowerSideLeftModelDL": 0x10B8, "gSignUpperSideRightModelDL": 0x11C0, "gSignLowerSideRightModelDL": 0x12C8,
        "gSignPostUpperModelDL": 0x13D0, "gSignPostLowerModelDL": 0x1488, "gSignPostStandModelDL": 0x1540,
        "gSignParticleDL": 0x1630}}),
    "object_snowman": (940, {  # Eenos (En_Snowman): the Eeno, its snow pile, its snowballs
        "skel": {"gEenoSkel": 0x45A0, "gEenoSnowPileSkel": 0x4A90},
        "anim": {"gEenoLargeSnowballCreateAnim": 0x404, "gEenoSmallSnowballCreateAnim": 0x7B4, "gEenoDamageAnim": 0x4628,
                 "gEenoSnowPileMoveAnim": 0x46D8, "gEenoLargeSnowballThrowAnim": 0x4F14,
                 "gEenoSmallSnowballThrowAnim": 0x544C, "gEenoEmergeAnim": 0x554C, "gEenoIdleAnim": 0x58CC},
        "dl": {"gEenoLargeSnowballDL": 0x10B0, "gEenoSmallSnowballDL": 0x4400, "gEenoSnowballFragment1DL": 0x5CB0,
               "gEenoSnowballFragment2DL": 0x6190, "gEenoSnowballFragment3DL": 0x6620}}),
    "object_bb": (704, {"skel_normal": {"gBubbleSkel": 0x1A30},  # Blue Bubbles (En_Bb)
                        "anim": {"gBubbleAttackAnim": 0x184, "gBubbleFlyingAnim": 0x444}}),
    "object_dekubaba": (700, {"skel_normal": {"gDekuBabaSkel": 0x2A40},  # Deku Babas (En_Dekubaba)
                              "anim": {"gDekuBabaPauseChompAnim": 0x208, "gDekuBabaFastChompAnim": 0x2B8},
                              "dl": {"gDekuBabaBaseLeavesDL": 0x10F0, "gDekuBabaStemTopDL": 0x1330,
                                     "gDekuBabaStemMiddleDL": 0x1628, "gDekuBabaStemBaseDL": 0x1828,
                                     "gDekuBabaStickDropDL": 0x3070}}),
    "object_dodongo": (687, {"skel_normal": {"object_dodongo_Skel_008318": 0x8318},  # Dodongos (En_Dodongo)
                             "anim": {"object_dodongo_Anim_0013C4": 0x13C4, "object_dodongo_Anim_001A44": 0x1A44,
                                      "object_dodongo_Anim_0028F0": 0x28F0, "object_dodongo_Anim_003088": 0x3088,
                                      "object_dodongo_Anim_003B14": 0x3B14, "object_dodongo_Anim_0042C4": 0x42C4,
                                      "object_dodongo_Anim_004C20": 0x4C20, "object_dodongo_Anim_008B1C": 0x8B1C},
                             "dl": {"gDodongoFireDL": 0x98A0},  # its breath (texture on segment 8)
                             "tex": {"gDodongoFire0Tex": (0x90A0, "I4", 32, 32), "gDodongoFire1Tex": (0x92A0, "I4", 32, 32),
                                     "gDodongoFire2Tex": (0x94A0, "I4", 32, 32),
                                     "gDodongoFire3Tex": (0x96A0, "I4", 32, 32)}}),
    "object_rat": (876, {"deps": ["gameplay_keep"], "skel": {"gRealBombchuSkel": 0x1858},  # Real Bombchus (En_Rat)
                         "anim": {"gRealBombchuSpotAnim": 0x174, "gRealBombchuRunAnim": 0x26C}}),
    "object_bat": (865, {"dl": {"gBadBatSetupDL": 0xA0, "gBadBatBodyDL": 0xC8,  # Bad Bats (En_Bat)
                                "gBadBatWingsFrame0DL": 0x1B0, "gBadBatWingsFrame1DL": 0x2A0,
                                "gBadBatWingsFrame2DL": 0x390, "gBadBatWingsFrame3DL": 0x480,
                                "gBadBatWingsFrame4DL": 0x570, "gBadBatWingsFrame5DL": 0x660,
                                "gBadBatWingsFrame6DL": 0x750, "gBadBatWingsFrame7DL": 0x840,
                                "gBadBatWingsFrame8DL": 0x930}}),
    "object_thiefbird": (697, {"skel": {"gTakkuriSkel": 0x61A0},  # Takkuri (En_Thiefbird)
                               "anim": {"gTakkuriDeathAnim": 0x88, "gTakkuriFlyWithItemAnim": 0x278,
                                        "gTakkuriFlyAnim": 0x604, "gTakkuriAttackAnim": 0x63C4},
                               "dl": {"gTakkuriFeatherMaterialDL": 0x3060, "gTakkuriFeatherModelDL": 0x30D8,
                                      "gTakkuriStolenBottleDL": 0x33B0, "gTakkuriStolenGreatFairysSwordDL": 0x3D58,
                                      "gTakkuriStolenKokiriSwordDL": 0x4348, "gTakkuriStolenRazorSwordDL": 0x4B88,
                                      "gTakkuriStolenGildedSwordDL": 0x55E0}}),
    "object_slime": (858, {"dl": {"gChuchuBodyDL": 0x4C0, "gChuchuEyesDL": 0x650, "gChuchuPuddleDL": 0xA10},  # Chuchus (En_Slime)
                           "tex": {"gChuchuEyeOpenTex": (0xF70, "RGBA16", 16, 8), "gChuchuEyeHalfTex": (0x1070, "RGBA16", 16, 8),
                                   "gChuchuEyeClosedTex": (0x1170, "RGBA16", 16, 8)}}),
    "object_rb": (987, {"skel_normal": {"gLeeverSkel": 0x1EE8}, "anim": {"gLeeverSpinAnim": 0x1E4}}),  # Leevers (En_Neo_Reeba)
    "object_kusa": (785, {"dl": {  # cuttable grass and its stump (En_Kusa)
        "gKusaSproutDL": 0x140, "gKusaStumpDL": 0x2E0}}),
    "object_bombiwa": (812, {"dl": {  # bombable boulders (Obj_Bombiwa): brown (near, far), big grey, chunks
        "object_bombiwa_DL_0009E0": 0x9E0, "object_bombiwa_DL_000AF0": 0xAF0,
        "object_bombiwa_DL_004560": 0x4560, "object_bombiwa_DL_004688": 0x4688,
        "object_bombiwa_DL_005990": 0x5990,
    }}),
    "object_wood02": (707, {"deps": ["gameplay_field_keep"], "dl": {  # trees and bushes (En_Wood02)
        "object_wood02_DL_000090": 0x90,
        "object_wood02_DL_000160": 0x160,
        "object_wood02_DL_000340": 0x340,
        "object_wood02_DL_000440": 0x440,
        "object_wood02_DL_000700": 0x700,
        "object_wood02_DL_0078D0": 0x78D0,
        "object_wood02_DL_007968": 0x7968,
        "object_wood02_DL_007AD0": 0x7AD0,
        "object_wood02_DL_007CA0": 0x7CA0,
        "object_wood02_DL_007D38": 0x7D38,
        "object_wood02_DL_007E20": 0x7E20,
        "object_wood02_DL_0080D0": 0x80D0,
        "object_wood02_DL_008160": 0x8160,
        "object_wood02_DL_009340": 0x9340,
    }}),
    "object_umajump": (759, {"dl": {"gHorseJumpFenceDL": 0x1220},  # the horse-jumping fence (Bg_Umajump)
        "col": {"object_umajump_Colheader_001438": 0x1438, "object_umajump_Colheader_001558": 0x1558}}),
    "object_bigicicle": (917, {"dl": {  # the big icicle (Obj_Bigicicle): shard, cracks, inside, stages
        "object_bigicicle_DL_0009B0": 0x9B0,
        "object_bigicicle_DL_000B20": 0xB20,
        "object_bigicicle_DL_000D60": 0xD60,
        "object_bigicicle_DL_000F40": 0xF40,
        "object_bigicicle_DL_0014F0": 0x14F0,
        "object_bigicicle_DL_001D10": 0x1D10,
        "object_bigicicle_DL_002530": 0x2530,
        "object_bigicicle_DL_002C20": 0x2C20,
    }, "matanim": {"object_bigicicle_Matanimheader_001678": 0x1678}}),
    "object_keikoku_obj": (873, {"dl": {  # the snowy mountain backdrops (Bg_Breakwall types 2, 3)
        "object_keikoku_obj_DL_0027D8": 0x27D8, "object_keikoku_obj_DL_0044A8": 0x44A8},
        "matanim": {"object_keikoku_obj_Matanimheader_004290": 0x4290}}),
    "object_posthouse_obj": (994, {"dl": {  # the Post Office's cap and curtain (Bg_Breakwall types 4, 5)
        "object_posthouse_obj_DL_000A50": 0xA50, "object_posthouse_obj_DL_001870": 0x1870},
        "col": {"object_posthouse_obj_Colheader_002948": 0x2948}}),
    "object_mamenoki": (776, {"dl": {  # soft soil and the bean lift (Obj_Bean): sprout, lift, soil, see-through soil
        "object_mamenoki_DL_000090": 0x90, "object_mamenoki_DL_0002D0": 0x2D0,
        "object_mamenoki_DL_000530": 0x530, "object_mamenoki_DL_002208": 0x2208},
        "col": {"object_mamenoki_Colheader_0004BC": 0x4BC}}),
    "object_gs": (830, {"deps": ["gameplay_keep"], "dl": {  # the Gossip Stone (En_Gs)
        "gGossipStoneMaterialDL": 0x950, "gGossipStoneDL": 0x9D0, "gGossipStoneBottomModelDL": 0xA60}}),
    "object_crow": (833, {"skel": {"gGuaySkel": 0x10C0}, "anim": {"gGuayFlyAnim": 0xF0}}),  # the Guay (En_Ruppecrow)
    "object_yb": (1061, {"skel": {"gYbSkel": 0x5F48}, "anim": {"object_yb_Anim_000200": 0x200}}),  # Kamaro (En_Yb)
    "object_comb": (929, {"dl": {"gBeehiveDL": 0xCB0, "gBeehiveFragmentDL": 0x1040}}),  # the beehive (Obj_Comb)
    "object_bee": (969, {"skel_normal": {"gBeeSkel": 0x1398}, "anim": {"gBeeFlyingAnim": 0x5C}}),  # the bees (En_Bee)
    "object_cow": (834, {"skel": {"gCowSkel": 0x4010, "gCowTailSkel": 0x4C30}, "anim": {  # the cows (En_Cow)
        "gCowChewAnim": 0x1CC, "gCowMooAnim": 0x4264, "gCowTailIdleAnim": 0x4348, "gCowTailSwishAnim": 0x4E98}}),
    "object_ms": (782, {"skel": {"gBeanSalesmanSkel": 0x3DC0}, "anim": {"gBeanSalesmanEatingAnim": 0x5EC}}),  # the bean seller (En_Ms)
    "object_kibako2": (818, {"dl": {"gLargeCrateDL": 0x960, "gLargeCrateFragment1DL": 0x1040},  # the large crate (Obj_Kibako2)
        "col": {"gLargeCrateCol": 0xB70}}),
    "object_st": (696, {"skel_normal": {"object_st_Skel_005298": 0x5298}, "anim": {  # Skulltulas (En_Sw, En_St)
        "object_st_Anim_000304": 0x304, "object_st_Anim_0055A8": 0x55A8, "object_st_Anim_005B98": 0x5B98},
        "dl": {"object_st_DL_004788": 0x4788, "object_st_DL_0046F0": 0x46F0, "object_st_DL_004658": 0x4658,
               "object_st_DL_0045C0": 0x45C0, "object_st_DL_004820": 0x4820, "object_st_DL_0048B8": 0x48B8,
               "object_st_DL_004950": 0x4950, "object_st_DL_0049E8": 0x49E8, "object_st_DL_003FB0": 0x3FB0,
               "object_st_DL_0043D8": 0x43D8}}),
    "object_mkk": (872, {"dl": {  # Boes (En_Mkk)
        "gBlackBoeBodyMaterialDL": 0x30, "gBlackBoeBodyModelDL": 0xB0, "gBlackBoeEndDL": 0xC8, "gBlackBoeEyesDL": 0x140,
        "gWhiteBoeBodyMaterialDL": 0x1F0, "gWhiteBoeBodyModelDL": 0x278, "gWhiteBoeEndDL": 0x290,
        "gWhiteBoeEyesDL": 0x310}}),
    "object_kibako": (862, {"dl": {  # the small crate, outdoors (Obj_Kibako)
        "gSmallCrateDL": 0x1180,
        "gSmallCrateFragmentDL": 0x1A70,
    }}),
    "gameplay_keep": (649, {"segment": 4, "dl": {  # MM's main keep: what the ported actors share (shadows, ...)
        "gSquareShadowDL": 0x75A40,
        "gameplay_keep_DL_029D10": 0x29D10,  # the mushroom's purple glow (Obj_Kinoko)
        "gKakeraLeafMiddleDL": 0x527F0, "gKakeraLeafTipDL": 0x528B0,  # grass bits flying (En_Kusa)
        "gSignRectangularDL": 0x5AED0,  # the whole square sign (En_Kanban)
        "gSignDirectionalDL": 0x5B430,  # the arrow signpost (En_A_Obj)
        "gEffFlash1DL": 0x23210,  # the owl statue's opening light (Obj_Warpstone)
        # the damage effects drawn on MM's enemies (MM's Actor_DrawDamageEffects: z_nv_mm_enemy.c)
        "gEffIceFragment2MaterialDL": 0x50648, "gEffIceFragment2ModelDL": 0x506E0,
        "gFrozenSteamMaterialDL": 0x51180, "gFrozenSteamModelDL": 0x51238, "gEffFire1DL": 0x7D590,
        "gLightOrbMaterial1DL": 0x23348, "gLightOrbModelDL": 0x23428,
        "gElectricSparkMaterialDL": 0x23480, "gElectricSparkModelDL": 0x234F0,
        "gSpinAttackDiskDL": 0x25850, "gSpinAttackCylinderDL": 0x25970,  # the big Skulltula's spin (En_St)
        "gDekuMaskDL": 0x56C0,  # the Deku Mask on Link's face, put on (the transformation scene)
        "gGoronMaskDL": 0x5A10,  # the Goron Mask, the same
        "gZoraMaskDL": 0x5360,  # the Zora Mask, the same
        "gFierceDeityMaskDL": 0xB260,  # the Fierce Deity's Mask, the same
        "gSwordBeamDL": 0x27CA0,  # the Fierce Deity's sword beam (En_M_Thunder)
        "gPinkDekuFlowerIdleDL": 0xED80,  # the Deku flowers (Obj_Etcetera), at rest
        "gameplay_keep_DL_06F380": 0x6F380,  # the Deku bubble (En_Arrow's): its setup,
        "gameplay_keep_DL_06F9F0": 0x6F9F0,  # being blown,
        "gameplay_keep_DL_06FAE0": 0x6FAE0,  # and flying
        "gGoldDekuFlowerIdleDL": 0x11BD0,
        "gCircleShadowDL": 0x76BC0,
        "gEffFire1DL": 0x7D590,  # a torch's flame (Obj_Syokudai)
        "gItemDropDL": 0x5F6F0,  # a drop's icon, shown inside a Chuchu (En_Slime; its texture on segment 8)
        "gameplay_keep_DL_01ACF0": 0x1ACF0,  # a small flame: candles, lamps (En_Light)
        "gDoorLeftDL": 0x20BB8,  # the plain wooden door (En_Door)
        "gDoorRightDL": 0x20D00,
        "gSunSparkleMaterialDL": 0x7AB10, "gSunSparkleModelDL": 0x7AB58,  # a firework spark (En_Hanabi)
        "gBombCapDL": 0x15FA0, "gBombBodyDL": 0x15DB0,  # a bomb: a Real Bombchu's tail (En_Rat)
        "gEffSparkDL": 0x37850,  # its fuse's spark (its texture on segment 8)
    }, "skel_normal": {"gDoorSkel": 0x22B28, "gPinkDekuFlowerSkel": 0x11518},
        "tex": {"gSun1Tex": (0x79B10, "I4", 64, 31),  # (its texture, set on segment 8)
                # the electric sparks on MM's enemies (z_nv_mm_enemy.c, segment 8)
                "gElectricSpark1Tex": (0x91DE0, "I4", 32, 32), "gElectricSpark2Tex": (0x91FE0, "I4", 32, 32),
                "gElectricSpark3Tex": (0x921E0, "I4", 32, 32), "gElectricSpark4Tex": (0x923E0, "I4", 32, 32),
                # the drops a Chuchu shows inside it (En_Slime)
                "gDropArrows1Tex": (0x5BEF0, "RGBA16", 32, 32), "gDropRecoveryHeartTex": (0x5E6F0, "RGBA16", 32, 32),
                "gDropMagicSmallTex": (0x5FFC0, "RGBA16", 32, 32)},
        "skel": {"gGoldDekuFlowerSkel": 0x127E8},  # (the Deku flowers, animated: Obj_Etcetera)
        "anim": {"gDoorHumanOpenLeftAnim": 0x204B4, "gDoorHumanOpenRightAnim": 0x205A0,
                 "gDekuFlowerBounceAnim": 0xEB7C, "gDekuFlowerRustleAnim": 0x117A8},
        "col": {"gPinkDekuFlowerCol": 0xE710, "gGoldDekuFlowerCol": 0x118D8}}),
    "gameplay_field_keep": (650, {"segment": 5, "dl": {  # MM's field keep (segment 5, as its dungeon keep): its doors (En_Door)
        "gKusaBushType1DL": 0x78A0, "gKusaBushType2DL": 0x7938,  # the bush, near and far (En_Kusa)
        "gGrottoDL": 0xC40,  # a grotto's hole (Door_Ana)
        # the rocks (En_Ishi): the small rock near and fading far, the silver boulder and its debris
        "gFieldSmallRockOpaDL": 0x66B0, "gFieldSmallRockXluDL": 0x6760,
        "gFieldSilverBoulderDL": 0x61E8, "gFieldSilverBoulderDebrisDL": 0x6420,
        "gFieldWoodDoorLeftDL": 0x4050,
        "gFieldWoodDoorRightDL": 0x4228,
    }}),
    # the shop doors of Clock Town (En_Door, by its schedule)
    "object_wdor01": (1099, {"dl": {"gLotteryCuriosityShopMayorHouseDoorDL": 0x548}}),
    "object_wdor02": (1100, {"dl": {"gPostOfficeTradingPostDoorDL": 0x548}}),
    "object_wdor03": (1101, {"dl": {"gInnSchoolDoorDL": 0x548}}),
    "object_wdor04": (1102, {"dl": {"gMilkBarDoorDL": 0x508}}),
    "object_wdor05": (1103, {"dl": {"gMusicBoxHouseDoorDL": 0x508}}),
    "object_tsubo": (786, {"dl": {  # the pot, outdoors (Obj_Tsubo)
        "gPotDL": 0x17C0,
        "gPotShardDL": 0x1960,
    }}),
    "object_racetsubo": (900, {"dl": {  # the magic pot: the clock tower's rooftop, the Goron racetrack (Obj_Tsubo)
        "gMagicPotDL": 0x278,
        "gMagicPotShardDL": 0x1610,
    }}),
    "object_syokudai": (714, {"deps": ["gameplay_dangeon_keep"], "dl": {  # the torches (Obj_Syokudai), by type
        "gObjectSyokudaiTypeSwitchCausesFlameDL": 0x3A0,
        "gObjectSyokudaiTypeNoSwitchDL": 0x870,
        "gObjectSyokudaiTypeFlameCausesSwitchDL": 0xB90,
    }}),
    "gameplay_dangeon_keep": (651, {"segment": 5, "dl": {  # MM's dungeon keep: the small crate, indoors (Obj_Kibako)
        "gameplay_dangeon_keep_DL_007890": 0x7890,
        "gameplay_dangeon_keep_DL_007980": 0x7980,
        "gameplay_dangeon_keep_DL_017EA0": 0x17EA0,  # the pot, indoors (Obj_Tsubo)
        "gameplay_dangeon_keep_DL_018090": 0x18090,
    }}),
    "object_mm": (796, {  # the Postman (En_Pm): his eyes set by the actor (segment 8)
        "skel": {"object_mm_Skel_0096E8": 0x96E8},
        "dl": {"object_mm_DL_008348": 0x8348, "object_mm_DL_0083E0": 0x83E0, "object_mm_DL_0085C8": 0x85C8},
        "anim": {f"object_mm_Anim_{o:06X}": o for o in
                 (0x000468, 0x00099C, 0x000FC4, 0x001F84, 0x002238, 0x0099B4, 0x00A4E0, 0x00A8D8, 0x00B09C,
                  0x00BA78, 0x00C32C, 0x00C640)},
        "tex": {"object_mm_Tex_002950": (0x2950, "CI8", 32, 16, 0x2250),
                "object_mm_Tex_002750": (0x2750, "CI8", 32, 16, 0x2250)},
    }),
    "object_pst": (947, {  # the mailboxes (En_Pst)
        "skel": {"gPostboxSkel": 0x1A80},
        "anim": {"gPostboxIdleAnim": 0x18},
    }),
    "object_an1": (768, {  # Anju (En_An): her face set by the actor (segments 8, 9)
        "skel": {"gAnju1Skel": 0x12618},
        "dl": {"gAnju1FoodTrayDL": 0x111E8, "gAnju1ChopsticksDL": 0x12478},
        "anim": {"gAnju1IdleAnim": 0x8B6C, "gAnju1WalkAnim": 0x13048, "gAnju1TasteAnim": 0x1090,
                 "gAnju1TasteEndAnim": 0x144C, "gAnju1LookUpRelievedAnim": 0x1E74, "gAnju1SurprisedAnim": 0x26B4,
                 "gAnju1WaitWithTrayAnim": 0x341C, "gAnju1WalkWithTrayAnim": 0x3EA8, "gAnju1BowAnim": 0x544C,
                 "gAnju1CookAnim": 0x65C8, "gAnju1SitAnim": 0x71E8, "gAnju1SittingInDisbeliefAnim": 0x7E08},
        "tex": {"gAnju1EyeOpenTex": (0xE1E0, "CI8", 32, 32, 0xDD20), "gAnju1EyeHalfTex": (0xEFA0, "CI8", 32, 32, 0xDD20),
                "gAnju1EyeClosedTex": (0xF3A0, "CI8", 32, 32, 0xDD20), "gAnju1EyeSadTex": (0xF9A0, "CI8", 32, 32, 0xDD20),
                "gAnju1EyeComfortTex": (0xFDA0, "CI8", 32, 32, 0xDD20),
                "gAnju1EyeRelievedClosedTex": (0x103A0, "CI8", 32, 32, 0xDD20),
                "gAnju1MouthClosedTex": (0xE6E0, "CI8", 32, 16, 0xDF20),
                "gAnju1MouthHappyTex": (0xF7A0, "CI8", 32, 16, 0xDF20),
                "gAnju1MouthOpenTex": (0x101A0, "CI8", 32, 16, 0xDF20)},
    }),
    "object_an2": (1017, {  # Anju's umbrella, and her walk holding it (En_An)
        "dl": {"gAnju2UmbrellaDL": 0x378},
        "anim": {"gAnju2UmbrellaWalkAnim": 0x42CC, "gAnju2UmbrellaIdleAnim": 0x28DC,
                 "gAnju2UmbrellaSitAnim": 0x38A0, "gAnju2UmbrellaCryAnim": 0x1B80},
    }),
    "object_an3": (1018, {  # Anju's broom, and her sweeping (En_An)
        "dl": {"gAnju3BroomDL": 0x308},
        "anim": {"gAnju3BroomSweepAnim": 0x12C0, "gAnju3BroomIdleAnim": 0x201C, "gAnju3BroomWalkAnim": 0x2A4C},
    }),
    "object_ah": (1030, {  # Anju's mother (En_Ah): her eyes and mouth set by the actor (segments 8, 9)
        "skel": {"object_ah_Skel_009E70": 0x9E70},
        "anim": {f"object_ah_Anim_{o:06X}": o for o in (0x968, 0xDDC, 0x1860, 0x2280)},
        "tex": {f"object_ah_Tex_{o:06X}": (o, "RGBA16", 32, 32) for o in
                (0x6D70, 0x7570, 0x7D70, 0x8570, 0x8D70, 0x9570)},
    }),
    "object_nb": (1027, {  # Anju's grandmother (En_Nb)
        "skel": {"gNbSkel": 0x8C40},
        "anim": {"gNbIdleAnim": 0x990, "gNbTalkAnim": 0x290, "gNbAngryAnim": 0x52C, "gNbRelievedAnim": 0x6D4},
    }),
    "object_dai": (957, {  # the Goron at the inn (En_Ig): his eyes set by the actor (segment 8)
        "skel": {"object_dai_Skel_0130D0": 0x130D0},
        "dl": {f"object_dai_DL_{o:06X}": o for o in (0x8710, 0x87B8, 0x89D8, 0x8B00, 0xC538)},
        "anim": {f"object_dai_Anim_{o:06X}": o for o in
                 (0x10F8, 0x14BC, 0x1E44, 0x3CAC, 0x40E0, 0x48B4, 0x5100)},
        "tex": {f"object_dai_Tex_{o:06X}": (o, "RGBA16", 32, 32) for o in
                (0x107B0, 0x10FB0, 0x117B0, 0x11FB0, 0x127B0)},
    }),
    "object_yado_obj": (1089, {  # the inn's upstairs windows (Obj_Yado): colors in segments 9, 0xA
        "dl": {"object_yado_obj_DL_000320": 0x320, "object_yado_obj_DL_000430": 0x430},
        "matanim": {"object_yado_obj_Matanimheader_0012E8": 0x12E8},
    }),
    "object_hariko": (976, {  # the bobblehead cow toy (Obj_Hariko)
        "dl": {"gHarikoBodyDL": 0x80, "gHarikoFaceDL": 0x110},
    }),
    "object_box": (682, {"deps": ["gameplay_keep"], "dl": {  # MM's chests (En_Box: OoT's, MM's look)
        f"gBoxChest{part}{kind}DL": off for (part, kind), off in {
            ("Base", ""): 0x6F0, ("Base", "Gilded"): 0xA50, ("Base", "Ornate"): 0xDB0,
            ("Lid", ""): 0x12E8, ("Lid", "Gilded"): 0x1850, ("Lid", "Ornate"): 0x1D58}.items()},
    }),
    "object_link_child": (654, {"deps": ["gameplay_keep"],  # young Link (MM's "human" Link): Termina's
        "skel_lod": {"gLinkHumanSkel": 0x1E244},
        "dl": {f"gLinkHuman{n}DL": o for n, o in {
            "Waist": 0xBDB0, "RightHandOpen": 0xD058, "LeftHandOpen": 0xD528, "LeftHandClosed": 0xE1C8,
            "RightHandClosed": 0xE738, "RightHandHoldingOcarina": 0xED18,
            # the gear page (z_nv_gear.c): the Great Fairy's Sword, the Hero's and Mirror shields
            "GreatFairysSword": 0x16898, "LeftHandHoldingGreatFairysSword": 0x1DCD8, "HerosShield": 0x17458,
            "MirrorShield": 0x16480, "RightHandHoldingHerosShield": 0x1DC28,
            "RightHandHoldingMirrorShield": 0x1DC48, "HerosShieldWithMtx": 0x1DBC8,
            "MirrorShieldWithMtx": 0x1DC18}.items()},
        "tex": {**{f"gLinkHumanEyes{n}Tex": (o, "CI8", 64, 32, 0x5000) for n, o in {
            "Open": 0x0, "Half": 0x800, "Closed": 0x1000, "Right": 0x1800, "Left": 0x2000, "Up": 0x2800,
            "Down": 0x3000, "Wincing": 0x3800}.items()},
                **{f"gLinkHumanMouth{n}Tex": (o, "CI8", 32, 32, 0x5200) for n, o in {
                    "Closed": 0x4000, "Half": 0x4400, "Open": 0x4800, "Smile": 0x4C00}.items()}},
    }),
    "object_link_boy": (653, {"deps": ["gameplay_keep"],  # the Fierce Deity (MM's PLAYER_FORM_FIERCE_DEITY)
        "skel_lod": {"gLinkFierceDeitySkel": 0xD878},
        "dl": {f"gLinkFierceDeity{n}DL": o for n, o in {
            "Waist": 0x49E0, "RightHand": 0x67D8, "LeftHand": 0x6EB8, "Sword": 0x7F28,
            "LeftHandHoldingSword": 0x80F0}.items()},
    }),
    "object_link_goron": (655, {"deps": ["gameplay_keep"],  # Goron Link (MM's PLAYER_FORM_GORON: the Goron Mask's form)
        "skel_lod": {"gLinkGoronSkel": 0x17A84},
        "dl": {f"gLinkGoron{n}DL": o for n, o in {
            "Waist": 0x8C00, "Sheath": 0x99D8, "RightHandOpen": 0x9EF8, "LeftHandOpen": 0xA500,
            "LeftHandClosed": 0xDE68, "RightHandClosed": 0xE7E8, "Curled": 0xBDD8,
            "RollingSpikesAndEffect": 0x14690, "GoronPunchEffect": 0x11AB8, "Spikes": 0xC540}.items()},
        "tex": {f"gLinkGoronEyes{n}Tex": (o, "CI8", 64, 32, 0x2200) for n, o in {
            "Open": 0x0, "Half": 0x800, "Closed": 0x1000, "Surprised": 0x1800}.items()},
    }),
    "object_link_zora": (656, {"deps": ["gameplay_keep"],  # Zora Link (MM's PLAYER_FORM_ZORA: the Zora Mask's form)
        "skel_lod": {"gLinkZoraSkel": 0x12C34},
        "dl": {**{f"gLinkZora{n}DL": o for n, o in {
            "Waist": 0xAB40, "Sheath": 0xB768, "RightHandClosed": 0xBBE0, "LeftHandClosed": 0xC270,
            "RightHandOpen": 0xFBB8, "LeftHandOpen": 0xFDF0}.items()},
            # his forearms' fins (MM's D_801C0AB4: left, right), and his back fins swimming (D_801C0ABC)
            "gLinkZoraLeftFinDL": 0xCC38, "gLinkZoraRightFinDL": 0xCDA0,
            "gLinkZoraLeftSwimFinDL": 0x10868, "gLinkZoraRightSwimFinDL": 0x10978},
        "tex": {**{f"gLinkZoraEyes{n}Tex": (o, "CI8", 64, 32, 0x5200) for n, o in {
            "Open": 0x0, "Half": 0x800, "Closed": 0x1000, "Right": 0x1800, "Left": 0x2000, "Up": 0x2800,
            "Down": 0x3000, "Wincing": 0x3800}.items()},
                **{f"gLinkZoraMouth{n}Tex": (o, "CI8", 32, 32, 0x5200) for n, o in {
                    "Closed": 0x4000, "Half": 0x4400, "Open": 0x4800, "Smile": 0x4C00}.items()}},
    }),
    "object_link_nuts": (657, {"deps": ["gameplay_keep"],  # Deku Link (MM's PLAYER_FORM_DEKU: the Deku Mask's form)
        "skel_lod": {"gLinkDekuSkel": 0xBA24},
        "dl": {**{f"gLinkDeku{n}DL": o for n, o in {
            "Waist": 0x2C20, "Sheath": 0x35F0, "RightShoulder": 0x36B0, "RightForearm": 0x37B8,
            "RightHand": 0x38C0, "LeftShoulder": 0x39B0, "LeftForearm": 0x3AB8, "LeftHand": 0x3BC0,
            "ClosedFlower": 0x8AA0, "OpenFlower": 0x8C50}.items()},
            # the flowers' stems in his hands, flying (MM's D_801C0B14: left, right)
            "gLinkDekuLeftFlowerStemDL": 0x8760, "gLinkDekuRightFlowerStemDL": 0x8660},
    }),
    "object_daiku": (779, {  # the carpenters (En_Daiku)
        "skel": {"object_daiku_Skel_00A850": 0xA850},
        "dl": {"object_daiku_DL_0070C0": 0x70C0, "object_daiku_DL_006FB0": 0x6FB0,  # their hats (by type)
               "object_daiku_DL_006E80": 0x6E80, "object_daiku_DL_006D70": 0x6D70,
               "object_daiku_DL_008EC8": 0x8EC8},  # the plank one of them carries
        "anim": {f"object_daiku_Anim_{o:06X}": o for o in
                 (0x000600, 0x000C44, 0x001114, 0x001A24, 0x002134, 0x002FA0, 0x00ACD0, 0x00B690,
                  0x00BEAC, 0x00C234, 0x00C92C, 0x00D328)},
    }),
}

# MM's masks as worn (MM's PLAYER_MASK_TRUTH ... GIANT, MM's D_801C0B20): segment 10, as MM loads them
MASK_OBJECTS = {
    "object_mask_truth": (661, {"segment": 10, "deps": ["gameplay_keep"], "dl": {"object_mask_truth_DL_0001A0": 0x1A0}}),
    "object_mask_kerfay": (664, {"segment": 10, "deps": ["gameplay_keep"], "dl": {"gKafeisMaskDL": 0xD40}}),
    "object_mask_yofukasi": (673, {"segment": 10, "deps": ["gameplay_keep"], "dl": {"object_mask_yofukasi_DL_000490": 0x490}}),
    "object_mask_rabit": (659, {"segment": 10, "deps": ["gameplay_keep"], "dl": {"object_mask_rabit_DL_000610": 0x610}}),
    "object_mask_ki_tan": (658, {"segment": 10, "deps": ["gameplay_keep"], "dl": {"object_mask_ki_tan_DL_0004A0": 0x4A0}}),
    "object_mask_json": (663, {"segment": 10, "deps": ["gameplay_keep"], "dl": {"object_mask_json_DL_0004C0": 0x4C0}}),
    "object_mask_romerny": (667, {"segment": 10, "deps": ["gameplay_keep"], "dl": {"object_mask_romerny_DL_0007A0": 0x7A0}}),
    "object_mask_zacho": (669, {"segment": 10, "deps": ["gameplay_keep"], "dl": {"object_mask_zacho_DL_000700": 0x700}}),
    "object_mask_posthat": (668, {"segment": 10, "deps": ["gameplay_keep"], "dl": {"object_mask_posthat_DL_000290": 0x290}}),
    "object_mask_meoto": (674, {"segment": 10, "deps": ["gameplay_keep"], "dl": {"object_mask_meoto_DL_0005A0": 0x5A0}}),
    "object_mask_bigelf": (665, {"segment": 10, "deps": ["gameplay_keep"], "dl": {"object_mask_bigelf_DL_0016F0": 0x16F0}}),
    "object_mask_gibudo": (662, {"segment": 10, "deps": ["gameplay_keep"], "dl": {"object_mask_gibudo_DL_000250": 0x250}}),
    "object_mask_gero": (672, {"segment": 10, "deps": ["gameplay_keep"], "dl": {"gDonGeroMaskDL": 0xDC0}}),
    "object_mask_dancer": (675, {"segment": 10, "deps": ["gameplay_keep"], "dl": {"object_mask_dancer_DL_000EF0": 0xEF0}}),
    "object_mask_skj": (660, {"segment": 10, "deps": ["gameplay_keep"], "dl": {"object_mask_skj_DL_0009F0": 0x9F0}}),
    "object_mask_stone": (670, {"segment": 10, "deps": ["gameplay_keep"], "dl": {"object_mask_stone_DL_000820": 0x820}}),
    "object_mask_bree": (671, {"segment": 10, "deps": ["gameplay_keep"], "dl": {"object_mask_bree_DL_0003C0": 0x3C0}}),
    "object_mask_bakuretu": (676, {"segment": 10, "deps": ["gameplay_keep"], "dl": {"object_mask_bakuretu_DL_0005C0": 0x5C0}}),
    "object_mask_bu_san": (677, {"segment": 10, "deps": ["gameplay_keep"], "dl": {"object_mask_bu_san_DL_000710": 0x710}}),
    # the Deku Mask fusing with Link's face (the transformation scene's second half: MM's D_801C0B20[27])
    "object_mask_goron": (678, {"segment": 10, "deps": ["gameplay_keep"], "dl": {"object_mask_goron_DL_0014A0": 0x14A0}}),
    "object_mask_zora": (679, {"segment": 10, "deps": ["gameplay_keep"], "dl": {"object_mask_zora_DL_000DB0": 0xDB0}}),
    "object_mask_boy": (681, {"segment": 10, "deps": ["gameplay_keep"], "dl": {"object_mask_boy_DL_000900": 0x900}}),
    "object_mask_nuts": (680, {"segment": 10, "deps": ["gameplay_keep"], "dl": {"object_mask_nuts_DL_001D90": 0x1D90}}),
    "object_mask_kyojin": (666, {"segment": 10, "deps": ["gameplay_keep"], "dl": {"object_mask_kyojin_DL_000380": 0x380}}),
}
OBJECTS.update(MASK_OBJECTS)

# MM's get-item models, all of them (mm_getitems.py writes the list from the decomp)
from mm_getitem_objects import GETITEM_OBJECTS  # noqa: E402
for _name, (_idx, _parts) in GETITEM_OBJECTS.items():
    if _name in OBJECTS:  # an actor's object that is also a get-item's (object_st: Skulltulas, their token): both
        for _kind, _syms in _parts.items():
            if isinstance(_syms, dict):
                OBJECTS[_name][1].setdefault(_kind, {}).update(_syms)
            elif _kind not in OBJECTS[_name][1]:
                OBJECTS[_name][1][_kind] = _syms
    else:
        OBJECTS[_name] = (_idx, _parts)


def _skeleton_limbs(data, off):
    """A skeleton's limbs (segment 6 offsets), from its limb table (Standard limbs)."""
    table = struct.unpack_from(">I", data, off)[0] & 0xFFFFFF
    count = data[off + 4]
    return [struct.unpack_from(">I", data, table + 4 * i)[0] & 0xFFFFFF for i in range(count)]


MATANIMS = {}  # resource path -> "MMAT" blob (make_mod.py writes them into the archive)


OTR_ANIMATION = 0x4F414E4D  # "OANM": SoH's Animation (here its Link type: frame count, the data's path)
OTR_PLAYER_ANIMATION = 0x4F50414D  # "OPAM": SoH's PlayerAnimation (the frames' joint values)


def write_player_anims(rom, res):
    """MM's player animations (all of them: mm_player_anims.py) as SoH's own Link animations, at
    "mm/player_anim/<name>", each with its frames at "mm/link_animetion/<offset>". MM's frames are
    OoT's format (22 joints and the face, a frame), so OoT's player code plays them as its own."""
    import mm_player_anims
    keep, _ = _load(rom, OBJECTS["gameplay_keep"][0])
    vs, ve, ps, pe = rom.entry_index(LINK_ANIMETION)
    frames = rom.data[ps:ps + ve - vs]  # (stored uncompressed)
    done = set()
    for name, off in mm_player_anims.PLAYER_ANIMS.items():
        count, seg = struct.unpack_from(">hxxI", keep, off)
        data_off = seg & 0xFFFFFF
        data_path = f"mm/link_animetion/{data_off:06X}"
        if data_off not in done:
            done.add(data_off)
            n = count * (22 * 3 + 1)
            vals = struct.unpack_from(f">{n}h", frames, data_off)
            os.makedirs(os.path.join(res, "mm", "link_animetion"), exist_ok=True)
            open(os.path.join(res, data_path), "wb").write(
                mm_scene._otr_header(OTR_PLAYER_ANIMATION) + struct.pack(f"<I{n}h", n, *vals))
        path = "__OTR__" + data_path
        os.makedirs(os.path.join(res, "mm", "player_anim"), exist_ok=True)
        open(os.path.join(res, "mm", "player_anim", name), "wb").write(
            mm_scene._otr_header(OTR_ANIMATION) + struct.pack("<IhI", 1, count, len(path)) + path.encode())
    print(f"player animations: {len(mm_player_anims.PLAYER_ANIMS)} ({len(done)} frame blocks)")


LINK_ANIMETION = 7  # MM's file of player animation frames (segment 7)


def write_matanims(res):
    for path, blob in MATANIMS.items():
        os.makedirs(os.path.dirname(os.path.join(res, path)), exist_ok=True)
        open(os.path.join(res, path), "wb").write(
            mm_scene._otr_header(mm_scene.LUS_BLOB) + struct.pack("<I", len(blob)) + blob)


def _load(rom, index):
    vs, ve, ps, pe = rom.entry_index(index)
    data = yaz0.decompress(rom.data[ps:pe]) if rom.data[ps:ps + 4] == b"Yaz0" else rom.data[ps:ps + ve - vs]
    return data, ps


def convert_objects(rom, out):
    """Every object in OBJECTS, in two passes: first all their display lists are walked (an object
    may draw with another's textures, as MM's torches do with gameplay_dangeon_keep's: "deps"),
    then each one's yml is written with all that was found in it."""
    files = {}
    for name, (index, parts) in OBJECTS.items():
        data, ps = _load(rom, index)
        files[name] = (Assets(parts.get("segment", 6), data), ps)  # (MM's keeps sit in their own: 4, 5)
    extras, others = {}, {}
    for name, (index, parts) in OBJECTS.items():
        a, ps = files[name]
        seg = a.seg
        segs = {seg: a}
        for dep in parts.get("deps", ()):
            segs[files[dep][0].seg] = files[dep][0]
        w = Walker(segs)
        extra = []
        skels = [(sym, off, True, "Standard") for sym, off in parts.get("skel", {}).items()]
        skels += [(sym, off, False, "Standard") for sym, off in parts.get("skel_normal", {}).items()]
        skels += [(sym, off, True, "LOD") for sym, off in parts.get("skel_lod", {}).items()]  # (Link's: near, far)
        for sym, off, flex, ltype in skels:
            for lo in _skeleton_limbs(a.data, off):
                for dl in struct.unpack_from(">II" if ltype == "LOD" else ">I", a.data, lo + 8):
                    if dl:
                        w.walk(dl)
                extra += [f"{name}_Limb_{lo:06X}:", "  type: OOT:LIMB", f"  offset: 0x{lo:06X}",
                          f"  symbol: {name}_Limb_{lo:06X}", f"  limb_type: {ltype}", ""]
            extra += [f"{sym}:", "  type: OOT:SKELETON", f"  offset: 0x{off:06X}", f"  symbol: {sym}",
                      f"  limb_type: {ltype}", f"  skel_type: {'Flex' if flex else 'Normal'}", ""]
        for sym, (off, fmt, tw, th, *tlut) in parts.get("tex", {}).items():  # named: an actor sets them
            extra += [f"{sym}:", "  type: TEXTURE", f"  offset: 0x{off:06X}", f"  symbol: {sym}", f"  format: {fmt}",
                      f"  width: {tw}", f"  height: {th}"] + ([f"  tlut: 0x{tlut[0]:X}"] if tlut else []) + [""]
        for sym, (off, count) in parts.get("vtx", {}).items():  # named: an actor copies or sets them
            extra += [f"{sym}:", "  type: OOT:ARRAY", f"  offset: 0x{off:06X}", f"  symbol: {sym}",
                      f"  count: {count}", "  array_type: VTX", ""]
        for sym, off in parts.get("anim", {}).items():
            extra += [f"{sym}:", "  type: OOT:ANIMATION", f"  offset: 0x{off:06X}", f"  symbol: {sym}", ""]
        for sym, off in parts.get("col", {}).items():  # a prop's collision (as the scenes': OoT's format)
            extra += [f"{sym}:", "  type: OOT:COLLISION", f"  offset: 0x{off:06X}", f"  symbol: {sym}", ""]
        for off in parts.get("dl", {}).values():
            w.walk((seg << 24) | off)
        extras[name], others[name] = extra, w.other_segments
    os.makedirs(out, exist_ok=True)
    for name, (index, parts) in OBJECTS.items():
        a, ps = files[name]
        for off, *_ in parts.get("tex", {}).values():
            a.tex.pop(off, None)
        header = f":config:\n  segments:\n    - [ {a.seg}, 0x{ps:X} ]\n"
        for dep in parts.get("deps", ()):
            header += f"    - [ {files[dep][0].seg}, 0x{files[dep][1]:X} ]\n"
        header += f"  directory: mm/objects/{name}\n"
        if parts.get("deps"):
            header += "  external_files:\n" + "".join(f"    - mm_us/objects/{d}.yml\n" for d in parts["deps"])
        names = {off: sym for sym, off in parts.get("dl", {}).items()}
        open(os.path.join(out, f"{name}.yml"), "w").write(
            yml_assets(a, name, header, names) + "\n".join(extras[name]) + "\n")
        for sym, moff in parts.get("matanim", {}).items():  # MM's AnimatedMaterial lists, as blobs
            MATANIMS[f"mm/objects/{name}/{sym}"] = mm_scene.matanim_blob_at(a.data, moff)
        print(f"{name}: {len(a.dls)} display lists, {len(a.vtx_arrays())} vertex arrays, {len(a.tex)} textures"
              + (f", {len(parts.get('anim', {}))} animations" if parts.get("anim") else "")
              + (f"; segments not handled: {sorted(others[name])}" if others[name] else ""))
