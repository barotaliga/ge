// The monsters a game's module lends (classic/lent_monsters.hpp) and the think that plays them
// (classic/lent_monsters_play.hpp), on the sample's round numbers in a world of one line: every
// sample row is sound and a broken one is named; an attack strikes on time and shows its run; a
// blow is preferred in reach; a lender's own mind is asked and obeyed; a flinch breaks an attack
// off and waits its turn; one that rises does so as often as it may; the numbers a game saves
// bring the same monster back; and the monster table names a lent monster for each part.
//
// ge:summary Test: lent monsters' rows checked, played think by think, and paired by the table
// ge:keywords test lent-monsters lent_think lent_fault lent_struck cr_monsters rtcw monster_as
// ge:skill classic shooter testing
#include "shooters_edge/classic/lent_monsters.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "shooters_edge/classic/lent_monsters_play.hpp"
#include "shooters_edge/client/remix/lent_figures.hpp"
#include "shooters_edge/client/remix/remix.hpp"
#include "shooters_edge/labs/lent_monsters_sample.hpp"
#include "shooters_edge/profiles/remix_monsters.hpp"
#include "shooters_edge/server/game_module.hpp"

namespace gc = ge::classic;
namespace pf = shooters_edge::profiles;
namespace cl = shooters_edge::client;
namespace sv = shooters_edge::server;

namespace {

const gc::LentMonster& sample(std::string_view name) {
  return *gc::lent_monster(shooters_edge::labs::kSampleLentMonsters, name);
}

// A line with the monster at 0 and its foe `dist` along it.
struct Line {
  float time = 1, dist = 1000, health = 40, drawn = 0.5f;
  bool sees = true, foe = true;
  float turned = 0;
  int shown = -1;
  struct Struck {
    float at;
    gc::LentStrike strike;
    int shot;
    float harm;
  };
  std::vector<Struck> strikes;
  std::vector<std::string> said;

  float now() const { return time; }
  gc::LentRoll roll() {
    return {[](void* of) { return static_cast<Line*>(of)->drawn; }, this};
  }
  bool sense(gc::LentSense& s) const {
    s.health = s.full = health;
    s.dist = dist;
    s.turned = turned;
    s.sees = s.clear = sees;
    return foe;
  }
  void face(float degrees) { turned = std::max(0.0f, turned - degrees); }
  bool go(float step) {
    dist -= step;
    return true;
  }
  bool aside(float, int) const { return true; }
  bool back(float step) {
    dist += step;
    return true;
  }
  gc::LentCover hide(float) const { return gc::LentCover::none; }
  void show(int frame) { shown = frame; }
  void say(std::string_view s) { said.emplace_back(s); }
  void strike(const gc::LentAttack& a, int shot, float, float harm) {
    strikes.push_back({time, a.strike, shot, harm});
  }
};

bool think(const gc::LentMonster& k, gc::LentLife& l, Line& w) {
  const bool on = gc::lent_think(k, l, w);
  w.time += gc::kLentThink;
  return on;
}

gc::LentChoice waits(const gc::LentMonster&, const gc::LentSense& s, gc::LentMemory& m,
                     const gc::LentRoll&) {
  m.v[0] += 1;
  gc::LentChoice c;
  c.what = m.v[0] < 3 ? gc::LentDo::hold : gc::LentDo::attack;
  c.for_s = 0.3f;
  c.shots = 2;
  c.harm = 0.5f;
  c.says = s.skill == 1 ? "x.wav" : "";
  return c;
}

}  // namespace

TEST(every_sample_row_is_sound_and_a_broken_one_is_named) {
  for (const gc::LentMonster& k : shooters_edge::labs::kSampleMonsters)
    CHECK_MSG(gc::lent_fault(k).empty(),
              std::string(k.name) + ": " + std::string(gc::lent_fault(k)));
  gc::LentMonster k = sample("ai_soldier");
  k.deaths = 3;
  CHECK(gc::lent_fault(k).find("deaths") != std::string_view::npos);
  std::vector<gc::LentRun> runs(k.runs.begin(), k.runs.end());
  runs[0].frames = 250;
  k = sample("ai_soldier");
  k.runs = runs;
  CHECK(gc::lent_fault(k).find("more frames") != std::string_view::npos);
  CHECK(gc::lent_frames(sample("ai_soldier"), 3).first == 46);
  CHECK(gc::lent_frames(sample("ai_soldier"), 3).count == 8);
  CHECK(gc::lent_frames(sample("ai_soldier"), 99).count == 0);
}

TEST(an_attack_strikes_on_time_and_shows_its_run) {
  const gc::LentMonster& k = sample("ai_soldier");
  gc::LentLife l;
  Line w;
  w.drawn = 0;  // no rest wanted
  gc::lent_wakes(l, w.time, w.health);
  CHECK(think(k, l, w));
  CHECK(l.doing == float(gc::LentDo::attack) && w.strikes.empty() && w.shown == 46);
  const float from = w.time - gc::kLentThink;
  for (int i = 0; i < 10; i++) think(k, l, w);
  CHECK(w.strikes.size() == 5);
  for (size_t i = 0; i < w.strikes.size(); i++) {
    CHECK(std::fabs(w.strikes[i].at - (from + 0.3f + 0.1f * float(i))) < 0.02f);
    CHECK(w.strikes[i].shot == int(i));
  }
}

TEST(out_of_reach_it_hunts_and_in_reach_it_hits_first) {
  const gc::LentMonster& k = sample("ai_zombie");
  gc::LentLife l;
  Line w;
  w.dist = 1500;  // past the spirit's reach
  gc::lent_wakes(l, w.time, w.health);
  think(k, l, w);
  CHECK(std::fabs(w.dist - 1490) < 0.01f && w.shown >= gc::lent_frames(k, k.run).first);
  w.dist = 50;
  l.until = 0;
  for (int i = 0; i < 6; i++) think(k, l, w);
  CHECK(w.strikes.size() == 1 && w.strikes[0].strike == gc::LentStrike::blow);
  w.foe = false;
  CHECK(!think(k, l, w));
}

TEST(a_lenders_mind_is_asked_and_obeyed) {
  gc::LentMonster k = sample("ai_soldier");
  k.mind = waits;
  gc::LentLife l;
  Line w;
  gc::lent_wakes(l, w.time, w.health);
  think(k, l, w);
  CHECK(l.memory.v[0] == 1 && w.shown < 20 && w.said == std::vector<std::string>{"x.wav"});
  for (int i = 0; i < 12; i++) think(k, l, w);
  CHECK(w.strikes.size() == 2 && w.strikes[0].harm == 0.5f);  // its own count and harm
  // An attack it can't take is a hunt, so it never stands still for good.
  gc::LentLife far;
  far.memory.v[0] = 5;
  w.dist = 5000;
  gc::lent_wakes(far, w.time, w.health);
  think(k, far, w);
  CHECK(w.dist < 5000 && far.doing == float(gc::LentDo::hunt));
}

TEST(a_flinch_breaks_off_an_attack_and_waits_its_turn) {
  const gc::LentMonster& k = sample("ai_soldier");
  gc::LentLife l;
  Line w;
  w.drawn = 0;
  gc::lent_wakes(l, w.time, w.health);
  think(k, l, w);
  gc::LentBlow blow;
  blow.points = 5;
  blow.health = 40;
  CHECK(gc::lent_struck(k, l, blow, w.time, w.roll()).flinches);
  think(k, l, w);
  CHECK(w.shown >= gc::lent_frames(k, 4).first && w.shown < gc::lent_frames(k, 5).first);
  CHECK(w.strikes.empty());
  for (int i = 0; i < 6; i++) think(k, l, w);
  CHECK(!gc::lent_struck(k, l, blow, w.time, w.roll()).flinches);  // too soon
  w.time += k.pain_wait_s;
  CHECK(gc::lent_struck(k, l, blow, w.time, w.roll()).flinches);
  l.doing = gc::kLentNothing;
  w.time += k.pain_wait_s;
  blow.points = 50;  // its last: no flinch
  CHECK(!gc::lent_struck(k, l, blow, w.time, w.roll()).flinches);
}

TEST(it_rises_as_often_as_it_may_and_never_from_pieces) {
  gc::LentLife l;
  const gc::LentMonster& k = sample("ai_zombie");
  CHECK(!gc::lent_will_rise(k, l, -200));
  CHECK(gc::lent_will_rise(k, l, -10));
  CHECK(!gc::lent_will_rise(k, l, -10));
  CHECK(!gc::lent_will_rise(sample("ai_soldier"), l, -10));
}

TEST(its_numbers_bring_the_same_monster_back) {
  const gc::LentMonster& k = sample("ai_soldier");
  gc::LentLife l;
  Line w;
  w.drawn = 0;
  gc::lent_wakes(l, w.time, w.health);
  for (int i = 0; i < 4; i++) think(k, l, w);
  gc::LentLife again = gc::lent_life(gc::lent_numbers(l));
  Line v = w;
  for (int i = 0; i < 20; i++) {
    think(k, l, w);
    think(k, again, v);
    CHECK(w.shown == v.shown && w.strikes.size() == v.strikes.size());
  }
}

// Where it hides, asked by both hosts: the nearest place out of sight it can walk to, kept while it
// still hides it, and none when nothing does.
TEST(it_hides_in_the_nearest_place_he_cannot_see) {
  namespace sh = ge::shooter;
  struct Hider {
    sh::Vec3f& me;
    sh::Vec3f& kept;
    float wall;  // he sees no place past x = wall
    bool shut;   // something stands in every way
    sh::Vec3f at() const { return me; }
    sh::Vec3f spot() const { return kept; }
    void goes_for(sh::Vec3f p) const { kept = p; }
    static sh::Vec3f ahead(float yaw) { return yaw == 0 ? sh::Vec3f{1, 0, 0} : sh::Vec3f{0, 1, 0}; }
    bool hidden(sh::Vec3f p) const { return p.x > wall; }
    bool open(sh::Vec3f) const { return !shut; }
    bool walks_to(sh::Vec3f, float step) const {
      me.x += step;
      return true;
    }
  };
  sh::Vec3f me{}, kept{};
  CHECK(gc::lent_hides(Hider{me, kept, 150, true}, 20) == gc::LentCover::none);
  CHECK(gc::lent_hides(Hider{me, kept, 150, false}, 20) == gc::LentCover::going);
  CHECK(kept.x == 192.0f);  // 96 is still in sight
  int steps = 1;
  while (steps < 20 && gc::lent_hides(Hider{me, kept, 150, false}, 20) == gc::LentCover::going)
    steps++;
  CHECK(steps == 9);  // the last step would pass it
  CHECK(gc::lent_hides(Hider{me, kept, 1000, false}, 20) == gc::LentCover::none);
}

TEST(the_table_names_a_lent_monster_for_each_part) {
  CHECK(pf::monster_as("monster_army", "rtcw") == "ai_soldier");
  CHECK(pf::monster_as("monster_mutant", "rtcw") == "ai_loper");
  CHECK(pf::monster_as("monster_fish", "rtcw") == "monster_fish");  // it has no swimmer
  CHECK(pf::monster_as("ai_soldier", "q1") == "monster_army");
  CHECK(pf::monster_as("ai_supersoldier", "q2") == "monster_tank");
  CHECK(pf::monster_as("monster_boss", "rtcw") == "monster_boss");
  CHECK(!pf::is_matched_monster(""));
}

// Return to Castle Wolfenstein's campaign dresses its own people (`sv_monsters`): its server is
// told whose monsters are worn, and its map's text stays as it is.
TEST(its_own_campaign_is_told_whose_monsters_to_wear) {
  cl::RemixFiles r;
  r.played = "rtcw";
  r.state.on = true;
  r.monsters = "q2";
  const auto has = [](const std::vector<std::string>& lines, std::string_view line) {
    return std::find(lines.begin(), lines.end(), line) != lines.end();
  };
  CHECK(has(cl::worn_lines(r, {}), "set sv_monsters \"q2\""));
  CHECK(cl::worn_line(r).find(" The monsters are ") != std::string::npos);
  const auto told = [&] {
    for (const auto& [k, v] : cl::own_server_remix(r))
      if (k == "sv_monsters") return v;
    return std::string("-");
  };
  CHECK(told() == "q2");
  r.monsters = "rtcw";
  CHECK(told().empty() && !has(cl::worn_lines(r, {}), "set sv_monsters \"rtcw\""));
  r.monsters = "q2";
  r.state.on = false;
  CHECK(told().empty());
  r.played = "q1";
  CHECK(told() == "-");  // no such setting there
  const std::string text = "{\n\"classname\" \"ai_soldier\"\n}\n";
  std::string out, error;
  CHECK(cl::remix_monsters(text, "rtcw", "q1", out, nullptr, error) && out == text);
}

// Quake's and Quake II's maps are given the lent monsters by the class name their rules spawn, with
// the one that was there; a part nobody lends stays the played game's.
TEST(a_map_is_given_the_lent_monsters) {
  sv::lend_monsters("rtcw", &shooters_edge::labs::kSampleLentMonsters);
  const std::string text =
      "{\n\"classname\" \"monster_army\"\n\"origin\" \"1 2 3\"\n}\n"
      "{\n\"classname\" \"monster_fish\"\n}\n{\n\"classname\" \"light\"\n}\n";
  std::string out, error;
  cl::RemixReport rep;
  CHECK(cl::remix_monsters(text, "q1", "rtcw", out, &rep, error));
  CHECK(out.find("\"classname\" \"monster_lent\"") != std::string::npos);
  CHECK(out.find("\"lent\" \"rtcw/ai_soldier\"") != std::string::npos);
  CHECK(out.find("\"was\" \"monster_army\"") != std::string::npos);
  CHECK(out.find("\"origin\" \"1 2 3\"") != std::string::npos);
  CHECK(out.find("\"monster_fish\"") != std::string::npos);
  CHECK(cl::remix_monsters(text, "q2", "rtcw", out, nullptr, error));
  CHECK(out.find("\"was\" \"monster_soldier\"") != std::string::npos);
  // Files that hold no figure of theirs: the played game's own stands there, never one unseen.
  const gc::content::SearchPath none;
  rep = {};
  CHECK(cl::remix_monsters(text, "q1", "rtcw", out, &rep, error, &none));
  CHECK(out.find("monster_lent") == std::string::npos && rep.undrawn == 1 && rep.swaps.empty());
  CHECK(out.find("\"monster_army\"") != std::string::npos);
  // A module that lends none: the played game's own.
  constexpr gc::LentMonsters kNone{};
  sv::lend_monsters("rtcw", &kNone);
  CHECK(cl::remix_monsters(text, "q1", "rtcw", out, nullptr, error));
  CHECK(out.find("monster_lent") == std::string::npos);
  CHECK(out.find("\"monster_army\"") != std::string::npos);
  sv::lend_monsters("rtcw", nullptr);
}

// The window's name for a lent monster's figure is no file: a row, or a refusal.
TEST(a_lent_figure_is_known_by_its_name) {
  CHECK(cl::names_lent("lent/rtcw/ai_soldier") && !cl::names_lent("progs/soldier.mdl"));
  sv::lend_monsters("rtcw", &shooters_edge::labs::kSampleLentMonsters);
  gc::content::OpenedModel m;
  std::string error;
  CHECK(!cl::open_lent({}, "lent/rtcw/ai_soldier", m, error));
  CHECK(error.find("SELECT GAME") != std::string::npos);  // its game's files are not there: said
  for (const char* name : {"lent/rtcw/nobody", "lent/none/x", "lent/x"})
    CHECK(!cl::open_lent({}, name, m, error) && error.empty());
  sv::lend_monsters("rtcw", nullptr);
}

TEST(a_stand_in_lends_in_a_modules_place) {
  sv::lend_monsters("rtcw", &shooters_edge::labs::kSampleLentMonsters);
  CHECK(sv::lent_monsters("rtcw") == &shooters_edge::labs::kSampleLentMonsters);
  sv::lend_monsters("rtcw", nullptr);
  CHECK(sv::lent_monsters("rtcw") != &shooters_edge::labs::kSampleLentMonsters);
  CHECK(sv::lent_monsters("nobody") == nullptr);
}
