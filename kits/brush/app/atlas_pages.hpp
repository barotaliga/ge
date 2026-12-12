// THE TEXTURES STREAMED (M105, `r_virtual_textures`): the map's texture atlas (draw_data.hpp's
// Scene::textures, the enhanced textures four times the classic size and more) kept on the CPU and
// put behind one virtual texture (render/virtual_texture.hpp), so the GPU holds only the pages the
// frame reads: a fixed atlas of tiles instead of the whole picture and its mips. The world's
// shader reads a texel through `atlas_texel` (bsp.wgsl, its `vt` feature): the page table to the
// tile, the tile's texel, the page marked as read; a page not in yet reads its nearest coarser
// page that is, so a wall comes in blurred and sharpens a frame or two later.
//
// The virtual texture is the atlas padded to a page times a power of two each way; its mips are the
// atlas's own (each texture's mips as the file has them) and, below the last one, the 2 x 2 mean
// of the level above, down to the mip that is one page. Nothing is copied: a page is cut from the
// scene's levels when the stream asks for it.
//
// ge:summary The map's texture atlas streamed through a virtual texture: the pages, the fill,
// ge:summary the frame
// ge:keywords virtual-texture r_virtual_textures atlas streaming page-table feedback residency
// ge:keywords atlas_texel vt textures enhanced-textures memory
// ge:skill brush render
// ge:test tests/brush_atlas_pages_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "brush/app/draw_data.hpp"
#include "render/virtual_texture.hpp"

namespace ge::brush::app {

// The atlas's tiles a side (each a page of kAtlasPage texels and its border): 24 x 24 tiles of
// 136 texels, 42 MB of RGBA8, whatever the size of the textures behind it.
inline constexpr uint32_t kAtlasPage = 128;
inline constexpr uint32_t kAtlasTiles = 24;
// The pages a frame streams in at most (the rest the next frames').
inline constexpr int kAtlasUploads = 48;
// The frames the world lets the GPU hold while it streams (a swap chain paces a window; a lab has
// none).
inline constexpr int32_t kPagesInFlight = 3;

// The virtual texture's shape for `atlas`: its size padded to a page times a power of two each
// way. `width` 0 when the atlas is empty.
render::VirtualTextureDesc atlas_pages_desc(const Atlas& atlas);

// The levels below the atlas's last, down to the virtual texture's last mip, each the 2 x 2 mean
// of the one above (the atlas's padding counted as its edge texel); [0] is mip `atlas.mips`.
std::vector<std::vector<uint8_t>> atlas_extra_mips(const Atlas& atlas,
                                                   const render::VirtualTextureDesc& desc);

// The page filler: mip m's texel (x, y) from the atlas's level m (clamped to its size), or from
// `extra` below its last level. `atlas` must outlive the filler (the scene does).
render::VtFill atlas_pages_fill(const Atlas& atlas, const render::VirtualTextureDesc& desc,
                                std::shared_ptr<const std::vector<std::vector<uint8_t>>> extra);

struct BspDraw;

// The streamed atlas made for `scene` into `draw.pages` when `draw.pages_wanted` (set_bsp_pages);
// false, with `pages` empty, otherwise (create_bsp then makes the whole atlas).
bool create_atlas_pages(gpu::Device& device, BspDraw& draw, const Scene& scene);

}  // namespace ge::brush::app
