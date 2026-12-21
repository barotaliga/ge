// THE BITS FOR THE OTHER FAMILY'S RULES (brush/rule_bits.hpp): a window solid and a ladder and a
// current nothing to version 46's rules, a sky side stopping their missiles; the other way only
// the plain bits, a side that stops missiles without a burst sky; the map's own rules change
// nothing; a version 29 map's cells read as version 38's.
//
// ge:summary Test: a map's contents and surface bits rewritten for the other family's rules
// ge:keywords test rule_bits contents-bits surface-flags window ladder current sky noimpact
// ge:skill brush testing
#include "brush/rule_bits.hpp"

#include "brush/map.hpp"
#include "check.hpp"

namespace {

namespace br = ge::brush;

br::Map with(br::Family family, int32_t contents, int32_t flags) {
  br::Map m;
  m.family = family;
  br::Leaf leaf;
  leaf.contents = contents;
  m.leaves.push_back(leaf);
  m.brushes.push_back({.first_side = 0, .sides = 1, .contents = contents});
  br::BrushSide side;
  side.flags = flags;
  m.brush_sides.push_back(side);
  br::Texture t;
  t.contents = contents;
  t.flags = static_cast<uint32_t>(flags);
  m.textures.push_back(t);
  return m;
}

}  // namespace

TEST(version_38s_window_ladder_and_sky_to_version_46s_rules) {
  br::Map m = with(br::Family::v38, 0x2 | 0x20 | 0x40000 | 0x20000000, 0x1 | 0x4 | 0x10);
  br::rule_bits(m, br::Family::v46);
  CHECK(static_cast<int32_t>(m.brushes[0].contents) == (0x1 | 0x20));
  CHECK(static_cast<int32_t>(m.leaves[0].contents) == (0x1 | 0x20));
  CHECK(static_cast<int32_t>(m.textures[0].contents) == (0x1 | 0x20));
  CHECK(static_cast<int32_t>(m.brush_sides[0].flags) == (0x4 | 0x10 | 0x20));
}

TEST(a_see_through_side_is_no_sky_to_version_46s_rules) {
  br::Map m = with(br::Family::v38, 0x1, 0x10 | 0x2);
  br::rule_bits(m, br::Family::v46);
  CHECK(static_cast<int32_t>(m.brush_sides[0].flags) == (0x2));
}

TEST(version_46s_hint_is_no_ladder_to_version_38s_rules) {
  br::Map m = with(br::Family::v46, 0x30000000 | 0x40000 | 0x8, 0x10);
  br::rule_bits(m, br::Family::v38);
  CHECK(static_cast<int32_t>(m.brushes[0].contents) == (0x8));
  CHECK(static_cast<int32_t>(m.brush_sides[0].flags) == (0x4));
}

TEST(a_maps_own_rules_change_nothing) {
  const int32_t all = 0x2 | 0x20000000;
  br::Map m = with(br::Family::v38, all, 0x11);
  br::rule_bits(m, br::Family::v38);
  CHECK(m.brushes[0].contents == all && m.brush_sides[0].flags == 0x11);
  br::Map cells = with(br::Family::v29, 0x1, 0x4);
  br::rule_bits(cells, br::Family::v38);
  CHECK(static_cast<int32_t>(cells.brush_sides[0].flags) == (0x4));
  br::rule_bits(cells, br::Family::v46);
  CHECK(static_cast<int32_t>(cells.brush_sides[0].flags) == (0x4 | 0x10 | 0x20));
}
