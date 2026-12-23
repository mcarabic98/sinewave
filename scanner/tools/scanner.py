#!/usr/bin/env python3
"""Pattern catalog scanner for Garry's Mod x64 (build 2026-12-14).

Static: scans the DLL images on disk.
Live:   scans the loaded modules of a running gmod_win64.exe process.

Usage:
    scanner.py static
    scanner.py live [pid]
    scanner.py json [pid]     # combined report to stdout as JSON
"""
import ctypes
import ctypes.wintypes as wt
import json
import os
import struct
import sys

GMOD = r"D:\SteamLibrary\steamapps\common\GarrysMod"
BIN_DIRS = [
    os.path.join(GMOD, "garrysmod", "bin", "win64"),
    os.path.join(GMOD, "bin", "win64"),
]

PROCESS_VM_READ = 0x0010
PROCESS_QUERY_INFORMATION = 0x0400
TH32CS_SNAPMODULE = 0x00000008
TH32CS_SNAPMODULE32 = 0x00000010

# name, module, pattern, [resolved-pointer operand offset], notes
# ptr == None means the pattern's match is itself the function/instruction of interest.
PATTERNS = [
    {
        "name": "CClientEffectRegistration_s_pHead",
        "module": "client.dll",
        "pattern": "48 8B 1D ?? ?? ?? ?? 48 85 DB 74 ?? 0F 1F 40 ?? 48 8B 0B",
        "rip_disp_offset": 3,
        "note": "mov rbx,[rip+s_pHead]; 51-byte pattern unchanged on 2026-12-14 build",
    },
    {
        "name": "CheckForSequenceChange",
        "module": "client.dll",
        "pattern": "48 85 D2 0F 84 ?? ?? ?? ?? 48 89 6C 24 ?? 48 89 74 24 ?? 48 89 7C 24",
        "rip_disp_offset": None,
        "note": "hook target (void*, CStudioHdr*, int, bool, bool); unchanged",
    },
    {
        "name": "CL_Move",
        "module": "engine.dll",
        "pattern": "48 89 5C 24 20 55 48 8D AC 24 ?? ?? ?? ?? B8 ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 2B E0 83 3D ?? ?? ?? ?? 02 0F B6 DA 0F 29 B4 24",
        "rip_disp_offset": None,
        "old_pattern": "40 55 53 48 8D AC 24 ?? ?? ?? ?? B8 ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 2B E0 0F 29 B4 24",
        "note": "UPDATED: prologue changed (mov [rsp+20],rbx; push rbp). Signature: void __fastcall(float xmm0, bool edx)",
    },
    {
        "name": "predictionRandomSeed",
        "module": "client.dll",
        "pattern": "0F B6 1D ?? ?? ?? ?? 0F 29 74 24",
        "rip_disp_offset": 3,
        "note": "movzx ebx,[rip+predictionRandomSeed]; unchanged",
    },
    {
        "name": "predictionPlayer",
        "module": "client.dll",
        "pattern": "44 89 15 ?? ?? ?? ?? 66 0F 6E 87",
        "rip_disp_offset": 3,
        "note": "mov [rip+predictionPlayer],r10d; unchanged",
    },
    {
        "name": "IMoveHelper",
        "module": "client.dll",
        "pattern": "48 8B 0D ?? ?? ?? ?? 48 8B 01 FF 50 ?? 48 8B 03 48 8B CB FF 90 ?? ?? ?? ?? 48 8B 4B",
        "rip_disp_offset": 3,
        "note": "mov rcx,[rip+moveHelper]; unchanged",
    },
    {
        "name": "CClientState",
        "module": "engine.dll",
        "pattern": "48 8D 0D ?? ?? ?? ?? C6 05 ?? ?? ?? ?? ?? E8 ?? ?? ?? ?? E8",
        "rip_disp_offset": 3,
        "note": "lea rcx,[rip+CClientState]; unchanged",
    },
    {
        "name": "ISurface_StartDrawing",
        "module": "vguimatsurface.dll",
        "pattern": "40 53 56 57 48 83 EC ?? 48 8B F9 80",
        "rip_disp_offset": None,
        "note": "function entry; unchanged",
    },
    {
        "name": "ISurface_FinishDrawing",
        "module": "vguimatsurface.dll",
        "pattern": "40 53 48 83 EC 20 33 C9 E8 ?? ?? ?? ?? 48 8B 0D ?? ?? ?? ?? 48 8B 01 FF 90 10 03 00 00",
        "rip_disp_offset": None,
        "old_pattern": "40 53 48 83 EC ?? 33 C9",
        "note": "TIGHTENED: old pattern matched 3 functions in the new build; this selects the correct one",
    },
    {
        "name": "PredictionCopy_TransferData",
        "module": "client.dll",
        "pattern": "48 89 5C 24 ?? 48 89 6C 24 ?? 48 89 74 24 ?? 57 48 83 EC ?? FF 05",
        "rip_disp_offset": None,
        "note": "function entry; unchanged",
    },
    {
        "name": "GetInterpolationTime",
        "module": "engine.dll",
        "pattern": "48 83 EC ?? 48 8B 05 ?? ?? ?? ?? 48 85 C0 75 ?? 48 8B 0D ?? ?? ?? ?? 48 8D 15",
        "rip_disp_offset": None,
        "old_pattern": "48 83 EC ?? 48 8B 0D ?? ?? ?? ?? 48 85 C9 75 ?? 48 8B 0D",
        "note": "UPDATED: compiler now uses rax instead of rcx for the first lazy-loaded ConVar pointer (cl_interp_ratio / cl_interp)",
    },
    {
        "name": "CL_RunPrediction",
        "module": "engine.dll",
        "pattern": "48 83 EC ?? 83 3D ?? ?? ?? ?? ?? 75 ?? 83 3D",
        "rip_disp_offset": None,
        "note": "function entry; unchanged",
    },
    {
        "name": "Studio_GetBoneCache",
        "module": "client.dll",
        "pattern": "48 89 5C 24 ?? 57 48 83 EC ?? 48 8B F9 FF 15 ?? ?? ?? ?? 8B D8 48 8B 05 ?? ?? ?? ?? 48 3B D8 74 ?? 45 33 C0 48 8D 0D ?? ?? ?? ?? 8B D3 FF 15 ?? ?? ?? ?? 84 C0 75 ?? F3 90 45 33 C0 48 8D 0D ?? ?? ?? ?? 8B D3 FF 15 ?? ?? ?? ?? EB ?? 90 8B 05 ?? ?? ?? ?? FF C0 89 05 ?? ?? ?? ?? 48 8B D7 48 8D 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 8B 15",
        "rip_disp_offset": None,
        "old_pattern": "48 89 5C 24 ?? 57 48 83 EC ?? 48 8B F9 FF 15 ?? ?? ?? ?? 8B 15 ?? ?? ?? ?? 48 8B D8 3B C2 74 ?? 45 33 C0 48 8D 0D ?? ?? ?? ?? 8B D3 FF 15 ?? ?? ?? ?? 84 C0 75 ?? F3 90 45 33 C0 48 8D 0D ?? ?? ?? ?? 8B D3 FF 15 ?? ?? ?? ?? EB ?? 90 8B 05 ?? ?? ?? ?? FF C0 89 05 ?? ?? ?? ?? 48 8B D7 48 8D 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 8B 15",
        "note": "UPDATED: early register allocation changed (mov ebx,eax; mov rax,[global]; cmp rbx,rax); tail still picks the correct lookup",
    },
    {
        "name": "CLC_Move_vtable",
        "module": "engine.dll",
        "pattern": "48 8D 05 ?? ?? ?? ?? 48 C7 44 24 70 00 00 00 00 48 89 44 24 60 E8 ?? ?? ?? ?? 48 8D 4D B0 E8",
        "rip_disp_offset": 3,
        "old_pattern": "48 8D 05 ?? ?? ?? ?? 4C 89 74 24 ?? BE",
        "note": "UPDATED: lea rax,[rip+CLC_Move::vftable] inside CL_Move; getAbsAddr() on the match yields the vtable",
    },
    # --- interfaces / remaining globals (added in wave 2) ---
    # kind: "slot" => target is a global pointer variable; "object" => target is the static object itself
    {
        'name': 'CInput_global',
        'module': 'client.dll',
        'pattern': '48 8B 0D ?? ?? ?? ?? 48 8B 01 FF 90 ?? ?? ?? ?? 85 C0 0F 85 ?? ?? ?? ?? E8 ?? ?? ?? ??',
        'rip_disp_offset': 3,
        'kind': 'slot',
        'target_rva': '0x896b90',
        'object_rva': '0xa4b830',
        'note': 'resolves to CInput* global pointer (slot 0x896B90 -> CHLInput instance). Old zxcmodule vmt[client][21]+0x3F formula still lands here, but this is direct',
    },
    {
        'name': 'ClientMode_global',
        'module': 'client.dll',
        'pattern': '48 8B 0D ?? ?? ?? ?? 48 8B D3 48 8B 01 FF 50 ?? 84 C0 74 ?? 0F B6 83 ?? ?? ?? ??',
        'rip_disp_offset': 3,
        'kind': 'slot',
        'target_rva': '0xa47c88',
        'object_rva': '0x8f5e70',
        'note': 'resolves to ClientModeShared* global pointer (slot 0xA47C88 -> ClientModeGModNormal instance)',
    },
    {
        'name': 'GlobalVars_global',
        'module': 'client.dll',
        'pattern': '48 8B 05 ?? ?? ?? ?? 44 8B 40 ??',
        'rip_disp_offset': 3,
        'kind': 'slot',
        'target_rva': '0x8818f8',
        'object_rva': '0x4d6e60',
        'note': 'resolves to CGlobalVars* global pointer (slot 0x8818F8 -> engine.dll CGlobalVars instance); zxcmodule zxcmodule layout (double curtime@0x10, double interval_per_tick@0x28) matches live memory',
    },
    {
        'name': 'ViewRender_global',
        'module': 'client.dll',
        'pattern': '48 8B 0D ?? ?? ?? ?? 48 8B 01 FF 90 ?? ?? ?? ?? 48 8B 03 48 8D 54 24 ??',
        'rip_disp_offset': 3,
        'kind': 'slot',
        'target_rva': '0xa38078',
        'object_rva': '0xa38100',
        'note': 'resolves to CViewRender* global pointer (slot 0xA38078 -> CViewRender instance)',
    },
    {
        'name': 'EntityList_global',
        'module': 'client.dll',
        'pattern': '48 8B 0D ?? ?? ?? ?? 48 8D 15 ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 8D 0D ?? ?? ?? ??',
        'rip_disp_offset': 3,
        'kind': 'slot',
        'target_rva': '0x881f70',
        'object_rva': '0x964d10',
        'note': 'resolves to IClientEntityList*/CClientEntityList* global pointer (slot 0x881F70 -> instance)',
    },
    {
        'name': 'Prediction_global',
        'module': 'client.dll',
        'pattern': '48 8B 0D ?? ?? ?? ?? 48 8B 01 FF 50 ?? 84 C0 74 ?? B2 01',
        'rip_disp_offset': 3,
        'kind': 'slot',
        'target_rva': '0x8680c8',
        'object_rva': '0x8f6520',
        'note': 'resolves to CPrediction*/CGMODPrediction* global pointer (slot 0x8680C8 -> CGMODPrediction instance)',
    },
    {
        'name': 'GameMovement_global',
        'module': 'client.dll',
        'pattern': '48 8B 0D ?? ?? ?? ?? 48 8B D7 4C 8B 05 ?? ?? ?? ??',
        'rip_disp_offset': 3,
        'kind': 'slot',
        'target_rva': '0x896b88',
        'object_rva': '0xa49b90',
        'note': 'resolves to IGameMovement*/CHL2GameMovement* global pointer (slot 0x896B88 -> instance)',
    },
    {
        'name': 'CHLClient_instance',
        'module': 'client.dll',
        'pattern': '48 8D 0D ?? ?? ?? ?? E9 ?? ?? ?? ?? CC 40 55',
        'rip_disp_offset': 3,
        'kind': 'object',
        'target_rva': '0x881dc0',
        'object_rva': None,
        'note': 'resolves directly to the static CHLClient object (0x881DC0); interface pointer = module_base + target_rva (no pointer slot)',
    },
    {
        'name': 'EngineClient_global',
        'module': 'engine.dll',
        'pattern': '48 8B 0D ?? ?? ?? ?? 48 85 C9 75 ?? B0 01',
        'rip_disp_offset': 3,
        'kind': 'slot',
        'target_rva': '0x49d3b8',
        'object_rva': '0x49d3c0',
        'note': 'resolves to IEngineClient*/CEngineClient* global pointer (slot 0x49D3B8 -> engine.dll+0x49D3C0 instance)',
    },
    {
        'name': 'ModelRender_global',
        'module': 'engine.dll',
        'pattern': '48 8B 0D ?? ?? ?? ?? 48 8B 11 FF 52 ?? 48 83 3D ?? ?? ?? ?? 00',
        'rip_disp_offset': 3,
        'kind': 'slot',
        'target_rva': '0x4d8078',
        'object_rva': '0x4d8080',
        'note': 'resolves to IVModelRender*/CModelRender* global pointer (slot 0x4D8078 -> engine.dll+0x4D8080 instance)',
    },
    {
        'name': 'ModelInfo_global',
        'module': 'engine.dll',
        'pattern': '48 8B 0D ?? ?? ?? ?? 48 8B D0 4C 8B 01 41 FF 50 ?? 44 8B F0 49 8B 85 ?? ?? ?? ??',
        'rip_disp_offset': 3,
        'kind': 'slot',
        'target_rva': '0x4f5380',
        'object_rva': '0x4f5400',
        'note': 'resolves to IVModelInfo*/CModelInfoClient* global pointer (slot 0x4F5380 -> engine.dll+0x4F5400 instance)',
    },
    {
        'name': 'EngineTrace_global',
        'module': 'engine.dll',
        'pattern': '48 8B 0D ?? ?? ?? ?? 48 8D 55 ?? F3 0F 11 5C 24 ?? 4C 8D 4D ?? F3 0F 11 64 24 ?? 41 B8 03 40 00 00',
        'rip_disp_offset': 3,
        'kind': 'slot',
        'target_rva': '0x4f3bd8',
        'object_rva': '0x4f3c00',
        'note': 'resolves to IEngineTrace*/CEngineTraceClient* global pointer (slot 0x4F3BD8 -> engine.dll+0x4F3C00 instance)',
    },
    {
        'name': 'Cvar_global',
        'module': 'vstdlib.dll',
        'pattern': '48 8B 0D ?? ?? ?? ?? 48 8B 01 FF 50 ?? B0 01',
        'rip_disp_offset': 3,
        'kind': 'slot',
        'target_rva': '0xeab88',
        'object_rva': '0x4a020',
        'note': 'resolves to ICvar*/CCvar* global pointer in vstdlib.dll (slot 0xEAB88 -> vstdlib.dll+0x4A020 instance)',
    },
    {
        'name': 'Surface_global',
        'module': 'vguimatsurface.dll',
        'pattern': '48 8B 0D ?? ?? ?? ?? 8B D5 48 8B 01 FF 90 ?? ?? ?? ?? 48 8B F0',
        'rip_disp_offset': 3,
        'kind': 'slot',
        'target_rva': '0x147a60',
        'object_rva': '0x122bb0',
        'note': 'resolves to ISurface*/CMatSystemSurface* global pointer in vguimatsurface.dll (slot 0x147A60 -> vguimatsurface.dll+0x122BB0 instance)',
    },
    {
        'name': 'Panel_global',
        'module': 'vgui2.dll',
        'pattern': '48 8B 0D ?? ?? ?? ?? 4C 8D 4C 24 ?? 4C 8D 44 24 ?? 48 8B 01',
        'rip_disp_offset': 3,
        'kind': 'slot',
        'target_rva': '0x86b50',
        'object_rva': '0x806b0',
        'note': 'resolves to IPanel*/vgui::VPanelWrapper* global pointer in vgui2.dll (slot 0x86B50 -> vgui2.dll+0x806B0 instance)',
    },
    {
        'name': 'LuaShared_global',
        'module': 'lua_shared.dll',
        'pattern': '48 8B 35 ?? ?? ?? ?? 4C 89 65 ??',
        'rip_disp_offset': 3,
        'kind': 'slot',
        'target_rva': '0xb2c00',
        'object_rva': '0xb2c10',
        'note': 'resolves to ILuaShared*/CLuaShared* global pointer in lua_shared.dll (slot 0xB2C00 -> lua_shared.dll+0xB2C10 instance)',
    },
]


class MODULEENTRY32(ctypes.Structure):
    _fields_ = [
        ("dwSize", wt.DWORD),
        ("th32ModuleID", wt.DWORD),
        ("th32ProcessID", wt.DWORD),
        ("GlblcntUsage", wt.DWORD),
        ("ProccntUsage", wt.DWORD),
        ("modBaseAddr", ctypes.POINTER(ctypes.c_byte)),
        ("modBaseSize", wt.DWORD),
        ("hModule", wt.HMODULE),
        ("szModule", wt.CHAR * 256),
        ("szExePath", wt.CHAR * 260),
    ]


def parse_pattern(text):
    out, mask = bytearray(), bytearray()
    for t in text.split():
        t = t.upper()
        if t in ("?", "??"):
            out.append(0)
            mask.append(0)
        else:
            out.append(int(t, 16))
            mask.append(1)
    return bytes(out), bytes(mask)


def find_all(data, pattern):
    pat, mask = parse_pattern(pattern)
    n = len(pat)
    hits = []
    if n == 0:
        return hits
    anchor = None
    for i, m in enumerate(mask):
        if m:
            anchor = (i, pat[i])
            break
    if anchor is None:
        return hits
    pos = 0
    while True:
        idx = data.find(bytes([anchor[1]]), pos)
        if idx < 0:
            break
        start = idx - anchor[0]
        if start >= 0 and start + n <= len(data):
            ok = True
            for j in range(n):
                if mask[j] and data[start + j] != pat[j]:
                    ok = False
                    break
            if ok:
                hits.append(start)
        pos = idx + 1
    return hits


class PE:
    def __init__(self, path):
        self.path = path
        self.data = open(path, "rb").read()
        self.image_base = 0
        self.sections = []
        if self.data[:2] != b"MZ":
            return
        e_lfanew = struct.unpack_from("<I", self.data, 0x3C)[0]
        if self.data[e_lfanew:e_lfanew + 4] != b"PE\0\0":
            return
        coff = e_lfanew + 4
        nsec = struct.unpack_from("<H", self.data, coff + 2)[0]
        opt_size = struct.unpack_from("<H", self.data, coff + 16)[0]
        opt = coff + 20
        magic = struct.unpack_from("<H", self.data, opt)[0]
        self.is64 = magic == 0x20B
        if self.is64:
            self.image_base = struct.unpack_from("<Q", self.data, opt + 24)[0]
        else:
            self.image_base = struct.unpack_from("<I", self.data, opt + 28)[0]
        sec_off = opt + opt_size
        for i in range(nsec):
            o = sec_off + i * 40
            name = self.data[o:o + 8].rstrip(b"\0").decode("ascii", "replace")
            vsize, vaddr, rawsize, rawptr = struct.unpack_from("<IIII", self.data, o + 8)
            self.sections.append({
                "name": name, "vsize": vsize, "vaddr": vaddr,
                "rawsize": rawsize, "rawptr": rawptr,
            })

    def rva_to_offset(self, rva):
        for s in self.sections:
            if s["vaddr"] <= rva < s["vaddr"] + max(s["vsize"], s["rawsize"]):
                delta = rva - s["vaddr"]
                if delta < s["rawsize"]:
                    return s["rawptr"] + delta
                return None
        return None

    def offset_to_rva(self, off):
        for s in self.sections:
            if s["rawptr"] <= off < s["rawptr"] + s["rawsize"]:
                return s["vaddr"] + (off - s["rawptr"])
        return None


def find_binary(name):
    for d in BIN_DIRS:
        p = os.path.join(d, name)
        if os.path.exists(p):
            return p
    return None


def resolve_rip(pe, rva, disp_off, data=None):
    """Resolve a rip-relative disp32 inside a 7-byte instruction starting at rva."""
    if data is None:
        data = pe.data
    off = pe.rva_to_offset(rva)
    if off is None or off + disp_off + 4 > len(data):
        return None
    disp = struct.unpack_from("<i", data, off + disp_off)[0]
    return (rva + 7 + disp) & 0xFFFFFFFFFFFFFFFF


def scan_static(patterns):
    results, cache = [], {}
    for item in patterns:
        mod = item["module"]
        if mod not in cache:
            path = find_binary(mod)
            cache[mod] = PE(path) if path else None
        pe = cache[mod]
        entry = {k: v for k, v in item.items() if k != "old_pattern"}
        if "old_pattern" in item:
            entry["old_pattern"] = item["old_pattern"]
        if not pe:
            entry["error"] = f"module not found: {mod}"
            results.append(entry)
            continue
        hits = find_all(pe.data, item["pattern"])
        matches = []
        for off in hits:
            rva = pe.offset_to_rva(off)
            m = {"rva": hex(rva), "va_preferred": hex(pe.image_base + rva)}
            if item.get("rip_disp_offset") is not None and rva is not None:
                tgt = resolve_rip(pe, rva, item["rip_disp_offset"])
                m["target_rva"] = hex(tgt)
                m["target_va_preferred"] = hex(pe.image_base + tgt)
            matches.append(m)
        entry["matches"] = matches
        entry["count"] = len(matches)
        results.append(entry)
    return results


def list_processes(exe_name):
    psapi = ctypes.WinDLL("psapi", use_last_error=True)
    kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
    psapi.EnumProcesses.argtypes = [ctypes.POINTER(wt.DWORD), wt.DWORD, ctypes.POINTER(wt.DWORD)]
    kernel32.OpenProcess.argtypes = [wt.DWORD, wt.BOOL, wt.DWORD]
    kernel32.OpenProcess.restype = wt.HANDLE
    kernel32.QueryFullProcessImageNameW.argtypes = [wt.HANDLE, wt.DWORD, wt.LPWSTR, ctypes.POINTER(wt.DWORD)]
    kernel32.CloseHandle.argtypes = [wt.HANDLE]
    pids = (wt.DWORD * 4096)()
    needed = wt.DWORD()
    psapi.EnumProcesses(pids, ctypes.sizeof(pids), ctypes.byref(needed))
    out = []
    for i in range(needed.value // ctypes.sizeof(wt.DWORD)):
        pid = pids[i]
        h = kernel32.OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, False, pid)
        if not h:
            continue
        buf = (wt.WCHAR * 1024)()
        size = wt.DWORD(ctypes.sizeof(buf))
        if kernel32.QueryFullProcessImageNameW(h, 0, buf, ctypes.byref(size)):
            if os.path.basename(buf.value).lower() == exe_name.lower():
                out.append(pid)
        kernel32.CloseHandle(h)
    return out


def enum_modules(pid):
    kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
    kernel32.CreateToolhelp32Snapshot.argtypes = [wt.DWORD, wt.DWORD]
    kernel32.CreateToolhelp32Snapshot.restype = wt.HANDLE
    kernel32.Module32First.argtypes = [wt.HANDLE, ctypes.POINTER(MODULEENTRY32)]
    kernel32.Module32Next.argtypes = [wt.HANDLE, ctypes.POINTER(MODULEENTRY32)]
    kernel32.CloseHandle.argtypes = [wt.HANDLE]
    snap = kernel32.CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid)
    if snap in (wt.HANDLE(-1).value, 0):
        return []
    mods, me = [], MODULEENTRY32()
    me.dwSize = ctypes.sizeof(MODULEENTRY32)
    ok = kernel32.Module32First(snap, ctypes.byref(me))
    while ok:
        mods.append({
            "name": me.szModule.decode("ascii", "replace"),
            "path": me.szExePath.decode("mbcs", "replace"),
            "base": ctypes.cast(me.modBaseAddr, ctypes.c_void_p).value,
            "size": me.modBaseSize,
        })
        ok = kernel32.Module32Next(snap, ctypes.byref(me))
    kernel32.CloseHandle(snap)
    return mods


def read_mem(kernel32, h, addr, size):
    buf = ctypes.create_string_buffer(size)
    got = ctypes.c_size_t()
    if not kernel32.ReadProcessMemory(h, ctypes.c_void_p(addr), buf, size, ctypes.byref(got)):
        return b""
    return buf.raw[:got.value]


def scan_live(pid, patterns):
    kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
    kernel32.OpenProcess.argtypes = [wt.DWORD, wt.BOOL, wt.DWORD]
    kernel32.OpenProcess.restype = wt.HANDLE
    kernel32.ReadProcessMemory.argtypes = [wt.HANDLE, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_size_t, ctypes.POINTER(ctypes.c_size_t)]
    kernel32.ReadProcessMemory.restype = wt.BOOL
    kernel32.CloseHandle.argtypes = [wt.HANDLE]
    h = kernel32.OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, False, pid)
    if not h:
        return {"pid": pid, "error": f"OpenProcess failed: {ctypes.get_last_error()}"}
    mods = enum_modules(pid)
    by_name = {m["name"].lower(): m for m in mods}
    images, results = {}, []
    try:
        for item in patterns:
            entry = {k: v for k, v in item.items() if k != "old_pattern"}
            if "old_pattern" in item:
                entry["old_pattern"] = item["old_pattern"]
            key = item["module"].lower()
            if key not in by_name:
                entry["error"] = f"module not loaded: {item['module']}"
                results.append(entry)
                continue
            if key not in images:
                m = by_name[key]
                images[key] = (m["base"], read_mem(kernel32, h, m["base"], m["size"]))
            base, data = images[key]
            hits = find_all(data, item["pattern"])
            matches = []
            for off in hits:
                m = {"va": hex(base + off), "rva": hex(off)}
                if item.get("rip_disp_offset") is not None:
                    if off + item["rip_disp_offset"] + 4 <= len(data):
                        disp = struct.unpack_from("<i", data, off + item["rip_disp_offset"])[0]
                        tgt_rva = (off + 7 + disp) & 0xFFFFFFFFFFFFFFFF
                        m["target_rva"] = hex(tgt_rva)
                        m["target_va"] = hex(base + tgt_rva)
                matches.append(m)
            entry["module_base"] = hex(base)
            entry["matches"] = matches
            entry["count"] = len(matches)
            results.append(entry)
    finally:
        kernel32.CloseHandle(h)
    return {"pid": pid, "modules": {
        k: {"base": hex(by_name[k]["base"]), "size": hex(by_name[k]["size"])}
        for k in ("client.dll", "engine.dll", "vguimatsurface.dll", "vstdlib.dll", "vgui2.dll", "lua_shared.dll") if k in by_name
    }, "results": results}


def main():
    mode = sys.argv[1] if len(sys.argv) > 1 else "static"
    if mode == "static":
        print(json.dumps(scan_static(PATTERNS), indent=2))
    elif mode in ("live", "json"):
        pids = list_processes("gmod_win64.exe")
        if len(sys.argv) > 2:
            targets = [int(sys.argv[2])]
        else:
            # pick the process that has client.dll loaded
            targets = []
            for pid in pids:
                names = {m["name"].lower() for m in enum_modules(pid)}
                if "client.dll" in names:
                    targets.append(pid)
                    break
        if not targets:
            print(json.dumps({"error": "no running gmod_win64.exe with client.dll loaded"}))
            return 1
        report = scan_live(targets[0], PATTERNS)
        if mode == "json":
            print(json.dumps(report, indent=2))
        else:
            print(f"PID {report.get('pid')}")
            print("modules:", json.dumps(report.get("modules", {})))
            for r in report.get("results", []):
                print(f"{r['name']}: count={r.get('count', r.get('error'))}", r.get("matches", [])[:2])
    return 0


if __name__ == "__main__":
    sys.exit(main())
