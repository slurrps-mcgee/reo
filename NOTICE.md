# RE: Outbreak Enhanced: licensing and attribution

**RE: Outbreak Enhanced** is a modified version of [Ninjacornix/reo](https://github.com/Ninjacornix/reo), which was in turn built on [sp00nznet/reo](https://github.com/sp00nznet/reo). It also includes online changes from [igorgum/reo](https://github.com/igorgum/reo). Changes for RE: Outbreak Enhanced are by slurrps-mcgee and contributors, from December 2026; [CHANGELOG.md](CHANGELOG.md) and the Git history record what changed and when.

RE: Outbreak Enhanced is a separate edition: it is released from this repository, listed on its own in RecompLauncher, and keeps its data in its own folder (`OutbreakEnhanced` on Linux and macOS, `data` beside the launcher on Windows), not the upstream port's `OutbreakRecomp`. The first start moves an existing `OutbreakRecomp` folder there once.

The project as a whole is licensed under **GPL-3.0-only**; see [LICENSE](LICENSE). Ninjacornix/reo's contributions are GPL-3.0-only, so every later version, this one included, stays under GPL-3.0-only. sp00nznet/reo's code is MIT, and its notice is kept below. Existing third-party code retains its own license and notices. This document does not relicense game content.

| Component | License / source |
| --- | --- |
| REO upstream | MIT, copyright 2026 sp00nz. Full notice: [LICENSES/REO-upstream-MIT.txt](LICENSES/REO-upstream-MIT.txt). Source: https://github.com/sp00nznet/reo |
| PS2Recomp | GPLv3; retain its `LICENSE` and the local patch sources. Source: the URL and revision in `.gitmodules` / Git's submodule entry |
| paraLLEl-GS-derived files | LGPL-3.0-or-later; [license](LICENSES/LGPL-3.0-or-later.txt), with original Arntzen Software AS and contributor notices retained in `tools/parallel_gs_backend/resident_gs/` |
| Noto Sans Mono glyphs in `tools/parallel_gs_backend/present_menu.glsl` | SIL Open Font License 1.1, copyright 2022 The Noto Project Authors; [license](LICENSES/Noto-Sans-Mono-OFL-1.1.txt). An 8 x 16 bitmap of ASCII rasterised from Noto Sans Mono Regular for the in-game Modern settings panel. Source: https://github.com/notofonts/latin-greek-cyrillic |
| `runtime/gs/stb_image_write.h` | Dual public-domain/MIT terms; the full notice is inside the header |
| `third_party/stb/stb_image.h` (texture pack PNG decoding in the renderer) | Dual public-domain/MIT terms, copyright 2017 Sean Barrett; the full notice is inside the header. Source: https://github.com/nothings/stb |
| `third_party/xxhash/xxhash.h` (texture pack names) and the C# port in `launcher/TexturePackPreview.cs` | BSD-2-Clause, copyright 2012-2021 Yann Collet; [license](LICENSES/xxHash-BSD-2-Clause.txt). Source: https://github.com/Cyan4973/xxHash (v0.8.3) |
| Launcher user interface: Avalonia 12.1.4 (all `Avalonia` packages) and MicroCom.Runtime, compiled into the launcher | MIT; [Avalonia](LICENSES/Avalonia-MIT.txt), [MicroCom](LICENSES/MicroCom-MIT.txt). Source: https://github.com/AvaloniaUI/Avalonia |
| Inter typeface, embedded by `Avalonia.Fonts.Inter` | SIL Open Font License 1.1, copyright 2020 The Inter Project Authors; [license](LICENSES/Inter-OFL-1.1.txt). Source: https://github.com/rsms/inter |
| `SkiaSharp` and `HarfBuzzSharp` 2D drawing and text shaping, with their native Skia and HarfBuzz libraries | MIT, copyright Xamarin and Microsoft; [license](LICENSES/SkiaSharp-HarfBuzzSharp-MIT.txt). The native libraries' own notices (Skia, HarfBuzz, FreeType, libpng, zlib and others): [third-party notices](LICENSES/SkiaSharp-HarfBuzzSharp-THIRD-PARTY-NOTICES.txt). Source: https://github.com/mono/SkiaSharp |
| ANGLE OpenGL ES library (Windows, `Avalonia.Angle.Windows.Natives`) | BSD-3-Clause, copyright The ANGLE Project Authors; [license](LICENSES/ANGLE-BSD-3-Clause.txt). Source: https://chromium.googlesource.com/angle/angle |
| `Tmds.DBus.Protocol` (Linux desktop integration) | MIT, copyright Tom Deseyn; [license](LICENSES/Tmds.DBus-MIT.txt). Source: https://github.com/tmds/Tmds.DBus |
| .NET runtime, bundled in the self-contained launcher | MIT, copyright .NET Foundation and contributors; [license](LICENSES/Microsoft.NETCore.App-LICENSE.TXT) and [third-party notices](LICENSES/Microsoft.NETCore.App-THIRD-PARTY-NOTICES.TXT) |
| AppImage type-2 runtime at the start of the Linux AppImage | MIT, copyright probonopd; statically links musl (MIT), libfuse ([LGPL-2.1](LICENSES/LGPL-2.1.txt)), squashfuse (BSD-2-Clause), zstd (BSD-3-Clause) and zlib. [Notice and source](LICENSES/AppImage-type2-runtime-MIT.txt): https://github.com/AppImage/type2-runtime (tag 20251108) |
| openSNAP server component and patch | Separately executed AGPL-3.0 service; [patch and provenance](network/server/README.md). Packages include server source/licence; Python and pip dependencies are installed separately. Account databases are not distributed |

Downloaded dependencies, including ELFIO, fmt, rabbitizer, toml11, raylib, Granite and Vulkan components, carry their own notices. Binary distributors must include the notices and corresponding source required by the exact components they build. This table is not a substitute for auditing a particular binary's dependency set.

The portable Windows build tools use LLVM/MinGW. Compiler, C/C++ runtime and
Windows header/import-library components retain their respective upstream
licences. Preserve the pinned toolchain's licence files and matching independent
dependency source archive when distributing the package; do not treat those
components as covered solely by this project's GPL grant.

Resident Evil, Outbreak and related game content and trademarks belong to Capcom and their other respective owners. RE: Outbreak Enhanced is an unofficial fan project; it is not affiliated with or endorsed by Capcom or Sony, and the name only describes which game it runs. The source and release packages exclude discs, BIOS, extracted assets, generated game code and save data. Users supply their own game data locally.

The README shows a few screenshots and a short clip of the game running (`docs/readme/`) to illustrate the project. Those pictures show Capcom's game and are not covered by the project's GPL grant; they are not in release packages. On first launch the launcher downloads retail cover and disc-label scans from third-party sites into the user's data folder ([sources](launcher/Assets/Covers/ARTWORK-NOTICE.md)); those images are not distributed by this project either.

Ignoring or untracking files does not remove them from old commits. Review the complete history before making an existing development repository public; publishing a clean source snapshot avoids carrying private development history into a new repository.

The GPU presentation path optionally uses SMAA by Jorge Jimenez, Jose I. Echevarria, Belen Masia, Fernando Navarro and Diego Gutierrez. Its shader and lookup tables retain their upstream MIT notices; see [LICENSES/SMAA-MIT.txt](LICENSES/SMAA-MIT.txt) and tools/parallel_gs_backend/smaa/upstream/SOURCE.json.
