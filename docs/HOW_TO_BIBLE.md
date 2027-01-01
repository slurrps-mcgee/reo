# How To Bible: how RE: Outbreak Enhanced works

Last reviewed 2026-12-21. Start here: this guide explains how RE: Outbreak Enhanced is built, packaged, released and updated, where each part lives in the repository, and how to add a new feature from start to release.

## Contents

- [1. Overview](#1-overview)
- [2. Repository map](#2-repository-map)
- [3. How the game is built from source](#3-how-the-game-is-built-from-source)
  - [The build script](#the-build-script)
  - [What the launcher does on import](#what-the-launcher-does-on-import)
  - [Example: build locally on Linux](#example-build-locally-on-linux)
- [4. The launcher](#4-the-launcher)
  - [Two layers](#two-layers)
  - [Pages and their code](#pages-and-their-code)
  - [Where the player’s data lives](#where-the-players-data-lives)
  - [How settings reach the game](#how-settings-reach-the-game)
- [5. How new features get into the game](#5-how-new-features-get-into-the-game)
  - [The key idea: every game function sits in a table](#the-key-idea-every-game-function-sits-in-a-table)
  - [Example 1: Partner chatter, a wrapper](#example-1-partner-chatter-a-wrapper)
  - [Example 2: Modern controls, changing the input the game reads](#example-2-modern-controls-changing-the-input-the-game-reads)
  - [Example 3: Modern camera, a native replacement](#example-3-modern-camera-a-native-replacement)
  - [Where hooks are switched on: the bootstrap](#where-hooks-are-switched-on-the-bootstrap)
  - [What it takes for a hook to run](#what-it-takes-for-a-hook-to-run)
  - [Routes that skip the bootstrap](#routes-that-skip-the-bootstrap)
  - [Rules every hook follows](#rules-every-hook-follows)
  - [Recipe: a new in-game feature](#recipe-a-new-in-game-feature)
- [6. Releases and CI](#6-releases-and-ci)
  - [Prepare release inputs](#prepare-release-inputs)
  - [Jobs, in order](#jobs-in-order)
  - [What a release zip holds](#what-a-release-zip-holds)
- [7. In-launcher updates](#7-in-launcher-updates)
  - [Step by step](#step-by-step)
  - [What can update](#what-can-update)
  - [Example: what the launcher reads](#example-what-the-launcher-reads)
- [8. Asset packs, texture packs and mods](#8-asset-packs-texture-packs-and-mods)
  - [Example: a translation pack](#example-a-translation-pack)
- [9. How to add new features](#9-how-to-add-new-features)
  - [The general workflow](#the-general-workflow)
  - [Example A: a setting the game reads (Partner chatter)](#example-a-a-setting-the-game-reads-partner-chatter)
  - [Example B: a launcher-only feature (Patch notes)](#example-b-a-launcher-only-feature-patch-notes)
  - [Example C: a gameplay feature (File #1 first)](#example-c-a-gameplay-feature-file-1-first)
  - [Example D: a release or CI change](#example-d-a-release-or-ci-change)
  - [Commands to run before a pull request](#commands-to-run-before-a-pull-request)
  - [Docs checklist](#docs-checklist)
- [10. Making a release](#10-making-a-release)
- [11. Troubleshooting and quick reference](#11-troubleshooting-and-quick-reference)
  - [Common problems](#common-problems)
  - [Quick reference](#quick-reference)

## 1. Overview

RE: Outbreak Enhanced turns the player’s own PS2 disc of Resident Evil Outbreak into a native PC game, compiled on the player’s computer. Nothing from the game itself is ever shipped: a release holds only the launcher and the project’s source code, and the launcher compiles the game from the player’s ISO.

The project is a fork of [Ninjacornix/reo](https://github.com/Ninjacornix/reo), with online improvements from [igorgum/reo](https://github.com/igorgum/reo). Releases, update checks and downloads come from [slurrps-mcgee/reo](https://github.com/slurrps-mcgee/reo).

The whole flow has five stages:

1. **Release.** A maintainer runs the Release workflow on GitHub. It builds the launcher for Windows and Linux, checks that the game still compiles from source on both, and publishes one zip per platform.
2. **Install.** The player unzips `RE-Outbreak-Enhanced-<OS>-<version>.zip` and opens the launcher.
3. **Import.** In **Game files** the player picks their ISO. The launcher checks it is the supported disc (File #1, NTSC-U v2.00, SLUS-20765), extracts the game’s files, then compiles the game from the bundled source.
4. **Play.** The launcher starts the compiled game and passes it the player’s settings (graphics, controls, camera, mods, texture packs).
5. **Update.** **Check for updates** reads the project’s GitHub releases. A newer version is downloaded, verified and installed over the launcher, which restarts. Settings, saves and the imported game are kept.

Platforms: Windows x64 and Linux x64 ship today. macOS is on hold. File #1 is the supported game; File #2 features are ported later.

## 2. Repository map

The repository splits into the game (what runs when you press Play), the launcher (the app the player opens), and the tools that build, test and release both.

| Folder | What lives there | Examples |
| --- | --- | --- |
| `game/` | The PC game’s own native code: hand-written replacements for game systems, and parsers for the game’s file formats | `game/native/` (audio, actors, AI, rendering helpers), `game/formats/` (AFS archives, AMO models, NBD and RDT files) |
| `runtime/` | The PS2 runtime the compiled game runs on: graphics, audio, input, memory cards, disc reads, mods | `runtime/gs/`, `runtime/spu2/`, `runtime/input/modern_settings.h` (in-game Modern settings panel), `runtime/mods/` (randomizers), `runtime/assets/` (asset pak reads) |
| `recomp/` | Settings that tell PS2Recomp how to turn the game’s PS2 code into C++, plus hand-written overrides | `recomp/config/outbreak.toml`, `recomp/overrides/` |
| `network/` | Online play: lobby, DNAS, the game server | `network/server/`, `network/lobby/` |
| `src/` | The game executable’s entry point and config | `src/main.cpp`, `src/config.cpp` |
| `launcher/` | The launcher. Files directly in `launcher/` are shared logic; `desktop/` is the window | `Updates*.cs`, `SourceGameBuild.cs`, `TexturePacks.cs`, `AssetPaks.cs`, `desktop/MainWindow.*.cs`, `desktop/Views/Shell.axaml` |
| `launcher/cross-tests/` | The launcher’s test runner (over 2,100 checks) | `Program.cs`, `LinuxUpdateTests.cs` |
| `tools/` | Build scripts, release packaging, CI scripts and many checkers | `tools/linux/build.py`, `tools/windows/build.py`, `tools/release/release.py`, `tools/ci/windows.ps1`, `tools/assets/pack_assets.py` |
| `third_party/` | Pinned outside projects, such as PS2Recomp | `third_party/PS2Recomp` |
| `.github/workflows/` | GitHub Actions: validation, build checks, the release | `release.yml`, `linux-validation.yml` |
| `docs/` | Feature and development documentation | `docs/LINUX.md`, `docs/CI.md`, `docs/MODDING.md`, `docs/development/CHANGES.md` |
| Top level | Player-facing documents | `README.md`, `REQUIREMENTS.md`, `PATCH_NOTES.md`, `CHANGELOG.md` |

The launcher is written in C# (.NET 10, Avalonia for the window). The game, runtime and network code are C++ built with CMake and Ninja. Build and release tools are Python, with one PowerShell script for Windows CI.

## 3. How the game is built from source

The game is static recompilation: PS2Recomp reads the game’s PS2 program (the ELF on the disc) and writes equivalent C++, which is compiled together with the project’s own runtime and native code into a PC executable. Because the generated code comes from the player’s disc, it is made on the player’s computer and never committed or shipped.

### The build script

One Python script per platform does the whole job: `tools/linux/build.py` and `tools/windows/build.py`. Run with a disc, it:

1. Fetches the pinned dependencies (PS2Recomp, paraLLEl-GS graphics, ELFIO, toml11, and raylib, fmt and rabbitizer for PS2Recomp’s CMake, `FETCHED`) and applies the project’s patches to them. Each is fetched at its pinned commit only, without history (`fetch_pinned` in `tools/macos/build.py`, submodules with `--depth 1`); raylib’s history alone was about 400 MB.
2. Imports the ISO: extracts the ELF and the game’s data files into `build-<os>/imports/`, once. In a git worktree, `disc_imports` uses the main checkout’s copy instead, and the launcher’s runtime checks play from that same copy (`DiscImport.BuildImport`). With `--disc` it imports nothing and reads a copy that is already imported (`imported_disc`: the ELF must hash right and the `BIN` folder be there); the launcher passes its own copy in a release package. The build reads only the ELF and `BIN` from the disc.
3. Runs PS2Recomp with `recomp/config/outbreak.toml` to generate C++ from the ELF, then reconstructs VU microcode and applies source recipes.
4. Builds the graphics library and the native gameplay libraries in `game/native/`.
5. Compiles and links the game (`reo_recomp`) with CMake and Ninja into `build-linux/` or `build-windows/`. `choose_jobs` in `tools/linux/build.py` (shared by the Windows script) runs one compile job per thread but two, and fewer when free memory is short (about 1.5 GB a job, 2 GB left free), and prints the number; `--jobs` overrides it.
6. Writes `native-build.json`, which the launcher reads to find the finished game.

`--check` runs everything that needs no disc: the recompiler, the graphics library and the native libraries. CI uses it to prove the source still compiles on each platform without any game data.

### What the launcher does on import

`launcher/SourceGameBuild.cs` drives the build from the launcher:

- A release package carries the source beside the launcher: `game-source.zip` on Linux, `build-inputs.zip` on Windows.
- `PrepareSource` unpacks it into the data folder under `src/<hash>/` (Linux: `game-source/<hash>/`), keyed by the archive’s SHA-256, so a new release gets a fresh copy. After that copy builds, `RemoveOlderSources` deletes the older releases’ copies.
- `StampUnpacked` sets every unpacked file to the current time. Zip files store local times with no time zone, and files dated in the future made Ninja think the build was never finished.
- `Build` runs the platform’s `build.py` against the player’s ISO and turns Ninja’s `[12/3400]` lines into the progress bar. The full log goes to `build-<os>/launcher-build.log`. In a release package it passes `--disc` with the launcher’s own disc copy (`SourceGameBuild.Arguments`, `ImportedData`), so the build makes no second 4 GB copy; a checkout keeps its own.
- The build lives in that unpacked source: `build-windows/` or `build-linux/`, with the program at `game/recomp/reo_recomp(.exe)` and the record `native-build.json`, about 1.3 GB in all (Windows also keeps its downloaded tools in `build-windows/tools/` and Python in `data/tools/`, and runs a copy of the program from `data/game-cache/`). The README's [Where Build game puts the game](../README.md#where-build-game-puts-the-game) is the player-facing table.
- On Windows the data folder path must be 150 characters or fewer, because Windows refuses programs in paths over 259 characters.

A Linux source checkout builds in place; a Windows checkout keeps its Visual Studio build (see `docs/BUILDING.md`).

### Example: build locally on Linux

```bash
# No disc needed: proves the source compiles (what CI runs)
python3 tools/linux/build.py --check

# Full build from your own ISO
python3 tools/linux/build.py --iso "/path/to/Outbreak File 1.iso"
```

Check `python3 tools/linux/build.py --help` for the exact options; the requirements are in `REQUIREMENTS.md` and `docs/LINUX.md`.

## 4. The launcher

The launcher is a .NET 10 app with an Avalonia window. It imports the disc, compiles the game, holds every setting, starts the game with those settings, and installs updates.

### Two layers

| Layer | Where | What it holds | Tested by |
| --- | --- | --- | --- |
| Core logic | Files directly in `launcher/` and `launcher/shared/`, built by `launcher/shared/Reo.Launcher.Core.csproj` | Settings, disc checks, import, source build, game start, mods, texture packs, updates. No window code, so it runs in tests on any OS | `launcher/cross-tests/` (`dotnet run --project launcher/cross-tests -c Release`) |
| Window | `launcher/desktop/`, built by `Reo.Launcher.Desktop.csproj` | The pages and controls: `Views/Shell.axaml` (layout), one `MainWindow.<Page>.cs` per page, `Controls/` (3D cases, discs, video) | `--headless-check <folder>`: opens every page without a screen, runs 346 checks and saves a screenshot of each page |

Keep logic in the core layer and keep `desktop/` thin: anything in the core layer can be tested on Linux in seconds.

### Pages and their code

| Page | Window code | Core logic |
| --- | --- | --- |
| Play | `MainWindow.Games.cs`, `Controls/GameCaseView.cs`, `CaseRaster.cs` | `GameSession.cs`, `GameCatalog.cs`, `GameArtwork.cs` |
| Graphics | `MainWindow.Graphics.cs` | `GraphicsOptions.cs`, `DisplayOptions.cs` |
| Audio | `MainWindow.Audio.cs` | `AudioMixer.cs`, `AudioOutputs.cs` |
| Game options, Controls | `MainWindow.Settings.cs`, `MainWindow.ControlLayout.cs`, `MainWindow.ModernCamera.cs` | `Settings.cs`, `ControlLayout.cs`, `ModernCamera.cs`, `LiveSettings.cs` |
| Save games | `MainWindow.MemoryCards.cs` | `MemoryCards.cs` |
| Co-op | `MainWindow.Online.cs` | `OnlineOptions.cs`, `HostedServer.cs`, `LanDiscovery.cs` |
| Mods | `MainWindow.Mods.cs` | `Mods.cs`, `AssetPaks.cs`, `ModConfiguration.cs` |
| Cheats | `MainWindow.Cheats.cs` | `Cheats.cs` |
| Texture packs | `MainWindow.TexturePacks.cs` | `TexturePacks.cs` |
| Game files | `MainWindow.Import.cs` | `DiscImport.cs`, `DiscValidation.cs`, `SourceGameBuild.cs`, `GamePaks.cs` |
| Launcher | `MainWindow.Launcher.cs`, `MainWindow.Storage.cs` | `Storage.cs` |
| Patch notes, Check for updates | `MainWindow.PatchNotes.cs`, `MainWindow.Updates.cs` | `PatchNotes.cs`, `Updates*.cs`, `UpdateWorker.cs` |
| Controller navigation (every page) | `MainWindow.GamepadNavigation.cs` | `GamepadNavigator.cs`, `Controller.NavigationState()` in `InputDevices.cs` |

Every page works with a controller: `MainWindow.GamepadNavigation.cs` reads all connected pads
each `Tick` and moves the focus to the nearest control in the pushed direction
(`GamepadNavigator.Nearest`); A presses the focused control through its automation provider, so
a new control needs nothing extra as long as it is focusable and a tab stop.

### Where the player’s data lives

`launcher/shared/PlatformPaths.cs` picks the data folder: `data/` beside the launcher on Windows, `~/.local/share/OutbreakEnhanced` on Linux (or `$XDG_DATA_HOME/OutbreakEnhanced`), and RecompLauncher's own folder when RecompLauncher starts it. Earlier versions used `OutbreakRecomp`, the upstream port's folder. On the first start with no `OutbreakEnhanced` folder yet, `App.Start` asks `Storage.LegacyCopySource` what to copy (the old folder, or the storage folder its `launcher-location.json` chose) and `Storage.CopyLegacyHome` copies it behind a progress window, holding the old folder's `.storage.lock` so the upstream launcher cannot change it meanwhile. The copy goes through `Storage.CopyData` (a staging folder, SHA-256 checks, saved paths rewritten to the new folder) and leaves out `game-source` (CMake build folders cannot move, so the game is compiled again), `temp`, the server and toolchain setups, the old storage choice and links. The original stays, so the upstream port keeps working. It holds the settings, memory cards, imported games, the unpacked game source and the compiled game. Updates never touch it, so replacing the launcher keeps everything.

### How settings reach the game

The game reads its settings from environment variables. When the player presses Play, `GameSession.cs` starts the compiled game with variables such as `REO_INTERNAL_RESOLUTION`, `REO_DISPLAY_ASPECT`, `REO_POST_AA` and `REO_MC0_ROOT` (memory card folder).

Settings that can change during play travel both ways. `LiveSettings.cs` packs the camera, control and HUD choices into one line in `REO_MODERN_SETTINGS`, for example `camera=1,view=third,layout=modern,fixed_layout=hybrid,sprint=toggle,chatter=normal` (`layout` is the layout the camera plays, `fixed_layout` the Fixed camera's own choice), and gives the game a file path in `REO_LIVE_SETTINGS`. The in-game panel (`runtime/input/modern_settings.h`, PAUSE > MODERN SETTINGS or RB; in File #1 drawn as a PAUSE page by `recomp/overrides/reo_pause_modern_settings.cpp`) writes changes to that file, and the launcher reads them back when the game exits.

## 5. How new features get into the game

The game’s own code is never edited. Every new feature, the modern camera and modern controls included, gets in by intercepting the recompiled game at a few fixed points: replacing a game function by its PS2 address, changing the controller input the game reads, or drawing on top of the finished picture. The launcher turns each feature on with an environment variable.

```mermaid
flowchart LR
    L["Launcher<br/>sets REO_* variables<br/>when you press Play"] --> B["recomp/reo_bootstrap.cpp<br/>checks the disc serial<br/>and the switches"]
    B -- "installs hooks at boot" --> F
    I["1. Input<br/>pad bridge feeds the game its buttons;<br/>Modern swaps them"] --> F["2. Game functions<br/>table by PS2 address;<br/>hooks wrap, skip or replace an entry"]
    F --> R["3. GPU renderer<br/>texture packs swap in HD images<br/>as textures are drawn"]
    R --> P["4. Present shader<br/>draws over the frame:<br/>crosshair, HUD, scanlines, CRT"]
```

Examples: Modern controls (1), partner chatter and the modern camera (2), texture packs (3), crosshair and HUD (4).

A controller press flows left to right: the input bridge, the game’s functions, the renderer, then the present shader. Most features hook the function table (2); the other three points change what goes in or what comes out.

### The key idea: every game function sits in a table

PS2Recomp turns each function of the PS2 program into a C++ function named after its address, such as `o2_006B7930_0x6b7930`. The game never calls these by name: every call goes through the runtime’s function table, looked up by PS2 address. Replace the table entry for an address, and every place in the game that calls that function now runs your code instead.

| Call | What it does |
| --- | --- |
| `runtime.registerFunction(address, replacement)` | Replaces a function in the main program |
| `runtime.registerOverlayFunction(base, magic, …, address, replacement)` | Replaces a function in an overlay, code the game loads later (File #1’s gameplay overlay `o2` loads at `0x570000`). The replacement is used whenever that overlay is loaded |
| `runtime.lookupFunction(address)` | Gets the current function at an address, so a replacement can call the original |

A replacement takes one of three shapes:

- **Wrap:** do something, then call the original function. Most features are wrappers.
- **Skip:** decide the original should not run. Put a return value in register `v0` (GPR 2) and jump back to the caller (`pc` = `ra`, GPR 31).
- **Replace:** native C++ does the whole job and writes the same game memory the original would.

### Example 1: Partner chatter, a wrapper

`recomp/overrides/reo_partner_chatter.h` is 68 lines and shows the whole pattern. The game function at `0x6B7930` makes a character speak one ad-lib line. The override wraps it:

```cpp
inline void speak(uint8_t* ram, R5900Context* ctx, PS2Runtime* runtime) {
    const uint32_t actor = GPR_U32(ctx, 4) & 0x1fffffffu;        // first argument: the character
    const int chatter = reo::modern_settings::get().chatter;       // the player's setting
    const bool partner = /* a computer-controlled character */ ram[actor + 0xff0] != 0;
    if (chatter == 2 && ram[0x3243f2] == 0 && partner) {          // Off, single play, a partner
        SET_GPR_U32(ctx, 2, 0);                                   // return 0: no line spoken
        ctx->pc = GPR_U32(ctx, 31);                               // back to the caller
        return;
    }
    o2_006B7930_0x6b7930(ram, ctx, runtime);                      // otherwise run the original
}

inline void install(PS2Runtime& runtime) {
    runtime.registerOverlayFunction(overlay_base, overlay_magic, overlay_id_offset, overlay_o2, 0x6b7930, speak);
}
```

The excerpt is trimmed; the real file also handles Less (one line per partner every 20 seconds) and logs what it leaves out. The setting arrives through `runtime/input/modern_settings.h`, which reads `REO_MODERN_SETTINGS` from the launcher and the in-game panel’s changes.

### Example 2: Modern controls, changing the input the game reads

The Modern control layout does not touch any game function. The game still reads a PS2 controller exactly as before; it just receives different buttons.

1. `recomp/overrides/reo_hw_bridge.cpp` feeds the game its controller state. Each sample passes through `pad2ApplyLayout`.
2. `pad2ApplyLayout` calls `reo::modern_layout::translate` in `runtime/input/modern_layout.h`, which rewrites the modern buttons into the original ones: LT becomes R1 (aim stance), RT becomes Cross (attack), B while aiming becomes the special action, L3 toggles sprint.
3. It only does this during play. In menus and scenes the game gets the original layout, so menus keep working.
4. It is on when the launcher sets `REO_CONTROL_LAYOUT=modern` (`launcher/ControlLayout.cs`), with `REO_SPRINT=hold` or toggle. The camera decides the layout: the Third and First person cameras play Modern and the Fixed camera Original or Hybrid, in the launcher (`ControlLayout.Sync`, `Offered`) and in game (`modern_settings::modern_active`).

This is the cheapest kind of feature: no game addresses, so it cannot break the game’s logic, and it works the same in File #1 and File #2.

The **Hybrid** layout (`REO_CONTROL_LAYOUT=hybrid`) shows the next step up. Its buttons are the same input rewrite: with the Fixed camera the D-pad is sent as a full left-stick push, so the game's own analog movement turns it into screen-direction movement instead of tank turns. One behaviour needed a game hook. When the camera cuts, the game keeps the walk straight only while the stick is within 10°, so `recomp/overrides/reo_hybrid_movement.cpp` wraps o2 `6621F0`. For the player's character, while the stick is within 35°, it hands the function the remembered angle, calls the original and puts the real angle back. The game's own code still does the work; the hook only changes one input to it (File #1 only).

### Example 3: Modern camera, a native replacement

The modern camera replaces the game’s room camera with native code. It lives in `recomp/overrides/native_camera/room_camera_adapter.cpp`.

- It registers replacements for the room camera function (File #1 `o2` `0x5BED30`), the aim update (`0x586AA0`) and the renderer command that publishes the view.
- The native camera first picks the room’s camera record as the original does, then the modern camera replaces the eye and aim point and publishes the view through the game’s own renderer command.
- Walking stays the game’s own analog movement, which already moves relative to whatever camera is published.
- While aiming, it writes the character’s yaw and gun elevation (actor fields `+0xBC8` and `+0xBE0`). With a firearm it also turns the chest and the joints above it just before the scene is drawn, until the barrel points at the crosshair, and puts them back right after (`aim_bones`; details in [MODERN_CAMERA.md](MODERN_CAMERA.md#first-person-aiming)).
- Mouse look comes from a runtime patch, `third_party/patches/ps2recomp/0132-mouse-look-capture.patch`; the crosshair is drawn by the present shader over the finished picture.
- Co-op works without extra code: the camera writes the same actor fields the game already sends to other players.
- Switches: the build needs `REO_BUILD_NATIVE_ROOM_CAMERA`; the launcher (`launcher/ModernCamera.cs`) sets `REO_NATIVE_ROOM_CAMERA=1`, `REO_CAMERA_VIEW=third|first|fixed` and `REO_CAMERA_TPS` with the distance, shoulder and sensitivity settings.

Full details are in `docs/MODERN_CAMERA.md`.

### Where hooks are switched on: the bootstrap

`recomp/reo_bootstrap.cpp` starts the game. After loading the program it checks the disc serial and installs each feature’s hooks. File #1’s block:

```cpp
#if defined(REO_GAME_FILE1)
    if (std::strcmp(g.serial, "SLUS-20765") == 0) {
        reo::cheats::install(runtime);
        reo::mods::install(runtime);
        reo::rumble::install(runtime);
        reo::audio::install(runtime);
        reo::widescreen::install(runtime);
        reo::subtitles::install(runtime);
        reo::partner_chatter::install(runtime);
    }
#endif
```

Bigger swaps such as the room camera install earlier, behind their environment variable, and stop the game with a clear error if the build or disc does not match.

### What it takes for a hook to run

A function hook does nothing until the bootstrap installs it. A file in `recomp/overrides/` that the bootstrap never calls leaves the game running the original function. A hook runs only when all four of these hold:

1. **Included.** `recomp/reo_bootstrap.cpp` `#include`s the hook’s header, for example `overrides/reo_partner_chatter.h`, so it is compiled into the game.
2. **Built in.** Areas behind a build flag need it set when the game is compiled. The room camera needs `REO_BUILD_NATIVE_ROOM_CAMERA`.
3. **Installed.** The bootstrap calls its `install(runtime)` inside the right disc check: `SLUS-20765` for File #1, `SLUS-20984` for File #2. A few hooks are installed by code the bootstrap calls rather than by the bootstrap itself, but every function swap starts from there.
4. **Switched on.** Its environment variable is set when the game starts, if it has one. The launcher sets `REO_NATIVE_ROOM_CAMERA=1` for the modern camera.

When a hook seems to do nothing, check these in order. Some hooks write a line to the game log when they install, such as `[NATIVE-ROOM-CAMERA] installed mode=1`.

### Routes that skip the bootstrap

Not every feature replaces a game function. These features change what goes into the game or what comes out of it, or the code that gets compiled, so they need no install call:

| Route | Where | How it is turned on | Used by |
| --- | --- | --- | --- |
| Controller input | `recomp/overrides/reo_hw_bridge.cpp` passes each sample through `runtime/input/modern_layout.h` | Reads `REO_CONTROL_LAYOUT` and `REO_SPRINT` itself | Modern controls |
| GPU renderer | `tools/parallel_gs_backend/resident_gs/texture_replacement.cpp` | Reads `REO_TEXTURE_PACKS` and `REO_TEXTURE_PACK_SERIAL` | Texture packs |
| Present shader | The shaders that draw the finished frame | Graphics settings from the launcher | Crosshair, HUD, scanlines, CRT, sharpening |
| Source recipes | `tools/local_build/source_recipes.py` with `recomp/config/local_source_recipes.json` (File #2: `recomp/config/file2/local_source_recipes.json`) | Applied every time the game is compiled | Instrumentation in the generated code |

Source recipes are a build-time route. While the game is compiled, the build script inserts hand-written lines at recorded places in the C++ that PS2Recomp generated. The recipes hold only those insertions and their positions, never copies of the game’s functions, and they are tied to one exact game program by its SHA-256 (`elfSha256`). They are used for instrumentation, such as measurements and logging inside generated functions. For a new gameplay feature, prefer a function hook: it is easier to read, can be switched off, and does not depend on the exact shape of the generated code.

Which route to use for a new feature:

- It changes what a game function does: a function hook, installed from the bootstrap.
- It changes the buttons the game receives: the controller bridge.
- It changes how textures or the finished picture look: the renderer or the present shader.

### Rules every hook follows

These come from `docs/native-gameplay/HYBRID_INTEGRATION_PLAN.md`:

- **Game memory stays the source of truth.** A hook reads and writes the same structures the original function does, so the rest of the recompiled game, saves and co-op stay consistent.
- **Off by default, with a switch.** One build flag (`REO_BUILD_NATIVE_<AREA>`) and one environment variable (`REO_NATIVE_<AREA>=1`) per area.
- **Fall back to the original.** When a hook meets a case it does not handle, it calls the original function and counts the refusal.
- **Smallest boundary.** Replace the smallest function that does the job, not a whole system at once.
- **Addresses belong to one disc.** Every address above is for SLUS-20765. File #2 has different addresses, which is why features land in File #1 first and are ported later.

### Recipe: a new in-game feature

1. Find the game function to hook. The symbol notes in `docs/` (such as `docs/FUNCTION_INDEX.md` and the `docs/SYMBOLS_*.md` files) record what known addresses do.
2. Write the hook in `recomp/overrides/reo_<feature>.h` with an `install(PS2Runtime&)` function, following Example 1.
3. Call `reo::<feature>::install(runtime)` in the File #1 block of `recomp/reo_bootstrap.cpp`.
4. Read the player’s choice from `reo::modern_settings::get()` (changeable in game) or an `REO_` environment variable (fixed at start).
5. Add the launcher setting as in section 9, Example A.
6. Build, play it, and release with the `<!-- reo:requires-rebuild -->` marker, since players must compile the game again to get it.

## 6. Releases and CI

Five GitHub Actions workflows guard the code. Four check every pull request; the fifth, **Prepare release**, runs only when a maintainer starts it and is the only way a release is published.

| Workflow | File | Runs on | What it proves |
| --- | --- | --- | --- |
| Linux validation | `.github/workflows/linux-validation.yml` | Pull requests and pushes to `main` and `develop` | Source checks, server compatibility, and the launcher’s tests and headless check on Linux |
| Windows validation | `.github/workflows/windows-validation.yml` | Same | The launcher’s tests (including the Windows-only update tests) and headless check on Windows |
| Linux build script | `.github/workflows/linux-build-script.yml` | Pull requests that touch build files; called by the release | `tools/linux/build.py --check`: everything a player’s build compiles without a disc |
| Windows build script | `.github/workflows/windows-build-script.yml` | Same | `tools/windows/build.py --check` |
| Prepare release | `.github/workflows/release.yml` | Manual only: Actions, Prepare release, Run workflow | Builds, checks and (with **publish** ticked) publishes the release |

### Prepare release inputs

| Input | Meaning | Example |
| --- | --- | --- |
| `tag` | The version. A suffix such as `-alpha.1` means a prerelease; a stable tag must be run from `main` | `v2.0.0-alpha.1`, `v2.0.0` |
| `publish` | Off: a dry run that builds and checks everything but publishes nothing. On: creates the tag and the GitHub release | off for a first try |
| `prerelease` | Marks the release as a testing prerelease | on for `-alpha` tags |

The release notes are not an input: they are always the whole of `PATCH_NOTES.md`, the same text the launcher's **Patch notes** window shows under its own version. The file holds only the next release's notes, rewritten for each release, with no version headings. An empty file, a version heading, or (when publishing) the same notes as the last published release stops the run before anything is built. The Windows and Linux packages (and the AppImage) each ship the file, and their launchers embed it; each job's headless check confirms the launcher shows exactly the shipped notes.

### Jobs, in order

1. **package-windows** and **package-linux** build the launcher and package it with this commit’s game source, using `tools/ci/windows.ps1` and `tools/release/release.py`.
2. **build-check-windows** and **build-check-linux** call the two build-script workflows, at the same time as packaging.
3. **assemble** runs only if all four pass. It verifies both packages and writes the checksums.
4. **publish** runs only when `publish` is ticked. It creates the tag on the selected commit, uploads the zips, and publishes the release with notes from `PATCH_NOTES.md`. A draft left by an earlier failed run is reused; a release that is already published is never overwritten.

### What a release zip holds

Each platform gets one zip, `RE-Outbreak-Enhanced-<Windows-x64|Linux-x64>-<tag>.zip`, also uploaded as a single-file artifact on the run.

| File | Windows | Linux |
| --- | --- | --- |
| Launcher | `Outbreak.Launcher.exe` (self-contained, one file) | `Outbreak.Launcher` and `libReo.Platform.so` |
| Game source | `build-inputs.zip` | `game-source.zip` |
| Identity | `distribution.json` | `release.json` |
| Update inventory | `package-manifest.json` (every file with its size and SHA-256) | `package-manifest.json` |
| Documents | `README.md`, `REQUIREMENTS.md`, `PATCH_NOTES.md`, `LICENSE`, `NOTICE.md`, `THIRD-PARTY-NOTICES.txt`, `LICENSES/` | `PATCH_NOTES.md`, `LICENSE`, `NOTICE.md`, `LICENSES/` |

The identity file records the version, the tag, the platform, `updateFormat` 2 and the update source, `https://github.com/slurrps-mcgee/reo`. No zip ever contains game files or a compiled game; `release.py` refuses to package one.

Linux also gets `RE-Outbreak-Enhanced-Linux-x64-<tag>.AppImage`: the same files in `usr/bin`, plus `AppRun` and `recomplauncher.json` at its root. Both zips carry `recomplauncher.json` too. Together they let [RecompLauncher](RECOMPLAUNCHER.md) install a release, ask for the disc, run `Outbreak.Launcher --prepare --game=<iso>` to build it, and start `--play file1`. Under RecompLauncher everything is written to its data folder (`RECOMPLAUNCHER_DATA`) and our own updater stays off.

## 7. In-launcher updates

**Check for updates** reads the releases of `slurrps-mcgee/reo`, and **Install** replaces the launcher with the newer version, then restarts it. Windows and Linux share every step except how the files are swapped.

```mermaid
flowchart TD
    C["1. Check<br/>newest GitHub release"] --> D["2. Download<br/>platform zip, SHA-256 check"]
    D --> V["3. Unpack and validate<br/>identity and file inventory"]
    V --> W["4a. Windows<br/>helper runs --apply-update<br/>after the launcher exits"]
    V --> X["4b. Linux<br/>InstallInPlace while running<br/>holds .reo-update.lock"]
    W --> S["5. Swap files safely (UpdateWorker)<br/>one-step replace per file, backup, full rollback<br/>identity and manifest written last"]
    X --> S
    S --> R["6. Restart<br/>new launcher waits for the old one"]
```

Steps 1 to 3 and 5 to 6 are the same code on both platforms; only step 4 differs, because Windows cannot replace a running program and Linux can.

### Step by step

1. **Check.** `Updates.Check` asks the GitHub API for the release list. It skips drafts, skips prereleases unless the installed version is itself a prerelease, and keeps the newest version above the installed one. Installed version and tag come from `distribution.json` or `release.json`.
2. **Pick the asset.** `Updates.ParseRelease` takes the zip for the running platform, `RE-Outbreak-Enhanced-Windows-x64-<tag>.zip` or `RE-Outbreak-Enhanced-Linux-x64-<tag>.zip`. Its download address must belong to `slurrps-mcgee/reo`, and the release must list a SHA-256 for it.
3. **Download and verify** (`Updates.Download.cs`). The zip goes to a work folder under the data folder; its SHA-256 must match.
4. **Unpack and validate** (`Updates.Package.cs`). `Extract` refuses paths that escape the folder and, on Linux, keeps each file’s Unix permissions so the launcher stays executable. `Validate` checks the identity (version, tag, platform, `updateFormat` 2, update source), checks every file against `package-manifest.json`, and refuses anything that looks like a compiled game.
5. **Warn about the game.** If the release notes contain the marker `<!-- reo:requires-rebuild -->` (`Updates.RebuildMarker`), the launcher asks first, because the game is compiled again on the first Play after updating. Add that marker to a release whose game-side changes need a rebuild.
6. **Install.**
   - Windows: a running program cannot be replaced, so `StartWorker` copies a helper to the work folder and starts it with `--apply-update plan.json`, then the launcher exits. The helper waits for it, installs the files, and starts the new launcher.
   - Linux: running programs can be replaced, so `Updates.InstallInPlace` installs the files directly, holding a `.reo-update.lock` file while it works.
7. **Swap the files safely.** Both paths use `UpdateWorker.InstallFiles`: each file is replaced in one step, the old one is kept in a backup folder, and any failure puts every file back. The identity file and `package-manifest.json` are written last, so a half-finished install never looks finished.
8. **Restart.** The new launcher starts with `--wait-for-launcher-exit <pid>` and `--update-complete <receipt>`, waits for the old one to close, and reports the result.

### What can update

`Updates.Updatable(root)` decides whether the Install button appears. A Windows package needs `distribution.json`; a Linux package needs `release.json` with `updateFormat` 2 and a `package-manifest.json`. A source checkout never self-updates, and Linux zips built before this feature need replacing by hand once.

### Example: what the launcher reads

A trimmed GitHub release, as `ParseRelease` sees it:

```json
{
  "tag_name": "v2.0.1",
  "draft": false,
  "prerelease": false,
  "assets": [
    {
      "name": "RE-Outbreak-Enhanced-Linux-x64-v2.0.1.zip",
      "browser_download_url": "https://github.com/slurrps-mcgee/reo/releases/download/v2.0.1/RE-Outbreak-Enhanced-Linux-x64-v2.0.1.zip",
      "digest": "sha256:…"
    }
  ]
}
```

And the Linux identity inside the zip, `release.json`:

```json
{
  "releaseTag": "v2.0.1",
  "version": "2.0.1",
  "prerelease": false,
  "platform": "linux-x64",
  "gameSource": "game-source.zip",
  "updateFormat": 2,
  "source": "https://github.com/slurrps-mcgee/reo"
}
```

To point updates at a different repository, change `RepositoryPath` in `launcher/Updates.cs` and `UPDATE_SOURCE` in `tools/release/release.py` together; the launcher refuses packages whose source does not match.

## 8. Asset packs, texture packs and mods

Asset packs and texture packs are two separate features that work side by side; neither replaced the other. Asset packs swap the game’s own files before the game reads them. Texture packs swap textures inside the renderer as they are drawn.

|  | Asset packs (`.pak`) | Texture packs | Gameplay mods (JSON) |
| --- | --- | --- | --- |
| What they change | Whole entries inside the game’s archives: text, fonts, textures, models, audio, movies | Textures only, replaced with high-resolution PNGs as the GPU draws them | Game rules and data: randomizers, item and enemy changes, effect patches |
| Format | A ZIP named `.pak` with a root `pak.json` and the replacement files | The PCSX2 layout: `<SERIAL>/replacements/…/<texture hash>-<palette hash>-<bits>.png`, as a `.zip` or a folder | One `.json` file per mod |
| Typical use | A fan translation (issue #25), new models or audio | HD texture packs such as NoBigDeal | Item Randomizer, enemy spawn randomizer |
| Launcher page | Mods | Texture packs | Mods |
| Launcher code | `launcher/AssetPaks.cs`, `Mods.cs` | `launcher/TexturePacks.cs`, `MainWindow.TexturePacks.cs` | `launcher/Mods.cs`, `ModConfiguration.cs` |
| Game side | `runtime/assets/` (`virtual_afs.h` presents patched archives) | The GPU renderer, `tools/parallel_gs_backend/resident_gs/texture_replacement.cpp`, which reads `REO_TEXTURE_PACKS` | `runtime/mods/` |
| Games | File #1 and File #2, solo only (off for co-op) | File #1 tested; the renderer is shared | File #1 and File #2 |
| Docs | `docs/MODDING.md`, `docs/ASSET_PAKS.md` | `docs/TEXTURE_PACKS.md` | `docs/MODDING.md` |

A third kind of `.pak` exists: `original-assets.pak`, a complete export of the player’s own game files. With **Game files, Use PAK instead of ISO**, the game boots from it without the disc. It is a private copy for the player, not a mod, and `GamePaks.cs` handles it.

### Example: a translation pack

An asset pack holds only the changed entries. The packing tool builds one from a folder of edited files:

```bash
python tools/assets/pack_assets.py "<reference>/assets.json" "<edited-folder>" "translation.pak" \
  --game file1 --id example.translation.file1 --name "Example translation"
```

The player imports `translation.pak` in **Mods** and ticks it. The game sees its archives with those entries replaced, and the disc stays untouched.

## 9. How to add new features

Every feature follows the same path: a branch from `main`, the code in the right layer, a test, the docs, a pull request that passes the four checks, then a release. New gameplay features land in File #1 first; File #2 gets them in a later port.

### The general workflow

1. Create a new branch from an up-to-date `main`: `git switch -c feature/my-feature origin/main`.
2. Make the changes. Put logic in the core layer (`launcher/*.cs` or the game code), and only controls in `launcher/desktop/`. Add checks to a test file and run the tests (commands below), and update the docs that describe the change (checklist at the end of this section).
3. Log the changes in `CHANGELOG.md`, under *Unreleased*.
4. Log the changes in `PATCH_NOTES.md` only when a new release is being done: that PR rewrites the file as the release's notes (section 10).
5. Log new features in `README.md`: the What's new table and the feature's section.
6. Create a pull request into `main`. Linux validation and Windows validation run on it, and the build-script checks run when build files change. Merge when green, then release with **Prepare release** (section 10).

### Example A: a setting the game reads (Partner chatter)

Partner chatter (Normal, Less, Off) is a complete example of a setting that starts in the launcher, reaches the game, and can be changed during play. A new setting of this kind touches the same six places.

1. **Store it** in `launcher/Settings.cs`. A property with a default is saved with the other settings automatically:

```csharp
public string PartnerChatter { get; set; } = "normal";
public string ResolvedChatter => Array.IndexOf(ChatterChoices, PartnerChatter) >= 0 ? PartnerChatter : "normal";
```

2. **Show it** in `launcher/desktop/Views/Shell.axaml` on its page:

```xml
<ComboBox x:Name="PartnerChatter" SelectionChanged="SettingChanged" Grid.Column="1" Width="150"
          AutomationProperties.Name="Partner chatter" />
```

3. **Load and save it** in `launcher/desktop/MainWindow.cs`, where every control is filled from settings and read back:

```csharp
PartnerChatter.SelectedIndex = Array.IndexOf(Settings.ChatterChoices, settings.ResolvedChatter);
// ...
settings.PartnerChatter = Settings.ChatterChoices[PartnerChatter.SelectedIndex];
```

4. **Send it to the game** in `launcher/LiveSettings.cs`: add `chatter={settings.ResolvedChatter}` to `Format`, and a case to `Apply` so a change made in game comes back:

```csharp
case "chatter" when Array.IndexOf(Settings.ChatterChoices, value) >= 0: settings.PartnerChatter = value; break;
```

A setting that never changes during play goes in `GameSession.cs` as its own `REO_` environment variable instead.

5. **Read it in the game** in `runtime/input/modern_settings.h`: a field, its parser, and a row in the in-game panel:

```cpp
int chatter = 0;  // 0 normal, 1 less, 2 off
else if (key == "chatter") v.chatter = value == "off" ? 2 : value == "less" ? 1 : 0;
{"PARTNERS", "Partner chatter", Show::always},
```

The gameplay code then reads `v.chatter` where partners choose whether to speak.

6. **Test it.** Add checks to an existing test file such as `launcher/cross-tests/PlatformPathsTests.cs` or a new one. A check is one line, a condition and a message:

```csharp
var settings = new Settings { PartnerChatter = "less" };
check(LiveSettings.Format(settings, true).Contains("chatter=less"), "Partner chatter reaches the game");
```

### Example B: a launcher-only feature (Patch notes)

The Patch notes window shows the shape of a feature that lives entirely in the launcher.

- **Logic:** `launcher/PatchNotes.cs` reads the embedded `PATCH_NOTES.md` and splits it into headings, bullets and paragraphs; `ForVersion` heads it with the launcher's version. No window code, so it is tested on any OS.
- **Window:** `launcher/desktop/MainWindow.PatchNotes.cs`, a `partial class MainWindow` file, plus the sidebar button in `Views/Shell.axaml`. **Older versions** opens the Releases page.
- **Tests:** `launcher/cross-tests/PatchNotesTests.cs`, registered in `launcher/cross-tests/Program.cs`:

```csharp
try{PatchNotesTests.Run(Check);}catch(Exception e){failures.Add("PatchNotes: "+e);}
```

Test files inside `launcher/cross-tests/` compile automatically. A test file directly in `launcher/` also needs a line in `launcher/cross-tests/Reo.Launcher.CrossTests.csproj`: `<Compile Include="../MyFeatureTests.cs" Link="MyFeatureTests.cs" />`.

### Example C: a gameplay feature (File #1 first)

Gameplay changes live in `game/native/` (hand-written systems such as actors, AI and audio) or `runtime/` (input, graphics, memory cards). Hand-written replacements for recompiled functions go in `recomp/overrides/`.

- Build and play it locally with `tools/linux/build.py --iso <your ISO>` (or the Windows build).
- Run `tools/linux/build.py --check` before pushing; it is what CI runs.
- If players must compile the game again to get the change, put `<!-- reo:requires-rebuild -->` in the release notes so the launcher warns before updating.
- Give the feature a launcher setting (Example A) when players should be able to turn it off.
- Port to File #2 later, and track it in `docs/FILE2_PORT.md`.

### Example D: a release or CI change

- Packaging rules live in `tools/release/release.py`; every rule has a test in `tools/release/test_release.py`.
- Workflows live in `.github/workflows/`. A new workflow cannot be started by hand until it exists on `main`, so test it on a pull request first.
- Try any release change with a **Prepare release** dry run (publish off) before a real release.

### Commands to run before a pull request

```bash
# Launcher tests (about 2,100 checks)
dotnet run --project launcher/cross-tests -c Release

# Launcher window: every page, with screenshots saved to the folder
dotnet build launcher/desktop/Reo.Launcher.Desktop.csproj -c Release -o build-ninja/check
build-ninja/check/Outbreak.Launcher --headless-check build-ninja/check/captures

# Release packaging tests
python3 -m unittest discover -s tools/release -p 'test_*.py'

# Game source compiles without a disc
python3 tools/linux/build.py --check
```

### Docs checklist

| File | Who reads it | What to add |
| --- | --- | --- |
| `PATCH_NOTES.md` | Players, in the Patch notes window and as the GitHub release notes | Only in a release's PR: the whole file is rewritten as that release's notes |
| `README.md` | Visitors | For a new feature: a row in the What’s new table and a short section if the feature is big |
| `CHANGELOG.md` | Developers | What changed technically, with file names |
| `docs/development/CHANGES.md` | Developers | The pull request, what it did and how it was tested |
| `docs/<FEATURE>.md` | Developers and modders | A feature doc for anything with settings, formats or limits |
| `REQUIREMENTS.md` | Players | Only when requirements or setup change |
| `docs/TESTING_FEATURES.md` | Testers | A section of its own for each new feature or fix (fixes in section 13 and its table), with steps, what to expect and the checks, and its checklist row; in a release's PR, section 1 ("This release") is rewritten |

## 10. Making a release

A release is one manual workflow run: a dry run first, then the same run with **publish** ticked. Players on an earlier version then see it in **Check for updates**.

- [ ] Merge everything for the release into `main` and wait for Linux validation and Windows validation to pass.
- [ ] Pick the version. Testing builds take a suffix (`v2.0.0-alpha.1`, then `-alpha.2`); stable builds have none (`v2.0.0`) and must be run from `main`. Updates go by version order, where `alpha` comes before `beta`, `beta` before `rc`, and `rc` before the stable version, so never go back to an earlier word.
- [ ] Set `DefaultVersion` in `launcher/Updates.cs` to the version without its suffix (`2.0.0` for `v2.0.0-alpha.1`) and merge it. `release.py` refuses to package a tag whose number does not match.
- [ ] In a PR for the release, rewrite `PATCH_NOTES.md` as this release's notes: what players will notice since the last release (the `CHANGELOG.md` lines since then), with `##` sections and no version headings. It is both the launcher's Patch notes and the GitHub release notes; a publish run with the last release's notes is refused.
- [ ] In the same PR, rewrite section 1 of [TESTING_FEATURES.md](TESTING_FEATURES.md) ("This release") with the release's changes and links to the tests for each, so testers can try the downloaded release.
- [ ] The release adds the `<!-- reo:requires-rebuild -->` marker itself (every package compiles the game from source).
- [ ] Add the matching entries to `CHANGELOG.md` and `docs/development/CHANGES.md`.
- [ ] Delete any old draft release or tag with the same name. A tag left by an earlier attempt blocks a new one.
- [ ] Run a dry run: Actions, **Prepare release**, Run workflow, enter the `tag`, leave **publish** off.
- [ ] Download both zips from the run’s artifacts and try them: unzip, open the launcher, import, play, then follow the test guide's section 1, smoke test and checklist.
- [ ] Run it again with **publish** ticked (and **prerelease** ticked for an `-alpha` tag).
- [ ] Open the release page and check both zips, the checksums and the notes.
- [ ] On an installed older version, press **Check for updates**, then **Install**, and confirm the launcher restarts on the new version.

The same run from the command line:

```bash
# Dry run
gh workflow run release.yml -R slurrps-mcgee/reo --ref main -f tag=v2.0.0-alpha.1 -f publish=false -f prerelease=true

# Publish
gh workflow run release.yml -R slurrps-mcgee/reo --ref main -f tag=v2.0.0-alpha.1 -f publish=true -f prerelease=true

# Remove a stale draft and tag before retrying
gh release delete v2.0.0-alpha.1 -R slurrps-mcgee/reo --cleanup-tag
```

## 11. Troubleshooting and quick reference

### Common problems

| Symptom | Cause | Fix |
| --- | --- | --- |
| “Game build failed” on import | A missing build tool or library, or a compile error | Open `build-<os>/launcher-build.log` in the unpacked source folder under the data folder; install what `REQUIREMENTS.md` lists |
| Ninja stops with “still dirty” | Unpacked files dated in the future (zip time-zone bug in packages before the fix) | Fixed in current builds by `StampUnpacked`. For an old folder: `find <folder> -newermt "$(date -Iseconds)" -type f -exec touch {} +` |
| Windows: “This folder is too deep” | The data folder path passes 150 characters | Move the launcher somewhere short, such as `D:\Outbreak` |
| No Install button on Linux | The package has no `package-manifest.json` (built before in-launcher updates) | Replace the launcher by hand once; later updates install themselves |
| Update refused: “not a matching RE: Outbreak Enhanced Linux update” or “identity is incomplete” | The package’s `source` is not `https://github.com/slurrps-mcgee/reo` | Use this project’s release zips |
| Asset packs refused at Play | The compiled game is older than the pack support, or co-op is on | Rebuild the game in Game files, or turn the packs off for co-op |
| Release publish fails on an existing tag | A tag or draft is left from an earlier attempt | `gh release delete <tag> -R slurrps-mcgee/reo --cleanup-tag`, then run again |
| A new workflow cannot be run by hand | GitHub only lists workflows that exist on the default branch | Test it on a pull request; it appears after merging |

### Quick reference

| What | Where or how |
| --- | --- |
| Update source | `RepositoryPath` in `launcher/Updates.cs`, `UPDATE_SOURCE` in `tools/release/release.py` |
| Release zip names | `RE-Outbreak-Enhanced-Windows-x64-<tag>.zip`, `RE-Outbreak-Enhanced-Linux-x64-<tag>.zip` |
| Supported disc | File #1, NTSC-U v2.00, SLUS-20765 |
| Data folder | Windows: `data/` beside the launcher. Linux: `~/.local/share/OutbreakEnhanced` (copied once from `OutbreakRecomp`) |
| Launcher tests | `dotnet run --project launcher/cross-tests -c Release` |
| Launcher window check | `Outbreak.Launcher --headless-check <folder>` |
| Runtime check folder | `tmp/checks/` in the checkout, ignored by git (`IntegrationChecks.Folder`): one per checkout, shared by its worktrees (`PlatformPaths.MainCheckout`), reused by every check (one at a time); the disc comes from the build’s copy |
| Disc copy | One per checkout: `build-<os>/imports/`, shared by its worktrees (`disc_imports` in `tools/linux/build.py`). A release package: only the launcher’s `imports/file1/`, which its build reads (`--disc`) |
| Dependency downloads | The pinned commit only, no history (`fetch_pinned`; `FETCHED` for PS2Recomp’s FetchContent libraries) |
| Folders kept bounded | checks: the last check's logs only; session logs: newest 40 (`GameSession.KeptSessions`); Windows game copies: 3 (`GameImageCache.KeptImages`); release sources: the current one |
| Release tests | `python3 -m unittest discover -s tools/release -p 'test_*.py'` |
| No-disc build check | `python3 tools/linux/build.py --check`, `python tools/windows/build.py --check` |
| Rebuild warning marker | `<!-- reo:requires-rebuild -->` in the release notes |
| Settings to the game | `REO_*` environment variables in `launcher/GameSession.cs`; live settings in `launcher/LiveSettings.cs` and `runtime/input/modern_settings.h` |
| Photo mode | `runtime/input/photo_mode.h` (state), `modern_settings.h` (row, controls), `room_camera_adapter.cpp` (free camera), `reo_bootstrap.cpp` (PNG to `REO_PHOTO_DIR`) |
| Runtime check options | `REO_CHECK_CONTROLLERS=1`, `REO_CHECK_FPS_COUNTER=1`, `REO_CHECK_PAUSE_ON_FOCUS_LOSS=1` (see docs/development/ADDING_CHANGES.md) |
| Deeper docs | `docs/CI.md`, `docs/PRERELEASE.md`, `docs/LOCAL_BUILDS.md`, `docs/LINUX.md`, `docs/MODDING.md`, `docs/TEXTURE_PACKS.md`, `docs/BUILDING.md` |
