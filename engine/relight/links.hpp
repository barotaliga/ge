// THE LINKS OF A CORNER, on their way into the field: which tiles its rays met, which pieces of
// what glows and which of the sky's, each with the share of its view it fills. relight/solve.cpp's
// own.
//
// ge:summary What a corner's rays met made into its links: tiles, pieces of what glows, the sky's
// ge:keywords relight links keep_links name_glows glint corner bounce radiosity sky-link
// ge:skill render
// ge:test tests/relight_field_test.cpp
#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <tuple>
#include <vector>

#include "relight/field.hpp"

namespace ge::relight {

// Tiles a corner keeps a link to: the ones that fill most of its view.
inline constexpr size_t kMostLinks = 48;
// A link's tile while the pieces of what glows have no numbers yet: this and on, the sky's pieces.
inline constexpr uint32_t kSkyLink = 0xffffff00u;
inline constexpr uint32_t kEvenSky = 0xfffffffeu;  // a sky without pieces, seen through a door

struct SeenTile {
  uint32_t tile, dir, gate;
};
struct Found {
  Link link;
  std::array<float, 3> way;
  uint32_t gate = kNoGate;
};
struct Glint {  // the rays of a corner that met one piece of what glows
  std::array<int, 4> piece;
  int rays;
  std::array<double, 3> way, at;
  uint32_t gate = kNoGate;
};

// The pieces of what glows numbered in the order the corners meet them, each corner's last links
// sent to them, a piece's middle the mean of where the rays met it.
template <class Glints, class Links>
void name_glows(const bake::Scene& scene, const Glints& glints, Links& links, Field& field) {
  std::map<std::array<int, 4>, uint32_t> number;
  std::vector<std::array<double, 4>> met;
  field.glows.clear();
  for (size_t i = 0; i < glints.size(); i++) {
    if (links[i].empty()) continue;
    size_t at = links[i].size() - glints[i].size();
    for (const auto& g : glints[i]) {
      const auto [it, fresh] =
          number.try_emplace(g.piece, static_cast<uint32_t>(field.glows.size()));
      if (fresh) {
        Glow made;
        made.material = static_cast<uint32_t>(g.piece[0]);
        std::copy_n(scene.materials[made.material].emit, 3, made.emit);
        field.glows.push_back(made);
        met.push_back({0, 0, 0, 0});
      }
      for (size_t k = 0; k < 3; k++) met[it->second][k] += g.at[k];
      met[it->second][3] += g.rays;
      links[i][at++].link.tile = static_cast<uint32_t>(field.tiles.size()) + it->second;
    }
  }
  for (size_t g = 0; g < field.glows.size(); g++)
    for (size_t k = 0; k < 3; k++)
      field.glows[g].centre[k] = static_cast<float>(met[g][k] / met[g][3]);
}

// One link a tile met (one a doorway it is met through), weighed by its rays; past kMostLinks the
// least go, and the kept ones take their share.
template <class Hits, class World, class Out>
void keep_links(Hits& hits, int good, const World& world, Out& out) {
  std::sort(hits.begin(), hits.end(), [](const auto& a, const auto& b) {
    return std::tie(a.tile, a.gate, a.dir) < std::tie(b.tile, b.gate, b.dir);
  });
  for (size_t a = 0; a < hits.size();) {
    size_t b = a;
    double way[3] = {0, 0, 0};
    for (; b < hits.size() && hits[b].tile == hits[a].tile && hits[b].gate == hits[a].gate; b++) {
      float d[3];
      world(hits[b].dir, d);
      for (int k = 0; k < 3; k++) way[k] += d[k];
    }
    const auto n = static_cast<double>(b - a);
    out.push_back({{hits[a].tile, static_cast<float>(n / good)},
                   {static_cast<float>(way[0] / n), static_cast<float>(way[1] / n),
                    static_cast<float>(way[2] / n)},
                   hits[a].gate});
    a = b;
  }
  if (out.size() <= kMostLinks) return;
  std::stable_sort(out.begin(), out.end(),
                   [](const auto& a, const auto& b) { return a.link.weight > b.link.weight; });
  double all = 0, kept = 0;
  for (size_t k = 0; k < out.size(); k++) (k < kMostLinks ? kept : all) += out[k].link.weight;
  out.resize(kMostLinks);
  for (auto& f : out) f.link.weight = static_cast<float>(f.link.weight * (all + kept) / kept);
}

}  // namespace ge::relight
