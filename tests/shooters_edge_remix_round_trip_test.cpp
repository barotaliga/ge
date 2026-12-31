// Tests: classic remix put on and taken off again, a map each time
// (games/shooters_edge/client/remix/remix_live.hpp): after a map played with another game's items,
// player, physics, sounds, monsters or any other `cr_` part, the next map with the part back at ""
// or at the game's own name is the first map again: every server setting, the server info and the
// model of every item. Quake's campaign (its server starts with the last map's settings), Quake's
// match and Quake II's match.
//
// ge:summary Tests: every cr_ setting borrowed, given back, and the next map as the first was
// ge:keywords test remix cr_items round-trip give-back stale-settings invisible-items every_map
// ge:skill shooter classic
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "bsp/write.hpp"
#include "check.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/remix/remix.hpp"
#include "shooters_edge/client/remix/remix_live.hpp"
#include "shooters_edge/games/q1/net/qw_game.hpp"
#include "shooters_edge/net/module_listen.hpp"
#include "shooters_edge/server/baseline_mod.hpp"
#include "shooters_edge/server/rules_runner.hpp"
#include "vfs/pak.hpp"

namespace {

namespace br = ge::bsp;
namespace cl = shooters_edge::client;
namespace pg = ge::quakec;
namespace sh = ge::shooter;

using Settings = std::map<std::string, std::string>;

const std::vector<std::string> kQuakeItems = {"item_shells",
                                              "item_spikes",
                                              "item_rockets",
                                              "item_cells",
                                              "item_health",
                                              "item_armor1",
                                              "item_armor2",
                                              "item_armorInv",
                                              "weapon_supershotgun",
                                              "weapon_nailgun",
                                              "weapon_supernailgun",
                                              "weapon_grenadelauncher",
                                              "weapon_rocketlauncher",
                                              "weapon_lightning",
                                              "item_artifact_super_damage",
                                              "item_artifact_invisibility",
                                              "item_artifact_envirosuit"};
const std::vector<std::string> kQuake2Items = {
    "ammo_shells",       "ammo_bullets",          "ammo_cells",
    "ammo_rockets",      "item_health",           "item_health_mega",
    "item_armor_combat", "item_armor_body",       "weapon_shotgun",
    "weapon_machinegun", "weapon_rocketlauncher", "weapon_railgun",
    "item_quad",         "item_power_shield"};

std::unique_ptr<cl::LoadedMap> load(std::string_view played) {
  const auto thing = [](const std::string& kind, int x, int y) {
    br::Entity e;
    e.pairs = {{"classname", kind},
               {"origin", std::to_string(x) + " " + std::to_string(y) + " 40"}};
    return e;
  };
  std::vector<br::Entity> all;
  const bool quake = played == "q1";
  all.push_back(thing("info_player_start", 128, 192));
  all.push_back(thing("info_player_deathmatch", 128, 192));
  int at = 0;
  for (const std::string& kind : quake ? kQuakeItems : kQuake2Items) {
    all.push_back(thing(kind, 60 + 12 * (at % 12), 40 + 40 * (at / 12)));
    at++;
  }
  std::vector<uint8_t> bsp, pak;
  std::string error;
  if (quake) {
    br::Fixture f = br::sample_fixture();
    f.entities.insert(f.entities.end(), all.begin(), all.end());
    CHECK_MSG(br::write_bsp(f, br::Family::v29, &bsp, &error), error);
  } else {
    br::BrushWorld world;
    world.models.resize(1);
    const float lo[3] = {-512, -512, -16}, hi[3] = {512, 512, 0};
    world.models[0].push_back(br::box_brush(lo, hi, sh::kSqSolid, "world/floor"));
    world.entities = all;
    CHECK_MSG(br::write_brush_world(world, &bsp, &error), error);
  }
  CHECK_MSG(ge::vfs::write_pak({{"maps/fixture.bsp", bsp}}, &pak, &error), error);
  cl::SearchPath files;
  CHECK(cl::add_archive(files, "pak0.pak", std::move(pak), error));
  std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(files, "fixture", error);
  CHECK_MSG(map != nullptr, error);
  return map;
}

pg::Progs program(bool campaign) {
  pg::Progs out;
  std::string why;
  const bool ok = campaign ? shooters_edge::server::campaign_mod(out, why)
                           : static_cast<bool>(cl::baseline_progs(out, why));
  CHECK_MSG(ok, why);
  return out;
}

// What a map is played with: every setting of its server, its info and the models it names.
struct Played {
  Settings settings;
  std::string info;
  std::vector<std::string> models;
};

Played played_now(const cl::Listen& l) {
  Played out;
  for (const ge::console::Cvar* v : std::as_const(l.server->cvars).sorted())
    if (!v->value.empty()) out.settings[v->name] = v->value;  // set empty is as never set
  for (const auto& name : l.server->models) out.models.emplace_back(name);
  for (const char* key : {"cr_enabled", "cr_items", "cr_items_look", "cr_player", "cr_physics",
                          "cr_player_collision", "cr_sounds", "cr_monsters", "cr_announcer",
                          "cr_awards", "cr_bots", "cr_grapple", "cr_techs"})
    out.info +=
        std::string(key) + "=" + shooters_edge::server::info_value(l.server->serverinfo, key) + " ";
  return out;
}

// The parts of a remix, by the setting's name.
struct Part {
  const char* name;
  std::string cl::RemixSettings::*value;
};
constexpr Part kParts[] = {{"cr_items", &cl::RemixSettings::items},
                           {"cr_player", &cl::RemixSettings::player},
                           {"cr_physics", &cl::RemixSettings::physics},
                           {"cr_player_collision", &cl::RemixSettings::collision},
                           {"cr_sounds", &cl::RemixSettings::sounds},
                           {"cr_monsters", &cl::RemixSettings::monsters},
                           {"cr_menu", &cl::RemixSettings::menu},
                           {"cr_crosshair", &cl::RemixSettings::crosshair},
                           {"cr_announcer", &cl::RemixSettings::announcer},
                           {"cr_awards", &cl::RemixSettings::awards},
                           {"cr_bots", &cl::RemixSettings::bots},
                           {"cr_hurt", &cl::RemixSettings::hurt},
                           {"cr_hitsound", &cl::RemixSettings::hitsound},
                           {"cr_grapple", &cl::RemixSettings::grapple},
                           {"cr_techs", &cl::RemixSettings::techs}};

// The same map started again with the remix at `s`, as the window does.
void next_map(cl::Listen& l, cl::RemixFiles& r, const cl::RemixSettings& s, std::string_view played,
              const std::string& lent) {
  r.played = std::string(played);
  r.state.on = s.enabled;
  r.state.other = lent;
  r.state.flag_basedir = "q2";
  cl::remix_dress(r, s, played);
  cl::wear_lines(l.opt, r, {});
  std::string error;
  CHECK_MSG(cl::listen_change(l, load(played), error), error);
  for (int i = 0; i < 3; i++) cl::listen_frame(l, {});
}

// `now` against the first map's, each difference named.
void same(const Played& first, const Played& now, const std::string& what) {
  Settings all = first.settings;
  all.insert(now.settings.begin(), now.settings.end());
  const auto of = [](const Settings& in, const std::string& name) {
    const auto at = in.find(name);
    return at == in.end() ? std::string() : at->second;
  };
  for (const auto& [name, value] : all) {
    const std::string was = of(first.settings, name), is = of(now.settings, name);
    std::string line = what;
    line.append(": ").append(name).append(" is \"").append(is).append("\", was \"");
    line.append(was).append("\"");
    CHECK_MSG(was == is, line);
  }
  CHECK_MSG(first.info == now.info, what + ": " + now.info);
  CHECK_MSG(first.models == now.models, what + ": other models, " +
                                            std::to_string(now.models.size()) + ", were " +
                                            std::to_string(first.models.size()));
}

// Every part, from every game, put on for a map and taken off for the next: alone, and beside a
// second part that stays on throughout (so the same server and the same files go on).
void round_trips(cl::Listen& l, std::string_view played) {
  cl::RemixFiles r;
  cl::RemixSettings own;
  own.enabled = true;
  for (const std::string lent : {"q2", "q3", "q1", "rtcw", "se"}) {
    if (lent == played) continue;
    for (const Part& stays : {Part{"nothing", nullptr}, kParts[5], kParts[1]}) {
      cl::RemixSettings home = own;
      if (stays.value != nullptr) home.*stays.value = lent;
      next_map(l, r, home, played, lent);
      const Played first = played_now(l);
      for (const std::string& back : {std::string(), std::string(played)}) {
        cl::RemixSettings s = home;
        for (const Part& part : kParts)
          if (part.value != stays.value) s.*part.value = lent;
        next_map(l, r, s, played, lent);
        // Quake II's grapple and techs are named to have them in its other matches too: off is
        // empty.
        for (const Part& part : kParts)
          if (part.value != stays.value)
            s.*part.value = part.name == std::string_view("cr_grapple") ||
                                    part.name == std::string_view("cr_techs")
                                ? std::string()
                                : back;
        next_map(l, r, s, played, lent);
        std::string what(played);
        what.append(", ").append(lent).append("'s parts then \"").append(back);
        what.append("\" beside ").append(stays.name);
        same(first, played_now(l), what);
      }
    }
  }
}

}  // namespace

TEST(quakes_campaign_is_its_own_again_after_every_part_of_a_remix) {
  const pg::Progs progs = program(true);
  cl::ListenOptions opt = shooters_edge::net::listen_options();
  opt.console = {"deathmatch 0"};
  cl::Listen l;
  std::string error;
  CHECK_MSG(cl::listen_campaign(l, progs, load("q1"), opt, error), error);
  if (l.rules != nullptr) round_trips(l, "q1");
}

TEST(quakes_match_is_its_own_again_after_every_part_of_a_remix) {
  const pg::Progs progs = program(false);
  cl::Listen l;
  std::string error;
  CHECK_MSG(cl::listen_start(l, progs, load("q1"), shooters_edge::net::listen_options(), error),
            error);
  if (l.rules != nullptr) round_trips(l, "q1");
}

TEST(quake2s_match_is_its_own_again_after_every_part_of_a_remix) {
  const pg::Progs progs = program(false);
  cl::Listen l;
  std::string error;
  CHECK_MSG(
      cl::listen_start(l, progs, load("q2"), shooters_edge::net::game_listen_options("q2"), error),
      error);
  if (l.rules != nullptr) round_trips(l, "q2");
}
