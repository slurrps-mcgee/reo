# HD texture packs and high-resolution output

The renderer can replace the game's textures with high-resolution images from texture
packs, and it scales the finished picture with sharper filters for 1440p and 4K
screens. The renderer is shared, so both work in File #1 and File #2. Only File #1 is
tested, because the NoBigDeal pack is made for SLUS-20765.

## Texture packs

### Format

Packs use the **PCSX2 texture replacement layout**, so packs made for PCSX2 work as
they are:

```
<SERIAL>/replacements/<any folders>/<texture hash>-<palette hash>-<bits>.png
```

`SERIAL` is `SLUS-20765` for File #1 and `SLUS-20984` for File #2. A pack is either a
`.zip` archive or a folder. **Keep zips zipped.** The renderer reads PNGs straight out
of the archive as it needs them. Stored and Deflate entries work, and so does Zip64.

How names are built (the same as PCSX2):

* The texture hash is XXH3-64 of the texture's 256-byte GS memory blocks, read in block
  order. Small textures, formats with masked bits (CT24, CT16, T8H, T4HL, T4HH) and
  region textures hash the expanded rows instead.
* The palette hash is XXH3-64 of the 16- or 256-entry 32-bit palette as the game
  uploaded it. PS2 alpha runs from 0 to 128.
* The bits field holds PSM, TW << 6 and TH << 10, plus TEXA for 16- and 24-bit
  textures.

Which names and images are accepted:

* Older dumps also set bit 14 (TCC). PCSX2 drops it, and so does the renderer.
* Names without leading zeros are accepted.
* Region names (`-r…`) are ignored.
* Names with extra text before `.png` are ignored, for example `…Duplicated.png`.
* PNGs keep the PS2 alpha range: 128 is opaque.

### Installing

Use the launcher's **Texture packs** page, below Cheats.

Adding packs:

* **Import .zip** or **Import folder** copies a pack into `<storage>/texture-packs`
  and enables it.
* Dropping `.zip` files into that folder works too. **Open texture packs folder**
  opens it. Packs found there are used automatically until you change the selection.
* The launcher also reads a `texture-packs` folder beside it (a development checkout
  or a portable install), but never changes it.

Choosing packs:

* Each game lists only the packs that have its serial folder. Packs for the other game
  are named below the list.
* Tick a pack to use it.
* If two packs replace the same texture, the one higher in the list wins. Use ↑ and ↓
  to reorder.
* **Use texture packs** switches every pack off and keeps your selection.
* **Remove** sends a pack in the storage folder to the Recycle Bin or Trash.

**Graphics** shows Kevin with the selected pack. The **Texture pack** choice under the
preview starts on the top enabled pack. You can switch it to another pack, or to
**Original textures** to compare.

### Why packs stay zipped

Nothing needs to be unzipped or installed. The game reads PNGs straight out of the zip:

* At start-up it reads only the zip's file directory: 4,025 names from the 3.3 GB
  NoBigDeal pack in under 0.1 s.
* An image is read from the zip the first time the game draws that texture, on a worker
  thread. The original texture shows until it is ready.
* PNG files are already compressed, so extracting would gain almost nothing. In the
  NoBigDeal pack, 1,944 of 4,074 images are stored uncompressed in the zip, and the
  whole pack is only 2% smaller zipped than unzipped. Extracting would mean a second
  3.3 GB copy on disk.
* Folder packs work too (**Import folder**), for packs that come unzipped or that you
  are editing.

### Compared with PCSX2

The format is the same, so a pack made for PCSX2 works here unchanged, and the names this
renderer computes match PCSX2's.

| | PCSX2 | This port |
| --- | --- | --- |
| Where packs go | Extracted into `textures/<SERIAL>/replacements/` | A `.zip` or folder on the Texture packs page; `<SERIAL>/replacements/` inside it |
| Turning it on | Graphics > Texture Replacement > Load Textures | Use texture packs (on by default) |
| Several packs | One folder; files are merged by hand | Any number, each enabled per game, in priority order |
| Loading | On demand, optionally asynchronous; Precache loads every image at start | On demand on a worker thread; no precache |
| Partly used (region) textures | Supported (`-r` names) | Not yet (see Limits) |
| Mipmapped textures | Replaced, mipmaps generated | Not yet |

### How the renderer applies a pack

The launcher passes the enabled packs to the game in two variables:

* `REO_TEXTURE_PACKS`: the pack paths, one per line, highest priority first.
* `REO_TEXTURE_PACK_SERIAL`: the game's serial.

`tools/parallel_gs_backend/resident_gs/texture_replacement.cpp` then works like this:

1. **Start-up.** It indexes the packs' file names without reading any images. The
   NoBigDeal pack's 4,025 textures index in under 0.1 s.
2. **Tracking GS memory.** It keeps a CPU copy of the GS memory that the game's image
   uploads write, and it emulates the GS palette (CLUT) buffer.
3. **Skipping GPU output.** Memory that the GPU writes (render targets, copies and
   clears) is marked unknown and never hashed.
4. **Matching.** When the game samples a whole, single-level texture that the renderer
   caches long-term, it computes the PCSX2 name from that CPU copy.
5. **Loading.** A worker thread decodes the matching PNG. The original texture draws
   until it is ready; the next use draws the replacement.
6. **Drawing.** The replacement is sampled with the original texture's coordinates and
   clamp rectangle. A 4× image therefore needs no geometry changes.
7. **Memory limit.** Decoded replacements stay on the GPU up to
   `REO_TEXTURE_PACK_VRAM_MB` (default 2048). The least recently used are released
   first.

### Game log

The game log (`stderr.log` of the session) shows:

* how many textures each pack indexed;
* `[TEXTURE-PACK] first replacement …` when the first one is drawn;
* up to six `not in pack: <name>` lines: textures the game used that no pack replaces. Pack
  authors can use these names;
* up to six `palette or format differs: …` lines: the texture is in a pack, but under
  another palette. The line lists the names the pack has for it;
* at exit, one `[TEXTURE-PACK] stats …` line with the counts:

| Count | Meaning |
| --- | --- |
| `replaced` | Distinct textures drawn from a pack |
| `matched` | Texture uploads that found a pack image |
| `not_in_pack` | Named, but no pack has it |
| `palette_or_format_differs` | The texture is in a pack, under another palette or format |
| `unknown_vram`, `palette_unknown` | Drawn by the GPU, so the CPU copy cannot name it |
| `other_format` | A format no pack uses |
| `skipped: region` | Partly used texture, not replaced yet (see Limits) |

### Limits

These textures are not replaced yet and keep their original look. The launcher's
Texture packs page says so too.

* **Partly used textures.** These are drawn from a clamped region of a texture, or with
  region repeat. parallel-gs caches only that region, while pack names cover the whole
  texture.
  * In a 20-second check in J's Bar (File #1), every one of these skips came from a
    single small 4-bit texture (32 × 32, clamped to 20 × 20) that the game re-uploads
    constantly. All the other textures were looked up, and 91% were found in the pack.
  * A first attempt to replace them (sampling the whole-texture image through the clamp)
    froze the game a few seconds into play. It was reverted, and these textures are
    left alone for now.
* **Textures with mipmaps.**
* **Textures sampled through a region repeat.**
* **Textures read back from render targets** (feedback, post effects).
* **Textures sampled at super-sampled resolution.**

## High-resolution output (4K)

**Graphics > Rendering** has four settings for high-resolution screens:

* **Internal resolution**: Native (640 × 448), 2× (1280 × 896) or 4× (2560 × 1792). 4×
  is the renderer's maximum (16 samples per pixel). Use it for 1440p and 4K screens.
* **Image scaling**: Bilinear, Nearest, **Bicubic** (Catmull-Rom) or **Lanczos**
  (3 lobes).
  * Bicubic and Lanczos keep edges crisp when the picture is enlarged.
  * When a 4× picture is shown on a smaller screen, the filter widens with the ratio,
    up to 2×. The result is smooth rather than shimmering.
* **Sharpening**: Off, Low, Medium or High. This is contrast-adaptive sharpening,
  applied after scaling.
* **PS2 dithering**: Original or Off. At 2× and 4× the PS2's 4 × 4 ordered dither shows
  as a screen-door pattern. Off gives smooth gradients.

The launcher passes each setting to the game in an environment variable:

| Setting | Variable | Values |
| --- | --- | --- |
| Image scaling | `REO_DISPLAY_FILTER`, `REO_UPSCALE_FILTER` | `linear` / `nearest`; `off` / `bicubic` / `lanczos` |
| Sharpening | `REO_SHARPENING` | `0`–`7` (the launcher uses 0, 2, 4, 7) |
| PS2 dithering | `REO_DITHERING` | `on` / `off` |

Where each setting is applied:

* **Scaling and sharpening** run in the final presentation shader,
  `present_upscale.glsl`. Flag bits 2-4 and 29-31 in `present_native.frag` select
  them.
* **The three presenters** (Windows, Linux and macOS) read the variables through
  `reo_gpu_present::qualityFlags()` in `presentation_mode.h`.
* **The Graphics preview** applies the same scaling and sharpening to Kevin.

A good starting point for 4K:

* Internal resolution 4×
* Image scaling Lanczos
* Sharpening Low
* PS2 dithering Off
* Anisotropic filtering 16×
* an HD texture pack
