// The served match's broadcast (gen3/serve_tv.hpp) over a toy match (an entity of one number, a
// player of one number, four seats): taken off the rules by the calls every served match answers,
// written from the first keyframe on, a byte for a pass with no step, its told lines told once,
// and a watcher's view the bytes of the live one through the server core's hooks.
//
// ge:summary Test: a served match broadcast off its rules and watched by the core's hooks
// ge:keywords test serve-tv broadcast capture audience watch-hooks keyframe told-lines
// ge:skill gen3 replay testing
#include <cstdint>
#include <string>
#include <vector>

#include "check.hpp"
#include "gen3/delta.hpp"
#include "gen3/serve_tv.hpp"
#include "gen3/tv_impl.hpp"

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
  static constexpr int32_t kMinusZero = INT32_MIN;  // read back as zero, as a float's -0 is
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
    if (changed) w.write_long(to->value == kMinusZero ? 0 : to->value);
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

// The part of a served match (serve.hpp) the broadcast reads.
struct Match {
  struct Line {
    int32_t client = -1;
    std::string text;
  };
  struct End {
    struct {
      std::vector<std::string> strings = std::vector<std::string>(8);
    } game;
  };
  struct Ent {
    gn::PickEnt pick;
    Toy::Entity state;
  };
  static constexpr int32_t kNobody = 1, kOne = 2, kAllBut = 4;
  static constexpr gn::PickRules kPick = {
      .flags = {.to_nobody = kNobody, .to_one = kOne, .to_all_but_one = kAllBut}};

  bool running = true;
  int32_t time = 1000;
  bool keep_told = false;
  std::vector<Line> told;
  End end;
  std::vector<int> health = {0, 100, 0, 50};  // 0: nobody in the seat
  std::vector<Ent> ents;

  const End& serve_end() const { return end; }
  int rules_seats() const { return static_cast<int>(health.size()); }
  bool rules_has(int slot) const { return health[static_cast<size_t>(slot)] != 0; }
  Toy::Player rules_player(int slot) const { return {health[static_cast<size_t>(slot)]}; }
  int rules_entity_count() const { return static_cast<int>(ents.size()); }
  gn::PickEnt rules_pick(int n) const { return ents[static_cast<size_t>(n)].pick; }
  const Toy::Entity& rules_state(int n) const { return ents[static_cast<size_t>(n)].state; }

  void add(int32_t value, int32_t flags = 0, int32_t client = 0, bool linked = true) {
    Ent e;
    e.pick.linked = linked;
    e.pick.flags = flags;
    e.pick.single_client = client;
    e.state.value = value;
    ents.push_back(e);
  }
};

Match match() {
  Match m;
  m.end.game.strings[2] = "arena";
  m.add(7);
  m.add(8, Match::kOne, 1);
  m.add(9, Match::kAllBut, 1);
  m.add(10, Match::kNobody);
  m.add(11, 0, 0, false);  // not in the world
  return m;
}

}  // namespace

TEST(a_match_is_taken_with_who_each_entity_is_for) {
  const Match m = match();
  State s;
  gn::serve_tv_capture(m, s);
  CHECK(s.server_time == 1000 && s.strings[2] == "arena");
  CHECK(!s.players[0].present && s.players[1].state.health == 100 && s.players[3].present);
  CHECK(s.entities[0].present && s.entities[0].audience == gn::TvFor::everyone);
  CHECK(s.entities[1].audience == gn::TvFor::only && s.entities[1].client == 1);
  CHECK(s.entities[2].audience == gn::TvFor::all_but && s.entities[2].state.number == 2);
  CHECK(!s.entities[3].present && !s.entities[4].present);
}

TEST(what_left_the_match_keeps_nothing_of_what_it_was) {
  Match m = match();
  State s;
  gn::serve_tv_capture(m, s);
  m.health[1] = 0;
  m.ents[0].pick.linked = false;
  gn::serve_tv_capture(m, s);
  CHECK(!s.players[1].present && s.players[1].state.health == 0);
  CHECK(!s.entities[0].present && s.entities[0].state.value == 0);
  m.running = false;  // between levels: nobody and nothing
  gn::serve_tv_capture(m, s);
  CHECK(!s.players[3].present && !s.entities[1].present);
}

TEST(a_watcher_moved_on_by_the_frames_sees_what_the_live_match_shows) {
  Match m = match();
  gn::ServeTv<Game> tv;
  std::vector<uint8_t> bytes;
  gn::serve_tv_frame(tv, m, bytes);
  CHECK(bytes.empty() && !m.keep_told);  // nobody records: nothing is written or kept
  gn::serve_tv_keyframe(tv, m, bytes);
  CHECK(!bytes.empty() && m.keep_told);

  ge::server::ServerGame hooks;
  gn::tv_watch_hooks<Game>(hooks);
  void* w = hooks.watch_open();
  std::string error;
  CHECK_MSG(hooks.watch_keyframe(w, bytes, error), error);
  CHECK(hooks.watch_players(w) == 4);

  bytes.clear();
  gn::serve_tv_frame(tv, m, bytes);
  CHECK(bytes.size() == 1);  // no step of the rules since

  m.time += 50;
  m.health[1] = 130;
  m.ents[1].state.value = 80;
  m.ents[2].state.value = Toy::kMinusZero;  // player 3 is shown it: what a watcher read counts
  m.told.push_back({1, "print hit"});
  bytes.clear();
  gn::serve_tv_frame(tv, m, bytes);
  CHECK(m.told.empty() && tv.kept.lines.size() == 1 && tv.kept.lines[0].text == "print hit");
  CHECK_MSG(hooks.watch_frame(w, bytes, error), error);
  for (const int player : {1, 3}) {
    std::vector<uint8_t> live, kept;
    gn::serve_player_view<Game>(m, player, live);
    hooks.watch_view(w, player, kept);
    CHECK(!live.empty() && live == kept);
  }
  hooks.watch_close(w);
}
