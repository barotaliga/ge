// The live map's pawn (pawn.hpp): a few eight-sided columns and a head, each in one flat colour.
//
// ge:summary The live map's plain little person built out of columns, and the sides' colours
// ge:keywords live-map pawn person side-colour column
// ge:skill map-design
#include "shooters_edge/livemap/pawn.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <span>

namespace shooters_edge::livemap {

namespace {

using ge::overview::Mesh;

constexpr int kSides = 8;
// The texture's columns, one flat colour each.
enum Dye : uint8_t { kClothes, kLegs, kSkin, kSteel, kDyes };
constexpr int kTexels = 4;  // a colour's square, texels

using Point = std::array<float, 3>;

uint32_t vertex(Mesh& m, const Point& p, Dye dye) {
  const auto id = uint32_t(m.pos.size() / 3);
  m.pos.insert(m.pos.end(), {p[0], p[1], p[2]});
  const float left = float(dye * kTexels);
  m.st.insert(m.st.end(), {left + kTexels / 2.0f, kTexels / 2.0f});
  m.rect.insert(m.rect.end(), {left, 0, float(kTexels), float(kTexels)});
  return id;
}

// A ring of a column: its middle, its half width along the column's two cross axes.
struct Ring {
  Point at;
  float a = 0, b = 0;
};

// A closed column through `rings`, crossed by the axes `u` and `v`.
void column(Mesh& m, std::span<const Ring> rings, const Point& u, const Point& v, Dye dye) {
  const auto first = uint32_t(m.pos.size() / 3);
  for (const Ring& r : rings)
    for (int i = 0; i < kSides; ++i) {
      const double t = 6.283185307179586 * (i + 0.5) / kSides;
      const float a = r.a * float(std::cos(t)), b = r.b * float(std::sin(t));
      vertex(m,
             {r.at[0] + a * u[0] + b * v[0], r.at[1] + a * u[1] + b * v[1],
              r.at[2] + a * u[2] + b * v[2]},
             dye);
    }
  for (uint32_t k = 0; k + 1 < rings.size(); ++k)
    for (uint32_t i = 0; i < kSides; ++i) {
      const uint32_t j = (i + 1) % kSides;
      const uint32_t p = first + k * kSides, q = p + kSides;
      m.idx.insert(m.idx.end(), {p + i, p + j, q + j, p + i, q + j, q + i});
    }
  const uint32_t low = vertex(m, rings.front().at, dye), high = vertex(m, rings.back().at, dye);
  const uint32_t top = first + uint32_t(rings.size() - 1) * kSides;
  for (uint32_t i = 0; i < kSides; ++i) {
    const uint32_t j = (i + 1) % kSides;
    m.idx.insert(m.idx.end(), {low, first + j, first + i, high, top + i, top + j});
  }
}

}  // namespace

uint32_t side_colour(std::string_view team) {
  if (team == "red" || team == "axis") return kSideColours[0];
  if (team == "blue" || team == "allies") return kSideColours[1];
  return kNoSide;
}

Mesh pawn_mesh(uint32_t colour) {
  Mesh m;
  m.tw = kTexels * kDyes;
  m.th = kTexels;
  m.tex.resize(size_t(m.tw) * size_t(m.th) * 4);
  const auto darker = [](uint32_t c) {
    return ((c >> 16 & 255) * 5 / 9) << 16 | ((c >> 8 & 255) * 5 / 9) << 8 | (c & 255) * 5 / 9;
  };
  const uint32_t dyes[kDyes] = {colour, darker(colour), 0xe3b58f, 0x4a4d54};
  for (int y = 0; y < m.th; ++y)
    for (int x = 0; x < m.tw; ++x) {
      const uint32_t c = dyes[x / kTexels];
      uint8_t* to = &m.tex[(size_t(y) * size_t(m.tw) + size_t(x)) * 4];
      to[0] = uint8_t(c >> 16), to[1] = uint8_t(c >> 8), to[2] = uint8_t(c), to[3] = 255;
    }
  const Point x{1, 0, 0}, y{0, 1, 0}, z{0, 0, 1};
  for (const float side : {-5.0f, 5.0f}) {
    const Ring leg[] = {{{1, side, -24}, 5, 3.5f}, {{0, side, 0}, 4.5f, 4.5f}};
    column(m, leg, x, y, kLegs);
    const Ring arm[] = {{{0, side * 2.1f, 15}, 3, 3}, {{12, side * 0.7f, 8}, 2.5f, 2.5f}};
    column(m, arm, y, z, kClothes);
  }
  const Ring body[] = {{{0, 0, -2}, 5.5f, 8}, {{0, 0, 13}, 6.5f, 10.5f}, {{0, 0, 18}, 4, 6}};
  column(m, body, x, y, kClothes);
  const Ring head[] = {
      {{1, 0, 17}, 3, 3}, {{1, 0, 21}, 6, 5.5f}, {{1, 0, 27}, 6, 5.5f}, {{1, 0, 31}, 3, 3}};
  column(m, head, x, y, kSkin);
  const Ring gun[] = {{{4, 0, 8}, 2.5f, 3}, {{27, 0, 8}, 1.8f, 1.8f}};
  column(m, gun, y, z, kSteel);
  return m;
}

}  // namespace shooters_edge::livemap
