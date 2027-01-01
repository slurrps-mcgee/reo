# RE: Outbreak Enhanced documentation

Start with the **[How To Bible](HOW_TO_BIBLE.md)**. It explains, start to finish, how the game is
built from source, how the launcher works, how new features get into the game, how releases
and updates work, and how to add a feature, with worked examples. Every other page goes deeper on
one part.

Players need only [REQUIREMENTS.md](../REQUIREMENTS.md) and the feature pages below.

## Working on the project

| Document | What it covers |
| --- | --- |
| [HOW_TO_BIBLE.md](HOW_TO_BIBLE.md) | The whole system and how to add to it |
| [development/ADDING_CHANGES.md](development/ADDING_CHANGES.md) | The working method: branches, where code goes, finding game data, runtime checks, what to update |
| [development/CHANGES.md](development/CHANGES.md) | Every merged pull request: what changed, why, and how it was checked |
| [TESTING_FEATURES.md](TESTING_FEATURES.md) | How to test everything: this release's changes, every feature and bug fix since the fork in a section of its own, and every launcher page and setting, with steps, what to expect, the automated checks, a smoke test and a checklist |
| [../CONTRIBUTING.md](../CONTRIBUTING.md) | Contribution rules: building and testing within memory and disk, what to update, licensing, formatting, what never to commit |
| [../tools/README.md](../tools/README.md) | The developer tools and regression checks |

## Building and releasing

| Document | What it covers |
| --- | --- |
| [LINUX.md](LINUX.md) | Building and running on Linux |
| [BUILDING.md](BUILDING.md) | Building on Windows, with or without Visual Studio |
| [LOCAL_BUILDS.md](LOCAL_BUILDS.md) | What a release package holds and how the launcher compiles the game from it |
| [CI.md](CI.md) | The four check workflows and **Prepare release** |
| [RECOMPLAUNCHER.md](RECOMPLAUNCHER.md) | Installing through RecompLauncher: the AppImage, `recomplauncher.json` and the `--prepare` build step |
| [MACOS.md](MACOS.md) | The macOS port (not shipped for now) |
| [IMPORT_PROFILE.md](IMPORT_PROFILE.md) | Disc import and build-time measurements (historical, 1.x) |

## The launcher

| Document | What it covers |
| --- | --- |
| [../launcher/README.md](../launcher/README.md) | Every page and how the launcher behaves |
| [SHARED-LAUNCHER.md](SHARED-LAUNCHER.md) | The desktop frontend: its port from WPF, checks and packaging |
| [GRAPHICS_PREVIEW.md](GRAPHICS_PREVIEW.md) | The Graphics page and its live Kevin preview |
| [LAUNCHER_LOG.md](LAUNCHER_LOG.md) | The Log page |
| [LAUNCHER_GAME_FONT.md](LAUNCHER_GAME_FONT.md) | The game font the launcher reads from your disc |
| [LAUNCHER_BACKGROUND_VIDEOS.md](LAUNCHER_BACKGROUND_VIDEOS.md) | The Play page's background movies |
| [GPU_MOVIE_SUPPORT.md](GPU_MOVIE_SUPPORT.md) | Which graphics cards decode the game's movies |
| [LIVE_SLOWDOWN_CHECKER.md](LIVE_SLOWDOWN_CHECKER.md) | Developer > Record slowdowns |

## Game features

| Document | What it covers |
| --- | --- |
| [MODERN_CAMERA.md](MODERN_CAMERA.md) | Camera modes, follow camera, first person, auto aim |
| [CONTROL_LAYOUT.md](CONTROL_LAYOUT.md) | The Modern layout, quick shot, Pot-Shot, in-game settings, HUD, partner chatter |
| [TEXTURE_PACKS.md](TEXTURE_PACKS.md) | HD texture packs and high-resolution output |
| [VSYNC.md](VSYNC.md) | Vertical sync |
| [COLLECTIONS_AUDIO_FIX.md](COLLECTIONS_AUDIO_FIX.md) | File #1 Collections menu audio |
| [FILE2_AUDIO.md](FILE2_AUDIO.md) | File #2 volume controls |
| [FILE2_UNLOCKS.md](FILE2_UNLOCKS.md) | File #2 Unlock everything |
| [ONLINE_UNLOCKS.md](ONLINE_UNLOCKS.md) | Unlocks in online play |

## Mods and asset packs

| Document | What it covers |
| --- | --- |
| [MODDING.md](MODDING.md) | Making a simple mod and an asset pack |
| [ASSET_PAKS.md](ASSET_PAKS.md) | Asset pack format and design |
| [ASSET_PAKS_IMPLEMENTATION.md](ASSET_PAKS_IMPLEMENTATION.md) | How asset packs were implemented and checked |
| [FILE2_RANDOMIZER.md](FILE2_RANDOMIZER.md) | The File #2 randomizer example mod |

## Online play

| Document | What it covers |
| --- | --- |
| [NETWORKING.md](NETWORKING.md) | Hosting, joining and the bundled server |
| [NATIVE_NETCODE.md](NATIVE_NETCODE.md) | The negotiated native networking extension |

## Game internals and research notes

These are reference notes from reverse-engineering the game. Code comments cite them by path, so
they stay where they are.

| Document | What it covers |
| --- | --- |
| [FILE2_PORT.md](FILE2_PORT.md) | Porting File #2 |
| [SCENARIO_RUNTIME.md](SCENARIO_RUNTIME.md) | Scenario slowdowns and crash investigation (issue #26) |
| [DIVERGENCES.md](DIVERGENCES.md) | Where the port behaves differently from the PS2, and why |
| [NATIVE_MODERNIZATION_DIRECTION.md](NATIVE_MODERNIZATION_DIRECTION.md) | The direction for replacing PS2 code with native code |
| [NATIVE_RECONSTRUCTION_PLAN.md](NATIVE_RECONSTRUCTION_PLAN.md) | The native reconstruction plan |
| [native-gameplay/HYBRID_INTEGRATION_PLAN.md](native-gameplay/HYBRID_INTEGRATION_PLAN.md) | Rules for native code running beside recompiled code |
| [SYMBOLS.md](SYMBOLS.md) | File #1 function mapping notebook; `SYMBOLS_*.md` hold one function each |
| [FUNCTION_INDEX.md](FUNCTION_INDEX.md), [FUNCTION_NOTEBOOKS.md](FUNCTION_NOTEBOOKS.md), [FUNCTION_LEAF_CLASSIFICATIONS.md](FUNCTION_LEAF_CLASSIFICATIONS.md) | The function index and its evidence |
| `STATIC_*.md` | Static analysis reviews of specific address ranges |
| [native-gameplay/](native-gameplay/), [native-media/](native-media/), [native-resources/](native-resources/README.md), [native-sjuni/](native-sjuni/README.md), [recvx-crosscheck/](recvx-crosscheck/README.md) | Notes on native gameplay, media, resource loading, the sound library and cross-checks |

## Keeping the docs current

When a change alters how something works, update the page above that covers it, and the How To
Bible if it changes the big picture. Add new pages to this index. Delete a page once it no
longer describes the code; git history keeps it.
