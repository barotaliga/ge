// THE SKY A TILE GIVES BACK: which pieces of the dome its corners see, off their links, the ones
// through a doorway too. A light worked out on the CPU (a figure's, a pool's) follows the hour by
// it as the walls do on the GPU, to the first bounce.
//
// ge:summary Visits the pieces of the sky a tile's corners see, each with its share of their view
// ge:keywords relight sky-dome sky_seen sky-link hour tile-albedo first-bounce
// ge:skill render
// ge:test tests/relight_pool_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>

#include "relight/field.hpp"

namespace ge::relight {

// `add(piece, share)` for each piece the corners of tile `t` see, the mean of the four; a piece may
// come more than once. Nothing in a field built without a dome.
template <class Add>
void sky_seen(const Field& field, uint32_t t, Add&& add) {
  if (!field.dome) return;
  const size_t first = field.tiles.size() + field.glows.size(), senders = field.senders();
  for (const uint32_t n : field.tiles[t].node) {
    const Node& node = field.nodes[n];
    for (uint32_t l = node.first; l < node.first + node.count; l++) {
      size_t from = field.links[l].tile;
      if (from >= senders) from = field.through[from - senders].tile;
      if (from < first || from >= senders) continue;
      add(from - first, double{field.links[l].weight} / 4);
    }
  }
}

}  // namespace ge::relight
