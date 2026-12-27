# MCC v13 Loader Research & Layer 2 Prototype Report

**Status:** Layer 1 (Workshop Discovery & Mode-Filtered `Select Map -> XBOX | MCC` Tabs) & Layer 2 Prototype (`mcc_v13_loader.{h,cpp}`) implemented and verified against real local Steam MCC & Steam Workshop `.map` caches.

---

## 1. Verified MCC v13 PC `.map` Binary Format

Measured across retail Halo 3 MCC (`engine_id = 0x202`), Halo 3: ODST MCC (`engine_id = 0x205`), and Steam Workshop mods (`app 976730`):

| Offset | Type | Field | Notes |
| --- | --- | --- | --- |
| `0x0000` | `char[4]` | Magic | `'daeh'` (little-endian PC MCC; Xbox 360 is `'head'`) |
| `0x0004` | `uint32` | Version | `13` (MCC Gen3 PC cache; Xbox 360 retail is `11`) |
| `0x0008` | `uint32` | File Size | Header-stored size (use 64-bit disk size for >4 GB maps) |
| `0x000C` | `uint32` | Engine ID | `0x202` = Halo 3 MCC, `0x205` = Halo 3: ODST MCC |
| `0x0014` | `uint32` | `total_tags_size` | Tag arena size in RAM (fits comfortably in 64-bit host RAM) |
| `0x0020..0x002F` | `4 x uint32` | Tag Names | `count`, `buffer_offset`, `buffer_size`, `indices_offset` |
| `0x0030..0x003F` | `4 x uint32` | String IDs | `count`, `buffer_offset`, `buffer_size`, `indices_offset` |
| `0x00A0` | `char[32]` | Build Date | ASCII build timestamp |
| `0x00C0` | `char[32]` | Map Name | Internal map identifier |
| `0x00E0` | `char[256]` | Scenario Path | Used for instant mode filtering (`levels\solo\*`, `levels\multi\*`, `levels\atlas\*`) |
| `0x02E0` | `uint64` | `tag_memory_base` | 64-bit virtual base for tag section |
| `0x02E8` | `uint64` | `tags_header_va` | 64-bit VA of `tags_header` (`'sgat'` signature at `+0x44`) |
| `0x04CC..0x04DB` | `4 x int32` | `section_masks[4]` | Signed deltas for `[debug, resource, tag, localize]` (`0` in Workshop maps; nonzero in retail MCC) |
| `0x04DC..0x04FB` | `4 x {u32,u32}` | Section Table | `{offset, size}` pairs; actual file offset = `(uint32)(offset + mask)` |
| `0x3FFC` | `char[4]` | Footer | `'toof'` |

### 64-bit Tag Table Addressing
- `tags_header` (`0x48` bytes, signature `'sgat'` at `+0x44`) stores 64-bit aligned `group_count`/`groups_va`, `instance_count`/`instances_va`, and `global_count`/`globals_va`.
- Tag groups: 16 bytes each (`183` groups in Halo 3 MCC, `196` groups in Halo 3: ODST MCC).
- Tag instances: **8 bytes each** (`int16 group_idx`, `uint16 salt`, `uint32 address_token`). Virtual address decodes via `va = ((uint64_t)address_token) << 2`, keeping 4 GB–16 GB address spaces inside a 32-bit token!
- `s_tag_block` preserves the compact 12-byte layout (`count`, `address_token`, `unused`) inside the shifted-token model.

---

## 2. Measured Live Prototype Results (4 Real Local Maps)

Verified via compiled `port/app/features/mcc_v13_loader.cpp` (`-Wall -Wextra -Werror -fno-exceptions -fno-rtti`):

| Map | Source | Disk Size | Engine | Groups | Instances | Tag Arena | `scnr` / `sbsp` | `bitm` | `snd!` | `rmsh` | `rmt2` (std/total) | `pixl` / `vtsh` | `zone` / `play` | Ptr-Blocks Verified |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `guardian.map` | Steam MCC H3 | 144.8 MB | `0x202` | 183 | 10,403 | 53.9 MB | 1 / 1 | 2,116 | 2,148 | 890 | 203 / 348 | 454 / 453 | 1 / 1 | **2,466 OK** |
| `sanandreas.map` | Workshop `3835809136` | **1,400.5 MB** | `0x202` | 183 | 18,660 | **73.6 MB** | 1 / 16 | 5,750 | 2,294 | 4,236 | 219 / 364 | 470 / 469 | 1 / 1 | **6,131 OK** |
| `sc100.map` | Steam MCC ODST | 252.2 MB | `0x205` | 196 | 20,778 | 152.8 MB | 1 / 4 | 2,708 | 7,650 | 904 | 316 / 508 | 613 / 613 | 1 / 1 | **3,221 OK** |
| `01_hijacked.map` | Workshop `3097471761` | 359.7 MB | `0x205` | 196 | 11,323 | 33.4 MB | 1 / 11 | 1,875 | 3,848 | 382 | 179 / 310 | 415 / 415 | 1 / 1 | **2,197 OK** |

**Key takeaway:** Even the **1.40 GB** GTA San Andreas Los Santos Halo 3 Workshop map only needs a **73.6 MB** tag arena in RAM; the bulk (`1,324 MB`) is streamable linear textures/geometry/audio resources!

---

## 3. Steam Workshop (`976730`) Discovery & Mode Filtering

- `ModInfo.json` specifies `"Engine"` (`"Halo3"` or `"Halo3ODST"`), `"Title"."Neutral"`, `"InheritSharedFiles"` (`"FromMCC"`), and `"MultiplayerMaps"` / `"FirefightMaps"`.
- Campaign mods include `CampaignInfo.json` -> `"CampaignMaps": ["campaign/01_hijacked.json", ...]`.
- ODST **quirk discovered & fixed**: Retail MCC ODST Campaign maps (`c100`, `c200`, `h100`, `l200`, `l300`) and Firefight maps (`sc100..sc150`) both reside under `levels\atlas\*`. Explicit map-name classification runs before the folder prefix so Campaign and Firefight tabs never leak into each other.

---

## 4. Roadmap: Layer 2 Prototype → Full Playable MCC v13 Map Boot

1. **64-bit Tag Arena & Shifted-Token Fixup (`cache_swap.cpp`):** Add a v13 load branch that allocates `hdr.tags_size` directly in 64-bit memory, bypasses big-endian byte-swapping (PC MCC is already little-endian), and maps `address_token << 2` directly to arena offsets.
2. **Linear BCn Texture Upload Path (`texture_convert.cpp`):** Bypass Xenos untiling for v13 maps (`engine_id == 0x202 / 0x205`) and upload linear BC1/BC3/BC5/BC7/RGBA8 subresources straight to Vulkan images.
3. **`rmt2` Shader-Pack Template Remap (`shader_pack.cpp`):** Match v13 `rmt2` template names (`shaders\shader_templates\_*`, `shaders\decal_templates\_*`, etc.) against our existing compiled Vulkan SPIR-V modules (`203–316` standard templates match immediately; remaining specialty templates map via option-mask fallback).
4. **Audio Decode Adapter:** Decode external MCC PC FMOD Vorbis banks located at `<mcc_dir>\fmod\pc\*.fsb` (verified real headers: Halo 3 `english.fsb` = `FSB5` v1, `32,984` samples, `mode=15` Vorbis; ODST `english.fsb` = `FSB5` v1, `27,668` samples, `mode=15` Vorbis; paired with `*.fsb.info`) into the existing XAudio2/SDL audio mixer alongside XMA2.
5. **`shared.map` & Resource Section Mounting:** Mount `<mcc_dir>\maps\shared.map` (verified `892.5 MB` H3 / `93.6 MB` ODST) as a secondary read-only stream handle for `InheritSharedFiles: "FromMCC"` mods and stream resource pages on demand from 64-bit file offsets.

## 5. Verified Live Layer 2 Adapter Measurements (`mcc_v13_loader.cpp`)

Compiled with `clang++ -O2 -Wall -Wextra -Werror -fno-exceptions -fno-rtti` and tested against local Steam MCC caches + real `H3SP` v2 shader packs:

| Map | Tag Arena | `shared.map` Mounted | `rmt2` Pack Remap (exact + family / total) | Unmatched |
| --- | --- | --- | --- | --- |
| H3 `guardian.map` | 53.9 MB (10,403 tags) | Yes (892.5 MB) | `170 + 178 / 348` (`tpl=1,108`) | **0** |
| H3 `construct.map` | 55.8 MB (10,684 tags) | Yes (892.5 MB) | `168 + 186 / 354` (`tpl=1,108`) | **0** |
| ODST `sc100.map` | 152.8 MB (20,778 tags) | Yes (93.6 MB) | `479 + 29 / 508` (`tpl=857`) | **0** |
| ODST `c100.map` | 36.6 MB (5,965 tags) | Yes (93.6 MB) | `261 + 3 / 264` (`tpl=857`) | **0** |

Linear BCn layout assertions also verified exact Vulkan/DX11 sizes (`BC1 1024² = 524,288 B`, `BC7 1024² = 1,048,576 B`, `BC7 1024² × 11 mips = 1,398,128 B`, `RGBA8 512² = 1,048,576 B`, `BC5 cube 256² × 6 = 393,216 B`).
