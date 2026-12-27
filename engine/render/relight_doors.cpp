// The doorways on the GPU: `Relight::gates` as relight_bounce.wgsl reads it (a head, the stand-ins,
// the tiles lit through a door, their lamps), and each frame's openness.
//
// ge:summary Defines relight_open, set_relight_gates, turn_relight_doors, stage_relight_gates
// ge:keywords relight door doorway openness gates stand-in door-lamp box-overlap
// ge:skill render
// ge:test tests/render_relight_test.cpp
#include "render/relight_doors.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <map>
#include <utility>

namespace ge::render {

namespace {

using BU = wgpu::BufferUsage;

constexpr float kShows = 1.0f / 256;  // of a doorway: less of a change is let lie
constexpr float kAjar = 0.03f;        // a door this near to shut or open is

// How much of what comes by `gate` gets through.
float let_by(const Relight& r, uint32_t gate) {
  float open = 1;
  for (const uint32_t d : {gate & 0xffffu, gate >> 16})
    if (d != relight::kNoDoor) open *= r.door_open[d];
  return open;
}

}  // namespace

float relight_open(const bake::DoorBox& shut, std::span<const RelightDoor> doors) {
  float filled = 0;
  for (const RelightDoor& d : doors) {
    float part = 1;
    for (int k = 0; k < 3 && part > 0; k++) {
      const float side = std::max(shut.high[k] - shut.low[k], 1e-3f);
      const float over = std::min(shut.high[k], d.high[k]) - std::max(shut.low[k], d.low[k]);
      part *= std::clamp(over / side, 0.0f, 1.0f);
    }
    filled += part;
  }
  const float open = 1 - std::min(filled, 1.0f);
  return open < kAjar ? 0.0f : (open > 1 - kAjar ? 1.0f : open);
}

void set_relight_gates(gpu::Device& device, Relight& r, const relight::Field& field) {
  r.doorways = field.doors;
  r.door_open.assign(field.doors.size(), 1.0f);
  r.door_lamps.clear();
  std::map<std::pair<uint32_t, uint32_t>, uint32_t> number;  // of a lamp behind a gate
  std::vector<uint32_t> tiles, lamps;
  for (const relight::DoorLamp& d : field.door_lamps) {
    const auto [it, fresh] =
        number.try_emplace({d.lamp, d.gate}, static_cast<uint32_t>(r.door_lamps.size()));
    if (fresh) r.door_lamps.push_back({d.lamp, d.gate});
    const auto at = static_cast<uint32_t>(lamps.size() / 4);
    if (tiles.empty() || tiles[tiles.size() - 4] != d.tile)
      tiles.insert(tiles.end(), {d.tile, at, 0, 0});
    tiles[tiles.size() - 2]++;
    lamps.insert(lamps.end(), {static_cast<uint32_t>(r.still.size()) + it->second,
                               std::bit_cast<uint32_t>(d.share), 0, 0});
  }
  r.through = static_cast<uint32_t>(field.through.size());
  r.door_tiles = static_cast<uint32_t>(tiles.size() / 4);
  // The head: how many of each, the doorways' first row in `changes`, the first stand-in in `sent`.
  std::vector<uint32_t> words = {r.through, r.door_tiles,
                                 static_cast<uint32_t>(r.still.size() + r.door_lamps.size()),
                                 static_cast<uint32_t>(field.senders())};
  words.reserve(4 + field.through.size() * 4 + tiles.size() + lamps.size());
  for (const relight::Through& t : field.through)
    words.insert(words.end(), {t.tile, t.gate,
                               static_cast<uint32_t>(float_to_half(t.light[0])) |
                                   static_cast<uint32_t>(float_to_half(t.light[1])) << 16,
                               static_cast<uint32_t>(float_to_half(t.light[2]))});
  words.insert(words.end(), tiles.begin(), tiles.end());
  words.insert(words.end(), lamps.begin(), lamps.end());
  r.gates = make_buffer(device, "relight.gates", words.size() * 4, BU::Storage);
  device.queue.WriteBuffer(r.gates, 0, words.data(), words.size() * 4);
}

bool turn_relight_doors(Relight& r, std::span<const RelightDoor> doors) {
  bool moved = false;
  for (size_t d = 0; d < r.doorways.size(); d++) {
    const float open = relight_open(r.doorways[d], doors);
    const bool ends = (open <= 0 || open >= 1) && open != r.door_open[d];
    if (!ends && std::fabs(open - r.door_open[d]) < kShows) continue;
    r.door_open[d] = open;
    moved = true;
  }
  return moved;
}

bool relight_doors_shut(const Relight& r) {
  return std::any_of(r.door_open.begin(), r.door_open.end(), [](float open) { return open < 1; });
}

size_t relight_gate_rows(const Relight& r) { return r.door_lamps.size() + r.doorways.size(); }

void stage_relight_gates(const Relight& r, std::vector<float>& changes) {
  for (const RelightDoorLamp& d : r.door_lamps) {
    const float less = r.level[d.lamp] * (let_by(r, d.gate) - 1);
    for (const double c : r.still[d.lamp].colour) changes.push_back(static_cast<float>(c) * less);
    changes.push_back(0);
  }
  for (const float open : r.door_open) changes.insert(changes.end(), {open, 0, 0, 0});
}

}  // namespace ge::render
