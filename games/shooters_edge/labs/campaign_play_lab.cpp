// LAB `campaign-play`: can a player get through a game's own single-player levels, start to finish?
// The solo player (kits/shooterbots/solo_run.hpp) plays the player's own packs level by level, each
// begun with what he carried out of the one before, by a list of steps a level (solo_plans.hpp) and
// what he finds out himself. A game is one adapter (solo_q1.hpp, solo_q2.hpp); this file knows
// nothing of any.
//
// The table, a level a row: out or not and why, how long by the level's clock and with all that was
// played in vain, saves, loads, where he died most, the trail's hash and whether it is the golden
// one. Pictures: each level's own floors from above with his trail, where he died, where he got
// out.
// `--reach=1` plays nothing: it lists what can be got to from the start and what shuts the rest
// off, which is what a plan is written from.
//
// ge:summary Lab: a game's single-player levels played start to exit by a bot, with goldens
// ge:keywords lab campaign-play level-play
// ge:keywords solo campaign episode e1m1 demo1 trail golden reach saves
// ge:keywords quake quake2 play-through real-maps
// ge:skill shooterbots labs
// ge:test tests/shooters_edge_solo_q1_test.cpp
#if SE_BUILT_Q1 && SE_BUILT_Q2
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "core/num_text.hpp"
#include "lab/lab.hpp"
#include "lab/raster.hpp"
#include "shooterbots/solo_plan.hpp"
#include "shooterbots/solo_run.hpp"
#include "shooterbots/way_world.hpp"
#include "shooters_edge/labs/solo_picture.hpp"
#include "shooters_edge/labs/solo_plans.hpp"
#include "shooters_edge/labs/solo_q1.hpp"
#include "shooters_edge/labs/solo_q2.hpp"

namespace {

namespace gl = ge::lab;
namespace sb = ge::shooterbots;
namespace sl = shooters_edge::labs;
using ge::core::num::to_fixed;

struct Played {
  std::string map;
  int skill = 0;
  sb::SoloReport report;
};

std::string hex(uint64_t v) {
  char out[24];
  std::snprintf(out, sizeof out, "%016llx", static_cast<unsigned long long>(v));
  return out;
}

std::string at(ge::shooter::Vec3f p) {
  return to_fixed(p.x, 0) + " " + to_fixed(p.y, 0) + " " + to_fixed(p.z, 0);
}

std::string state_of(const sb::SoloThing& t) {
  const char* const names[] = {"ready", "going", "done", "off", "gone"};
  const char* const works[] = {"", "touch", "hand", "shot"};
  std::string out = names[static_cast<size_t>(t.state)];
  if (t.work != sb::SoloWork::none) out += std::string(" ") + works[static_cast<size_t>(t.work)];
  if (!t.needs.empty()) out += " needs " + std::string(t.needs);
  return out;
}

// What can be got to from the start of the level the game is in.
template <typename Game>
void list_reach(gl::Lab& lab, Game& game) {
  sb::SoloView v;
  const sb::SoloHost host = game.host();
  if (!lab.arg("at").empty()) {
    ge::shooter::Vec3f p;
    std::istringstream in(lab.arg("at"));
    in >> p.x >> p.y >> p.z;
    game.stand(p);
  }
  // The level's own things take their places in its first moments.
  for (int i = 0; i < static_cast<int>(lab.arg_num("wait-s") * 1000 / 14); i++)
    if (!host.look(host.ctx, v) || !host.play(host.ctx, sb::SoloKeys{}, 14)) break;
  if (!host.look(host.ctx, v)) {
    lab.fail("campaign-play: " + game.error, "next: read the error");
    return;
  }
  sb::SoloGround ground(v.body);
  gl::LabTable t{"what can be got to from the start of " + game.map(),
                 {"thing", "what", "from", "up to", "state", "found", "s", "shut off by"},
                 {}};
  for (const sb::SoloReached& r : sb::solo_reach(v, ground)) {
    std::string shut;
    for (const std::string& s : r.shut_by) shut += (shut.empty() ? "" : ", ") + s;
    const sb::SoloThing* thing = v.find(r.thing);
    t.rows.push_back({std::to_string(r.thing), r.what, thing != nullptr ? at(thing->lo) : "",
                      thing != nullptr ? at(thing->hi) : "",
                      thing != nullptr ? state_of(*thing) : "", r.found ? "yes" : "no",
                      to_fixed(r.seconds, 1), shut});
  }
  lab.table(t);
  gl::LabTable f{"who is there", {"foe", "what", "name", "sets off", "at", "health"}, {}};
  for (const sb::SoloThing& who : v.things)
    if (who.kind == sb::SoloKind::foe)
      f.rows.push_back({std::to_string(who.id), std::string(who.sort), std::string(who.name),
                        std::string(who.target), at(who.middle()), to_fixed(who.health, 0)});
  lab.table(f);
  gl::LabTable c{"what carries him", {"thing", "from", "up to", "to", "s"}, {}};
  for (const sb::WayCarry& w : v.way.carries)
    c.rows.push_back(
        {std::to_string(w.thing), at(w.lo), at(w.hi), at(w.to), to_fixed(w.seconds, 1)});
  lab.table(c);
}

void say_line(void* ctx, const std::string& line) {
  std::fprintf(static_cast<std::FILE*>(ctx), "%s\n", line.c_str());
}

// Levels played one after another from the one the game is in.
template <typename Game>
std::vector<Played> play_levels(gl::Lab& lab, Game& game, int levels, int skill) {
  std::vector<Played> out;
  std::vector<std::string> been;
  for (int i = 0; i < levels; i++) {
    Played p;
    p.map = game.map();
    // A level come back to is another one to him: `demo2.2` in the tables.
    been.push_back(p.map);
    if (const auto times = std::ranges::count(been, been.back()); times > 1)
      p.map += "." + std::to_string(times);
    p.skill = skill;
    sb::SoloPlan plan;
    std::string error;
    const std::string typed = lab.arg("steps");
    std::string text(typed.empty() ? sl::solo_steps(p.map) : std::string_view(typed));
    for (char& c : text) c = c == ';' ? '\n' : c;
    if (!sb::solo_plan(text, &plan, &error)) {
      lab.fail("campaign-play: the steps of " + p.map + ": " + error, "next: solo_plans.hpp");
      return out;
    }
    sb::SoloRules rules;
    rules.trail = true;
    rules.step_s = static_cast<float>(lab.arg_num("step-s"));
    rules.played_s = static_cast<float>(lab.arg_num("level-s"));
    if (lab.arg("say") == "1") {
      rules.say = &say_line;
      rules.say_ctx = stderr;
    }
    p.report = sb::solo_run(game.host(), plan, rules);
    out.push_back(p);
    std::fprintf(stderr, "%s: %s %s, %.0f s (%.0f played), %d loads, trail %s\n", p.map.c_str(),
                 p.report.out ? "out" : "NOT OUT:", p.report.why_not.c_str(),
                 static_cast<double>(p.report.level_s), static_cast<double>(p.report.played_s),
                 p.report.loads, hex(p.report.trail_hash).c_str());
    if (!p.report.out || i + 1 == levels) break;
    if (!game.next_level()) {
      lab.fail("campaign-play: " + game.error, "next: read the error");
      break;
    }
  }
  return out;
}

void report(gl::Lab& lab, const std::vector<Played>& all) {
  gl::LabTable t{"each level",
                 {"level", "out", "why not", "steps", "level s", "played s", "saves", "loads",
                  "stuck", "died most", "health", "ways", "trail", "golden"},
                 {}};
  double out = 0, loads = 0, played = 0;
  for (const Played& p : all) {
    const sb::SoloReport& r = p.report;
    out += r.out ? 1 : 0;
    loads += r.loads;
    played += r.played_s;
    std::string worst;
    if (!r.deaths.empty())
      worst =
          std::to_string(r.deaths[0].times) + " at " + at(r.deaths[0].at) + " by " + r.deaths[0].by;
    const uint64_t golden = sl::solo_golden(all[0].map, p.map, p.skill);
    t.rows.push_back({p.map, r.out ? "yes" : "no", r.why_not,
                      std::to_string(r.steps) + "/" + std::to_string(r.of), to_fixed(r.level_s, 1),
                      to_fixed(r.played_s, 1), std::to_string(r.saves), std::to_string(r.loads),
                      std::to_string(r.stuck), worst, to_fixed(r.health, 0), std::to_string(r.ways),
                      hex(r.trail_hash),
                      golden == 0              ? "-"
                      : golden == r.trail_hash ? "same"
                                               : "MOVED"});
  }
  lab.table(t);
  lab.metric("levels.played", static_cast<double>(all.size()), "count");
  lab.metric("levels.out", out, "count");
  lab.metric("loads", loads, "count");
  lab.metric("played_s", played, "s");
}

// The trails over the floors of the maps in `pak`.
void draw(gl::Lab& lab, const std::vector<Played>& all, const std::vector<uint8_t>& content,
          const ge::vfs::Pak& pak) {
  ge::vfs::Palette colours;
  std::string error;
  const ge::vfs::PakEntry* e = ge::vfs::pak_find(pak, "gfx/palette.lmp");
  const bool coloured =
      e != nullptr && ge::vfs::read_palette(ge::vfs::pak_file(content, *e), &colours, &error);
  for (const Played& p : all) {
    const std::string file = "maps/" + p.map.substr(0, p.map.find('.')) + ".bsp";
    const ge::vfs::PakEntry* map = ge::vfs::pak_find(pak, file.c_str());
    if (map == nullptr || !lab.wants(p.map)) continue;
    gl::Picture picture;
    if (!sl::solo_picture(ge::vfs::pak_file(content, *map), coloured ? &colours : nullptr, p.report,
                          static_cast<int>(lab.arg_num("px")), &picture, &error)) {
      std::string what = "campaign-play: ";
      what += file;
      what += ": ";
      what += error;
      lab.fail(what, "next: ge map info on that file");
      continue;
    }
    lab.shot(
        {p.map,
         p.map + " PLAYED " + (p.report.out ? "TO ITS EXIT" : "AND NOT GOT OUT OF"),
         "The way he went, from above: orange where he began (the green disc), yellow where he "
         "ended (the white ring: he got out). A red cross: he died there and went on from a save.",
         "a trail that goes through no wall and ends at the level's exit",
         {{"skill", std::to_string(p.skill)},
          {"level time", to_fixed(p.report.level_s, 0) + " s"},
          {"deaths", std::to_string(p.report.died.size())}}},
        picture);
  }
}

template <typename Game>
void play_game(gl::Lab& lab, Game& game, const std::vector<uint8_t>* content,
               const ge::vfs::Pak* pak) {
  if (lab.arg("reach") == "1") {
    list_reach(lab, game);
    return;
  }
  const std::vector<Played> all = play_levels(lab, game, static_cast<int>(lab.arg_num("levels")),
                                              static_cast<int>(lab.arg_num("skill")));
  report(lab, all);
  if (pak != nullptr) draw(lab, all, *content, *pak);
  if (lab.arg("reach") == "2") list_reach(lab, game);
}

bool read_file(const std::string& path, std::vector<uint8_t>& out) {
  std::ifstream in(path, std::ios::binary);
  out.assign(std::istreambuf_iterator<char>(in), {});
  return !out.empty();
}

void run(gl::Lab& lab) {
  const int skill = static_cast<int>(lab.arg_num("skill"));
  if (lab.arg("as") == "q2") {
    const auto game = std::make_unique<sl::SoloQ2>();
    std::vector<uint8_t> bytes;
    const std::string first = lab.arg("first");
    if (!read_file(lab.arg("game"), bytes))
      lab.fail("campaign-play: no pack at --game=" + lab.arg("game"),
               "next: --game=<Quake II's pak0.pak, the demo's or the game's>");
    else if (!game->begin(std::move(bytes), first.empty() ? "demo1" : first, skill))
      lab.fail("campaign-play: " + game->error, "next: check --first");
    else
      play_game(lab, *game, &game->content(), &game->pak());
    return;
  }
  const auto seed = static_cast<uint32_t>(lab.arg_num("seed"));
  const auto game = std::make_unique<sl::SoloQ1>();
  sl::Q1Packs packs;
  std::string error, first = lab.arg("first");
  bool begun = false;
  if (lab.arg("game").empty()) {
    if (first.empty()) first = "hall";
    begun =
        game->begin(first, skill, seed, &shooters_edge::bots::coop_hall_exit_map, nullptr, false);
  } else {
    if (!packs.open(lab.arg("game"), error)) {
      lab.fail("campaign-play: " + error, "next: --game=<a release zip, a pack or a folder>");
      return;
    }
    if (first.empty()) first = "e1m1";
    begun = game->begin(first, skill, seed, &sl::Q1Packs::map, &packs, packs.registered());
  }
  if (!begun) {
    lab.fail("campaign-play: " + game->error, "next: check --first");
    return;
  }
  play_game(lab, *game, &packs.content, packs.content.empty() ? nullptr : &packs.pak);
}

const gl::LabSpec kSpec{
    "campaign-play",
    gl::LabKind::scenario,
    "game:shooters_edge",
    "kits/shooterbots/solo_run.hpp over each classic game's own campaign",
    "shooterbots",
    "Does a player who walks, fights, heals and works the switches get through a game's own "
    "single-player levels, from the start to the exit?",
    {
        {"game", "", "the player's own release zip, pack or folder (none: the coop hall)"},
        {"as", "q1", "whose campaign: q1 or q2"},
        {"first", "", "the level to begin on (none: the game's first)"},
        {"levels", "1", "at most this many levels, one after another"},
        {"skill", "1", "the campaign's skill (0..3)"},
        {"seed", "1", "the campaign's seed"},
        {"steps", "", "steps instead of the level's own, `;` between them"},
        {"step-s", "400", "played at one step before it is given up, s"},
        {"level-s", "3600", "played in one level before it is given up, s"},
        {"reach", "0",
         "1: only what can be got to from the start and what shuts the rest off; 2: from where he "
         "ends"},
        {"px", "1100", "a trail's picture on its long side, pixels"},
        {"at", "", "with --reach: from this place instead, x y z"},
        {"wait-s", "0.5", "with --reach: so long after he is there, s"},
        {"say", "0", "1: what he does, a line a second, on stderr"},
    },
    "--levels=1",
    run,
};
GE_LAB(kSpec);

}  // namespace

#endif  // SE_BUILT_Q1 && SE_BUILT_Q2
