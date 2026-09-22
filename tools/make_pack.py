#!/usr/bin/env python3
"""Deus Ex (GOTY 1.112fm, Deus Exe 5.3) for Wine-NX: the game folder for the card.

    make_pack.py [--no-mod] [--reset-config] [--hud] [DEST]   (default: deusex/sd, a local copy of the card)
    make_pack.py --overlay [--hud] DEST                        only the pack's own files, for a release

Writes DEST/switch/wine/drive_c/deusex/ = deusex/game/ with the changes Wine-NX
needs, the game's own files left as they are in deusex/game. --overlay writes only
the files the pack brings (the mod, SDL3.dll, the Visual C++ 2015-2022 runtime, DXVK,
deusex-setup.exe and the .txt files next to the exe): no game files, and the changes
to them (Fire.dll, DeusEx.rut_u, DeusEx.ini, User.ini) are made on the console by
deusex-setup.exe from the player's own game (tools/src/deusex_setup, the same results).
  System/msvcr110.dll, msvcp110.dll   Deus Exe is built with Visual C++ 2012, which
                                      Wine-NX does not ship (deusex/components/vc2012,
                                      from Microsoft's redistributable)
  System/DeusEx.exe, SDL3.dll,        DXController 1.6.1 (github.com/dsgls/DXController,
         DeusEx.u, DXController.u     GPLv3): native pad support through SDL3, on
                                      Kentie's Deus Exe; --no-mod keeps the plain game
  System/SDL3.dll                     the mod's SDL 3.4.14 with SDL_JOYSTICK_DIRECTINPUT off
                                      by default: Wine-NX has no DirectInput8 COM class, and
                                      that failure took the XInput pad down with it; and
                                      hidapi, which cannot start without cfgmgr32.dll, no
                                      longer retried every frame (patch_sdl)
  System/DeusEx.rut_u                 the mod's DeusEx.u with the Russian translation's strings:
                                      with Language=rut the engine loads DeusEx.rut_u in place
                                      of DeusEx.u, and the translation's own one is the stock
                                      package, which the mod's DXController.u cannot link to
  System/d3d9.dll                     Wine-NX's DXVK (drive_c/dxvk/d3d9.dll of the runtime in
                                      components/wine-nx): D3D9Drv loads d3d9 with
                                      LoadLibraryA, which looks in the exe's folder and then
                                      system32, so d3d9=dxvk's C:\\dxvk was never reached and
                                      Wine's own d3d9 (wined3d over OpenGL) drew the game
  System/Fire.dll                     the procedural textures (water, fire) without the
                                      self-modifying code Wine-NX's Box64 cannot see, which
                                      crashed loading Liberty Island (tools/fire_smc.py)
  System/msvcp140.dll, vcruntime140   the mod's launcher is built with Visual C++ 2015-2022:
                                      msvcp140 is not in Wine-NX, vcruntime140 is but the
                                      Microsoft msvcp140 goes with its own (deusex/components/
                                      vc2022, from Microsoft's redistributable 14.44)
  System/DeusEx.ini                   Direct3D 9 renderer (through DXVK), fullscreen 960x540
                                      (stretched to the screen, larger interface), first start
                                      marked done (no options window, renderer kept),
                                      the launcher's raw input off and 60 fps; with the mod,
                                      A/B and X/Y swapped to the Switch's labels
  System/User.ini                     next / previous belt item on keys (no mouse wheel
                                      on the pad)
  System/deusex.wine-nx.txt           title, DXVK
  System/deusex.args.txt              -skipdialog -localdata: straight into the game, and its
                                      settings, log and saves in the game folder, not
                                      Documents
  System/deusex.keys.txt              the pad
  System/deusex.box64.txt             larger Box64 blocks (as the launcher suggests for Wine)
  System/deusex-setup.exe             the setup program, run once on the console (its NSP):
                                      Fire.dll, DeusEx.rut_u, the ini files, DirectSound
  *.wine-nx.txt hidden=1              Setup.exe, runme.exe, the manual's installer
  System/dxvk.conf                    DXVK: frames without waiting for the screen's refresh
                                      (26-40 fps, not held to 30 or 20); --hud adds its
                                      frame counter in the top left corner
Files are cloned on APFS (cp -c), so the local copy costs no space. Nothing in DEST is
deleted and outside System nothing is replaced, so it can be the card itself: saves
and the player's DeusEx.ini / User.ini stay (--reset-config writes the ini files again).
"""
import os, shutil, struct, subprocess, sys

import fire_smc

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
GAME = os.path.join(HERE, "game")
ARGS = [a for a in sys.argv[1:] if not a.startswith("--")]
WITH_MOD = "--no-mod" not in sys.argv
RESET_CONFIG = "--reset-config" in sys.argv
OVERLAY = "--overlay" in sys.argv
HUD = "--hud" in sys.argv
DEST = os.path.join(ARGS[0] if ARGS else os.path.join(HERE, "sd"), "switch", "wine", "drive_c", "deusex")
MOD = os.path.join(HERE, "components", "dxcontroller", "v1.6.1")
MOD_FILES = ["DeusEx.exe", "SDL3.dll", "DeusEx.u", "DXController.u"]
SETUP_EXE = os.path.join(HERE, "components", "deusex_setup", "deusex-setup.exe")   # tools/build_win32.sh
# DXVK from Wine-NX Test Build 2 (tools/fetch_components.sh): in this folder's components/,
# or in the parent's when this folder sits inside a bigger project
DXVK = next((p for p in (os.path.join(base, "components", "wine-nx", "switch", "wine", "drive_c", "dxvk", "d3d9.dll")
                         for base in (HERE, os.path.dirname(HERE))) if os.path.exists(p)),
            os.path.join(HERE, "components", "wine-nx", "switch", "wine", "drive_c", "dxvk", "d3d9.dll"))
FRESH = {}   # settings files the destination did not have yet

INI = {   # section: {key: value}; sections the file lacks are added at its end
    # The launcher (Deus Exe, and DXController's build of it) treats FirstRun below
    # ENGINE_VERSION (1100) as a first start: it switches the renderer to the old
    # D3DDrv, sizes the screen itself and shows its options window (Launcher.cpp,
    # RunPreGameDialogs). The GOG files say 0.
    "FirstRun": {"FirstRun": "1100"},
    # The launcher's own settings (FixApp.cpp): no raw input, which Wine-NX gives
    # the mouse none of; frames capped at the Switch screen's 60 Hz (default 120);
    # real fullscreen instead of DXController's default borderless window, because
    # DXVK applies a Direct3D 9 gamma ramp only to a fullscreen swapchain
    # (d3d9_swapchain.cpp, SetGammaRamp) and Deus Ex sets its brightness with one:
    # in a window the game was much darker.
    "DeusExe": {"RawInput": "False", "FPSLimit": "60", "BorderlessFullscreenWindow": "False"},
    "Engine.Engine": {"GameRenderDevice": "D3D9Drv.D3D9RenderDevice"},
    # 960x540: Wine-NX's win32u emulates the modes below the screen's 1280x720 and
    # stretches them to it. The interface scales only by whole multiples of 640x480
    # (Extension's XRootWindow): at 1280x720 it is x1 and small, x2 (the launcher's
    # GUIScalingFix) leaves it 640x360 and cuts the 640x480 screens; at 960x540 it is
    # a third larger and every screen fits.
    "WinDrv.WindowsClient": {"FullscreenViewportX": "960", "FullscreenViewportY": "540",
                             "WindowedViewportX": "1280", "WindowedViewportY": "720",
                             "FullscreenColorBits": "32", "WindowedColorBits": "32",
                             "StartupFullscreen": "True"},
}
MOD_INI = {
    # The mod binds the pad by position, Xbox style: bottom button = A (Joy1: jump,
    # confirm), right = B (Joy2: reload, back), left = X (Joy3: use), top = Y (Joy4:
    # ammo), and Wine-NX hands XInput the Switch pad the same way (dlls/xinput1_3/
    # nx_pad.h). Swapped here so the buttons go by their Switch labels: A = the mod's
    # A, B = B, X = X, Y = Y (a, b, x, y are SDL's names for bottom, right, left, top).
    "DXController.GamepadButtonMap": {"a": "Joy2", "b": "Joy1", "x": "Joy4", "y": "Joy3"},
}
USER = {
    "Engine.Input": {"PageUp": "PrevBeltItem", "Home": "NextBeltItem"},
}

KEYS = """\
# deusex.exe on Wine-NX: the pad as keyboard and mouse. With DXController the game reads
# the pad itself (SDL3 through XInput), and Wine-NX stops sending these keys while a
# program polls XInput; they are the fallback, and the whole map without the mod.
# Wine-NX names (runtime.c wine_nx_pad_key_names), and only these:
#   UP DOWN LEFT RIGHT X Y L R ZL ZR PLUS MINUS STICKL STICKR A B
# UP/DOWN/LEFT/RIGHT are the D-pad and the left stick together.
# A or B set to 0 send the left / right mouse button. The right stick moves the mouse.
# Bindings from DefUser.ini; PageUp/Home are added to User.ini by make_pack.py.
A=0x0        # left mouse: fire, click in menus
B=0x0        # right mouse: use / pick up / talk
X=0xBA       # ; : reload
Y=0x70       # F1: inventory
L=0x21       # PageUp: previous belt item
R=0x24       # Home: next belt item
ZL=0x58      # X: crouch
ZR=0x20      # Space: jump
PLUS=0x1B    # Esc: main menu
MINUS=0x71   # F2: goals
STICKL=0x14  # CapsLock: walk / run
STICKR=0xDB  # [ : scope
UP=0x26      # Up: forward
DOWN=0x28    # Down: back
LEFT=0x25    # Left: strafe left
RIGHT=0x27   # Right: strafe right
"""
SIDECARS = {
    "System/deusex.wine-nx.txt": "# Deus Exe (Kentie) or DXController's build of it; the Direct3D 9 renderer goes through DXVK.\ntitle=Deus Ex\nd3d9=dxvk\n",
    # -skipdialog: no launcher window. -localdata: settings, logs and saves stay in the
    # game folder; by default the launcher keeps them in Documents\Deus Ex and reads its
    # copies there first (FileManagerDeusExe.cpp), so the ini here was ignored.
    "System/deusex.args.txt": "-skipdialog -localdata\n",
    "System/deusex.keys.txt": KEYS,
    # Box64 for deusex.exe (Wine-NX reads NAME.box64.txt next to the exe; names and
    # values from wine-nx-probe/source/box64_options.h): larger translated blocks, as
    # the launcher suggests for Wine games (defaults 2 and 128). Fire.dll's rewritten
    # loops are flushed before they run, so block size does not matter for them.
    "System/deusex.box64.txt": "BOX64_DYNAREC_BIGBLOCK=3\nBOX64_DYNAREC_FORWARD=1024\n",
    "System/deusex-setup.wine-nx.txt": "# One-time setup: Fire.dll, the Russian package, the settings, DirectSound.\n"
                                       "# Its [DEUSEX SETUP] lines are in wine-nx-runtime.log.\ntitle=Deus Ex: Setup (run once)\n",
    "System/Setup.wine-nx.txt": "hidden=1\n",
    "System/runme.wine-nx.txt": "hidden=1\n",
    "Manual/ar405eng.wine-nx.txt": "hidden=1\n",
}
# DXVK (C:\dxvk or System\d3d9.dll) reads dxvk.conf from the game's current folder.
# Frames go to the screen as soon as they are drawn: the game runs at 26-40 fps on the
# console, and waiting for the 60 Hz refresh held each frame to the next one, so it
# ran at 30 or 20. No tearing was seen on the console.
DXVK_CONF = ("# Deus Ex on Wine-NX: frames are shown without waiting for the screen's refresh.\n"
             "d3d9.presentInterval = 0\n")
SIDECARS["System/dxvk.conf"] = DXVK_CONF
# and DXVK's frame counter in the top left corner (--hud)
HUD_CONF = {"System/dxvk.conf": DXVK_CONF + "dxvk.hud = fps\n"}


def patch_ini(src, dst, changes):
    """Sets keys in sections, keeping the file's order, comments and CRLF."""
    text = open(src, "rb").read().decode("latin-1")
    eol = "\r\n" if "\r\n" in text else "\n"
    lines = text.split(eol)
    section, done = None, set()
    out = []
    for line in lines:
        s = line.strip()
        if s.startswith("[") and s.endswith("]"):
            # keys the section lacked go at its end
            if section in changes:
                for k, v in changes[section].items():
                    if (section, k) not in done:
                        insert_at = len(out)
                        while insert_at and not out[insert_at - 1].strip():
                            insert_at -= 1
                        out.insert(insert_at, f"{k}={v}")
                        done.add((section, k))
            section = s[1:-1]
        elif section in changes and "=" in line:
            k = line.split("=", 1)[0].strip()
            for key, v in changes[section].items():
                if k.lower() == key.lower():
                    line = f"{key}={v}"
                    done.add((section, key))
        out.append(line)
    if section in changes:
        for k, v in changes[section].items():
            if (section, k) not in done:
                out.append(f"{k}={v}")
    seen = {l.strip()[1:-1] for l in lines if l.strip().startswith("[") and l.strip().endswith("]")}
    for sec in changes:
        if sec not in seen:
            while out and not out[-1].strip():
                out.pop()
            out += ["", f"[{sec}]"] + [f"{k}={v}" for k, v in changes[sec].items()] + [""]
            done.update((sec, k) for k in changes[sec])
    with open(dst, "wb") as f:
        f.write(eol.join(out).encode("latin-1"))


def ci(d, p):
    """UE1 compact index at p: (value, position after it)."""
    first = b = d[p]; p += 1
    v, sh = b & 0x3f, 6
    while b & (0x40 if sh == 6 else 0x80):
        b = d[p]; p += 1
        v |= (b & 0x7f) << sh; sh += 7
    return (-v if first & 0x80 else v), p


def compact(v):
    out = bytearray([v & 0x3f | (0x40 if v > 0x3f else 0)]); v >>= 6
    while v:
        out.append(v & 0x7f | (0x80 if v > 0x7f else 0)); v >>= 7
    return bytes(out)


def package(path):
    """A UE1 package (version 68): its bytes, name table, {object path: (offset, size)}."""
    d = open(path, "rb").read()
    _, ver, _, _, nc, no, ec, eo, _, _ = struct.unpack_from("<IHHIIIIIII", d, 0)
    assert ver >= 64, path
    names, p = [], no
    for _ in range(nc):
        n, p = ci(d, p); names.append(d[p:p + n - 1].decode("latin-1")); p += n + 4
    exps, p = [], eo
    for _ in range(ec):
        _, p = ci(d, p); _, p = ci(d, p)   # class, super
        outer = struct.unpack_from("<i", d, p)[0]
        name, p = ci(d, p + 4)
        size, p = ci(d, p + 4)             # after the flags
        off = 0
        if size > 0:
            off, p = ci(d, p)
        exps.append((outer, names[name], off, size))
    paths = {}
    for outer, name, off, size in exps:
        parts = [name]
        while outer > 0:
            parts.append(exps[outer - 1][1]); outer = exps[outer - 1][0]
        paths[".".join(reversed(parts))] = (off, size)
    return d, names, paths


def props(d, names, pos, wanted):
    """Tagged properties from pos on while their names are in wanted (struct and string
    values only): [(name, info byte, struct name, size and index bytes, value)], end."""
    out = []
    while True:
        start = pos
        n, pos = ci(d, pos)
        if names[n] not in wanted:
            return out, start
        info = d[pos]; pos += 1
        assert info & 0x0f in (10, 13), (names[n], info)   # struct, string
        struct_name = None
        if info & 0x0f == 10:
            struct_name, pos = ci(d, pos)
            struct_name = names[struct_name]
        mid = pos
        pos += {5: 1, 6: 2, 7: 4}.get(info >> 4 & 7, 0)
        if info & 0x80:   # array index
            pos += 1 if d[pos] < 0x80 else 2 if d[pos] < 0xc0 else 4
        val = pos
        # by the strings' own lengths: the translation left some size codes as they were
        for _ in range(2 if info & 0x0f == 10 else 1):
            k, pos = ci(d, pos); pos += k
        out.append((names[n], info, struct_name, d[mid:val], d[val:pos]))


def translate_mod_package(stock_path, rut_path, mod_path, out_path):
    """Writes out_path = the mod's DeusEx.u with the changes the Russian translation made to
    the stock one (DeusEx.u -> DeusEx.rut_u): the InfoLink speaker names (DataLinkPlay's
    defaults) and the drone's "Reconstruction will be complete in N seconds" (AugDrone).
    The mod left both objects as they were, apart from its name and object numbers; each
    changed object keeps its size, so nothing else in the file moves."""
    s, r, m = package(stock_path), package(rut_path), package(mod_path)
    assert s[1] == r[1] and s[2] == r[2], "DeusEx.rut_u: другая раскладка, чем у DeusEx.u"
    obj = lambda pkg, path: pkg[0][pkg[2][path][0]:sum(pkg[2][path])]
    changed = sorted(p for p in s[2] if obj(s, p) != obj(r, p))
    assert changed == ["AugDrone.Active", "DataLinkPlay"], changed
    data = bytearray(m[0])

    # AugDrone.Active: string constants in the state's code, translated in place
    so, ro, mo = obj(s, "AugDrone.Active"), obj(r, "AugDrone.Active"), obj(m, "AugDrone.Active")
    strings = set()
    for i in range(len(so)):
        if so[i] != ro[i]:
            st = so.rindex(b"\x1f", 0, i + 1)   # EX_StringConst
            assert b"\0" not in so[st:i], i
            strings.add((st, so.index(b"\0", i) + 1))
    for st, end in strings:
        old, new = so[st:end], ro[st:end]
        assert mo.count(old) == 1, old
        mo = mo.replace(old, new)
    off, size = m[2]["AugDrone.Active"]
    data[off:off + size] = mo

    # DataLinkPlay defaults: infoLinkNames[] and EndTransmission; the translation's tags,
    # with the mod's numbers for the names in them
    wanted = {"infoLinkNames", "EndTransmission"}
    regions = []
    for pkg, o in ((s, obj(s, "DataLinkPlay")), (r, obj(r, "DataLinkPlay")), (m, obj(m, "DataLinkPlay"))):
        names = pkg[1]
        tag = compact(names.index("infoLinkNames")) + b"\x5a" + compact(names.index("S_InfoLinkNames"))
        assert o.count(tag) == 1, "DataLinkPlay: infoLinkNames"
        start = o.index(tag)
        tags, end = props(o, names, start, wanted)
        regions.append((o, start, tags, end))
    (so, s0, st, s1), (ro, r0, rt, r1), (mo, m0, mt, m1) = regions
    assert so[:s0] == ro[:r0] and so[s1:] == ro[r1:], "DataLinkPlay: перевод меняет что-то ещё"
    assert st == mt, "DataLinkPlay: мод поменял имена Инфолинка"
    new = b"".join(compact(m[1].index(name)) + bytes([info])
                   + (compact(m[1].index(sn)) if sn else b"") + rest + value
                   for name, info, sn, rest, value in rt)
    mo = mo[:m0] + new + mo[m1:]
    off, size = m[2]["DataLinkPlay"]
    assert len(mo) == size, (len(mo), size)
    data[off:off + size] = mo
    with open(out_path, "wb") as f:
        f.write(data)


def patch_sdl(src, dst):
    """Writes dst = the mod's SDL3.dll (SDL 3.4.14) with two changes for Wine-NX.

    1. SDL_GetHintBoolean("SDL_JOYSTICK_DIRECTINPUT", true) calls default to false, as
       if the variable were set to 0 (Wine-NX's environment is fixed, so it cannot be).
       SDL's Windows joystick driver creates DirectInput8 through CoCreateInstance;
       Wine-NX does not register that class, so the driver failed to start, XInput
       included, and the pad stayed keys and mouse. Without DirectInput it reads the
       pad through XInput, which Wine-NX gives the Switch controller.
    2. SDL_hid_device_change_count returns 0 while hidapi is not started, instead of
       trying to start it again. hidapi needs cfgmgr32.dll, which Wine-NX lacks, so it
       never starts there, and the HIDAPI joystick driver asks for that count on every
       pad update: every frame the game loaded hid.dll, searched all the DLL folders on
       the SD card for cfgmgr32.dll and unloaded hid.dll again. The driver still tries
       to start hidapi once, when SDL starts."""
    d = bytearray(open(src, "rb").read())
    pe = struct.unpack_from("<I", d, 0x3c)[0]
    opt, optsz, nsec = pe + 24, struct.unpack_from("<H", d, pe + 20)[0], struct.unpack_from("<H", d, pe + 6)[0]
    base = struct.unpack_from("<I", d, opt + 28)[0]
    sections = [struct.unpack_from("<8sIIII", d, opt + optsz + i * 40)[2:] for i in range(nsec)]
    def va(o):
        for rva, rsize, raw in sections:
            if raw <= o < raw + rsize:
                return base + rva + o - raw
    def offset(v):
        for rva, rsize, raw in sections:
            if base + rva <= v < base + rva + rsize:
                return raw + v - base - rva
    name = d.index(b"\0SDL_JOYSTICK_DIRECTINPUT\0") + 1
    # push 1 (the default); push offset name; call SDL_GetHintBoolean
    call = b"\x6a\x01\x68" + struct.pack("<I", va(name)) + b"\xe8"
    sites, i = [], d.find(call)
    while i >= 0:
        sites.append(i); i = d.find(call, i + 1)
    targets = {va(i + 12) + struct.unpack_from("<i", d, i + 8)[0] for i in sites}
    assert len(sites) == 4 and len(targets) == 1, (sites, targets)   # SDL 3.4.14: joystick, haptic, GameInput x2
    for i in sites:
        d[i + 1] = 0

    # SDL's own calls go to the X_REAL functions; the export X is "jmp [slot]", and the
    # dynamic API fills the slot with "mov [slot], X_REAL".
    edir = offset(base + struct.unpack_from("<I", d, opt + 96)[0])
    nfuncs, nnames, funcs, names, ords = struct.unpack_from("<IIIII", d, edir + 20)
    exports = {}
    for k in range(nnames):
        n = offset(base + struct.unpack_from("<I", d, offset(base + names) + 4 * k)[0])
        o = struct.unpack_from("<H", d, offset(base + ords) + 2 * k)[0]
        exports[bytes(d[n:d.index(b"\0", n)])] = base + struct.unpack_from("<I", d, offset(base + funcs) + 4 * o)[0]
    def real(export):
        stub = offset(exports[export])
        assert d[stub:stub + 2] == b"\xff\x25", export
        fill = b"\xc7\x05" + d[stub + 2:stub + 6]
        assert d.count(fill) == 1, export
        return struct.unpack_from("<I", d, d.index(fill) + 6)[0]
    hid_init, change_count = real(b"SDL_hid_init"), real(b"SDL_hid_device_change_count")
    # cmp [SDL_hidapi_refcount], 0; jne counted; call SDL_hid_init; test eax, eax;
    # jns counted; xor eax, eax; ret; counted: ...
    f = offset(change_count)
    assert d[f:f + 2] == b"\x83\x3d" and d[f + 6:f + 10] == b"\x00\x75\x0c\xe8", d[f:f + 21].hex()
    assert change_count + 14 + struct.unpack_from("<i", d, f + 10)[0] == hid_init
    assert d[f + 14:f + 21] == b"\x85\xc0\x79\x03\x33\xc0\xc3", d[f:f + 21].hex()
    d[f + 9:f + 14] = b"\xeb\x07\x90\x90\x90"   # the call becomes a jump to "xor eax, eax; ret"
    with open(dst, "wb") as f:
        f.write(d)


def overlay():
    """Only the pack's own files, in DEST: what a release carries."""
    system = os.path.join(DEST, "System")
    os.makedirs(system, exist_ok=True)
    os.makedirs(os.path.join(DEST, "Manual"), exist_ok=True)
    for name in ("DeusEx.exe", "DeusEx.u", "DXController.u"):
        shutil.copy2(os.path.join(MOD, name), os.path.join(system, name))
    patch_sdl(os.path.join(MOD, "SDL3.dll"), os.path.join(system, "SDL3.dll"))
    for name in ("msvcp140.dll", "vcruntime140.dll"):
        shutil.copy2(os.path.join(HERE, "components", "vc2022", name), os.path.join(system, name))
    for src, name in ((DXVK, "d3d9.dll"), (SETUP_EXE, "deusex-setup.exe")):
        if not os.path.exists(src):
            sys.exit(f"нет {src}")
        shutil.copy2(src, os.path.join(system, name))
    for rel, text in {**SIDECARS, **(HUD_CONF if HUD else {})}.items():
        with open(os.path.join(DEST, rel), "w", newline="\n") as f:
            f.write(text)
    print(f"готово: {DEST} (только файлы пака)")


def main():
    if OVERLAY:
        if not ARGS:
            sys.exit("--overlay: укажите папку")
        return overlay()
    if not os.path.isfile(os.path.join(GAME, "System", "deusex.exe")):
        sys.exit("нет deusex/game/System/deusex.exe")
    # copied over what is there, nothing deleted: DEST may be the card, with saves
    FRESH.update({n: not os.path.exists(os.path.join(DEST, "System", n)) for n in ("DeusEx.ini", "User.ini")})
    for base, _, files in os.walk(GAME):
        rel = os.path.relpath(base, GAME)
        os.makedirs(os.path.join(DEST, rel), exist_ok=True)
        for name in files:
            if name == ".DS_Store":
                continue
            src, dst = os.path.join(base, name), os.path.join(DEST, rel, name)
            if os.path.exists(dst):
                # outside System (maps, textures, saves) only what is missing is added;
                # in System the game's files are put back, the settings kept
                if rel != "System" or name.lower() in ("deusex.ini", "user.ini"):
                    continue
                os.remove(dst)
            if subprocess.run(["cp", "-c", src, dst], capture_output=True).returncode:
                shutil.copy2(src, dst)
    for name in ("msvcr110.dll", "msvcp110.dll"):
        shutil.copy2(os.path.join(HERE, "components", "vc2012", name), os.path.join(DEST, "System", name))
    if os.path.exists(DXVK):
        shutil.copy2(DXVK, os.path.join(DEST, "System", "d3d9.dll"))
    else:
        print(f"нет {DXVK}: System/d3d9.dll не положен, игра рисует через wined3d")
    if os.path.exists(SETUP_EXE):
        shutil.copy2(SETUP_EXE, os.path.join(DEST, "System", "deusex-setup.exe"))
    fire = os.path.join(DEST, "System", "Fire.dll")
    os.remove(fire)   # the clone of the game's own
    fire_smc.patch(os.path.join(GAME, "System", "Fire.dll"), fire)
    if WITH_MOD:
        for name in MOD_FILES:
            shutil.copy2(os.path.join(MOD, name), os.path.join(DEST, "System", name))
        patch_sdl(os.path.join(MOD, "SDL3.dll"), os.path.join(DEST, "System", "SDL3.dll"))
        if os.path.exists(os.path.join(GAME, "System", "DeusEx.rut_u")):
            rut = os.path.join(DEST, "System", "DeusEx.rut_u")
            os.remove(rut)   # the clone of the translation's own
            translate_mod_package(os.path.join(GAME, "System", "DeusEx.u"),
                                  os.path.join(GAME, "System", "DeusEx.rut_u"),
                                  os.path.join(MOD, "DeusEx.u"), rut)
        for name in ("msvcp140.dll", "vcruntime140.dll"):
            shutil.copy2(os.path.join(HERE, "components", "vc2022", name), os.path.join(DEST, "System", name))
    else:   # the plain game: the files as they are in deusex/game
        for name in MOD_FILES:
            if os.path.exists(os.path.join(GAME, "System", name)):
                shutil.copy2(os.path.join(GAME, "System", name), os.path.join(DEST, "System", name))
            elif os.path.exists(os.path.join(DEST, "System", name)):
                os.remove(os.path.join(DEST, "System", name))
    for name, changes in (("DeusEx.ini", {**INI, **(MOD_INI if WITH_MOD else {})}), ("User.ini", USER)):
        path = os.path.join(DEST, "System", name)
        if os.path.exists(path) and not RESET_CONFIG and not FRESH.get(name):
            continue   # the player's settings stay; --reset-config writes them again
        if os.path.exists(path):
            os.remove(path)   # a clone shares data with deusex/game: write a new file
        patch_ini(os.path.join(GAME, "System", name), path, changes)
    for rel, text in {**SIDECARS, **(HUD_CONF if HUD else {})}.items():
        with open(os.path.join(DEST, rel), "w", newline="\n") as f:
            f.write(text)
    print(f"готово: {DEST} ({'с DXController' if WITH_MOD else 'без мода'})")


if __name__ == "__main__":
    main()
