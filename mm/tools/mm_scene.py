"""MM scenes as SoH scenes: headers in SoH's XML formats, models through Torch.

The scene and room headers are read from the player's MM ROM and written as SoH XML
(soh/soh/resource/importer/scenecommand/*Factory.cpp, the XML readers), keeping what OoT's
engine already understands and leaving out MM's own pieces until something uses them:
- actors and objects (MM's ids), doors, exits, paths, cutscenes;
- the minimap, actor cutscenes and texture animation.

The meshes and collision come from Torch (mm2torch.py declares them), under mm/scenes/.

Layout (SoH loads scenes from scenes/shared/<file>/<file>, z_play_otr.cpp):
    scenes/shared/mm_<scene>_scene/mm_<scene>_scene       scene header (XML)
    scenes/shared/mm_<scene>_scene/mm_<scene>_room_NN     room header (XML)
    mm/scenes/<SCENE>_scene/...                           display lists, vertices, textures,
                                                          collision (Torch)
"""

import os
import struct
from xml.sax.saxutils import quoteattr

import yaz0
from mm2torch import commands, room_headers
from mm_entrances import Layout, soh_name
import mm_actors

SKIPPED = {}  # MM actors left out of the rooms so far: {id: count} (make_mod.py reports it)


def _el(tag, **attrs):
    return "<%s %s/>" % (tag, " ".join("%s=%s" % (k, quoteattr(str(v))) for k, v in attrs.items()))


def mm_rot(r):
    """MM actor entries keep spawn flags in a rotation's low 7 bits; the angle is in degrees
    above them (the decomp's ActorEntry)."""
    return (((r & 0xFFFF) >> 7) & 0x1FF) * 0x10000 // 360 & 0xFFFF


def _s16(v):
    return v - 0x10000 if v & 0x8000 else v


def collision_offset(sdata):
    for cmd, _, w1 in commands(sdata, 0):
        if cmd == 0x03:
            return w1 & 0xFFFFFF
    raise ValueError("scene has no collision")


def exits(scene, sdata, lay, spawns):
    """The scene's exit list (0x13): MM's entrance numbers as ours. An exit into a place that
    isn't built yet goes "back": to this scene's start position nearest that exit's polygons
    (the spot that place's own exit would bring Link to), shown with a note (z_nv_mm.c)."""
    cmds = {cmd: (a1, w1) for cmd, a1, w1 in commands(sdata, 0)}
    if 0x13 not in cmds:
        return []
    col = collision_offset(sdata)
    nverts = struct.unpack_from(">H", sdata, col + 0x0C)[0]
    vtx = struct.unpack_from(">I", sdata, col + 0x10)[0] & 0xFFFFFF
    npolys = struct.unpack_from(">H", sdata, col + 0x14)[0]
    polys = struct.unpack_from(">I", sdata, col + 0x18)[0] & 0xFFFFFF
    stypes = struct.unpack_from(">I", sdata, col + 0x1C)[0] & 0xFFFFFF
    verts = [struct.unpack_from(">3h", sdata, vtx + 6 * i) for i in range(nverts)]
    where = {}  # exit index (1-based) -> the vertices of its polygons
    for i in range(npolys):
        t, a, b, c = struct.unpack_from(">4H", sdata, polys + 16 * i)
        ex = (struct.unpack_from(">I", sdata, stypes + 8 * t)[0] >> 8) & 0x1F
        if ex:
            where.setdefault(ex, []).extend(verts[k & 0x1FFF] for k in (a, b, c))
    count = max(where) if where else 0
    base = cmds[0x13][1] & 0xFFFFFF
    out = []
    for i in range(count):
        v = struct.unpack_from(">H", sdata, base + 2 * i)[0]
        e = lay.mm_entrance(v)
        if e is None:
            pts = where.get(i + 1)
            spawn = 0
            if pts:
                cx = sum(p[0] for p in pts) / len(pts)
                cz = sum(p[2] for p in pts) / len(pts)
                spawn = min(range(len(spawns)),
                            key=lambda k: (spawns[k][1] - cx) ** 2 + (spawns[k][3] - cz) ** 2)
            e = lay.back[(scene, spawn)]
        out.append(e)
    return out


def scene_xml(scene, sdata, rooms, lay):
    """The scene header, from MM's main header."""
    base = soh_name(scene) + "_scene"
    cmds = {cmd: (a1, w1) for cmd, a1, w1 in commands(sdata, 0)}
    S = ['<Room Version="0">']

    # no OoT music or ambience: MM's own (z_nv_mm_audio.c, from "_sound")
    S.append("    " + _el("SetSoundSettings", Reverb=0, NatureAmbienceId=0x13, SeqId=0x7F))
    S.append("    <SetRoomList>")
    for r in range(rooms):
        S.append("        " + _el("RoomEntry", Path=f"scenes/shared/{base}/{soh_name(scene)}_room_{r:02d}",
                                   VromStart=0, VromEnd=0))
    S.append("    </SetRoomList>")
    S.append("    " + _el("SetCameraSettings", CameraMovement=0, WorldMapArea=0))
    col = collision_offset(sdata)
    S.append("    " + _el("SetCollisionHeader", FileName=f"mm/scenes/{scene}_scene/{scene}_sceneCollisionHeader_{col:06X}"))

    # spawns (0x00) and the entrance list (0x06) that picks among them
    n, w1 = cmds[0x00]
    spawns = [struct.unpack_from(">8h", sdata, (w1 & 0xFFFFFF) + 16 * i) for i in range(n)]
    entrances = []
    if 0x06 in cmds:
        p = cmds[0x06][1] & 0xFFFFFF
        while len(entrances) < 32 and p + 2 <= len(sdata):
            spawn, room = sdata[p], sdata[p + 1]
            if spawn >= n or room >= rooms:
                break
            entrances.append((spawn, room))
            p += 2
    S.append("    <SetEntranceList>")
    for spawn, room in entrances or [(0, 0)]:
        S.append("        " + _el("EntranceEntry", Spawn=spawn, Room=room))
    S.append("    </SetEntranceList>")
    S.append("    " + _el("SetSpecialObjects", ElfMessage=0, GlobalObject=0))
    if 0x0D in cmds:
        xml, n, info = paths_xml(sdata, cmds[0x0D][1] & 0xFFFFFF)
        if n:
            PATHS[base] = xml
            PATH_INFO[base] = info
            S.append("    <SetPathways>")
            S.append("        " + _el("Pathway", FilePath=f"scenes/shared/{base}/{base}_paths"))
            S.append("    </SetPathways>")
    if 0x0E in cmds:
        n, w1 = cmds[0x0E]
        ds, skipped = mm_actors.doors(sdata, w1 & 0xFFFFFF, n)
        for k, v in skipped.items():
            SKIPPED[k] = SKIPPED.get(k, 0) + v
        if ds:
            S.append("    <SetTransitionActorList>")
            for d in ds:
                S.append("        " + _el("TransitionActorEntry", **d))
            S.append("    </SetTransitionActorList>")
    ex = exits(scene, sdata, lay, spawns)
    if ex:
        S.append("    <SetExitList>")
        for e in ex:
            S.append("        " + _el("ExitEntry", Id=e))
        S.append("    </SetExitList>")
    S.append("    <SetStartPositionList>")
    for _id, x, y, z, rx, ry, rz, params in spawns:
        # OoT's player (actor 0). MM's start modes D/E/F are OoT's (idle, a few slow steps in, steps
        # in at the exit's speed); the rest (MM's owl, telescope...) start idle for now. No OoT bg
        # camera: MM's spawn camera (the low byte) is the entrance view, z_nv_mm_csmgr.c
        mode = (params >> 8) & 0xF
        S.append("        " + _el("StartPositionEntry", Id=0, PosX=x, PosY=y, PosZ=z, RotX=0, RotY=mm_rot(ry),
                                   RotZ=0, Params=((mode if mode in (13, 14, 15) else 13) << 8) | 0xFF))
    S.append("    </SetStartPositionList>")

    if 0x11 in cmds:
        w1 = cmds[0x11][1]
        S.append("    " + _el("SetSkyboxSettings", Unknown=0, SkyboxId=(w1 >> 24) & 0xFF, Weather=0,
                               Indoors=(w1 >> 8) & 0xFF))

    # lighting (0x0F): MM's EnvLightSettings, the same 22 bytes as OoT's
    if 0x0F in cmds:
        n, w1 = cmds[0x0F]
        S.append("    <SetLightingSettings>")
        for i in range(n):
            b = sdata[(w1 & 0xFFFFFF) + 22 * i:(w1 & 0xFFFFFF) + 22 * (i + 1)]
            sb = [_s16(x | 0xFF00) if x & 0x80 else x for x in b]  # signed bytes for directions
            near, far = struct.unpack_from(">hh", b, 18)
            S.append("        " + _el(
                "LightingSetting", AmbientColorR=b[0], AmbientColorG=b[1], AmbientColorB=b[2],
                Light1DirX=sb[3], Light1DirY=sb[4], Light1DirZ=sb[5],
                Light1ColorR=b[6], Light1ColorG=b[7], Light1ColorB=b[8],
                Light2DirX=sb[9], Light2DirY=sb[10], Light2DirZ=sb[11],
                Light2ColorR=b[12], Light2ColorG=b[13], Light2ColorB=b[14],
                FogColorR=b[15], FogColorG=b[16], FogColorB=b[17], FogNear=near & 0xFFFF, FogFar=far))
        S.append("    </SetLightingSettings>")
    S.append("    <EndMarker/>")
    S.append("</Room>")
    return "\n".join(S) + "\n"


PATHS = {}  # scene file -> its paths resource (XML), written beside the scene by write_scene
PATH_INFO = {}  # scene file -> [(additional path index, custom value)] per path (MM's, OoT's Path has neither)


def paths_xml(sdata, off):
    """MM's path list (0x0D): entries of count, an extra index, a custom value and the points'
    address, until one that isn't a path. As SoH's XML Path resource (PathFactory.cpp)."""
    out = ['<Path Version="0">']
    info = []
    p = off
    while p + 8 <= len(sdata):
        count, extra, custom, ptr = struct.unpack_from(">BBhI", sdata, p)
        if count == 0 or (ptr >> 24) != 2 or (ptr & 0xFFFFFF) + 6 * count > len(sdata):
            break
        info.append((extra, custom))
        out.append("    <PathData>")
        for k in range(count):
            x, y, z = struct.unpack_from(">3h", sdata, (ptr & 0xFFFFFF) + 6 * k)
            out.append("        " + _el("PathPoint", X=x, Y=y, Z=z))
        out.append("    </PathData>")
        p += 8
    out.append("</Path>")
    return "\n".join(out) + "\n", (p - off) // 8, info


HALFDAYS = {}  # room file -> its entries' half-day masks (write_scene writes them beside the room)

LUS_BLOB = 0x4F424C42  # "OBLB", libultraship ResourceType.h


def _otr_header(res_type):
    """libultraship's 64-byte binary resource header (as re1/tools/soh_scene.py writes it)."""
    return struct.pack("<BB2xIIQ", 0, 1, res_type, 0, 0).ljust(64, b"\0")


def room_xml(scene, r, rdata):
    """A room header: its behaviour, time, skybox, mesh, and the actors OoT has a version of
    (mm_actors.py; MM's own actors are left out until ported)."""
    name = f"{scene}_room_{r:02d}"
    cmds = {cmd: (a1, w1) for cmd, a1, w1 in commands(rdata, 0)}
    R = ['<Room Version="0">']
    R.append("    " + _el("SetRoomBehavior", GameplayFlags1=0, GameplayFlags2=0))
    if 0x16 in cmds:
        R.append("    " + _el("SetEchoSettings", Echo=cmds[0x16][1] & 0xFF))
    if 0x10 in cmds:
        w1 = cmds[0x10][1]
        # no increment: Termina's clock is ours (z_nv_mm_clock.c), and OoT's must stand still here
        R.append("    " + _el("SetTimeSettings", Hour=0xFF, Minute=0xFF, TimeIncrement=0))
    if 0x12 in cmds:
        w1 = cmds[0x12][1]
        R.append("    " + _el("SetSkyboxModifier", SkyboxDisabled=(w1 >> 24) & 0xFF,
                               SunMoonDisabled=(w1 >> 16) & 0xFF))

    if 0x01 in cmds:
        n, w1 = cmds[0x01]
        acts, objs, skipped = mm_actors.actors(rdata, w1 & 0xFFFFFF, n)
        for k, v in skipped.items():
            SKIPPED[k] = SKIPPED.get(k, 0) + v
        if objs:
            R.append("    <SetObjectList>")
            for o in objs:
                R.append("        " + _el("ObjectEntry", Id=o))
            R.append("    </SetObjectList>")
        HALFDAYS[f"{soh_name(scene)}_room_{r:02d}"] = [hd for *_x, hd in acts]
        CSIDS[f"{soh_name(scene)}_room_{r:02d}"] = list(mm_actors.LAST_CSIDS)
        if acts:
            R.append("    <SetActorList>")
            for aid, p, x, y, z, rx, ry, rz, _hd in acts:
                R.append("        " + _el("ActorEntry", Id=aid, PosX=x, PosY=y, PosZ=z, RotX=rx, RotY=ry, RotZ=rz,
                                           Params=p))
            R.append("    </SetActorList>")

    off = cmds[0x0A][1] & 0xFFFFFF
    kind, count = rdata[off], rdata[off + 1]
    start = struct.unpack_from(">I", rdata, off + 4)[0] & 0xFFFFFF

    def path(dl):
        return f"mm/scenes/{scene}_scene/{name}DL_{dl & 0xFFFFFF:06X}" if dl else ""

    if kind == 0:
        R.append(f'    <SetMesh Data="0" MeshHeaderType="0" PolyNum="{count}">')
        for i in range(count):
            opa, xlu = struct.unpack_from(">II", rdata, start + 8 * i)
            R.append("        " + _el("Polygon", PolyType=0, MeshOpa=path(opa), MeshXlu=path(xlu)))
    elif kind == 2:
        R.append(f'    <SetMesh Data="0" MeshHeaderType="2" PolyNum="{count}">')
        for i in range(count):
            x, y, z, radius, opa, xlu = struct.unpack_from(">4hII", rdata, start + 16 * i)
            R.append("        " + _el("Polygon", PolyType=2, PosX=x, PosY=y, PosZ=z, Unknown=radius,
                                       MeshOpa=path(opa), MeshXlu=path(xlu)))
    else:
        raise ValueError(f"{name}: room mesh type {kind} not handled yet")
    R.append("    </SetMesh>")
    R.append("    <EndMarker/>")
    R.append("</Room>")
    return "\n".join(R) + "\n"


def matanim_blob(sdata):
    """MM's animated materials (scene command 0x1A) as "MMAT": a count, then per entry its segment
    (s8: 1-6 for 8-0xD, negative on the last), type (u8) and data (z_nv_mm_scene.c):
      0 tex scroll: xStep, yStep, width, height (4 bytes); 1 two-layer scroll: two of those;
      2-4 colors: keyFrameLength, keyFrameCount (u16), hasEnv (u8), then the prim colors (r, g, b,
      a, lodFrac), the env colors (r, g, b, a) and the key frames (u16): as many as MM reads
      (keyFrameLength for type 2, keyFrameCount for 3 and 4);
      5 texture cycle: not carried yet (none of our scenes has one), its segment left empty.
    None if the scene has none."""
    cmd = {c: (b, w) for c, b, w in commands(sdata, 0)}
    if 0x1A not in cmd:
        return None
    return matanim_blob_at(sdata, cmd[0x1A][1] & 0xFFFFFF)


def matanim_blob_at(sdata, p):
    """The same, from an AnimatedMaterial list at offset p of a file (a scene's, or an object's:
    MM's actors draw theirs with AnimatedMat_Draw)."""
    entries = []
    while True:
        seg, typ, par = struct.unpack_from(">bxhI", sdata, p)
        p += 8
        if seg == 0:
            break
        q = par & 0xFFFFFF
        body = b""
        if typ == 0:
            body = sdata[q:q + 4]
        elif typ == 1:
            body = sdata[q:q + 8]
        elif typ in (2, 3, 4):
            klen, kcount, prim, env, keys = struct.unpack_from(">HHIII", sdata, q)
            n = klen if typ == 2 else kcount
            body = struct.pack("<HHB", klen, kcount, 1 if env else 0)
            body += sdata[(prim & 0xFFFFFF):(prim & 0xFFFFFF) + 5 * n]
            if env:
                body += sdata[(env & 0xFFFFFF):(env & 0xFFFFFF) + 4 * n]
            if typ != 2:
                body += b"".join(struct.pack("<H", struct.unpack_from(">H", sdata, (keys & 0xFFFFFF) + 2 * k)[0])
                                 for k in range(kcount))
        entries.append(struct.pack("<bBH", seg, typ, len(body)) + body)
        if seg < 0:
            break
    if not entries:
        return None
    return b"MMAT" + struct.pack("<i", len(entries)) + b"".join(entries)


CSIDS = {}  # room: each actor entry's MM csId (0x7F none)


def csmgr_blob(sdata, hdr=0):
    """MM's actor cutscenes (scene command 0x1B) and their cameras (0x02), as "MCSM": the cutscene
    count and entries (MM's ActorCutscene, 16 bytes, little-endian), the camera count and entries
    (setting, Vec3s count, first Vec3s), then the Vec3s data (z_nv_mm_csmgr.c)."""
    cmds = {cmd: (a1, w1) for cmd, a1, w1 in commands(sdata, hdr)}
    if (0x1B not in cmds) and (0x02 not in cmds):
        return None
    n, w = cmds.get(0x1B, (0, 0))
    q = w & 0xFFFFFF
    out = b"MCSM" + struct.pack("<i", n)
    for i in range(n):
        out += struct.pack("<hhhhhBBhBB", *struct.unpack_from(">hhhhhBBhBB", sdata, q + 16 * i))
    cams, data = [], b""
    if 0x02 in cmds:
        nc, wc = cmds[0x02]
        qc = wc & 0xFFFFFF
        for i in range(nc):
            setting, count, ptr = struct.unpack_from(">hhI", sdata, qc + 8 * i)
            cams.append(struct.pack("<hhi", setting, count, len(data) // 6))
            for k in range(count):
                data += struct.pack("<3h", *struct.unpack_from(">3h", sdata, (ptr & 0xFFFFFF) + 6 * k))
    out += struct.pack("<i", len(cams)) + b"".join(cams)
    out += struct.pack("<i", len(data) // 6) + data
    # each spawn's camera (MM's player params & 0xFF: Play_Init gives the main camera that cutscene
    # camera, the entrance views START0/START2; 0xFF none)
    spawns = b""
    if 0x00 in cmds:
        ns, ws = cmds[0x00]
        spawns = bytes(struct.unpack_from(">8h", sdata, (ws & 0xFFFFFF) + 16 * i)[7] & 0xFF for i in range(ns))
    out += struct.pack("<i", len(spawns)) + spawns
    return out


def _cs_script(sdata, q):
    """One MM cutscene script (z_demo.c's Cutscene_ProcessScript layout) at q, every field turned
    little-endian so z_nv_mm_cutscene.c reads MM's own command structs."""
    out = bytearray()

    def take(fmt):
        nonlocal q
        vals = struct.unpack_from(">" + fmt, sdata, q)
        q += struct.calcsize(">" + fmt)
        out.extend(struct.pack("<" + fmt, *vals))
        return vals

    total, _frames = take("ii")
    for _ in range(total):
        (cmd,) = take("I")
        if cmd == 0xFFFFFFFF:  # CS_CAM_STOP
            break
        if cmd == 90:  # CS_CMD_CAMERA_SPLINE: its size in bytes, then splines until numEntries -1
            (size,) = take("i")
            end = q + size
            while q < end:
                n, _u2 = take("2h")
                if n == -1:  # (the end: just these 4 bytes)
                    break
                take("2h")
                for _k in range(2 * n):
                    take("BBh3hh")  # CsCmdCamPoint: at points, then eye points
                for _k in range(n):
                    take("4h")  # CsCmdCamMisc
            if q < end:  # (anything left in the command's bytes: kept as it is)
                out.extend(sdata[q:end])
                q = end
            continue
        (count,) = take("i")
        for _k in range(count):
            if (100 <= cmd <= 149) or cmd in (200, 201) or (450 <= cmd <= 599):
                take("6H6i3f")  # CsCmdActorCue
            elif cmd == 10:
                take("6H")  # CsCmdText
            elif cmd in (0x9B, 0x9C, 0x9D, 400):  # 12-byte commands: three u16, then bytes
                take("3H6s")
            else:
                take("3H2s")  # the 8-byte ones
    end_marker = struct.unpack_from(">I", sdata, q)[0]
    if end_marker == 0xFFFFFFFF:  # CS_END
        take("II")
    return bytes(out)


def scripts_blob(sdata, hdr=0):
    """MM's cutscene scripts (scene command 0x17) as "MCSC": the count, per script its offset and
    length in the data, nextEntrance (s16), spawn and spawnFlags (u8); then the scripts."""
    cmds = {cmd: (a1, w1) for cmd, a1, w1 in commands(sdata, hdr)}
    if 0x17 not in cmds:
        return None
    n, w = cmds[0x17]
    heads, data = [], b""
    for i in range(n):
        ptr, nextEnt, spawn, flags = struct.unpack_from(">IhBB", sdata, (w & 0xFFFFFF) + 8 * i)
        body = _cs_script(sdata, ptr & 0xFFFFFF)
        heads.append(struct.pack("<iihBB", len(data), len(body), nextEnt, spawn, flags))
        data += body
        while len(data) % 4:
            data += b"\0"
    return b"MCSC" + struct.pack("<i", n) + b"".join(heads) + data


def alt_headers(data, seg):
    """A scene's or room's alternate headers (command 0x18): [offset or None (the same as the main
    one)] for layers 1, 2, ... (MM's gSaveContext.sceneLayer)."""
    cmds = {cmd: w1 for cmd, _a1, w1 in commands(data, 0)}
    if 0x18 not in cmds:
        return []
    out, p = [], cmds[0x18] & 0xFFFFFF
    while p + 4 <= len(data):
        ptr = struct.unpack_from(">I", data, p)[0]
        if ptr != 0 and (ptr >> 24 != seg or (ptr & 0xFFFFFF) >= len(data)):
            break
        out.append((ptr & 0xFFFFFF) if ptr else None)
        p += 4
    return out


def storm_rooms(rooms, load):
    """The rooms whose behaviour (command 0x08) lets the storm in (MM's envCtx.stormState: bit 12 of
    its second word): the day's rain falls there (z_nv_mm_weather.c). A bit per room."""
    mask = 0
    for r in range(min(rooms, 32)):
        for cmd, _a1, w1 in commands(load(f"{r:02d}"), 0):
            if cmd == 0x08 and (w1 >> 12) & 1:
                mask |= 1 << r
    return mask


def skybox_stars(rooms, load):
    """The scene's stars (MM's En_Test4, the three-day events actor: its params >> 10, times 100, set
    gSkyboxNumStars), from the first room that has one; 0 for none."""
    for r in range(rooms):
        d = load(f"{r:02d}")
        for cmd, a1, w1 in commands(d, 0):
            if cmd == 0x01:
                off = w1 & 0xFFFFFF
                for k in range(a1):
                    aid = struct.unpack_from(">H", d, off + 16 * k)[0]
                    params = struct.unpack_from(">H", d, off + 16 * k + 14)[0]
                    if (aid & 0xFFF) == 0x15A:
                        return (params >> 10) * 100
    return 0


def sound_blob(sdata, hdr=0, storm=0, stars=0):
    """MM's sound settings (command 0x15): "MSND", spec, ambience (0x13: the music at all hours),
    MM's sequence (z_nv_mm_audio.c's music), the sky's config (command 0x11's third byte: MM's
    envCtx.skyboxConfig, z_nv_mm_sky.c); then the storm rooms (u32, storm_rooms) and the stars (u16,
    skybox_stars), 2 pad bytes."""
    cmds = {cmd: (a1, w1) for cmd, a1, w1 in commands(sdata, hdr)}
    if 0x15 not in cmds:
        return None
    a1, w1 = cmds[0x15]
    sky = (cmds[0x11][1] >> 16) & 0xFF if 0x11 in cmds else 0
    return b"MSND" + bytes([a1 & 0xFF, (w1 >> 8) & 0xFF, w1 & 0xFF, sky]) + struct.pack("<IHH", storm, stars, 0)


def _blob_file(path, blob):
    open(path, "wb").write(_otr_header(LUS_BLOB) + struct.pack("<I", len(blob)) + blob)


def write_layers(d, scene, sdata, rooms, load):
    """MM's alternate scene layers (z_nv_mm_layer.c): per layer the scene's cutscenes, scripts and
    spawns ("<scene>_scene_layerN_csmgr" / "_csscripts" / "_spawns"), and per room that has its own
    header its actors and objects ("<room>_layerN_actors", "MLYR": objects (u16), then OoT ActorEntry
    records), with their half-days and csIds beside them as the main header's."""
    base = soh_name(scene) + "_scene"
    for L, hdr in enumerate(alt_headers(sdata, 2), 1):
        if hdr is None:
            continue
        pre = os.path.join(d, f"{base}_layer{L}")
        cs = csmgr_blob(sdata, hdr)
        if cs:
            _blob_file(pre + "_csmgr", cs)
        snd = sound_blob(sdata, hdr, storm_rooms(rooms, lambda r: load(f"{scene}_room_{r}")),
                         skybox_stars(rooms, lambda r: load(f"{scene}_room_{r}")))
        if snd:
            _blob_file(pre + "_sound", snd)
        scr = scripts_blob(sdata, hdr)
        if scr:
            _blob_file(pre + "_csscripts", scr)
        cmds = {cmd: (a1, w1) for cmd, a1, w1 in commands(sdata, hdr)}
        ns, ws = cmds.get(0x00, (0, 0))  # (written even with none: the layer's marker)
        if True:
            sp = [struct.unpack_from(">8h", sdata, (ws & 0xFFFFFF) + 16 * i) for i in range(ns)]
            _blob_file(pre + "_spawns", b"MSPN" + struct.pack("<i", ns) + b"".join(
                struct.pack("<3hH", e[1], e[2], e[3], mm_rot(e[5]) & 0xFFFF) for e in sp))
    for r in range(rooms):
        rdata = load(f"{scene}_room_{r:02d}")
        room = f"{soh_name(scene)}_room_{r:02d}"
        for L, hdr in enumerate(alt_headers(rdata, 3), 1):
            if hdr is None:
                continue
            rc = {cmd: (a1, w1) for cmd, a1, w1 in commands(rdata, hdr)}
            acts, objs = [], []
            ids = []
            if 0x01 in rc:
                n, w1 = rc[0x01]
                acts, objs, skipped = mm_actors.actors(rdata, w1 & 0xFFFFFF, n)
                ids = list(mm_actors.LAST_CSIDS)
            blob = b"MLYR" + struct.pack("<i", len(objs)) + struct.pack(f"<{len(objs)}H", *objs)
            blob += struct.pack("<i", len(acts)) + b"".join(
                struct.pack("<H3h3HH", aid & 0xFFFF, x, y, z, rx & 0xFFFF, ry & 0xFFFF, rz & 0xFFFF, p & 0xFFFF) for aid, p, x, y, z, rx, ry, rz, _hd in acts)
            _blob_file(os.path.join(d, f"{room}_layer{L}_actors"), blob)
            masks = [hd for *_x, hd in acts]
            if any(m not in (0, mm_actors.HALFDAYBIT_ALL) for m in masks):
                _blob_file(os.path.join(d, f"{room}_layer{L}_halfdays"),
                           b"MHDY" + struct.pack("<i", len(masks)) + struct.pack(f"<{len(masks)}H", *masks))
            if any(c != 0x7F for c in ids):
                _blob_file(os.path.join(d, f"{room}_layer{L}_csids"), b"MCSI" + struct.pack("<i", len(ids)) + bytes(ids))


def write_scene(rom, scene, rooms, out):
    """The scene's XML headers into <out>/scenes/shared/..."""
    def load(name):
        _, _, ps, pe = rom.entry(name)
        return yaz0.decompress(rom.data[ps:pe])

    d = os.path.join(out, "scenes", "shared", soh_name(scene) + "_scene")
    os.makedirs(d, exist_ok=True)
    sdata = load(scene)
    open(os.path.join(d, soh_name(scene) + "_scene"), "w").write(scene_xml(scene, sdata, rooms, Layout(rom)))
    base = soh_name(scene) + "_scene"
    if base in PATHS:
        open(os.path.join(d, base + "_paths"), "w").write(PATHS[base])
        # "MPTH", a count, then per path MM's additional path index (u8), a pad byte and its custom
        # value (s16): what MM's people chain their routes by (z_nv_mm_subs.c)
        info = PATH_INFO[base]
        blob = b"MPTH" + struct.pack("<i", len(info)) + b"".join(struct.pack("<BBh", e, 0, c) for e, c in info)
        open(os.path.join(d, base + "_pathinfo"), "wb").write(_otr_header(LUS_BLOB) + struct.pack("<I", len(blob)) + blob)
    cs = csmgr_blob(sdata)
    if cs:
        open(os.path.join(d, base + "_csmgr"), "wb").write(_otr_header(LUS_BLOB) + struct.pack("<I", len(cs)) + cs)
    scr = scripts_blob(sdata)
    if scr:
        open(os.path.join(d, base + "_csscripts"), "wb").write(_otr_header(LUS_BLOB) + struct.pack("<I", len(scr)) + scr)
    snd = sound_blob(sdata, 0, storm_rooms(rooms, lambda r: load(f"{scene}_room_{r}")),
                     skybox_stars(rooms, lambda r: load(f"{scene}_room_{r}")))
    if snd:
        _blob_file(os.path.join(d, base + "_sound"), snd)
    write_layers(d, scene, sdata, rooms, load)
    mat = matanim_blob(sdata)
    if mat:
        open(os.path.join(d, base + "_matanim"), "wb").write(_otr_header(LUS_BLOB) + struct.pack("<I", len(mat)) + mat)
    for r in range(rooms):
        rdata = load(f"{scene}_room_{r:02d}")
        room = f"{soh_name(scene)}_room_{r:02d}"
        open(os.path.join(d, room), "w").write(room_xml(scene, r, rdata))
        ids = CSIDS.get(room, [])
        if any(c != 0x7F for c in ids):
            # "MCSI", a count, one u8 per actor entry: its MM csId (z_nv_mm_csmgr.c)
            blob = b"MCSI" + struct.pack("<i", len(ids)) + bytes(ids)
            open(os.path.join(d, room + "_csids"), "wb").write(
                _otr_header(LUS_BLOB) + struct.pack("<I", len(blob)) + blob)
        masks = HALFDAYS.get(room, [])
        if any(m not in (0, mm_actors.HALFDAYBIT_ALL) for m in masks):
            # "MHDY", a count, one u16 per actor entry (z_nv_mm_halfday.c)
            blob = b"MHDY" + struct.pack("<i", len(masks)) + struct.pack(f"<{len(masks)}H", *masks)
            open(os.path.join(d, room + "_halfdays"), "wb").write(
                _otr_header(LUS_BLOB) + struct.pack("<I", len(blob)) + blob)
