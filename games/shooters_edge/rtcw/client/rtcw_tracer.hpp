// WHAT THIS GAME'S EFFECTS MEET IN A MAP, whosever map it is: a map with brushes by its brushes,
// a map that keeps only a tree of open and solid leaves (Quake's) by that tree.
//
//   RtcwTracer way(map, brushes);        // `brushes`: null on a map without
//   way.trace(from, to, low, high, mask) // a Quake map's by the line alone, whatever the box
//   way.contents(at)                     // this game's contents bits
//
// On a Quake map the leaf's kind stands for the contents (solid, water, slime, lava), its sky
// turns everything away as this game's does, and what a wall is made of (wood, metal, loose
// earth) is read off its texture's name.
//
// ge:summary A line through any classic map with this game's contents and surface words
// ge:keywords rtcw classic-remix tracer line-trace leaf-tree solid-leaf surface-class
// ge:skill render
// ge:test tests/rtcw_tracer_test.cpp
#pragma once

#include <cstdint>

#include "brush/map.hpp"
#include "brush/trace.hpp"

namespace shooters_edge::client {

class RtcwTracer {
 public:
  // By its brushes: every map of this game's own.
  RtcwTracer(ge::brush::BrushTracer& brushes) : map_(&brushes.map()), brushes_(&brushes) {}
  RtcwTracer(const ge::brush::Map& map, ge::brush::BrushTracer* brushes)
      : map_(&map), brushes_(brushes) {}

  ge::brush::Trace trace(const float* from, const float* to, const float* low, const float* high,
                         int32_t mask) const;
  int32_t contents(const float* at) const;

 private:
  const ge::brush::Map* map_;
  ge::brush::BrushTracer* brushes_;
};

}  // namespace shooters_edge::client
