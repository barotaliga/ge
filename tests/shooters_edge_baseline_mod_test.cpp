// Tests: the baseline mod (the arena's rules in C++, games/shooters_edge/games/q1/server/) played
// by four bots on the arena with its door and plat. It compiles with the engine-side layout (crc
// and offsets, so the loader's layout check takes it), spawns every entity of its entity text
// (nothing inhibited, no unknown key or classname), and plays a deathmatch: pickups, hits and frags
// with obituaries by weapon, missiles in the air, the door opening for a player, the frag log
// adding up to the frags, the time limit ending the match; and the same match twice is the same to
// the bit. Its pickups name an item in the loaded game's words when the game's profile gives them
// (`localinfo` under each class name), in its own when none is given. A dead player leaves a
// backpack (`sv_droppack`, on) and, when asked, the Quad Damage and the cloak (`sv_dropquad`,
// `sv_dropring`, off) with the time they had left.
//
// ge:summary Tests: the baseline QC mod compiles with the engine's layout and plays a deathmatch
// ge:keywords test baseline-mod baseline_mod mod-match deathmatch bots door plat frags
// ge:keywords obituaries pickups layout-check pickup-message item-name localinfo sv_droppack
// ge:keywords sv_dropquad sv_dropring dropped-power cloak
// ge:skill quakec shooter testing
#include <set>
#include <string>
#include <vector>

#include "check.hpp"
#include "quakec/file.hpp"
#include "quakec/layout.hpp"
#include "shooters_edge/games/q1/server/mod_match.hpp"
#include "shooters_edge/profiles/items.hpp"
#include "shooters_edge/server/baseline_mod.hpp"

namespace sv = shooters_edge::server;
namespace pg = ge::quakec;

namespace {

struct Built {
  bool ok = false;
  std::string error;
  pg::Progs progs;
};

const Built& baseline() {
  static const Built b = [] {
    Built out;
    out.ok = sv::baseline_mod(out.progs, out.error);
    return out;
  }();
  return b;
}

sv::ModMatchReport play(std::vector<std::string> first_lines = {}) {
  sv::ModMatchOptions o;
  o.compiled = &baseline().progs;
  o.compiled_name = "the baseline mod";
  o.entities = sv::kBaselineArenaEntities;
  o.bots = 2;
  o.max_frames = 5100;  // the minute's match and the five seconds before the level changes
  o.console = std::move(first_lines);
  o.console.insert(o.console.end(), {"deathmatch 1", "timelimit 1"});
  return sv::run_mod_match(o);
}

const sv::ModMatchReport& match() {
  static const sv::ModMatchReport rep = play();
  return rep;
}

int prints_with(const sv::ModMatchReport& r, const std::string& part) {
  int n = 0;
  for (const std::string& p : r.prints) n += p.find(part) != std::string::npos ? 1 : 0;
  return n;
}

// The prints joined into lines (a print comes in pieces, each line's consecutive).
std::vector<std::string> print_lines(const sv::ModMatchReport& r) {
  std::vector<std::string> lines(1);
  for (const std::string& p : r.prints) {
    for (char c : p) {
      if (c == '\n')
        lines.emplace_back();
      else
        lines.back() += c;
    }
  }
  return lines;
}

// What each "You got the <name>" line names.
std::vector<std::string> names_got(const std::vector<std::string>& lines) {
  const std::string head = "You got the ";
  std::vector<std::string> out;
  for (const std::string& l : lines)
    if (l.rfind(head, 0) == 0) out.push_back(l.substr(head.size()));
  return out;
}

const sv::MoverPath* mover(const sv::ModMatchReport& r, const char* classname) {
  for (const sv::MoverPath& m : r.movers)
    if (m.classname == classname) return &m;
  return nullptr;
}

}  // namespace

TEST(the_baseline_mod_compiles_with_the_engines_layout) {
  const Built& b = baseline();
  CHECK_MSG(b.ok, b.error);
  CHECK(b.progs.crc == pg::kClassicCrc);
  // Written and read back with the layout check on: the engine finds its globals and fields.
  const std::vector<uint8_t> bytes = pg::write_progs(b.progs);
  pg::Progs back;
  std::string error;
  pg::LoadOptions lo;
  lo.check_layout = true;
  CHECK_MSG(pg::load_progs(bytes.data(), bytes.size(), back, error, lo), error);
  CHECK(pg::find_function(back, "PutClientInServer") > 0);
  CHECK(pg::find_function(back, "StartFrame") > 0);
}

TEST(the_baseline_arena_spawns_without_complaint) {
  const sv::ModMatchReport& r = match();
  CHECK_MSG(r.ok, r.error);
  CHECK(r.inhibited == 0);
  for (const std::string& m : r.map_messages) CHECK_MSG(false, "map message: " + m);
  CHECK(r.faults == 0);
  CHECK_MSG(r.last_fault.empty(), r.last_fault);
}

TEST(the_baseline_mod_plays_a_deathmatch_to_its_time_limit) {
  const sv::ModMatchReport& r = match();
  CHECK(r.ended);
  CHECK(r.end_time >= 65.0 && r.end_time < 65.1);  // the limit, then 5 s on the scores
  CHECK(prints_with(r, "entered the game") == 2);
  CHECK(prints_with(r, "You got") + prints_with(r, "You receive") >= 4);
  CHECK(prints_with(r, " was shot by ") >= 2);
  CHECK(prints_with(r, "Timelimit hit.") == 1);
  CHECK(!r.missiles.empty());
  // Every death is one obituary and one respawn; the frags are kills less suicides.
  int deaths = 0;
  float frags = 0;
  for (const sv::PlayerPath& p : r.players) {
    deaths += p.deaths;
    frags += p.frags;
  }
  CHECK(deaths >= 4);
  const int kills = prints_with(r, " by ");
  const int own = prints_with(r, " fragged themselves") + prints_with(r, " died") +
                  prints_with(r, " drowned") + prints_with(r, " burned");
  CHECK(kills + own >= deaths);
  CHECK(static_cast<int>(frags) == kills - own);
}

TEST(the_baseline_mod_names_pickups_in_its_own_words_by_default) {
  const std::vector<std::string> lines = print_lines(match());
  const std::set<std::string> own = {"Double Scattergun", "Spiker",          "Heavy Spiker",
                                     "Grenade Launcher",  "Rocket Launcher", "Arc Gun",
                                     "Quad Damage",       "Shield",          "Cloak"};
  const std::vector<std::string> got = names_got(lines);
  for (const std::string& n : got) CHECK_MSG(own.count(n) == 1, "a pickup named " + n);
  int ammo = 0;
  for (const std::string& l : lines) ammo += l == "You got ammunition";
  CHECK_MSG(ammo + static_cast<int>(got.size()) >= 2,
            "only " + std::to_string(ammo + got.size()) + " ammunition and weapon pickups");
}

TEST(the_baseline_mod_names_pickups_in_the_loaded_games_words) {
  namespace pf = shooters_edge::profiles;
  const sv::ModMatchReport r = play(pf::item_name_lines(pf::kQ1Names));
  CHECK_MSG(r.ok, r.error);
  const std::vector<std::string> lines = print_lines(r);
  std::set<std::string> theirs;
  for (const pf::ItemName& n : pf::kQ1Names) theirs.insert(std::string(n.name));
  const std::vector<std::string> got = names_got(lines);
  CHECK_MSG(got.size() >= 2, "only " + std::to_string(got.size()) + " named pickups");
  for (const std::string& n : got) CHECK_MSG(theirs.count(n) == 1, "a pickup named " + n);
  for (const std::string& l : lines) {
    CHECK_MSG(l != "You got ammunition", "an ammunition pickup in the mod's own words");
    CHECK_MSG(l.rfind("You got a backpack", 0) != 0, "a backpack in the mod's own words: " + l);
  }
}

TEST(the_door_opens_for_a_player_and_closes_again) {
  const sv::MoverPath* door = mover(match(), "func_door");
  CHECK(door != nullptr);
  if (door == nullptr) return;
  float top = 0;
  for (float z : door->z) top = z > top ? z : top;
  CHECK_MSG(top == 120, "the door rose to " + std::to_string(top) + ", not its 120");
  CHECK(door->z.front() == 0);
  CHECK(door->z.back() == 0);
  int closings = 0;
  for (size_t i = 1; i < door->z.size(); i++)
    closings += door->z[i] < door->z[i - 1] && door->z[i - 1] == 120;
  CHECK(closings >= 1);
}

// The first player in spawns on the plat: it rides him up its 96 units, waits, and comes down.
TEST(the_plat_carries_a_player_up_and_comes_back_down) {
  const sv::MoverPath* plat = mover(match(), "func_plat");
  CHECK(plat != nullptr);
  if (plat == nullptr) return;
  int rides = 0;
  bool bounds = true;
  for (size_t i = 0; i < plat->z.size(); i++) {
    bounds = bounds && plat->z[i] >= 0 && plat->z[i] <= 96;
    rides += i > 0 && plat->z[i] == 96 && plat->z[i - 1] < 96 ? 1 : 0;
  }
  CHECK(bounds);
  CHECK(rides >= 1);
  CHECK(plat->z.back() == 0);
}

TEST(the_baseline_match_replays_to_the_bit) {
  const sv::ModMatchReport again = play();
  CHECK(again.final_digest == match().final_digest);
  CHECK(again.digests == match().digests);
}

namespace {

// The arena with the Quad Damage and the cloak on its floor, played longer.
sv::ModMatchReport play_powers(std::vector<std::string> lines) {
  static const std::string entities = std::string(sv::kBaselineArenaEntities) +
                                      "{\n\"classname\" \"item_artifact_super_damage\"\n"
                                      "\"origin\" \"-160 96 24\"\n}\n"
                                      "{\n\"classname\" \"item_artifact_invisibility\"\n"
                                      "\"origin\" \"-256 384 24\"\n}\n";
  sv::ModMatchOptions o;
  o.compiled = &baseline().progs;
  o.compiled_name = "the baseline mod";
  o.entities = entities;
  o.bots = 2;
  o.max_frames = 5100;
  o.console = std::move(lines);
  o.console.insert(o.console.end(), {"deathmatch 1", "timelimit 1"});
  return sv::run_mod_match(o);
}

int lines_starting(const sv::ModMatchReport& r, const std::string& head) {
  int n = 0;
  for (const std::string& l : print_lines(r)) n += l.rfind(head, 0) == 0 ? 1 : 0;
  return n;
}

}  // namespace

TEST(a_dead_player_leaves_the_backpack_and_when_asked_the_powers) {
  const sv::ModMatchReport kept = play_powers({});
  CHECK_MSG(kept.ok, kept.error);
  std::string said;
  for (const std::string& l : kept.console) said += l;
  CHECK_MSG(lines_starting(kept, "You got the Cloak") >= 1, "nobody took the cloak: " + said);
  CHECK(lines_starting(kept, "You got a backpack") >= 1);
  const sv::ModMatchReport bare = play_powers({"sv_droppack 0"});
  CHECK_MSG(bare.ok, bare.error);
  CHECK(lines_starting(bare, "You got a backpack") == 0);
  const sv::ModMatchReport dropped = play_powers({"sv_dropquad 1", "sv_dropring 1"});
  CHECK_MSG(dropped.ok, dropped.error);
  const int before =
      lines_starting(kept, "You got the Quad Damage") + lines_starting(kept, "You got the Cloak");
  const int after = lines_starting(dropped, "You got the Quad Damage") +
                    lines_starting(dropped, "You got the Cloak");
  CHECK_MSG(after > before, "powers taken: " + std::to_string(before) + " kept, " +
                                std::to_string(after) + " dropped");
}
