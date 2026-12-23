# sinewave injector

Standalone x64 injector for `sinewave.dll`, built with the same Sinewave menu framework
(Direct3D 9 + Dear ImGui, Onest fonts, glass panel, cards, rail). The window is exactly the
menu panel (640x546) with a rounded window region, so no background margin surrounds it.
Drag it by the header and use the header buttons to minimize or close it.

## Build

Requirements: CMake 3.21+ and MSVC (Visual Studio Build Tools 2022/2026) with the Windows SDK.
It reuses the vendored ImGui and menu sources from `../client`, so build the client first or
at least keep the repository layout intact.

```bat
build.bat
```

or manually:

```bat
cmake -S . -B build -G "Visual Studio 18 2026" -A x64
cmake --build build --config Release --parallel
```

The result is `build/bin/sinewave_injector.exe` (x64, static CRT). By default it looks for
`sinewave.dll` next to the executable, one directory above it, and then in
`../client/build/bin/sinewave.dll`.

## What is checked before injection

- **Game is running** — enumerates processes and looks for `gmod_win64.exe`. If the process
  has a visible top-level window it is preferred when several helpers share the name. If
  only the 32-bit `gmod.exe` is running, the injector reports a wrong executable and refuses.
- **Architecture** — `IsWow64Process2` confirms the target is a native x64 process.
- **Game version** — hashes the running installation's `garrysmod/bin/win64/client.dll`,
  `bin/win64/engine.dll` and `gmod_win64.exe` (SHA-256 via `bcrypt`) and compares them to the
  supported build `2026-12-14` (the build the client pattern catalog was verified against).
  Files are re-checked when their size or modification time changes, so a Steam update while
  the injector is open flips the status to `Unsupported version`.
- **Selected DLL** — existence, PE32+ header, `AMD64` machine type and `IMAGE_FILE_DLL`.
  The path is resolved to an absolute path before injection.
- **Game modules ready** — the required game modules (`client.dll`, `engine.dll`,
  `vguimatsurface.dll`, `vstdlib.dll`, `vgui2.dll`, `lua_shared.dll`) must be loaded before
  manual or automatic injection is allowed.
- **Already loaded** — the target module list is checked for the DLL's file name.

Injection stays disabled until every check passes. The **Info** tab lists the expected
hashes, quick-start steps and the latest activity; the full log is written to
`%LOCALAPPDATA%\sinewave\injector.log`.

## Injection

`OpenProcess` with the rights needed for remote memory and thread creation, `VirtualAllocEx`
for the UTF-16 path, `WriteProcessMemory`, then `CreateRemoteThread` on `LoadLibraryW`.
After the thread finishes the injector verifies that the module appears in the target's
module list. Errors are shown in the Inject card (access denied suggests running the
injector as administrator).

## Launch & Inject

When Garry's Mod is not running, the main button becomes **Launch & Inject** (enabled once
the selected DLL is valid). It starts the game and injects automatically:

1. Finds Steam through the registry (`SteamPath` / `InstallPath`) and
   `steamapps/libraryfolders.vdf`; asks Steam to launch app `4000` with
   `steam.exe -applaunch 4000 -novid` (falls back to `steam://rungameid/4000`, then to a
   direct `gmod_win64.exe -game garrysmod -novid` launch using the library folders).
2. Polls for `gmod_win64.exe`, verifies the build, and waits until the required game modules
   are loaded plus a 4-second settle period so the client initializes after the game.
3. Injects the DLL automatically and shows the result in the Inject card.

While waiting, the card shows the current stage, **Cancel auto-inject** cancels the pending
action, and the flow times out after 120 seconds (for example if Steam needs attention).
When the game is started outside the injector, the button stays **Inject DLL**.

## Usage

1. Start `sinewave_injector.exe` either before or after Garry's Mod.
2. To launch and inject in one click, keep the default DLL or pick another one with
   **Browse files** / drag-and-drop, then press **Launch & Inject**.
3. If Garry's Mod is already running, wait for **Running** and **Supported version** and
   press **Inject DLL**.
4. In game, press `INSERT` to open the Sinewave menu.

## Updating the supported build

When Garry's Mod updates, regenerate the patterns in `../scanner`, rebuild the client, then
update `kSupportedBuild`, `kSupportedBuildAscii` and the SHA-256 values in `src/game.hpp` to
the new files and rebuild the injector.
