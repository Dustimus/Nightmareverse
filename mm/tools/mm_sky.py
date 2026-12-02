"""MM's sky (z_nv_mm_sky.c): its two sets of five faces, d2_fine_static (the clear sky) and
d2_cloud_static (the cloudy one), CI8 on the one palette d2_fine_pal_static (256 RGBA16 colors),
written straight into the mod as libultraship textures (as mm_pause.py's) under mm/textures/sky/.

Faces 1-4 are the sides (128x64), face 5 the top (128x128), as MM's skyboxes.xml lays them out."""
import os
import struct

import yaz0

# their indices in MM's file table (the decomp's assets/extractor/filelists/mm.txt, from 0)
FILES = {"d2_fine_static": 1132, "d2_cloud_static": 1133, "d2_fine_pal_static": 1134}
OTEX = 0x4F544558  # libultraship ResourceType::Texture
CI8 = 4            # libultraship TextureType::Palette8bpp
RGBA16 = 2


def _file(rom, index):
    vs, ve, ps, pe = rom.entry_index(index)
    raw = rom.data[ps:pe] if pe else rom.data[ps:ps + ve - vs]
    return yaz0.decompress(raw) if raw[:4] == b"Yaz0" else raw


def _write(d, name, kind, w, h, data):
    from mm_scene import _otr_header
    body = struct.pack("<IIII", kind, w, h, len(data)) + data
    open(os.path.join(d, name), "wb").write(_otr_header(OTEX) + body)


def write_textures(rom, res):
    d = os.path.join(res, "mm", "textures", "sky")
    os.makedirs(d, exist_ok=True)
    for kind, fname in (("Clear", "d2_fine_static"), ("Cloudy", "d2_cloud_static")):
        data = _file(rom, FILES[fname])
        assert len(data) == 0xC000, (fname, hex(len(data)))
        for i in range(5):
            h = 128 if i == 4 else 64
            _write(d, f"gNvMmSky{kind}{i + 1}Tex", CI8, 128, h, data[0x2000 * i:0x2000 * i + 128 * h])
    pal = _file(rom, FILES["d2_fine_pal_static"])
    assert len(pal) == 0x200, hex(len(pal))
    _write(d, "gNvMmSkyTLUT", RGBA16, 16, 16, pal)
    print("MM sky textures: 11")
