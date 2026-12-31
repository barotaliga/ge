// The kit's served match on a toy game: a level resumed from a save (the restore between the
// settle frames and the baselines, the clock's one jump, each player's resumed begin) and a game
// that keeps no saves refused. The records are Quake III Arena's; the rules are a few vectors.
//
// ge:summary Tests the kit's served match on a toy game: a level resumed from a save, unseen copies
// ge:keywords serve resume save restore serve_level_resumed resumed-begin clock-jump baseline
// ge:skill gen3 net
#include <functional>
#include <string>
#include <vector>

#include "check.hpp"
#include "gen3/serve_impl.hpp"
#include "shooters_edge/games/q3/net/q3_net_server.hpp"

using namespace shooters_edge::net;

namespace {

namespace g3 = ge::gen3;

struct Line {
  int32_t client = -1;
  std::string text;
};
struct Door {
  int32_t entity = 0;
  bool open = false;
};

constexpr int kEnts = 16, kSeats = 4;

// The served match over toy rules; `Saves` says whether it has the restore call at all.
template <bool Saves>
struct ToyServe : g3::Serve<ToyServe<Saves>, Q3EndGame, Line> {
  struct Config {
    int32_t frame_ms = 50;
    uint32_t seed = 1;
    std::string host_name = "toy", keywords, version;
  } config;
  Q3ServerEnd end;
  std::function<std::string(int, const std::string&)> admit;
  // Entity 7 stands in for nobody: never shown, but the game names it to be sent unseen.
  static constexpr g3::PickRules kPick = {
      .flags = {.stand_in = 0x100}, .portal_range = false, .unseen = true, .cap = 64};

  std::vector<ge::classic::Q3EntityState> ents = std::vector<ge::classic::Q3EntityState>(kEnts);
  std::vector<uint8_t> linked = std::vector<uint8_t>(kEnts);
  bool has[kSeats] = {};
  std::vector<int32_t> changed;
  std::vector<std::string> texts = std::vector<std::string>(4096);
  std::vector<Line> out, drops;
  std::vector<Door> doors;
  std::string printed, fault_text;
  std::vector<std::string> console;
  std::vector<int32_t> frames_at;  // the level time of every rules' frame
  std::vector<g3::ServeBegin> begins;
  bool restores = true;
  int32_t saved_ms = 0;
  int restored_at_frames = -1;  // how many frames had run when the restore came

  void rules_start(bool, uint32_t, const std::string&) {
    std::fill(linked.begin(), linked.end(), uint8_t{0});
    linked[1] = 1;  // the map's own thing
  }
  void rules_end() {}
  void rules_frame(int32_t level_ms) { frames_at.push_back(level_ms); }
  int rules_seats() const { return kSeats; }
  bool rules_has(int slot) const { return has[slot]; }
  void rules_forget(int slot) { has[slot] = false; }
  std::string rules_connect(int slot, const std::string&, bool) {
    has[slot] = true;
    return {};
  }
  void rules_begin(int, g3::ServeBegin how) { begins.push_back(how); }
  void rules_move(int, const ge::classic::Q3Command&, std::vector<ge::replay::PlayerCommand>&) {}
  void rules_words(int, const std::vector<std::string_view>&) {}
  void rules_info(int, const std::string&) {}
  void rules_gone(int slot) { has[slot] = false; }
  bool rules_console(const std::vector<std::string_view>&) { return false; }
  ge::server::LobbyPhase rules_phase() const { return ge::server::LobbyPhase::match; }
  std::vector<int32_t>& rules_changed() { return changed; }
  const std::string& rules_text(int32_t n) const { return texts[size_t(n)]; }
  std::vector<Line>& rules_out() { return out; }
  std::vector<Line>& rules_drops() { return drops; }
  void rules_out_read() {}
  std::vector<Door>& rules_doors() { return doors; }
  std::string& rules_printed() { return printed; }
  std::vector<std::string>& rules_console_lines() { return console; }
  std::string& rules_fault() { return fault_text; }
  int rules_entity_max() const { return kEnts; }
  int rules_entity_count() const { return kEnts; }
  bool rules_linked(int n) const { return linked[size_t(n)] != 0; }
  int32_t rules_link_count(int) const { return 1; }
  void rules_bounds(int, ge::shooter::Vec3f& lo, ge::shooter::Vec3f& hi) const { lo = hi = {}; }
  ge::classic::Q3EntityState& rules_state(int n) { return ents[size_t(n)]; }
  g3::PickEnt rules_pick(int n) const {
    g3::PickEnt p;
    p.linked = linked[size_t(n)] != 0;
    p.unseen = n == 7;
    if (n == 7) p.flags = 0x100;
    return p;
  }
  ge::classic::Q3PlayerState rules_player(int) const { return {}; }
  g3::PickEye rules_eye(const ge::classic::Q3PlayerState&) const { return {}; }
  void rules_info_pairs(std::string& info) const { g3::serve_pair(info, "status", "playing"); }
  void rules_system_pairs(std::string&) const {}
  bool rules_no_info(int) const { return false; }
  bool rules_warmup_opens() const { return false; }
  void rules_warmup_until(int32_t) {}
  bool rules_console_line(const std::string&, const std::vector<std::string>&) { return false; }
  int32_t rules_score(int) const { return 0; }
  const std::string& rules_name(int) const { return printed; }
  void rules_set_ping(int, int32_t) {}
  Q3ServerEnd& serve_end() { return end; }
  const Q3ServerEnd& serve_end() const { return end; }
  std::function<std::string(int, const std::string&)>& serve_admit() { return admit; }
  void rules_unseen(ge::classic::Q3EntityState& copy) { copy.flags |= 0x40; }
  void pump_in(int64_t) {}
  void pump_out(int64_t) {}

  // The save laid over the settled level: a thing the map does not have, at the saved time.
  bool rules_restore(int32_t& level_ms)
    requires Saves
  {
    restored_at_frames = int(frames_at.size());
    if (!restores) {
      fault_text = "the save is damaged";
      return false;
    }
    linked[5] = 1;
    ents[5].origin[0] = 777;
    level_ms = saved_ms;
    return true;
  }
};

template <bool Saves>
void open_toy(ToyServe<Saves>& s) {
  Q3ServerConfig config;
  config.max_clients = kSeats;
  g3::server_start(s.end, config, [](const ge::net::Address&, std::span<const uint8_t>) {});
  s.serve_open(kEnts, kSeats);
}

}  // namespace

TEST(a_resumed_level_restores_after_the_settle_frames_and_jumps_the_clock_once) {
  ToyServe<true> s;
  open_toy(s);
  s.saved_ms = 90000;
  CHECK(s.serve_level_resumed("toy", "", nullptr));
  CHECK(s.fault.empty());
  CHECK(s.restored_at_frames == 3);  // after the three settle frames, before any other
  // The frames before the save ran on the fresh clock; the one after goes on from the save's.
  CHECK(s.frames_at.size() == 4);
  CHECK(s.frames_at[2] == 300);
  CHECK(s.frames_at[3] == 90000 + 100);
  CHECK(s.time == 90100);
  // Baselines are what was linked once the save was laid: the save's own thing too.
  CHECK(s.end.game.baselines[5].origin[0] == 777.0f);
  CHECK(s.end.game.baselines[5].number == 5);
  CHECK(s.end.game.baselines[1].number == 1);
}

TEST(a_player_s_first_begin_in_a_resumed_level_is_the_saved_one) {
  ToyServe<true> s;
  open_toy(s);
  CHECK(s.serve_level_resumed("toy", "", nullptr));
  s.has[0] = s.has[1] = true;
  for (int n = 0; n < 2; n++) {
    Q3ServerEvent e;
    e.kind = Q3ServerEvent::Kind::began;
    e.slot = n;
    s.end.events.push_back(e);
  }
  Q3ServerEvent again;
  again.kind = Q3ServerEvent::Kind::began;
  again.slot = 0;
  s.end.events.push_back(again);
  s.serve_frame(1000);
  CHECK(s.begins.size() == 3);
  CHECK(s.begins[0] == g3::ServeBegin::resumed);
  CHECK(s.begins[1] == g3::ServeBegin::resumed);
  CHECK(s.begins[2] == g3::ServeBegin::first);  // the save's begin is used once
}

TEST(a_fresh_level_begins_players_first_and_keeps_its_clock) {
  ToyServe<true> s;
  open_toy(s);
  CHECK(s.serve_level("toy", "", nullptr));
  CHECK(s.restored_at_frames == -1);
  CHECK(s.time == 400);
  s.has[0] = true;
  Q3ServerEvent e;
  e.kind = Q3ServerEvent::Kind::began;
  s.end.events.push_back(e);
  s.serve_frame(1000);
  CHECK(s.begins.size() == 1 && s.begins[0] == g3::ServeBegin::first);
}

TEST(a_damaged_save_or_a_game_without_saves_is_refused) {
  ToyServe<true> bad;
  open_toy(bad);
  bad.restores = false;
  CHECK(!bad.serve_level_resumed("toy", "", nullptr));
  CHECK(bad.fault == "the save is damaged");
  CHECK(!bad.running);

  ToyServe<false> none;
  open_toy(none);
  CHECK(!none.serve_level_resumed("toy", "", nullptr));
  CHECK(none.fault.find("keeps no saves") != std::string::npos);
}

TEST(an_entity_sent_unseen_is_marked_on_the_snapshot_s_copy_only) {
  ToyServe<true> s;
  open_toy(s);
  CHECK(s.serve_level("toy", "", nullptr));
  s.has[0] = true;
  s.linked[6] = s.linked[7] = 1;
  ToyServe<true>::View view;
  CHECK(s.serve_view(0, view));
  bool saw6 = false, saw7 = false;
  for (const ge::classic::Q3EntityState& e : view.entities) {
    if (e.number == 6) saw6 = (e.flags & 0x40) == 0;
    if (e.number == 7) saw7 = (e.flags & 0x40) != 0;
  }
  CHECK(saw6 && saw7);
  CHECK((s.ents[7].flags & 0x40) == 0);  // the rules' own entity is untouched
}
