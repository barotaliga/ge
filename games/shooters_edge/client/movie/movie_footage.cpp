// A recording read through for a film (movie_reel.hpp's `read_footage`).
//
// ge:summary Every player's place, view and lives over a whole recording, for a film's cameras
// ge:keywords footage flights rockets-in-the-air read_footage player-tracks film
// ge:keywords recording-players places-over-time
// ge:skill shooter replay
// ge:test tests/shooters_edge_movie_footage_test.cpp
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <string_view>
#include <utility>

#include "core/num_text.hpp"
#include "shooters_edge/client/demos/demo_highlights.hpp"
#include "shooters_edge/client/demos/demo_players.hpp"
#include "shooters_edge/client/demos/demo_scan.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"
#include "shooters_edge/client/movie/movie_reel.hpp"
#include "shooters_edge/client/view/view.hpp"

namespace shooters_edge::client {

namespace gm = ge::movie;
using ge::core::Vec3;

namespace {

constexpr size_t kSlots = 32;
constexpr int kHealthStat = kStatHealth;

struct Seen {
  gm::FootagePlayer player;
  bool ever = false;
};

// The player whose view the recording is: where he stands and looks is told apart from the rest.
bool own_place(const DemoState& s, sh::Vec3f& at, sh::Vec3f& angles) {
  if (s.intermission || s.eye_unset ||
      s.spectator[static_cast<size_t>(std::max(s.player, 0)) % s.spectator.size()])
    return false;
  at = s.own_at ? *s.own_at : s.eye - sh::Vec3f{0, 0, s.view_height};
  angles = s.angles;
  return true;
}

gm::Taken taken(double at_s, const sh::Vec3f& at, const sh::Vec3f& angles, bool there) {
  gm::Taken t;
  t.at_s = at_s;
  t.pos = {at.x, at.z, at.y};
  t.yaw = engine_heading(angles.y);
  t.pitch = engine_pitch(angles.x);
  t.there = there;
  return t;
}

// A death's means as a sentence has it: the weapon's word a game told, else what was in the
// killer's hand (Quake's), else what was seen flying. "" when nobody knows.
std::string means_of(const DemoKill& k, bool quake) {
  struct Row {
    std::string_view word;
    const char* said;
  };
  static constexpr Row kRows[] = {
      {"sg", "a shotgun"},       {"ssg", "a super shotgun"}, {"mg", "a machinegun"},
      {"cg", "a chaingun"},      {"ng", "a nailgun"},        {"sng", "a super nailgun"},
      {"gl", "a grenade"},       {"grenades", "a grenade"},  {"grenade", "a grenade"},
      {"rl", "a rocket"},        {"rocket", "a rocket"},     {"lg", "lightning"},
      {"rg", "a railgun"},       {"pg", "plasma"},           {"hb", "a hyperblaster"},
      {"blaster", "a blaster"},  {"bfg", "a BFG"},           {"axe", "the axe"},
      {"gauntlet", "a gauntlet"}};
  static constexpr const char* kInHand[] = {"axe", "sg", "ssg", "ng", "sng", "gl", "rl", "lg"};
  std::string_view word = k.told;
  if (word.empty() && quake && k.killer_active > 0) word = kInHand[static_cast<size_t>(k.weapon)];
  if (word.empty() && k.shot) word = k.launch == ge::shooter::Launch::grenade ? "gl" : "rl";
  if (word.empty()) return "";
  for (const Row& r : kRows)
    if (r.word == word) return std::string(" with ") + r.said;
  return " with " + std::string(word);
}

// What happened, in words, in order: every kill, and every run of them.
std::vector<gm::FootageEvent> events_of(const DemoScan& scan) {
  std::vector<gm::FootageEvent> out;
  const bool quake = scan.format == DemoFormat::single || scan.format == DemoFormat::client ||
                     scan.format == DemoFormat::multiview;
  const auto name = [&](int slot) { return player_name(scan.names, slot); };
  for (const DemoKill& k : scan.kills) {
    if (k.killer < 0 || k.killer == k.victim) continue;
    std::string said =
        name(k.killer) + (k.telefrag ? " telefragged " : " killed ") + name(k.victim);
    if (!k.telefrag) said += means_of(k, quake);
    if (k.airborne) said += " in the air";
    if (k.gib) said += ", to pieces";
    if (k.mate) said += ", a teammate";
    if (k.killer_dead_s > 0) said += ", dead himself";
    out.push_back({k.t, std::move(said)});
  }
  for (const ge::replay::Highlight& h : demo_highlights(scan, -1).list)
    if (h.beats.size() > 1 && h.subject >= 0) {
      const double took = h.beats.back() - h.beats.front();
      out.push_back({h.beats.back(), name(h.subject) + " has " + std::to_string(h.beats.size()) +
                                         " kills in " + ge::core::num::to_fixed(took, 1) + " s"});
    }
  std::stable_sort(out.begin(), out.end(),
                   [](const auto& a, const auto& b) { return a.at_s < b.at_s; });
  return out;
}

// What flies through a recording, each from the frame it is first seen in until it is gone.
class Flights {
 public:
  explicit Flights(gm::Footage& into) : into_(into) {}

  void frame(const std::vector<ge::shooter::MatchShot>& shots, double at_s,
             const std::array<Seen, kSlots>& seen) {
    constexpr double kFastest = 2500;  // units a second: an entity further off is another shot
    for (Open& o : open_) o.gone = true;
    for (const ge::shooter::MatchShot& s : shots) {
      if (!s.missile && !s.grenade) continue;
      const Vec3 at{double(s.origin.x), double(s.origin.z), double(s.origin.y)};
      const auto it = std::ranges::find(open_, s.entity, &Open::entity);
      if (it != open_.end()) {
        gm::FootageFlight& f = into_.flights[it->flight];
        const gm::FootageFlight::At& last = f.frames.back();
        if (at_s <= last.at_s) {
          it->gone = false;
          continue;
        }
        if (apart(at, last.pos) < 64 + kFastest * (at_s - last.at_s)) {
          f.frames.push_back({at_s, at});
          it->gone = false;
          continue;
        }
        open_.erase(it);
      }
      open_.push_back({s.entity, into_.flights.size(), false});
      into_.flights.push_back({.what = s.missile ? "rocket" : "grenade",
                               .by = shooter(at, seen),  // his slot, until `settle`
                               .frames = {{at_s, at}}});
    }
    std::erase_if(open_, [](const Open& o) { return o.gone; });
  }
  void cut() { open_.clear(); }  // another level

  // Slots to players, `player_of` each slot's; what was seen once alone went nowhere.
  void settle(const std::array<int, kSlots>& player_of) {
    std::erase_if(into_.flights, [](const gm::FootageFlight& f) { return f.frames.size() < 2; });
    for (gm::FootageFlight& f : into_.flights)
      if (f.by >= 0) f.by = player_of[static_cast<size_t>(f.by)];
  }

 private:
  struct Open {
    int entity = 0;
    size_t flight = 0;
    bool gone = false;
  };
  static double apart(const Vec3& a, const Vec3& b) {
    return std::hypot(a.x - b.x, a.y - b.y, a.z - b.z);
  }
  // Whoever stands nearest where it is first seen; -1: nobody near enough to have shot it.
  static int shooter(const Vec3& at, const std::array<Seen, kSlots>& seen) {
    double best = 160;
    int who = -1;
    for (size_t k = 0; k < kSlots; k++) {
      if (seen[k].player.frames.empty() || !seen[k].player.frames.back().there) continue;
      const double d = apart(at, seen[k].player.frames.back().pos);
      if (d < best) best = d, who = static_cast<int>(k);
    }
    return who;
  }

  gm::Footage& into_;
  std::vector<Open> open_;
};

}  // namespace

void add_map(const std::string& map, std::vector<std::string>& maps) {
  const std::string file = "maps/" + map + ".bsp";
  if (!map.empty() && std::ranges::find(maps, file) == maps.end()) maps.push_back(file);
}

bool read_maps(const ReelGame& game, const std::string& file, std::vector<std::string>& maps,
               std::string& error) {
  Timedemo t;
  if (!timedemo_start(*game.files, file, t, error, *game.adapter)) return false;
  for (;;) {
    const TimedemoStep st = timedemo_step(t, error);
    add_map(t.demo.state.map, maps);
    if (st == TimedemoStep::error) return false;
    if (st == TimedemoStep::end) return true;
  }
}

bool read_footage(const ReelGame& game, const std::string& file, gm::Footage& footage,
                  std::vector<int>& slots, std::string& error) {
  Timedemo t;
  if (!timedemo_start(*game.files, file, t, error, *game.adapter)) return false;
  footage = {};
  footage.file = file;
  footage.name = std::filesystem::path(file).stem().string();
  std::array<Seen, kSlots> seen;
  const DemoState& s = t.demo.state;
  double kept = -1;
  DemoScanner scan;
  scan.begin(t.demo);
  Flights flights(footage);
  for (;;) {
    const TimedemoStep st = timedemo_step(t, error);
    if (st == TimedemoStep::error) return false;
    if (st == TimedemoStep::end) break;
    if (footage.map.empty()) footage.map = s.map;
    const double at = t.timeline.t;
    scan.frame(t.demo, at, st == TimedemoStep::new_level);
    footage.seconds = at;
    if (st == TimedemoStep::new_level) flights.cut();
    flights.frame(scan.shots(), at, seen);
    if (kept >= 0 && at < kept + kFootageStepS) continue;
    kept = at;
    const bool single = s.format == DemoFormat::single;
    const bool many = s.format == DemoFormat::multiview || !t.demo.multiview_source.empty();
    const size_t own = static_cast<size_t>(single ? s.view_entity - 1 : s.player);
    for (size_t k = 0; k < kSlots; k++) {
      const int slot = static_cast<int>(k);
      DemoEntity e;
      bool there = false;
      if (single) {
        if (k < static_cast<size_t>(s.max_clients) && k + 1 < s.entities.size()) {
          e = s.entities[k + 1];
          there = e.present && e.model > 0 && !s.spectator[k];
        }
      } else if (!(many && s.names[k].empty())) {
        // Whether one without a model number stands there is the game's word.
        there = player_stands(s, slot, e) && e.present;
      }
      there = there && !e.dead;
      sh::Vec3f place, angles;
      if (there) place = e.origin, angles = player_look(s, slot, e);
      if (!many && k == own && own_place(s, place, angles)) there = s.stats[kHealthStat] > 0;
      Seen& p = seen[k];
      if (!there && !p.ever) continue;
      p.ever = true;
      if (there && s.names[k].size() > 0) p.player.name = player_name(s.names, slot);
      if (!there && !p.player.frames.empty()) {
        if (!p.player.frames.back().there) continue;
        gm::Taken last = p.player.frames.back();
        last.at_s = at, last.there = false;
        p.player.frames.push_back(last);
        continue;
      }
      p.player.frames.push_back(taken(at, place, angles, there));
    }
  }
  scan.finish();
  footage.events = events_of(scan.out);
  slots.clear();
  std::array<int, kSlots> player_of;
  player_of.fill(-1);
  for (size_t k = 0; k < kSlots; k++) {
    if (!seen[k].ever) continue;
    if (seen[k].player.name.empty())
      seen[k].player.name = player_name(s.names, static_cast<int>(k));
    player_of[k] = static_cast<int>(slots.size());
    slots.push_back(static_cast<int>(k));
    footage.players.push_back(std::move(seen[k].player));
  }
  flights.settle(player_of);
  if (footage.players.empty()) {
    error = "nobody plays in " + file;
    return false;
  }
  return true;
}

}  // namespace shooters_edge::client
