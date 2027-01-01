// LAB `campaign-play`: can a player get through a game's own single-player levels, start to finish?
// The solo player plays the player's own packs level by level, each begun with what he carried out
// of the one before, by a list of steps a level (solo_plans.hpp) and what he finds out himself. The
// engine runs it, with saves (engine/play/level_run.hpp; docs/labs.md § Level labs), over
// solo_game.hpp. A game is one adapter (solo_q1.hpp, solo_q2.hpp); this file knows nothing of any.
//
// The tables: each level's run, what it did against the kept one, and who killed him where. A level
// that ended and does not any more fails the lab. `--keep=1` prints the rows to keep. Pictures:
// each level's own floors from above with his trail, where he died, where he got out.
// `--reach=1` plays nothing: it lists what can be got to from the start and what shuts the rest
// off, which is what a plan is written from.
//
// ge:summary Lab: a game's single-player levels played start to exit by a bot, with goldens
// ge:keywords lab campaign-play level-play
// ge:keywords solo campaign episode e1m1 demo1 trail golden kept-rows reach saves level_run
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
#include <utility>
#include <vector>

#include "core/num_text.hpp"
#include "lab/lab.hpp"
#include "lab/raster.hpp"
#include "play/level_report.hpp"
#include "play/level_run.hpp"
#include "shooterbots/solo_game.hpp"
#include "shooterbots/solo_plan.hpp"
#include "shooterbots/solo_run.hpp"
#include "shooterbots/way_world.hpp"
#include "shooters_edge/labs/solo_picture.hpp"
#include "shooters_edge/labs/solo_plans.hpp"
#include "shooters_edge/labs/solo_q1.hpp"
#include "shooters_edge/labs/solo_q2.hpp"

namespace {

namespace gl = ge::lab;
namespace play = ge::play;
namespace sb = ge::shooterbots;
namespace sl = shooters_edge::labs;
using ge::core::num::to_fixed;

struct Played {
  std::string map, row;  // `row`: the name its run is kept by
  play::LevelResult run;
  std::vector<sb::Vec3f> way;
  std::vector<sb::SoloKillers> killers;
  double hurt = 0;  // taken off him, health and armour
  int guests = 0;   // monsters another game's stand in for
};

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

void say_line(void*, const std::string& line) { std::fprintf(stderr, "%s\n", line.c_str()); }

// Levels played one after another from the one the game is in.
template <typename Game>
std::vector<Played> play_levels(gl::Lab& lab, Game& game, int levels, const std::string& dice) {
  std::vector<Played> out;
  std::vector<std::string> been;
  for (int i = 0; i < levels; i++) {
    Played p;
    p.map = game.map();
    // A level come back to is another one to him: `demo2.2` in the tables.
    been.push_back(p.map);
    if (const auto times = std::ranges::count(been, been.back()); times > 1)
      p.map += "." + std::to_string(times);
    p.row = been[0] + ">" + p.map + dice;
    sb::SoloPlan plan;
    std::string error;
    const std::string typed = lab.arg("steps");
    std::string text(typed.empty() ? sl::solo_steps(p.map) : std::string_view(typed));
    for (char& c : text) c = c == ';' ? '\n' : c;
    if (!sb::solo_plan(text, &plan, &error)) {
      lab.fail("campaign-play: the steps of " + p.map + ": " + error, "next: solo_plans.hpp");
      return out;
    }
    const sb::SoloHost host = game.host();
    sb::SoloGameOptions options;
    if (lab.arg("say") == "1") options.say = &say_line;
    sb::SoloLevelGame level(host, plan, options);
    play::LevelRules rules = sb::solo_rules(lab.arg_num("step-s"), lab.arg_num("level-s"));
    // Part of the way in: only the first of the levels.
    play::LevelStart start = level.here(static_cast<int>(lab.arg_num("step")));
    if (const std::string from = lab.arg("from"); !from.empty()) {
      std::istringstream in(from);
      in >> start.at[0] >> start.at[1] >> start.at[2];
    }
    if (i == 0 && (start.goal > 0 || !lab.arg("from").empty())) rules.start = &start;
    const double before = game.hurt.taken;
    p.run = play::play_level(level, rules);
    p.hurt = game.hurt.taken - before;
    p.guests = game.swapped();
    p.way = level.way();
    p.killers = level.killers();
    out.push_back(p);
    std::fprintf(stderr, "%s: %s%s, %.0f s (%.0f played), %d returns, %.0f hurt, %d guests\n",
                 p.row.c_str(), play::level_end_name(p.run.end),
                 p.run.why.empty() ? "" : (": " + p.run.why).c_str(), p.run.level_s, p.run.played_s,
                 p.run.returns, p.hurt, p.guests);
    if (p.run.end != play::LevelEnd::left || i + 1 == levels) break;
    if (!game.next_level()) {
      lab.fail("campaign-play: " + game.error, "next: read the error");
      break;
    }
  }
  return out;
}

void report(gl::Lab& lab, const std::vector<Played>& all) {
  std::vector<std::pair<std::string, play::LevelResult>> runs;
  gl::LabTable held{"against the kept runs", {"run", "is"}, {}};
  gl::LabTable killers{"what killed him", {"run", "step", "at", "by", "times"}, {}};
  gl::LabTable cost{"what it took off him", {"run", "health and armour", "guests"}, {}};
  double out = 0, returns = 0, played = 0, hurt = 0;
  for (const Played& p : all) {
    runs.emplace_back(p.row, p.run);
    out += p.run.end == play::LevelEnd::left ? 1 : 0;
    returns += p.run.returns;
    played += p.run.played_s;
    hurt += p.hurt;
    cost.rows.push_back({p.row, to_fixed(p.hurt, 0), std::to_string(p.guests)});
    for (size_t i = 0; i < std::min<size_t>(p.killers.size(), 3); i++) {
      const sb::SoloKillers& k = p.killers[i];
      killers.rows.push_back(
          {p.row, std::to_string(k.goal), at(k.at), k.by, std::to_string(k.times)});
    }
    if (!p.run.why.empty()) lab.note(p.row + ": " + p.run.why);
    const auto now = play::level_row(p.row, p.run);
    if (now && lab.arg("keep") == "1") std::fprintf(stderr, "keep: %s\n", to_text(*now).c_str());
    // Steps of one's own are another run than the kept one.
    const auto kept = play::read_level_row(sl::solo_kept(p.row));
    if (!now || !kept || !lab.arg("steps").empty()) continue;
    const play::Held h = play::hold_level(*kept, *now);
    held.rows.push_back({p.row, h.text});
    if (h.hold == play::Hold::broken)
      lab.fail("campaign-play: " + h.text, "next: `--say=1` on that level, then the picture");
  }
  lab.table(play::runs_table(runs));
  lab.table(cost);
  if (!held.rows.empty()) lab.table(held);
  if (!killers.rows.empty()) lab.table(killers);
  lab.metric("levels.played", static_cast<double>(all.size()), "count");
  lab.metric("levels.out", out, "count");
  lab.metric("returns", returns, "count");
  lab.metric("played_s", played, "s");
  lab.metric("hurt", hurt, "hp");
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
    if (!sl::solo_picture(ge::vfs::pak_file(content, *map), coloured ? &colours : nullptr,
                          {p.way, p.run.deaths, p.run.end == play::LevelEnd::left},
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
         p.map + " PLAYED " +
             (p.run.end == play::LevelEnd::left ? "TO ITS EXIT" : "AND NOT GOT OUT OF"),
         "The way he went, from above: orange where he began (the green disc), yellow where he "
         "ended (the white ring: he got out). A red cross: he died there and went on from a save.",
         "a trail that goes through no wall and ends at the level's exit",
         {{"run", p.row},
          {"level time", to_fixed(p.run.level_s, 0) + " s"},
          {"deaths", std::to_string(p.run.deaths.size())}}},
        picture);
  }
}

template <typename Game>
void play_game(gl::Lab& lab, Game& game, const std::string& dice,
               const std::vector<uint8_t>* content, const ge::vfs::Pak* pak) {
  if (lab.arg("reach") == "1") {
    list_reach(lab, game);
    return;
  }
  const std::vector<Played> all =
      play_levels(lab, game, static_cast<int>(lab.arg_num("levels")), dice);
  gl::LabTable foes{"what each sort of monster took off him",
                    {"monster", "s after him in sight", "took", "a second"},
                    {}};
  for (const auto& [name, f] : game.hurt.foes)
    foes.rows.push_back({name, to_fixed(f.seen_s, 1), to_fixed(f.took, 0),
                         to_fixed(f.seen_s > 0 ? f.took / f.seen_s : 0, 2)});
  lab.table(foes);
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
  sl::SoloGuests guests{lab.arg("monsters"), lab.arg("match") != "0"};
  std::string whose;  // in the rows' names, so a level with guests is held to no kept run
  if (!guests.game.empty()) whose = "." + guests.game + (guests.match ? "" : ".own");
  if (lab.arg("as") == "q2") {
    const auto game = std::make_unique<sl::SoloQ2>();
    std::vector<uint8_t> bytes;
    const std::string first = lab.arg("first");
    game->guests = guests;
    if (!read_file(lab.arg("game"), bytes))
      lab.fail("campaign-play: no pack at --game=" + lab.arg("game"),
               "next: --game=<Quake II's pak0.pak, the demo's or the game's>");
    else if (!game->begin(std::move(bytes), first.empty() ? "demo1" : first, skill))
      lab.fail("campaign-play: " + game->error, "next: check --first");
    else
      play_game(lab, *game, "." + std::to_string(skill) + whose, &game->content(), &game->pak());
    return;
  }
  const auto seed = static_cast<uint32_t>(lab.arg_num("seed"));
  const auto game = std::make_unique<sl::SoloQ1>();
  sl::Q1Packs packs;
  packs.guests = guests;
  game->guests = &packs.guests;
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
  play_game(lab, *game, "." + std::to_string(skill) + "." + std::to_string(seed) + whose,
            &packs.content, packs.content.empty() ? nullptr : &packs.pak);
}

const gl::LabSpec kSpec{
    "campaign-play",
    gl::LabKind::scenario,
    "game:shooters_edge",
    "engine/play/level_run.hpp and the solo player over each classic game's own campaign",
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
        {"monsters", "",
         "q1, q2 or rtcw: that game's monsters in the levels (`cr_monsters`; none: their own)"},
        {"match", "1", "with --monsters, 0: with their own numbers (`cr_monsters_match 0`)"},
        {"steps", "", "steps instead of the level's own, `;` between them"},
        {"step", "0", "begin at this step of the plan, 0 the first"},
        {"from", "", "begin at this place, x y z"},
        {"step-s", "400", "of the level's clock at one step with nothing new set going, s"},
        {"level-s", "3600", "the longest way through a level, s"},
        {"reach", "0",
         "1: only what can be got to from the start and what shuts the rest off; 2: from where he "
         "ends"},
        {"px", "1100", "a trail's picture on its long side, pixels"},
        {"at", "", "with --reach: from this place instead, x y z"},
        {"wait-s", "0.5", "with --reach: so long after he is there, s"},
        {"say", "0", "1: what he does, a line a second, on stderr"},
        {"keep", "0", "1: print each run's row for solo_plans.hpp on stderr"},
    },
    "--levels=1",
    run,
};
GE_LAB(kSpec);

}  // namespace

#endif  // SE_BUILT_Q1 && SE_BUILT_Q2
