// The kit's multi-view broadcast (gen3/tv.hpp) over toy records (an entity of one number, a
// player of one number) and four players: a keyframe read back whole, a frame of what moved, the
// one-byte frame of nothing new, a player's view keeping only what that player was shown, damage
// refused, and the TV wire's header naming the game and its level (gen3/tv_wire.hpp).
//
// ge:summary Test: the multi-view broadcast over toy records: keyframes, frames, views, the wire
// ge:keywords test tv multi-view keyframe frame view audience tv_wire header variant records
// ge:skill gen3 replay testing
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "check.hpp"
#include "gen3/delta.hpp"
#include "gen3/tv_impl.hpp"
#include "gen3/tv_wire.hpp"

namespace gn = ge::gen3;

namespace {

struct Toy {
  struct Entity {
    int number = 0;
    int32_t value = 0;
  };
  struct Player {
    int32_t health = 0;
  };
  static constexpr int kEntityBits = 6;
  static void write_entity(gn::BitWriter& w, const Entity& from, const Entity* to, bool force) {
    if (!to) {
      w.write_bits(from.number, kEntityBits);
      w.write_bits(1, 1);
      return;
    }
    const bool changed = to->value != from.value;
    if (!changed && !force) return;
    w.write_bits(to->number, kEntityBits);
    w.write_bits(0, 1);
    w.write_bits(changed ? 1 : 0, 1);
    if (changed) w.write_long(to->value);
  }
  static bool read_entity(gn::BitReader& r, const Entity& from, Entity& to, int number) {
    if (r.read_bits(1)) {
      to = {gn::kEntityNoneOf<Toy>, 0};
      return false;
    }
    to = from;
    to.number = number;
    if (r.read_bits(1)) to.value = r.read_long();
    return true;
  }
  static void write_player(gn::BitWriter& w, const Player* from, const Player& to) {
    gn::write_time(w, from ? from->health : 0, to.health);
  }
  static void read_player(gn::BitReader& r, const Player* from, Player& to) {
    to.health = gn::read_time(r, from ? from->health : 0);
  }
};

struct Game {
  using Records = Toy;
  static constexpr int kMaxClients = 4;
};
using State = gn::TvState<Game>;

State match() {
  State s;
  s.server_time = 1000;
  s.strings[gn::kCsServerInfo] = "\\mapname\\arena";
  s.players[1] = {true, {100}};
  s.entities[10] = {true, gn::TvFor::everyone, 0, {10, 7}};
  s.entities[11] = {true, gn::TvFor::only, 1, {11, 8}};     // shown to player 1 alone
  s.entities[12] = {true, gn::TvFor::all_but, 1, {12, 9}};  // shown to all but player 1
  return s;
}

}  // namespace

TEST(a_keyframe_reads_back_whole_and_a_frame_moves_it_on) {
  const State a = match();
  std::vector<uint8_t> bytes;
  gn::tv_write_keyframe(a, bytes);
  State got;
  std::string error;
  CHECK(gn::tv_read(got, bytes, error));
  CHECK(got.server_time == 1000 && got.strings[gn::kCsServerInfo] == a.strings[gn::kCsServerInfo]);
  CHECK(got.players[1].present && got.players[1].state.health == 100 && gn::tv_players(got) == 2);
  CHECK(got.entities[11].audience == gn::TvFor::only && got.entities[11].state.value == 8);
  State b = a;
  b.server_time = 1050;
  b.players[1].state.health = 120;
  b.entities[10].present = false;
  b.lines.push_back({-1, "print hello"});
  bytes.clear();
  gn::tv_write_frame(a, b, bytes);
  CHECK(gn::tv_read(got, bytes, error));
  CHECK(got.server_time == 1050 && got.players[1].state.health == 120 && !got.entities[10].present);
  CHECK(got.lines.size() == 1 && got.lines[0].client == -1 && got.lines[0].text == "print hello");
  State c = b;
  c.lines.clear();
  bytes.clear();
  gn::tv_write_frame(c, c, bytes);
  CHECK(bytes.size() == 1);  // nothing new: one byte
  CHECK(gn::tv_read(got, bytes, error) && got.lines.empty());
}

TEST(a_view_keeps_only_what_the_player_was_shown) {
  const State a = match();
  std::vector<uint8_t> view, other;
  gn::tv_view(a, 1, view);
  State b = a;
  b.entities[12].state.value = 99;  // not shown to player 1: the view does not move
  gn::tv_view(b, 1, other);
  CHECK(!view.empty() && view == other);
  b.entities[11].state.value = 99;  // shown to player 1 alone: it does
  other.clear();
  gn::tv_view(b, 1, other);
  CHECK(view != other);
  std::vector<uint8_t> none;
  gn::tv_view(a, 2, none);  // not in
  CHECK(none.empty());
}

TEST(bytes_that_are_no_frame_are_refused) {
  State s;
  std::string error;
  const std::vector<uint8_t> junk = {9, 1, 2};
  CHECK(!gn::tv_read(s, junk, error) && !error.empty());
}

TEST(the_wire_names_the_game_and_level_in_its_header) {
  gn::TvWire w;
  w.server = "node";
  std::vector<uint8_t> keyframe;
  gn::tv_write_keyframe(match(), keyframe);
  gn::tv_wire_keyframe(w, "toy", "arena", keyframe, 100);
  CHECK(!gn::tv_wire_due(w, 100 + gn::kWireKeyframeMs - 1) &&
        gn::tv_wire_due(w, 100 + gn::kWireKeyframeMs));
  gn::tv_wire_frame(w, std::vector<uint8_t>{3}, 200);
  gn::tv_wire_tick(w, 100 + gn::kWireBlockMs);
  const std::vector<uint8_t> file = gn::tv_wire_fresh(w);
  ge::replay::StreamReader r;
  std::string error;
  CHECK(ge::replay::read_stream_header(file, r, error));
  std::string variant, map;
  for (const auto& [k, v] : r.header.meta) {
    if (k == "variant") variant = v;
    if (k == "map") map = v;
  }
  CHECK(variant == "toy" && map == "arena" && w.keyframes == 1 && w.frames == 1 && w.blocks == 1);
  CHECK(gn::tv_wire_fresh(w).empty());
}
