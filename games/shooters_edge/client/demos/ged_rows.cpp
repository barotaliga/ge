// A server's recording stepped through its game's watcher into every player's samples
// (ged_rows.hpp).
//
// voice: agent (training rows are read by the bots' labs and tools: their errors land in a lab's
// report, never in front of a player)
//
// ge:summary ged_row_tracks: the frames and commands tracks of a server recording paired per player
// ge:keywords ged-rows ged_row_tracks server-record commands-track training-rows
// ge:skill shooterbots replay bots
// ge:test tests/shooters_edge_ged_rows_test.cpp
#include "shooters_edge/client/demos/ged_rows.hpp"

#include <algorithm>
#include <map>
#include <memory>
#include <sstream>

#include "replay/commands.hpp"
#include "replay/stream.hpp"
#include "server/record.hpp"

namespace shooters_edge::client {

namespace {

namespace sh = ge::shooter;
namespace rp = ge::replay;

int sign_of(float v) { return v > 0 ? 1 : v < 0 ? -1 : 0; }

// The bit a button's name has in the header's list, -1 when none has it.
int bit_named(const rp::CommandLayout& layout, const std::string& name) {
  std::istringstream words(layout.buttons);
  std::string w;
  for (int bit = 0; words >> w; ++bit)
    if (w == name) return bit;
  return -1;
}

// One player as the pass keeps him.
struct Seen {
  bool have = false;   // `place` is his, from the frame before, and he plays on
  bool moved = false;  // `place.velocity` is known (kept, or taken from two places)
  bool cut = true;     // the next sample starts a segment
  server::WatchPlace place;
  double t = 0;      // the place's time, s
  int commands = 0;  // this frame's
  int forward = 0, side = 0;
  bool attack = false, jump = false;
  uint32_t weapon = 0, fired = 0;  // the game's numbers: in hand, and the last weapon fired
};

// The classic weapon slot (1 the axe .. 8 the arc, net_view.hpp) of the game's weapon `number`, by
// the name the recording gives it; -1 when it names none or one no slot is.
int fire_slot(const rp::CommandLayout& layout, uint32_t number) {
  static constexpr std::string_view kSlots[8] = {
      "axe",           "shotgun",          "super_shotgun",   "nailgun",
      "super_nailgun", "grenade_launcher", "rocket_launcher", "lightning"};
  const std::string name = rp::weapon_name(layout, number);
  for (int k = 0; k < 8; ++k)
    if (name == kSlots[k]) return k + 1;
  return -1;
}

// An event of the pass: a frame or a commands chunk, in time order; a frame's commands first.
struct Event {
  int64_t time_ms = 0;
  int order = 0;  // 0 commands, 1 frame
  const rp::Chunk* chunk = nullptr;
};

}  // namespace

bool ged_row_tracks(std::span<const uint8_t> file, const GedRowGame& g, GedRowRead& out,
                    std::string& error) {
  out = {};
  if (g.game == nullptr || g.place == nullptr || g.game->watch_open == nullptr ||
      g.game->watch_keyframe == nullptr || g.game->watch_frame == nullptr) {
    error =
        "the game has no watcher or no places for its recordings; next: give its server game "
        "watch hooks and a WatchPlaceFn (server/watch_place.hpp)";
    return false;
  }
  rp::StreamReader r;
  if (!rp::read_stream_header(file, r, error)) {
    error = "not a server recording: " + error + "; next: name a .ged a server wrote";
    return false;
  }
  rp::CommandLayout layout;
  if (!rp::commands_layout(r.header.meta, layout)) {
    error =
        "the recording has no commands track, so it holds no player's keys; next: record "
        "with sv_demo_inputs 1";
    return false;
  }
  for (const auto& [key, value] : r.header.meta)
    if (key == "map") out.map = value;
  const int attack_bit = bit_named(layout, "attack"), jump_bit = bit_named(layout, "jump");

  std::unique_ptr<void, void (*)(void*)> watch(g.game->watch_open(), g.game->watch_close);
  const int slots = std::clamp(g.slots, 0, static_cast<int>(rp::kCommandPlayers));
  std::vector<Seen> seen(static_cast<size_t>(slots));
  std::map<int, RowTrack> tracks;
  rp::CommandState cs;
  std::vector<rp::PlayerCommand> cmds;
  bool keyed = false;
  // Every slot's place after a frame (or the first keyframe) at `t`, s.
  const auto read_places = [&](double t) {
    for (int k = 0; k < slots; ++k) {
      Seen& p = seen[static_cast<size_t>(k)];
      server::WatchPlace now;
      g.place(watch.get(), k, now);
      if (!now.in || !now.alive) {
        p.have = p.moved = false;
        p.cut = true;
        continue;
      }
      const double dt = t - p.t;
      if (p.have && (sh::length(now.origin - p.place.origin) >= kRowTeleport || dt > kRowGapS)) {
        p.cut = true;
        p.have = false;
      }
      if (!now.has_velocity) {
        now.velocity = {};
        if (p.have && dt > 0) now.velocity = (now.origin - p.place.origin) * (1.0f / float(dt));
      }
      p.moved = now.has_velocity || p.have;
      p.place = now;
      p.t = t;
      p.have = true;
    }
  };
  rp::Block b;
  while (rp::next_block(r, b, error)) {
    rp::commands_reset(cs);
    std::vector<Event> events;
    for (const rp::Chunk& c : b.chunks) {
      if (c.track == ge::server::kRecordKeyframeTrack && !keyed) {
        if (!g.game->watch_keyframe(watch.get(), c.bytes, error)) return false;
        keyed = true;
        read_places(static_cast<double>(c.time_ms) / 1000.0);
      } else if (c.track == ge::server::kRecordFramesTrack) {
        events.push_back({c.time_ms, 1, &c});
      } else if (c.track == ge::server::kRecordCommandsTrack) {
        events.push_back({c.time_ms, 0, &c});
      }
    }
    std::stable_sort(events.begin(), events.end(), [](const Event& x, const Event& y) {
      return x.time_ms != y.time_ms ? x.time_ms < y.time_ms : x.order < y.order;
    });
    if (!keyed) {
      error = "the recording's first block has no keyframe; next: record it again whole";
      return false;
    }
    for (const Event& e : events) {
      const double t = static_cast<double>(e.time_ms) / 1000.0;
      if (e.order == 0) {
        cmds.clear();
        if (!rp::read_commands(cs, e.chunk->bytes, cmds, error)) return false;
        for (const rp::PlayerCommand& c : cmds) {
          ++out.commands;
          if (c.player >= static_cast<uint32_t>(slots)) continue;
          Seen& p = seen[c.player];
          ++p.commands;
          p.forward = sign_of(c.move[0]);
          p.side = sign_of(c.move[1]);
          p.attack = p.attack || (attack_bit >= 0 && (c.buttons >> attack_bit & 1u) != 0);
          if (c.weapon != 0) p.weapon = c.weapon;
          if (c.fired != 0) p.fired = c.fired;
          p.jump = p.jump || c.move[2] > 0 || (jump_bit >= 0 && (c.buttons >> jump_bit & 1u) != 0);
        }
        continue;
      }
      // The frame: its commands started from the places of the frame before.
      for (int k = 0; k < slots; ++k) {
        Seen& p = seen[static_cast<size_t>(k)];
        if (p.commands > 0 && p.have && p.moved) {
          out.paired += p.commands;
          RowTrack& track = tracks[k];
          if (track.map.empty()) track.map = out.map;
          if (p.cut) {
            ++track.segments;
            p.cut = false;
          }
          RowSample m;
          m.t = p.t;
          m.origin = p.place.origin;
          m.velocity = p.place.velocity;
          m.pitch = p.place.pitch;
          m.yaw = p.place.yaw;
          m.action.forward = p.forward;
          m.action.side = p.side;
          // Fired: the weapon that shot, else the one in hand, by the classic slot its name is;
          // -1 when the recording names none.
          m.action.fire = p.attack ? fire_slot(layout, p.fired != 0 ? p.fired : p.weapon) : 0;
          m.action.jump = p.jump;
          m.segment = track.segments - 1;
          track.samples.push_back(m);
        }
        p.commands = 0;
        p.attack = p.jump = false;
        p.fired = 0;
      }
      if (!g.game->watch_frame(watch.get(), e.chunk->bytes, error)) return false;
      ++out.frames;
      out.seconds = t;
      read_places(t);
    }
  }
  if (!error.empty()) return false;
  for (auto& [slot, track] : tracks) out.players.push_back({slot, std::move(track)});
  return true;
}

}  // namespace shooters_edge::client
