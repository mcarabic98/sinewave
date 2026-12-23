# sinewave client

Internal x64 client base for Garry's Mod (Source 2013 / `gmod_win64.exe`), written in C++20.
The DLL resolves the game interfaces from the pattern catalog in `../scanner`, installs a
Direct3D 9 overlay with Dear ImGui, exposes a hook manager (MinHook), a JSON config and a
feature registry. New features plug into this base without touching the bootstrap code.

## Third-party libraries (`third_party/`)

| Library | Version / source | Purpose |
|---|---|---|
| Dear ImGui | `v1.93.1-docking` (`ocornut/imgui`) | overlay rendering, DX9 + Win32 backends |
| MinHook | `master` (`TsudaKageyu/minhook`) | x64 detours (overlay + future game hooks) |
| nlohmann/json | `3.12.0` single header | config storage |
| stb_image | single header (`nothings/stb`) | decoding embedded PNG menu icons/logo |

They are vendored under `third_party/`; no network access is required to build.

## Build

Requirements: CMake 3.21+ and MSVC (Visual Studio Build Tools 2022/2026) with the Windows SDK.

```bat
build.bat
```

or manually:

```bat
cmake -S . -B build -G "Visual Studio 18 2026" -A x64
cmake --build build --config Release --parallel
```

The result is `build/bin/sinewave.dll` (x64, static CRT, exports `SinewaveShutdown` and
`SinewaveVersion`).

## Runtime layout

- **Log file:** `%LOCALAPPDATA%\sinewave\client.log`
- **Config file:** `%LOCALAPPDATA%\sinewave\config.json`
- **Menu:** the integrated **Sinewave** menu, adapted to the
  client's Direct3D 9 overlay. `INSERT` (configurable in Settings) toggles it.
  Pages: **Aimbot**, **ESP**, **Movement**, **Configs**, **Settings**. The backdrop
  blur is a D3D9 dual-Kawase implementation (falls back to solid glass if the shader
  pipeline cannot be created).

### Bunny hop (Movement → Jump)

Auto-jumps while Space is held. Hooks `ClientMode::CreateMove` (ClientModeGModNormal
vtable +0xA8) before movement processing:

- **Normal** — jumps on every landing with no delay (airborne `IN_JUMP` is cleared so
  the landing edge is always fresh).
- **Legit** — waits 2 grounded ticks (~30 ms at 66 Hz) after each landing before
  pressing jump again.
- **Disable in noclip** — skipped while the local player's `m_MoveType` (byte @ 0x1FC,
  written by the `movetype` netvar proxy) is `MOVETYPE_NOCLIP` (8).
- **Disable in vehicle** — skipped while `DT_BasePlayer.m_hVehicle` holds a valid handle.

Netvar offsets are resolved at startup from `CHLClient::GetAllClasses` (verified live:
`DT_BasePlayer.m_fFlags = 0x450`, `DT_BasePlayer.m_hVehicle = 0x2CB0`). The local
player pointer is decoded from the getter called by `ClientModeGModNormal::CreateMove`.

### Triggerbot (Aimbot → Triggerbot)

Attacks automatically when the crosshair ray intersects a valid target. It hooks
`ClientMode::CreateMove` and sets `IN_ATTACK` (button bit 0) in `CUserCmd::buttons`.

- **Attack targets** — **Players** (`CGMOD_Player`, excluding bookkeeping entities such as
  `CPlayerResource`) and/or **NPCs** (`*npc*` / NextBot network classes).
- **Delay** — 0–1000 ms between attacks. At 0 ms the next attack is allowed on the next
  tick; each attack still uses a one-tick press and one-tick release in tap mode.
- **Hold on automatic weapons** — keeps `IN_ATTACK` held while the target stays valid.
  When disabled, the triggerbot taps the attack button (one tick on, one tick off) and
  repeats after the configured delay.
- **Smart melee range** — for melee weapons the ray is limited to the weapon's reach
  instead of the 8192-unit hitscan range. The active weapon's class and `HoldType` are read
  from the client Lua state (`GetClass()`, `GetHoldType()`), falling back to
  `DT_WeaponSWEP.m_strHoldType`. Reaches: fists 48, knives 65, chainsaw 80, generic melee
  (crowbar/stunstick/bat/etc.) 75, swords/axes 95, polearms 120.
- **Do not attack** — **Teammates** (equal `m_iTeamNum`, skipped when the local team is
  unassigned 1001, spectator 1002, or 0), **Immortals** (`m_takedamage <= 1`), **Noclip**
  (`m_MoveType == 8`), **Admins** (`Player:IsAdmin()` queried through the client GMod Lua
  interface, cached for 2 s).

Targeting casts a ray from `m_vecOrigin + m_vecViewOffset` along the current view angles and
tests it against each candidate's collision AABB (`DT_CollisionProperty`; player hull
fallback `(-16,-16,0)..(16,16,72)`), choosing the closest intersection. Dead entities
(`m_iHealth <= 0`, and `m_lifeState != 0` for players) are ignored. The triggerbot releases
its target and clears timers while the menu is open or the feature is disabled.

### ESP (ESP page)

Renders projected 2D/3D boxes and labels over players and NPCs. Entity data is gathered on
the game main thread from `CreateMove` (so client Lua calls never touch the render hook
thread) into a double-buffered target list protected by a mutex, then drawn in the D3D9
overlay pass without flicker or frame-to-frame corruption.

- **Show** — filter targets by **Players** (`CGMOD_Player`) and/or **NPCs**
  (`*npc*` / NextBot classes).
- **Box mode** — **2D Full** (complete rectangle), **2D Corners** (corner brackets) or
  **3D** (12-edge wireframe box rotated by the entity's `m_angRotation` yaw). Projection uses
  `IVEngineClient::WorldToScreenMatrix()` (vtable slot 36).
- **Box / Outline / Filled box / Photo fill** — box color, optional `Outline` toggle with
  its own color (drawn behind both 2D and 3D box edges), solid fill and photo fill. Photo fill
  uses the embedded default photo (the attached green-cat sticker) when the photos folder is
  empty, or loads custom `.png` / `.jpg` / `.jpeg` images (up to 64) from
  `%LOCALAPPDATA%\sinewave\esp_photos`. **Open folder** opens that directory and **Reload**
  rescans it; entities pick a photo by entity index.
- **Dormant players** — keeps rendering entities whose `Entity:IsDormant()` is true, using
  the last non-dormant snapshot (origin, bounds, health, armor, name, weapon).
- **Thin box** — tightens 2D boxes to 75% width / 95% height and enforces a 9×18 minimum,
  matching RijiN's player ESP so boxes hug the model and stay visible at long range.
- **Bars** — separate vertical **health** bar (`m_iHealth` / `m_iMaxHealth`) and **armor**
  bar (`Player:Armor()`), with independent colors; **HP color by value** tints the health
  bar green / yellow / orange / red by remaining fraction, and **Bar ticks** overlays 5 or 10
  divisions; **Team check** skips teammates when the local team is meaningful (GMod
  unassigned 1001 / spectator 1002 / 0 are ignored).
- **Text** — **Name** (`Entity:GetName()` then `Player:Nick()`), **Distance** (meters,
  unit scale 0.0254), **Weapon** (`GetPrintName()` localized through
  `language.GetPhrase()`, falling back to the class name), **Health** and **Armor**.
  **Text outline** switches labels between an 8-direction outline (RijiN style) and a plain
  shadow.
- **Flags** — stack of status tags anchored to the right side of the box (draggable in the
  preview): **STAFF** (`GetUserGroup` in admin/superadmin/moderator/owner/coowner/developer/
  headadmin/trialadmin/manager), **GOD MODE** (`FL_GODMODE` or `HasGodMode()`), **DEMI-GOD**
  (health > 1000), **NOCLIP** (`MoveType == MOVETYPE_NOCLIP`, hidden in vehicles),
  **IN VEHICLE** (players only, `m_hVehicle`), **ON FIRE** (`FL_ONFIRE` / `m_bOnFire`),
  **FROZEN** (`FL_FROZEN` / `FL_ATCONTROLS`). Flags come from the client Lua entity
  (`GetFlags()`, 500 ms cache) with a memory fallback; GMod64 uses shifted values
  (`FL_FROZEN = 1<<6`, `FL_ATCONTROLS = 1<<7`, `FL_GODMODE = 1<<15`, `FL_ONFIRE = 1<<28`).
- **Max distance** — `No limit` at the left end of the slider, otherwise 5–20000 m on a
  logarithmic scale for usable control at short ranges.
- **Target tracking** — boxes use the client-side interpolated `C_BaseEntity` origin
  (`+0x31C`), not the latest raw netvar origin, so the box follows the rendered model while
  moving. Label anchors outside the box use the preview reference box size (82×130) instead
  of scaling with a small distant box, so labels keep constant spacing and do not collapse
  on top of each other.
- **ESP Preview** — a live client-side `DModelPanel` renders `male_07` behind the menu (as a
  mouse/keyboard-disabled popup so it also shows above GMod's Q spawn menu); the panel
  region is captured from the backbuffer into an opaque X8 texture and drawn inside the
  preview card. Text labels and both bars can be dragged with the mouse inside the preview
  and are clamped to the preview viewport. Their normalized box-relative anchors
  (`pos_name`, `pos_distance`, `pos_weapon`, `pos_health_text`, `pos_armor_text`,
  `pos_health_bar`, `pos_armor_bar`, `pos_flags`) are shared with the in-game ESP, so the
  layout edited in the preview is the layout used on screen. The VGUI model panel is hidden
  immediately when the menu closes, when ESP page is not active, or when the preview is
  scrolled out of view.

### Aimbot (Aimbot page)

Raytrace aimbot driven from `ClientMode::CreateMove`, using `EngineTraceClient->TraceRay`
(vtable slot 4) for visibility and the live entity list for candidates.

- **Aim key / FOV / Smoothing** — configurable key + hold/toggle/always mode, screen-space
  pixel FOV, and curve smoothing (ease-out interpolation + optional lateral bend).
- **Hitboxes / Priority / Max distance / Visibility / Team check** — head/chest/arms/legs
  points derived from the collision bounds; priority by crosshair, distance or health.
- **No recoil** — subtracts the local player's `m_vecPunchAngle` from `cmd->viewangles`
  while firing.
- **No spread** — for HL2 (`weapon_ar2`, `weapon_smg1`, `weapon_shotgun`, `weapon_pistol`,
  `weapon_357`) and M9K SWEPs (`m9k_*`, using Lua `GetTable().Primary.Spread` /
  `IronAccuracy`), reseeds the vstdlib RNG with the command seed and cancels the random
  cone offset on the command angles.
- **Projectile lead** — ballistic solver for crossbow, HL2 RPG, M9K launchers
  (RPG7/M202/Davy/M79/EX41/Matador/Milkor) and thrown harpoons, with target-velocity
  iteration and gravity drop compensation.
- **Humanize (curves)** — ease-out approach with a configurable sine bend.
- **Silent aim** — writes the aim angles into `CUserCmd` only on firing ticks and keeps
  the user's real camera angles via the `EngineClient::SetViewAngles` detour; movement is
  rebased so holding WASD does not change direction.
- **Backtrack** — keeps a short per-player origin/velocity history and sets the command
  tick count to the chosen historical simulation time (window configurable 20–200 ms).

### Visuals page

- **Watermark** — draggable while the menu is open; FPS, ping (engine net channel
  average latency), server name (`GetHostName`), nickname (`LocalPlayer():Nick()` with
  Cyrillic font fallback) and local time.
- **Crosshair** — Cross / Dot / Circle / Cross + dot, size, gap, thickness, outline,
  color, optional hiding of the game crosshair (`crosshair 0`).
- **Keystrokes** — draggable WASD + Space + LMB/RMB overlay with scale and mouse toggle.
- **FOV** — world FOV and separate viewmodel FOV applied after the original
  `CViewRender::OverrideView` runs so the engine cannot overwrite them.
- **Fullbright** — sets `mat_fullbright` directly through the ConVar interface
  (`ICvar::FindVar` slot 13) and restores the original value.
- **Effects** — jump circle (world-projected expanding ring on jump), kill effect
  (expanding ring + KILL text when a tracked entity dies while attacking), target HUD
  (name, HP/AP bars, distance, weapon of the entity under the crosshair).
- **Minimap** — parses the current map's Source BSP v20 (planes/vertices/edges/surfedges/
  faces, 16-byte lump directory) and draws nearby wall edges, players/NPCs/entities and the
  local player arrow; size, world range, rotate-with-view, geometry/entity toggles.

### Chams, Xray (ESP page)

Chams are implemented through the client GMod Lua state driven from `CreateMove`: a
persistent `PostDrawOpaqueRenderables` hook creates a `VertexLitGeneric` material and
draws a flat-color overlay with `render.MaterialOverride` + `SetColorModulation` +
`SetBlend` + `Entity:DrawModel()`. Original models are never hidden, so their animation,
bones and interpolation stay intact. Viewmodels and player hands use the same material
through `PreDrawViewModel` / `PreDrawPlayerHands` (reset in the matching `Post*` hooks).
Viewmodel classes are excluded from the entity list.

- **Chams** — flat color override for players, NPCs, other entities and own viewmodel/hands.
- **Xray** — real semi-transparent world walls with 5–100% wall opacity: the render view
  alternates `r_drawopaqueworld` between opaque and hidden passes, captures both
  full-screen frames into D3D9 render-target textures and composites the opaque world over
  the see-through frame with the configured alpha. It does not recolor players/NPCs.

### Misc page, camera and movement

- **Thirdperson / Freecam** — camera offsets applied after the original `OverrideView`;
  a GMod Lua `ShouldDrawLocalPlayer` hook keeps the local player model visible and
  `PreDrawViewModel` hides the first-person viewmodel. Freecam uses WASD/Space/Ctrl/Shift
  and freezes player movement input; thirdperson supports camera collision.
- **Autostrafe** (Movement page) — Legit / Normal / Rage modes. Uses the Source 30 u/s air
  acceleration target angle (`asin(30 / speed)`), gentle vs. fast view correction, keeps
  forward movement, and lets Rage choose the strafe direction automatically.
- **Notifications** — feed for screenshot attempts (`is_taking_screenshot`), damage dealt
  to targets and damage taken, kills, deaths and spectators (observer mode/target netvars).
- **Screengrab bypass** — hides the overlay while the engine screenshot flag is set,
  skips chams/xray application and camera overrides during engine screenshots, and wraps
  client Lua `render.Capture` to temporarily disable chams around Lua capture calls.
- **Array list** — can be disabled, with details/scale/opacity controls and a position reset.
- **Minimap** — only players, NPCs and prop/vehicle entities are plotted; service entities
  are ignored.
- **Binds** — each module has its own bind (hold/toggle/always) inside its own card; the
  optional **Bind list HUD** shows modules that have a key bound. All modules start disabled.

### Bug fixes in this pass

- **Menu camera drift** — game hooks are installed lazily and retried every 500 ms;
  `ClientMode_global` / `ViewRender_global` slots are re-dereferenced when they become
  non-null after injection in the main menu. `menu_open_` is atomic, mirrored immediately
  from `gui::set_open_state`, starts true until the first ImGui frame, and camera
  overrides are skipped while the menu is open.
- **Blur glow at 2–4** — the blur/preview capture callbacks are queued before ESP/HUD
  geometry, `draw::frosted` draws the blurred scene first and tints over it (no raw
  backbuffer leak at the rounded AA edge), and blur targets are rebuilt immediately when
  the strength slider changes.
- **ESP preview** — drag positions snap to preset anchors (top/bottom/left/right layouts
  and bar positions), the preview card draws its own dark gradient/grid background when
  the live model is not ready, the VGUI model panel paints an opaque background itself,
  and capture coordinates are scaled from ImGui display space to backbuffer pixels.
- **Cyrillic text** — the embedded Onest font files now contain full Latin + Cyrillic
  static weights, so the menu and every HUD module use the same font (no system fallback).
- **Aimbot crash** — the GMod trace filter needs the extra third virtual slot, and
  `ICvar::FindVar` uses slot 13 (not 17), fixing trace/spread/cvar reads.
- **ESP latency** — target positions, health and bounds are refreshed on the render frame
  right before drawing (`Esp::update_live`), and candidate/Lua caches are refreshed faster.
- **Preview lag** — while the preview card is moving, the live VGUI panel is hidden and
  the last captured frame moves with ImGui at full frame rate.
- **Minimap service entities** — only player/NPC/prop classes are tracked.

### Array list

Enabled features are listed in the top-right corner of the screen with compact state
details built from the live menu values each frame: **Aimbot** (key and FOV),
**Triggerbot** (targets, delay, hold mode; disabled by default), **Bhop**
(`Normal` / `Legit`), **Speedhack** (percentage), **Noclip** (speed), **Sprint**,
**Player ESP** (box mode and photo fill) and **Text** (selected label fields). The list uses
the same frosted backdrop blur, glass opacity and blur strength as the main menu (the
backbuffer blur capture also runs while the menu is closed whenever the list is visible).
While the menu is open the list can be dragged with the mouse and stays clamped on screen.
Disabling a feature removes its row immediately, including while the menu is open.

### Input while the menu is open

- The menu uses the real hardware cursor, so the cursor moves smoothly regardless of the
  game's frame rate. The cursor is not confined to the game window and may leave it freely;
  the game's `SetCursorPos` recentering calls are dropped while the menu is open, and a
  `SetCursor` detour keeps the cursor shape ImGui requested (arrow / hand / text) instead
  of letting the game reset it. The game does not receive mouse messages or raw input while
  the menu is open; ImGui gets `WM_MOUSEMOVE` and mouse buttons through the WndProc hook,
  while the global cursor position is sampled every frame (and before button messages) so
  the menu keeps tracking the cursor when it leaves and re-enters the window.
- The menu is modal: `ClientMode::CreateMove` zeroes movement/buttons and freezes
  `viewangles`, and an `EngineClient::SetViewAngles` detour drops view-angle updates while
  the menu is open. Keyboard/text input comes through WndProc.
- The panel's frosted-glass pass renders its blur levels with alpha writes enabled (the
  game may leave `D3DRS_COLORWRITEENABLE` at RGB only, which made the blurred texture
  transparent), and the overlay draw disables `D3DRS_SRGBWRITEENABLE` while ImGui renders
  (Source leaves sRGB framebuffer writes enabled in-game, which washed the menu out in
  match/level scenes). Glass opacity and blur strength are adjustable in Settings.
- When the menu closes in a captured game session, the cursor is put back at its pre-menu
  position so Source does not apply the menu's mouse movement as a one-time camera turn.

On injection the client:

1. Loads the config and initializes MinHook.
2. Scans every loaded module with the 30 patterns from `scanner/` (via the generated
   `src/core/patterns_catalog.hpp`) and resolves interfaces/functions in `sdk::Context`.
   Slot patterns are dereferenced; object/vtable/variable patterns keep the target address.
3. Creates a temporary D3D9 device, hooks `IDirect3DDevice9::EndScene` (vtable +42) and
   `Reset` (vtable +16) with MinHook, then releases the dummy device.
4. On the first `EndScene` initializes ImGui (Win32 + DX9) and the Sinewave menu (embedded
   Onest fonts, PNG icons/logo, DX9 blur), hooks the game WNDPROC, and renders the menu
   and enabled features every frame.

## Source map

```
src/
  dllmain.cpp              DLL entry, init thread, shutdown export
  core/
    log.*                  file + OutputDebugString logger
    module.*               PEB module enumeration, readability checks
    pattern.*              IDA-signature parser/scanner, rip-relative resolver, PatternStore
    patterns_catalog.hpp   generated from scanner/patterns_report.json
    hooks.*                MinHook wrapper with named hooks
    config.*               dotted-key JSON config
  sdk/
    context.*              resolved Interfaces/Functions table (pattern -> pointer)
    netvars.*              RecvTable/RecvProp parser (CHLClient::GetAllClasses)
    entity.*               Entity field helpers (flags, move type, vehicle, health, team,
                           bounds, weapon handle, hold type)
    entity_list.*          CClientEntityList wrapper (network class names, handles)
    gmod_lua.*             client GMod Lua queries (admin status, active weapon info)
    usercmd.hpp            CUserCmd layout + in_buttons / flags / MoveType values
    math.hpp               Vector/Vector2/QAngle/Matrix3x4
    vcall.hpp              virtual-call helper
  render/
    overlay.*              D3D9 EndScene/Reset hooks, ImGui init, WNDPROC, hardware cursor hooks, ClipCursor
  sinewave/                 integrated Sinewave menu (adapted to D3D9):
    app/                   gui.cpp (menu shell/state), arraylist (active feature HUD), config_service
    core/                  texture (DX9), blur_renderer (DX9 dual Kawase), asset_path
    helpers/               widgets, popups, dropdowns, color picker, text field, fonts, icons
    pages/                 aimbot, esp (boxes/bars/text/range/photos), movement, configs, settings
    theme/                 colors, layout, animations, config
    data/                  embedded Onest fonts, PNG icons, logo, default ESP photo
  features/
    bhop.*                 Normal/Legit auto-jump module (CreateMove logic)
    esp.*                  Player/NPC ESP (boxes, bars, labels, dormant snapshots, photo fill)
    triggerbot.*           Crosshair triggerbot (targeting, delay, hold, melee reach, ignore rules)
    feature.*              Feature base class + FeatureManager (hotkeys, config, tick)
    registry.*             register_builtin_features(): add new features here
  hooks/
    game_hooks.*           ClientMode::CreateMove + EngineClient::SetViewAngles detours, local player slot
```

## Adding a feature

1. Values edited in the menu are available through `gui::features()` (aimbot/esp/movement
   page states), `gui::settings()`, and `gui::configs()`; menu open state is `gui::is_open()`.
2. For base feature callbacks derive from `features::Feature` and register it in
   `features::register_builtin_features()`:
   `FeatureManager::instance().add<MyFeature>();` (`on_frame` runs inside the ImGui frame).
3. Add source files to `SINEWAVE_SOURCES` in `CMakeLists.txt`.
4. For game detours use `core::HookManager::instance().add<Fn>(name, target, detour)` with
   the target from `sdk::Context::instance().functions()` (or keep them in `game_hooks.cpp`).

## Updating patterns

Patterns live in `../scanner` (`patterns_report.json` / `gmod_patterns.hpp`). When the scanner
catalog is regenerated, rebuild the client catalog with:

```bat
py -3 tools\generate_patterns.py
```

The generator maps every entry to `Entry`, `Slot`, `Object`, `Variable` or `VTable` and embeds
the reference RVAs for diagnostics only; runtime resolution always scans signatures. If the
game updates, the log reports when a signature matches at a different RVA or fails, and the
startup log lists the resolved address of every pattern.
