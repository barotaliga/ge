// A HELD SET'S SKINS IN ONE PICTURE: the renderer lays every held weapon's skin side by side in one
// atlas (engine/render/morph.hpp), and a built weapon's is wide enough that eight of them fill it.
// A game with more weapons of ours than that (Quake II's eleven, Quake III Arena's nine) has each
// skin drawn smaller, all of them by as much, until the whole set fits; a set that fits is left as
// it is. The colours are averaged as light, so a skin drawn smaller is no darker.
//
// ge:summary A held set's skins drawn smaller, all alike, until the set fits the renderer's atlas
// ge:keywords held-skins atlas fit_skins fit_width shrink resample mip area-average
// ge:skill held-weapons render
// ge:test tests/shooters_edge_held_skins_test.cpp
#pragma once

#include <span>

#include "viewmodel/held.hpp"

namespace shooters_edge::view {

inline constexpr int kHeldAtlasPx = 4096;  // the atlas's side (render::kMorphAtlasSize)

// The widest whole width, at most `width`, at which `count` pictures of `width` by `height` fit a
// square of `side` laid in rows with a pixel between them.
int fit_width(int count, int width, int height, int side = kHeldAtlasPx);

// Every skin wider than the set can hold drawn at that width: colour, glow, shine and material.
void fit_skins(std::span<ge::viewmodel::HeldModel> set);

}  // namespace shooters_edge::view
