"""MM's audio (sequences, soundfonts, samples) from the player's own ROM, for Termina.

Torch's OoT audio extractor (OOT:AUDIO) reads MM's too: MM's audio tables sit in its code file at
the offsets below (from 2S2H's audio XML), its Audiobank, Audioseq and Audiotable files where MM's
dmadata puts them (US 1.0). Torch writes them under "audio/audio/" with the fonts naming their
samples "audio/samples/...", which are OoT's paths; postprocess() moves them to "mm/audio/" and
points the fonts at MM's own samples, so SoH's lists of OoT's audio ("audio/fonts*",
"audio/sequences*") never see them; z_nv_mm_audio.c registers them at start-up.
"""

import os
import re
import shutil
import struct

# MM US 1.0: code (Yaz0) and the three audio files, in the ROM
CODE_ROM = 0xA684D0
AUDIOBANK_ROM = 0x20700
AUDIOSEQ_ROM = 0x46AF0
AUDIOTABLE_ROM = 0x97F70
# the audio tables, in code
SOUND_FONT_TABLE = 0x13B6C0
SEQUENCE_TABLE = 0x13BB70
SAMPLE_BANK_TABLE = 0x13C380
SEQUENCE_FONT_TABLE = 0x13B960

# MM's sequences by id (names as 2S2H's; the number after the last _ is MM's id)
SEQ_NAMES = [
    'Sequence_0', 'Sequence_1', 'TerminaField_02', 'ChaseTheme_03', 'MajorasMask_04', 'SongOfHealing_05',
    'StoneTowerTemple_06', 'InvertedStoneTowerTemple_07', 'EventFaulure1_08', 'EventFaulure2_09',
    'SongOfHealing(HMS)_0A', 'SongOfHealing(Organ)_0B', 'SouthernSwamp_0C', 'Aliens_0D', 'MiniGame_0E',
    'SharpsCurse_0F', 'GreatBay_10', 'IkanaValley_11', 'DekuPalace_12', 'MountainVillage_13', 'PiratesFortress_14',
    'ClockTownDay1_15', 'ClockTownDay2_16', 'ClockTownDay3_17', 'FileSelect_18', 'ClearEvent_19',
    'Enemy_1A', 'Boss_1B', 'WoodfallTemple_1C', 'ClockTownMainSequence_1D', 'Opening_1E', 'Interior_1F',
    'GameOver_20', 'ClearBoss_21', 'GetItem_22', 'ClockTownDay2Ptr_23', 'GetHeart_24', 'TimedMinigame_25',
    'GoronRace_26', 'MusicBoxHouse_27', 'FairyFountain_28', 'ZeldasLullaby_29', 'RosaSisters_2A',
    'OpenChest_2B', 'MarineResearchLab_2C', 'GiantsTheme_2D', 'SongOfStorms(GuruGuru)_2E', 'RomaniRanch_2F',
    'GoronVillage_30', 'MayorsOffice_31', 'EponasSong(Ocarina)_32', 'SunsSong(Ocarina)_33', 'SongOfTime(Ocarina)_34',
    'SongOfStorms(Ocarina)_35', 'ZoraHall_36', 'GetMask_37', 'Miniboss_38', 'GetSmallItem_39', 'AstralObservatory_3A',
    'Cavern_3B', 'MilkBar_3C', 'ZeldaAppear_3D', 'SariasSOng_3E', 'GoronRaceGoal_3F', 'HorseRace_40',
    'HorseRaceGoal_41', 'Ingo_42', 'KotakePotionShop_43', 'Shop_44', 'Owl_45', 'ShootingGallery_46',
    'SongOfSoaring(Ocarina)_47', 'SongOfHealing(Ocarina)_48', 'InvertedSongOfTime(Ocarina)_49', 'SongOfDoubleTime(Ocarina)_4A',
    'SonataOfAwakening(Ocarina)_4B', 'GoronLullaby(Ocarina)_4C', 'NewWaveBossaNova_4D', 'ElegyOfEmptiness_4E',
    'OathToOrder_4F', 'SwordTrainingHall_50', 'LullabyIntro(Ocarina)_51', 'BremenMarch_52', 'GetSong_53',
    'BalladOfTheWindFish_54', 'SongOfSoaring_55', 'MilkBarDuplicate_56', 'FinalHours_57', 'MikauRiff_58',
    'MikauFinale_59', 'FrogSong_5A', 'SonataOfAwakening(Ocarina)_5B', 'GoronLullaby(Ocarina)_5C',
    'NewWaveBossaNova(Ocarina)_5D', 'ElegyOfEmptiness(Ocarina)_5E', 'OathToOrder(Ocarina)_5F', 'MajorasLair_60',
    'LullabyIntroPtr(Ocarina)_61', 'JamSessionBass_62', 'PianoSession_63', 'IndigoGoSession_64',
    'SnowheadTemple_65', 'GreatBayTemple_66', 'NewWaveSaxophone_67', 'NewWaveVocal_68', 'MajorasWrath_69',
    'MajorasIncarnation_6A', 'MajorasMask_6B', 'BassPlay_6C', 'DrumsPlay_6D', 'PianoPlay_6E', 'IkanaCastle_6F',
    'GatheringGiants_70', 'KamaroDance_71', 'CremiaCarriage_72', 'KeatonQuiz_73', 'EndCredits(FirstHalf)_74',
    'OpeningLoop_75', 'TitleTheme_76', 'DungeonAppear_77', 'WoodfallClear_78', 'SnowheadClear_79',
    'Sequence_122', 'IntoTheMoon_7B', 'GoodbyeGiants_7C', 'TatleAndTale_7D', 'MoonsDestruction_7E',
    'Credits(SecondHalf)_7F',
]


def write_yml(yml_root):
    """Torch's config for MM's audio: <yml_root>/mm_us/audio/audio.yml."""
    d = os.path.join(yml_root, "mm_us", "audio")
    os.makedirs(d, exist_ok=True)
    y = [":config:", "  segments:",
         f"    - [ 128, 0x{CODE_ROM:08X} ]", f"    - [ 1, 0x{AUDIOBANK_ROM:08X} ]",
         f"    - [ 2, 0x{AUDIOSEQ_ROM:08X} ]", f"    - [ 3, 0x{AUDIOTABLE_ROM:08X} ]", "",
         "audio:", "  type: OOT:AUDIO", "  offset: 0x00", "  symbol: audio",
         f"  sound_font_table_offset: 0x{SOUND_FONT_TABLE:X}", f"  sequence_table_offset: 0x{SEQUENCE_TABLE:X}",
         f"  sample_bank_table_offset: 0x{SAMPLE_BANK_TABLE:X}",
         f"  sequence_font_table_offset: 0x{SEQUENCE_FONT_TABLE:X}", "  sequences:"]
    y += [f"    - {n}" for n in SEQ_NAMES]
    open(os.path.join(d, "audio.yml"), "w").write("\n".join(y) + "\n")


_SAMPLE_REF = re.compile(rb"(....)(audio/samples/)", re.S)


def _repoint(data):
    """A font's sample references (u32 length, then the path): to MM's own samples."""
    out, pos = bytearray(), 0
    for m in _SAMPLE_REF.finditer(data):
        n = struct.unpack("<I", m.group(1))[0]
        start = m.start(2)
        path = data[start:start + n]
        if not path.startswith(b"audio/samples/") or len(path) != n:
            continue
        new = b"mm/" + path
        out += data[pos:m.start()] + struct.pack("<I", len(new)) + new
        pos = start + n
    out += data[pos:]
    return bytes(out)


# MM's sample banks in Audiotable: 0 at 0, 1 an alias of 0, 2 after 0 (MM's sample bank table)
SAMPLE_BANK_BASE = {0: 0x0, 1: 0x0, 2: 0x538CC0}
_SAMPLE_NAME = re.compile(r"sample_(\d+)_([0-9A-Fa-f]+)_META$")


def _restore_sample(data, name, rom):
    """Torch reads at most 0x500000 bytes of the sample banks (enough for OoT's); MM's bank 0 is
    0x538CC0, so a sample beyond keeps its header, loop and book but not its data: put it back from
    the ROM. (The resource: 0x40 header; codec, medium, unk, relocated, u32 size, the data; the
    loop: start, end, count, u32 n, n s16; the book: order, npredictors, u32 n, n s16.)"""
    m = _SAMPLE_NAME.search(name)
    if not m or rom is None:
        return data
    size = struct.unpack_from("<I", data, 0x44)[0]
    p = 0x48 + size
    if p + 16 <= len(data):
        n = struct.unpack_from("<I", data, p + 12)[0]
        q = p + 16 + 2 * n
        if q + 12 <= len(data):
            nb = struct.unpack_from("<I", data, q + 8)[0]
            if q + 12 + 2 * nb == len(data):
                return data  # (whole)
    bank, off = int(m.group(1)), int(m.group(2), 16)
    start = AUDIOTABLE_ROM + SAMPLE_BANK_BASE.get(bank, 0) + off
    return data[:0x48] + rom[start:start + size] + data[0x48:]


def postprocess(res, rom=None):
    """Torch's "audio/audio/..." to "mm/audio/...", the fonts pointing at MM's samples, the samples
    Torch cut short made whole (`rom`: the ROM's bytes)."""
    src = os.path.join(res, "audio", "audio")
    if not os.path.isdir(src):
        return 0
    dst = os.path.join(res, "mm", "audio")
    os.makedirs(dst, exist_ok=True)
    count = 0
    for kind in ("sequences", "fonts", "samples"):
        s = os.path.join(src, kind)
        if not os.path.isdir(s):
            continue
        os.makedirs(os.path.join(dst, kind), exist_ok=True)
        for f in os.listdir(s):
            data = open(os.path.join(s, f), "rb").read()
            if kind == "fonts":
                data = _repoint(data)
            elif kind == "samples":
                data = _restore_sample(data, f, rom)
                # (medium: SoH keeps every sample in memory, as OoT's are all marked; MM marks some
                # "cartridge" (2), which the engine would fetch from a ROM address)
                data = data[:0x41] + b"\x00" + data[0x42:]
            open(os.path.join(dst, kind, f), "wb").write(data)
            count += 1
    shutil.rmtree(os.path.join(res, "audio"))
    return count
