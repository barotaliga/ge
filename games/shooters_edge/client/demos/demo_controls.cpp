// A demo's players read in step, each by his own reader (demo_controls.hpp).
//
// ge:summary Reads every player of a demo in step and names the map's items
// ge:keywords demo-controls read_demo_controls item_places watched_facts
// ge:skill input replay shooter
// ge:test tests/shooters_edge_demo_controls_test.cpp
#include "shooters_edge/client/demos/demo_controls.hpp"

#include <iterator>
#include <map>
#include <utility>

#include "shooters_edge/classic/way_map.hpp"
#include "shooters_edge/client/demos/demo_players.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"
#include "shooters_edge/client/demos/watched_moments.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/profiles/game_profile.hpp"

namespace shooters_edge::client {
namespace {

namespace gi = ge::input;

constexpr std::string_view kByPicture = "picture";  // the `step` of a watched player's recording
constexpr double kStandsOver = 24;  // his origin over his feet, in every classic game
constexpr double kSameTime = 1e-6;  // s
constexpr double kBegins = 2;       // s: a client's recording has its first commands by then
constexpr int kOwnRecording = -1;   // the one player of his own recording, among `players`

// One player followed: his own reader of the demo (none where the demo is one player's own).
struct Followed {
  std::unique_ptr<Demo> demo;
  WatchedMoments moments;
  // The last place told, for his speed where the demo doesn't say it.
  double t = -1;
  gi::ControlsPlace place;
  double first = -1;       // when he was first met
  bool commanded = false;  // his commands have begun
};

struct Reading {
  Timedemo ahead;  // the first reader
  const WatchedRow* row = nullptr;
  std::unique_ptr<LoadedMap> map;
  std::map<int, std::shared_ptr<Followed>> players;  // by slot
  std::shared_ptr<Followed> told;                    // whose moment was told last
};

// Whether the demo shows whichever player is asked for.
bool every_player(const Demo& d) {
  return d.state.format == DemoFormat::multiview || !d.multiview_source.empty() ||
         d.eyes_source != nullptr;
}

// The match's settings as `d` shows them: for a game that gives each player his own (a side, a
// class), those of the player it follows (`Demo::track`).
void match_fact(const Demo& d, gi::ControlsStart& s) {
  const ClientModule* const m = d.state.module;
  const profiles::GameProfile* const p = m != nullptr ? profiles::find_game(m->id) : nullptr;
  const std::string rules = m != nullptr && m->watched != nullptr ? m->watched->rules(d) : "";
  if (p != nullptr && p->module_rules)
    s.set_fact("host", rules.empty() ? "hostdedicated" : "hostdedicated " + rules);
  else if (m != nullptr && m->watched != nullptr)
    s.set_fact("rules", rules);
}

// The game's move over the map, of whoever's moment was told as it was first asked: the engine
// keeps one copy for the player it cuts out.
gi::FitStep moves_of(const std::shared_ptr<Reading>& r) {
  if (!r->told || !r->told->moments.moves()) return {};
  return [r, his = std::shared_ptr<Followed>(), by = gi::FitStep()](
             const gi::FitBody& body, const gi::FitKeys& keys, double seconds) mutable {
    if (!his) {
      his = r->told;
      by = his->moments.moves();
    }
    return by(body, keys, seconds);
  };
}

// The moments `f` has since the last call, told `shift` later than the demo's own clock has them
// (the play bar's); false: enough was read. `first` is called before each.
// `own`: it is a client's own recording, which holds his commands.
bool tell(Reading& r, const std::shared_ptr<Followed>& f, bool own, double shift,
          const std::function<void()>& first, const gi::ControlsMoment& moment) {
  for (gi::Watched& w : f->moments.take()) {
    if (f->first < 0) f->first = w.t;
    f->commanded |= w.has_commands;
    // A client's recording opens with frames from before its first command: a way begun on one
    // would be taken for a recording without any.
    if (own && !f->commanded && w.t < f->first + kBegins) continue;
    if (!w.knows_speed) {
      const double passed = f->t < 0 ? -1 : w.t - f->t;
      if (passed == 0) w.place.velocity = f->place.velocity;
      for (size_t i = 0; i < 3 && passed > 0 && passed < 1 && !w.at_once; i++)
        w.place.velocity[i] = (w.place.at[i] - f->place.at[i]) / passed;
    }
    f->t = w.t;
    f->place = w.place;
    w.t += shift;
    r.told = f;
    first();
    if (!moment(w)) return false;
  }
  return true;
}

}  // namespace

void watched_facts(const Demo& d, std::string_view folder, gi::ControlsStart& s) {
  const ClientModule* const m = d.state.module;
  if (m != nullptr) s.set_fact("game", std::string(m->id));
  if (!folder.empty()) s.set_fact("folder", std::string(folder));
  s.set_fact("map", d.state.map);
  // A recording of everyone opened without picking a player shows one all the same.
  if (every_player(d) && d.track < 0 && can_follow(d.state, d.state.player)) {
    Demo shown = d;
    shown.track = d.state.player;
    match_fact(shown, s);
  } else {
    match_fact(d, s);
  }
  s.set_fact("step", std::string(kByPicture));
}

std::vector<std::pair<std::string, std::array<double, 3>>> item_places(const LoadedMap& map,
                                                                       const Demo& d, bool match) {
  std::vector<std::pair<std::string, std::array<double, 3>>> out;
  const WatchedRow* const row = d.state.module != nullptr ? d.state.module->watched : nullptr;
  ge::classic::WayMap ways;
  std::string error;
  if (row == nullptr || row->item == nullptr ||
      !ge::classic::way_map(map.bsp.map, {}, &ways, &error, {.match = match}))
    return out;
  for (const ge::classic::WayMap::Spot& s : ways.spots) {
    const std::string name = s.start ? std::string() : row->item(s.name, s.flags);
    if (name.empty()) continue;
    out.push_back({name,
                   {(static_cast<double>(s.lo.x) + static_cast<double>(s.hi.x)) / 2,
                    (static_cast<double>(s.lo.y) + static_cast<double>(s.hi.y)) / 2,
                    static_cast<double>(s.lo.z) + kStandsOver}});
  }
  return out;
}

bool read_demo_controls(std::vector<uint8_t> bytes, const DemoMapOf& map_of, gi::ControlsDemo& demo,
                        const gi::ControlsMoment& moment, std::string& error) {
  const auto r = std::make_shared<Reading>();
  if (!open_demo(std::move(bytes), r->ahead.demo, error)) return false;
  r->ahead.start = r->ahead.demo;
  r->ahead.active = true;
  const Demo& d = r->ahead.demo;
  const DemoState& s = d.state;
  bool any = false;
  bool fresh = false;  // the map changed: the hands and the move come with its first moment
  const auto hands = [&] {
    if (r->told->demo) match_fact(*r->told->demo, demo.start);  // a way cut from here is his
    if (!fresh) return;
    fresh = false;
    demo.hands = r->row->hands();
    demo.moves = moves_of(r);
    if (const double own = r->told->moments.picture(); own > 0) demo.hands.picture = own;
  };
  for (;;) {
    const TimedemoStep step = timedemo_step(r->ahead, error);
    if (step == TimedemoStep::end) break;
    if (step == TimedemoStep::error) {
      if (!any) return false;
      error.clear();  // a damaged end: what came before it is good
      break;
    }
    if (step == TimedemoStep::new_level) {
      r->players.clear();
      r->told.reset();
      r->row = s.module != nullptr ? s.module->watched : nullptr;
      if (r->row == nullptr) {
        error = "players' controls can't be read from this game's demos yet";
        return false;
      }
      std::string folder;
      r->map = map_of(s, folder);
      demo = {};
      watched_facts(d, folder, demo.start);
      const bool match = demo.start.fact("rules").find("deathmatch 0") == std::string_view::npos;
      if (r->map != nullptr) demo.places = item_places(*r->map, d, match);
      fresh = true;
    }
    const double shift = r->ahead.timeline.t - s.time;
    if (!every_player(d)) {
      std::shared_ptr<Followed>& f = r->players[kOwnRecording];
      if (!f) f = std::make_shared<Followed>();
      f->moments.source("demo", r->row, r->map.get());
      f->moments.frame(d, s.time);
      if (!tell(*r, f, d.state.format == DemoFormat::client && !d.recorder_watches, shift, hands,
                moment))
        return true;
      any = true;
      continue;
    }
    std::erase_if(r->players, [&](const auto& p) { return !can_follow(s, p.first); });
    for (int slot = 0; slot < static_cast<int>(s.names.size()); slot++) {
      if (!can_follow(s, slot) || r->players.contains(slot)) continue;
      const auto f = std::make_shared<Followed>();
      f->demo = std::make_unique<Demo>(d);
      f->demo->track = slot;
      r->players.emplace(slot, f);
    }
    for (auto it = r->players.begin(); it != r->players.end();) {
      const std::shared_ptr<Followed> f = it->second;
      Demo& his = *f->demo;
      bool reads = true;
      while (reads && his.state.levels == s.levels && his.state.time < s.time - kSameTime) {
        std::string why;
        reads = next_frame(his, why) == DemoRead::frame;
        if (!reads || his.state.levels != s.levels || his.state.player != it->first) continue;
        f->moments.source("demo", r->row, r->map.get());
        f->moments.frame(his, his.state.time);
        if (!tell(*r, f, false, shift, hands, moment)) return true;
        any = true;
      }
      it = reads ? std::next(it) : r->players.erase(it);
    }
  }
  return true;
}

}  // namespace shooters_edge::client
