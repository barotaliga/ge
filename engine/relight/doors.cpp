// Defines gate_between and the field's stand-ins for what is seen through a doorway.
//
// ge:summary Defines gate_between, lay_links, light_through and find_door_lamps
// ge:keywords relight door gate slab segment-box through stand-in door-lamp links
// ge:skill render
// ge:test tests/relight_doors_test.cpp
#include "relight/doors.hpp"

#include <algorithm>
#include <map>
#include <utility>

#include "core/parallel.hpp"

namespace ge::relight {

namespace {

constexpr float kSill = 0.02f;      // m round a door's box that counts as within it
constexpr float kInset = 0.03f;     // m a way must come into the box to cross it
constexpr float kInsetMost = 0.1f;  // and no more than this share of the box

bool within(const bake::DoorBox& d, const float p[3]) {
  for (int k = 0; k < 3; k++)
    if (p[k] < d.low[k] - kSill || p[k] > d.high[k] + kSill) return false;
  return true;
}

bool crosses(const bake::DoorBox& d, const float a[3], const float b[3]) {
  float from = 0, to = 1;
  for (int k = 0; k < 3; k++) {
    const float in = std::min(kInset, (d.high[k] - d.low[k]) * kInsetMost);
    const float low = d.low[k] + in - a[k], high = d.high[k] - in - a[k], step = b[k] - a[k];
    if (step == 0) {
      if (low > 0 || high < 0) return false;
      continue;
    }
    const float s = low / step, t = high / step;
    from = std::max(from, std::min(s, t));
    to = std::min(to, std::max(s, t));
    if (from >= to) return false;
  }
  return true;
}

}  // namespace

uint32_t gate_between(std::span<const bake::DoorBox> doors, const float a[3], const float b[3]) {
  uint32_t gate = kNoGate;
  int met = 0;
  const size_t count = std::min<size_t>(doors.size(), kNoDoor);
  for (size_t d = 0; d < count && met < 2; d++) {
    if (!crosses(doors[d], a, b) || within(doors[d], a)) continue;
    gate = met++ == 0 ? 0xffff0000u | static_cast<uint32_t>(d)
                      : (gate & 0xffffu) | static_cast<uint32_t>(d) << 16;
  }
  return gate;
}

void lay_links(const std::vector<std::vector<Found>>& links, Field& field,
               std::vector<std::array<float, 3>>& ways) {
  const auto first_sky = static_cast<uint32_t>(field.tiles.size() + field.glows.size()),
             first_through = static_cast<uint32_t>(field.senders());
  std::map<std::pair<uint32_t, uint32_t>, uint32_t> number;  // of a sender behind a gate
  size_t total = 0;
  for (const auto& l : links) total += l.size();
  field.links.reserve(total);
  ways.reserve(total);
  for (size_t i = 0; i < links.size(); i++) {
    field.nodes[i].first = static_cast<uint32_t>(field.links.size());
    field.nodes[i].count = static_cast<uint32_t>(links[i].size());
    for (const Found& f : links[i]) {
      Link link = f.link;
      if (link.tile == kEvenSky) {
        link.tile = kNone;
      } else if (link.tile >= kSkyLink) {
        link.tile = first_sky + (link.tile - kSkyLink);
      }
      if (f.gate != kNoGate) {
        const auto [it, fresh] =
            number.try_emplace({link.tile, f.gate}, static_cast<uint32_t>(field.through.size()));
        if (fresh) field.through.push_back({link.tile, f.gate, {0, 0, 0}});
        link.tile = first_through + it->second;
      }
      field.links.push_back(link);
      ways.push_back(f.way);
    }
  }
}

void light_through(const bake::Scene& scene, std::span<const std::array<float, 3>> sent,
                   Field& field) {
  const size_t tiles = field.tiles.size(), lit = tiles + field.glows.size();
  for (Through& t : field.through) {
    const float* light = scene.sky;
    if (t.tile < tiles) {
      light = sent[t.tile].data();
    } else if (t.tile < lit) {
      light = field.glows[t.tile - tiles].emit;
    } else if (t.tile != kNone && field.dome) {
      light = field.dome->light[t.tile - lit].data();
    }
    std::copy_n(light, 3, t.light);
  }
}

void find_door_lamps(const bake::Scene& scene, size_t workers, Field& field) {
  field.door_lamps.clear();
  if (field.doors.empty()) return;
  constexpr float kOff = 0.02f;  // m the places asked stand off the face
  std::vector<std::vector<DoorLamp>> found(field.tiles.size());
  core::parallel_bands(field.tiles.size(), workers, [&](size_t from, size_t to) {
    for (size_t t = from; t < to; t++) {
      const Tile& tile = field.tiles[t];
      const Sheet& sheet = field.sheets[tile.sheet];
      float at[5][3];
      for (int k = 0; k < 3; k++) {
        const float off = static_cast<float>(sheet.n[k]) * kOff;
        for (size_t c = 0; c < 4; c++) at[c][k] = field.nodes[tile.node[c]].p[k] + off;
        at[4][k] = tile.centre[k] + off;
      }
      for (uint32_t s = 0; s < tile.named; s++) {
        const bake::Light& l = scene.lights[tile.lamps[s]];
        // The sun passes a door at the pixel too (render/relight.hpp).
        if (l.kind == bake::LightKind::sun) continue;
        const float lamp[3] = {static_cast<float>(l.pos[0]), static_cast<float>(l.pos[1]),
                               static_cast<float>(l.pos[2])};
        const size_t first = found[t].size();
        for (const auto& p : at) {
          const uint32_t gate = gate_between(field.doors, p, lamp);
          if (gate == kNoGate) continue;
          auto it = std::find_if(found[t].begin() + static_cast<std::ptrdiff_t>(first),
                                 found[t].end(), [&](const DoorLamp& d) { return d.gate == gate; });
          if (it == found[t].end())
            it = found[t].insert(it, {static_cast<uint32_t>(t), tile.lamps[s], gate, 0});
          it->share += tile.share[s] / std::size(at);
        }
      }
    }
  });
  size_t total = 0;
  for (const auto& f : found) total += f.size();
  field.door_lamps.reserve(total);
  for (const auto& f : found) field.door_lamps.insert(field.door_lamps.end(), f.begin(), f.end());
}

}  // namespace ge::relight
