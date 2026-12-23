# Garry's Mod x64 — pattern catalog (build 2026-12-14)

Verified against binaries in `D:\SteamLibrary\steamapps\common\GarrysMod` (2026-12-14 19:28) and live memory of `gmod_win64.exe` (PID 19912). Every pattern has exactly 1 match in its module.

## Summary

| # | Name | Module | Match RVA | Resolved target RVA | Kind | Status |
|---|------|--------|-----------|---------------------|------|--------|
| 1 | `CClientEffectRegistration_s_pHead` | client.dll | `0x39bd10` | `0xa5a288` | entry | unchanged |
| 2 | `CheckForSequenceChange` | client.dll | `0x2d6340` | `—` | entry | unchanged |
| 3 | `CL_Move` | engine.dll | `0x9c1d0` | `—` | entry | UPDATED |
| 4 | `predictionRandomSeed` | client.dll | `0x368c55` | `0x87d080` | entry | unchanged |
| 5 | `predictionPlayer` | client.dll | `0x2b95b1` | `0x87d0e8` | entry | unchanged |
| 6 | `IMoveHelper` | client.dll | `0x253e7f` | `0xa302c8` | entry | unchanged |
| 7 | `CClientState` | engine.dll | `0x1cc664` | `0x656200` | entry | unchanged |
| 8 | `ISurface_StartDrawing` | vguimatsurface.dll | `0x1c110` | `—` | entry | unchanged |
| 9 | `ISurface_FinishDrawing` | vguimatsurface.dll | `0x17130` | `—` | entry | UPDATED |
| 10 | `PredictionCopy_TransferData` | client.dll | `0x2bc7a0` | `—` | entry | unchanged |
| 11 | `GetInterpolationTime` | engine.dll | `0xb1740` | `—` | entry | UPDATED |
| 12 | `CL_RunPrediction` | engine.dll | `0xa1220` | `—` | entry | unchanged |
| 13 | `Studio_GetBoneCache` | client.dll | `0x191260` | `—` | entry | UPDATED |
| 14 | `CLC_Move_vtable` | engine.dll | `0x9c353` | `0x3a2b68` | entry | UPDATED |
| 15 | `CInput_global` | client.dll | `0x72a0c` | `0x896b90` | slot | new |
| 16 | `ClientMode_global` | client.dll | `0x1c5eb5` | `0xa47c88` | slot | new |
| 17 | `GlobalVars_global` | client.dll | `0x64d47` | `0x8818f8` | slot | new |
| 18 | `ViewRender_global` | client.dll | `0x1770b8` | `0xa38078` | slot | new |
| 19 | `EntityList_global` | client.dll | `0x54684` | `0x881f70` | slot | new |
| 20 | `Prediction_global` | client.dll | `0xd9ac5` | `0x8680c8` | slot | new |
| 21 | `GameMovement_global` | client.dll | `0x2b986d` | `0x896b88` | slot | new |
| 22 | `CHLClient_instance` | client.dll | `0x208e13` | `0x881dc0` | object | new |
| 23 | `EngineClient_global` | engine.dll | `0x1f540` | `0x49d3b8` | slot | new |
| 24 | `ModelRender_global` | engine.dll | `0x113a42` | `0x4d8078` | slot | new |
| 25 | `ModelInfo_global` | engine.dll | `0x119e5b` | `0x4f5380` | slot | new |
| 26 | `EngineTrace_global` | engine.dll | `0x2b660` | `0x4f3bd8` | slot | new |
| 27 | `Cvar_global` | vstdlib.dll | `0xf074` | `0xeab88` | slot | new |
| 28 | `Surface_global` | vguimatsurface.dll | `0x117a0` | `0x147a60` | slot | new |
| 29 | `Panel_global` | vgui2.dll | `0xdd4d` | `0x86b50` | slot | new |
| 30 | `LuaShared_global` | lua_shared.dll | `0x13955` | `0xb2c00` | slot | new |

## Interfaces / globals map (what each pattern resolves to)

`slot` = the pattern resolves to a global pointer variable (dereference it to get the interface/object pointer). `object` = the pattern resolves directly to the static object address.

| Pattern | Resolves to | Live target (PID 19912) |
|---------|-------------|-------------------------|
| `CInput_global` | CInput* (`CHLInput` instance @ client.dll+0xA4B830) -> `0x7FF8FD49B830` | `0x896b90` |
| `ClientMode_global` | ClientModeShared* (`ClientModeGModNormal` @ client.dll+0x8F5E70) -> `0x7FF8FD345E70` | `0xa47c88` |
| `GlobalVars_global` | CGlobalVars* (engine.dll+0x4D6E60) -> `0x7FF9037A6E60` | `0x8818f8` |
| `ViewRender_global` | CViewRender* (@ client.dll+0xA38100) -> `0x7FF8FD488100` | `0xa38078` |
| `EntityList_global` | IClientEntityList* (`CClientEntityList` @ client.dll+0x964D10) -> `0x7FF8FD3B4D10` | `0x881f70` |
| `Prediction_global` | CPrediction* (`CGMODPrediction` @ client.dll+0x8F6520) -> `0x7FF8FD346520` | `0x8680c8` |
| `GameMovement_global` | IGameMovement* (`CHL2GameMovement` @ client.dll+0xA49B90) -> `0x7FF8FD499B90` | `0x896b88` |
| `CHLClient_instance` | CHLClient object (`client`) @ client.dll+0x881DC0 (use as pointer directly) | `0x881dc0` |
| `EngineClient_global` | IEngineClient* (`CEngineClient` @ engine.dll+0x49D3C0) -> `0x7FF90376D3C0` | `0x49d3b8` |
| `ModelRender_global` | IVModelRender* (`CModelRender` @ engine.dll+0x4D8080) -> `0x7FF9037A8080` | `0x4d8078` |
| `ModelInfo_global` | IVModelInfo* (`CModelInfoClient` @ engine.dll+0x4F5400) -> `0x7FF9037C5400` | `0x4f5380` |
| `EngineTrace_global` | IEngineTrace* (`CEngineTraceClient` @ engine.dll+0x4F3C00) -> `0x7FF9037C3C00` | `0x4f3bd8` |
| `Cvar_global` | ICvar* (`CCvar` @ vstdlib.dll+0x4A020) -> `0x7FF916C3A020` | `0xeab88` |
| `Surface_global` | ISurface* (`CMatSystemSurface` @ vguimatsurface.dll+0x122BB0) -> `0x7FF908522BB0` | `0x147a60` |
| `Panel_global` | IPanel* (`vgui::VPanelWrapper` @ vgui2.dll+0x806B0) -> `0x7FF915B406B0` | `0x86b50` |
| `LuaShared_global` | ILuaShared* (`CLuaShared` @ lua_shared.dll+0xB2C10) -> `0x7FF906502C10` | `0xb2c00` |

## Patterns

### 1. CClientEffectRegistration_s_pHead (client.dll)

```
48 8B 1D ?? ?? ?? ?? 48 85 DB 74 ?? 0F 1F 40 ?? 48 8B 0B
```
- Match RVA: `0x39bd10`
- Resolved target RVA: `0xa5a288` (target VA = module base + this RVA)
- Note: mov rbx,[rip+s_pHead]; 51-byte pattern unchanged on 2026-12-14 build

### 2. CheckForSequenceChange (client.dll)

```
48 85 D2 0F 84 ?? ?? ?? ?? 48 89 6C 24 ?? 48 89 74 24 ?? 48 89 7C 24
```
- Match RVA: `0x2d6340`
- Note: hook target (void*, CStudioHdr*, int, bool, bool); unchanged

### 3. CL_Move (engine.dll)

```
48 89 5C 24 20 55 48 8D AC 24 ?? ?? ?? ?? B8 ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 2B E0 83 3D ?? ?? ?? ?? 02 0F B6 DA 0F 29 B4 24
```
- Match RVA: `0x9c1d0`
- Old zxcmodule pattern: `40 55 53 48 8D AC 24 ?? ?? ?? ?? B8 ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 2B E0 0F 29 B4 24`
- Note: UPDATED: prologue changed (mov [rsp+20],rbx; push rbp). Signature: void __fastcall(float xmm0, bool edx)

### 4. predictionRandomSeed (client.dll)

```
0F B6 1D ?? ?? ?? ?? 0F 29 74 24
```
- Match RVA: `0x368c55`
- Resolved target RVA: `0x87d080` (target VA = module base + this RVA)
- Note: movzx ebx,[rip+predictionRandomSeed]; unchanged

### 5. predictionPlayer (client.dll)

```
44 89 15 ?? ?? ?? ?? 66 0F 6E 87
```
- Match RVA: `0x2b95b1`
- Resolved target RVA: `0x87d0e8` (target VA = module base + this RVA)
- Note: mov [rip+predictionPlayer],r10d; unchanged

### 6. IMoveHelper (client.dll)

```
48 8B 0D ?? ?? ?? ?? 48 8B 01 FF 50 ?? 48 8B 03 48 8B CB FF 90 ?? ?? ?? ?? 48 8B 4B
```
- Match RVA: `0x253e7f`
- Resolved target RVA: `0xa302c8` (target VA = module base + this RVA)
- Note: mov rcx,[rip+moveHelper]; unchanged

### 7. CClientState (engine.dll)

```
48 8D 0D ?? ?? ?? ?? C6 05 ?? ?? ?? ?? ?? E8 ?? ?? ?? ?? E8
```
- Match RVA: `0x1cc664`
- Resolved target RVA: `0x656200` (target VA = module base + this RVA)
- Note: lea rcx,[rip+CClientState]; unchanged

### 8. ISurface_StartDrawing (vguimatsurface.dll)

```
40 53 56 57 48 83 EC ?? 48 8B F9 80
```
- Match RVA: `0x1c110`
- Note: function entry; unchanged

### 9. ISurface_FinishDrawing (vguimatsurface.dll)

```
40 53 48 83 EC 20 33 C9 E8 ?? ?? ?? ?? 48 8B 0D ?? ?? ?? ?? 48 8B 01 FF 90 10 03 00 00
```
- Match RVA: `0x17130`
- Old zxcmodule pattern: `40 53 48 83 EC ?? 33 C9`
- Note: TIGHTENED: old pattern matched 3 functions in the new build; this selects the correct one

### 10. PredictionCopy_TransferData (client.dll)

```
48 89 5C 24 ?? 48 89 6C 24 ?? 48 89 74 24 ?? 57 48 83 EC ?? FF 05
```
- Match RVA: `0x2bc7a0`
- Note: function entry; unchanged

### 11. GetInterpolationTime (engine.dll)

```
48 83 EC ?? 48 8B 05 ?? ?? ?? ?? 48 85 C0 75 ?? 48 8B 0D ?? ?? ?? ?? 48 8D 15
```
- Match RVA: `0xb1740`
- Old zxcmodule pattern: `48 83 EC ?? 48 8B 0D ?? ?? ?? ?? 48 85 C9 75 ?? 48 8B 0D`
- Note: UPDATED: compiler now uses rax instead of rcx for the first lazy-loaded ConVar pointer (cl_interp_ratio / cl_interp)

### 12. CL_RunPrediction (engine.dll)

```
48 83 EC ?? 83 3D ?? ?? ?? ?? ?? 75 ?? 83 3D
```
- Match RVA: `0xa1220`
- Note: function entry; unchanged

### 13. Studio_GetBoneCache (client.dll)

```
48 89 5C 24 ?? 57 48 83 EC ?? 48 8B F9 FF 15 ?? ?? ?? ?? 8B D8 48 8B 05 ?? ?? ?? ?? 48 3B D8 74 ?? 45 33 C0 48 8D 0D ?? ?? ?? ?? 8B D3 FF 15 ?? ?? ?? ?? 84 C0 75 ?? F3 90 45 33 C0 48 8D 0D ?? ?? ?? ?? 8B D3 FF 15 ?? ?? ?? ?? EB ?? 90 8B 05 ?? ?? ?? ?? FF C0 89 05 ?? ?? ?? ?? 48 8B D7 48 8D 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 8B 15
```
- Match RVA: `0x191260`
- Old zxcmodule pattern: `48 89 5C 24 ?? 57 48 83 EC ?? 48 8B F9 FF 15 ?? ?? ?? ?? 8B 15 ?? ?? ?? ?? 48 8B D8 3B C2 74 ?? 45 33 C0 48 8D 0D ?? ?? ?? ?? 8B D3 FF 15 ?? ?? ?? ?? 84 C0 75 ?? F3 90 45 33 C0 48 8D 0D ?? ?? ?? ?? 8B D3 FF 15 ?? ?? ?? ?? EB ?? 90 8B 05 ?? ?? ?? ?? FF C0 89 05 ?? ?? ?? ?? 48 8B D7 48 8D 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 8B 15`
- Note: UPDATED: early register allocation changed (mov ebx,eax; mov rax,[global]; cmp rbx,rax); tail still picks the correct lookup

### 14. CLC_Move_vtable (engine.dll)

```
48 8D 05 ?? ?? ?? ?? 48 C7 44 24 70 00 00 00 00 48 89 44 24 60 E8 ?? ?? ?? ?? 48 8D 4D B0 E8
```
- Match RVA: `0x9c353`
- Resolved target RVA: `0x3a2b68` (target VA = module base + this RVA)
- Old zxcmodule pattern: `48 8D 05 ?? ?? ?? ?? 4C 89 74 24 ?? BE`
- Note: UPDATED: lea rax,[rip+CLC_Move::vftable] inside CL_Move; getAbsAddr() on the match yields the vtable

### 15. CInput_global (client.dll)

```
48 8B 0D ?? ?? ?? ?? 48 8B 01 FF 90 ?? ?? ?? ?? 85 C0 0F 85 ?? ?? ?? ?? E8 ?? ?? ?? ??
```
- Match RVA: `0x72a0c`
- Resolved target RVA: `0x896b90` (target VA = module base + this RVA)
- Kind: `slot`
- Note: resolves to CInput* global pointer (slot 0x896B90 -> CHLInput instance). Old zxcmodule vmt[client][21]+0x3F formula still lands here, but this is direct

### 16. ClientMode_global (client.dll)

```
48 8B 0D ?? ?? ?? ?? 48 8B D3 48 8B 01 FF 50 ?? 84 C0 74 ?? 0F B6 83 ?? ?? ?? ??
```
- Match RVA: `0x1c5eb5`
- Resolved target RVA: `0xa47c88` (target VA = module base + this RVA)
- Kind: `slot`
- Note: resolves to ClientModeShared* global pointer (slot 0xA47C88 -> ClientModeGModNormal instance)

### 17. GlobalVars_global (client.dll)

```
48 8B 05 ?? ?? ?? ?? 44 8B 40 ??
```
- Match RVA: `0x64d47`
- Resolved target RVA: `0x8818f8` (target VA = module base + this RVA)
- Kind: `slot`
- Note: resolves to CGlobalVars* global pointer (slot 0x8818F8 -> engine.dll CGlobalVars instance); zxcmodule zxcmodule layout (double curtime@0x10, double interval_per_tick@0x28) matches live memory

### 18. ViewRender_global (client.dll)

```
48 8B 0D ?? ?? ?? ?? 48 8B 01 FF 90 ?? ?? ?? ?? 48 8B 03 48 8D 54 24 ??
```
- Match RVA: `0x1770b8`
- Resolved target RVA: `0xa38078` (target VA = module base + this RVA)
- Kind: `slot`
- Note: resolves to CViewRender* global pointer (slot 0xA38078 -> CViewRender instance)

### 19. EntityList_global (client.dll)

```
48 8B 0D ?? ?? ?? ?? 48 8D 15 ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 8D 0D ?? ?? ?? ??
```
- Match RVA: `0x54684`
- Resolved target RVA: `0x881f70` (target VA = module base + this RVA)
- Kind: `slot`
- Note: resolves to IClientEntityList*/CClientEntityList* global pointer (slot 0x881F70 -> instance)

### 20. Prediction_global (client.dll)

```
48 8B 0D ?? ?? ?? ?? 48 8B 01 FF 50 ?? 84 C0 74 ?? B2 01
```
- Match RVA: `0xd9ac5`
- Resolved target RVA: `0x8680c8` (target VA = module base + this RVA)
- Kind: `slot`
- Note: resolves to CPrediction*/CGMODPrediction* global pointer (slot 0x8680C8 -> CGMODPrediction instance)

### 21. GameMovement_global (client.dll)

```
48 8B 0D ?? ?? ?? ?? 48 8B D7 4C 8B 05 ?? ?? ?? ??
```
- Match RVA: `0x2b986d`
- Resolved target RVA: `0x896b88` (target VA = module base + this RVA)
- Kind: `slot`
- Note: resolves to IGameMovement*/CHL2GameMovement* global pointer (slot 0x896B88 -> instance)

### 22. CHLClient_instance (client.dll)

```
48 8D 0D ?? ?? ?? ?? E9 ?? ?? ?? ?? CC 40 55
```
- Match RVA: `0x208e13`
- Resolved target RVA: `0x881dc0` (target VA = module base + this RVA)
- Kind: `object`
- Note: resolves directly to the static CHLClient object (0x881DC0); interface pointer = module_base + target_rva (no pointer slot)

### 23. EngineClient_global (engine.dll)

```
48 8B 0D ?? ?? ?? ?? 48 85 C9 75 ?? B0 01
```
- Match RVA: `0x1f540`
- Resolved target RVA: `0x49d3b8` (target VA = module base + this RVA)
- Kind: `slot`
- Note: resolves to IEngineClient*/CEngineClient* global pointer (slot 0x49D3B8 -> engine.dll+0x49D3C0 instance)

### 24. ModelRender_global (engine.dll)

```
48 8B 0D ?? ?? ?? ?? 48 8B 11 FF 52 ?? 48 83 3D ?? ?? ?? ?? 00
```
- Match RVA: `0x113a42`
- Resolved target RVA: `0x4d8078` (target VA = module base + this RVA)
- Kind: `slot`
- Note: resolves to IVModelRender*/CModelRender* global pointer (slot 0x4D8078 -> engine.dll+0x4D8080 instance)

### 25. ModelInfo_global (engine.dll)

```
48 8B 0D ?? ?? ?? ?? 48 8B D0 4C 8B 01 41 FF 50 ?? 44 8B F0 49 8B 85 ?? ?? ?? ??
```
- Match RVA: `0x119e5b`
- Resolved target RVA: `0x4f5380` (target VA = module base + this RVA)
- Kind: `slot`
- Note: resolves to IVModelInfo*/CModelInfoClient* global pointer (slot 0x4F5380 -> engine.dll+0x4F5400 instance)

### 26. EngineTrace_global (engine.dll)

```
48 8B 0D ?? ?? ?? ?? 48 8D 55 ?? F3 0F 11 5C 24 ?? 4C 8D 4D ?? F3 0F 11 64 24 ?? 41 B8 03 40 00 00
```
- Match RVA: `0x2b660`
- Resolved target RVA: `0x4f3bd8` (target VA = module base + this RVA)
- Kind: `slot`
- Note: resolves to IEngineTrace*/CEngineTraceClient* global pointer (slot 0x4F3BD8 -> engine.dll+0x4F3C00 instance)

### 27. Cvar_global (vstdlib.dll)

```
48 8B 0D ?? ?? ?? ?? 48 8B 01 FF 50 ?? B0 01
```
- Match RVA: `0xf074`
- Resolved target RVA: `0xeab88` (target VA = module base + this RVA)
- Kind: `slot`
- Note: resolves to ICvar*/CCvar* global pointer in vstdlib.dll (slot 0xEAB88 -> vstdlib.dll+0x4A020 instance)

### 28. Surface_global (vguimatsurface.dll)

```
48 8B 0D ?? ?? ?? ?? 8B D5 48 8B 01 FF 90 ?? ?? ?? ?? 48 8B F0
```
- Match RVA: `0x117a0`
- Resolved target RVA: `0x147a60` (target VA = module base + this RVA)
- Kind: `slot`
- Note: resolves to ISurface*/CMatSystemSurface* global pointer in vguimatsurface.dll (slot 0x147A60 -> vguimatsurface.dll+0x122BB0 instance)

### 29. Panel_global (vgui2.dll)

```
48 8B 0D ?? ?? ?? ?? 4C 8D 4C 24 ?? 4C 8D 44 24 ?? 48 8B 01
```
- Match RVA: `0xdd4d`
- Resolved target RVA: `0x86b50` (target VA = module base + this RVA)
- Kind: `slot`
- Note: resolves to IPanel*/vgui::VPanelWrapper* global pointer in vgui2.dll (slot 0x86B50 -> vgui2.dll+0x806B0 instance)

### 30. LuaShared_global (lua_shared.dll)

```
48 8B 35 ?? ?? ?? ?? 4C 89 65 ??
```
- Match RVA: `0x13955`
- Resolved target RVA: `0xb2c00` (target VA = module base + this RVA)
- Kind: `slot`
- Note: resolves to ILuaShared*/CLuaShared* global pointer in lua_shared.dll (slot 0xB2C00 -> lua_shared.dll+0xB2C10 instance)
