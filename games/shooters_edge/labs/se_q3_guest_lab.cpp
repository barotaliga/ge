// LAB `se-q3-guest`: QUAKE III ARENA'S BOTS IN QUAKE'S OR QUAKE II'S MATCH (classic remix's
// `cr_bots q3`). The host game's own rules play `--map` from its packs (`--host`, a comma between
// packs, the first at the bottom): Quake's program from its packs, or Quake II's rules; `--bots`
// bots are seated as a server seats them (bots/bot_seats.hpp) with Quake III Arena's bots as the
// guests, so each is played by Quake III Arena's own bot brain over a guest match mirrored from
// the host's every frame (q3/server/q3_guest.hpp), its bot folder read from `--pack`. The host's
// body, weapons, items and move are the bots', the brain only steers them. The table is the
// host's scoreboard with each bot's distance run, its firing steps, its deaths and the weapons it
// carried at the end; the picture is the map from above with every bot's path and every death.
// Without `--pack` and `--host` nothing plays and it says so. Every number is deterministic.
//
// ge:summary Lab: Quake III Arena's bots as guests in Quake's or Quake II's match (cr_bots q3)
// ge:keywords lab q3 cr-bots guest-bots se-q3-guest bot-brain remix dm2 q2dm1 plan-view paths
// ge:keywords other-game-rules deaths frags
// ge:skill bots shooter labs
// ge:test tests/shooters_edge_q3_guest_test.cpp
#include <algorithm>
#include <bit>
#include <cmath>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "brush/cells.hpp"
#include "brush/map.hpp"
#include "brush/read.hpp"
#include "core/num_text.hpp"
#include "lab/lab.hpp"
#include "lab/raster.hpp"
#include "progs/file.hpp"
#include "progs/layout.hpp"
#include "shooters_edge/bots/bot_seats.hpp"
#include "shooters_edge/bots/pilot_run.hpp"
#include "shooters_edge/labs/q3_lab_maps.hpp"
#include "shooters_edge/server/bsp_map.hpp"
#include "shooters_edge/server/game_module.hpp"
#include "shooters_edge/server/qc_server.hpp"

namespace {

namespace br = ge::brush;
namespace gl = ge::lab;
namespace pg = ge::progs;
namespace sh = ge::shooter;
namespace sb = ge::shooterbots;
namespace sv = shooters_edge::server;
namespace bt = shooters_edge::bots;
namespace lb = shooters_edge::labs;

std::string fixed(double v, int places) { return ge::core::num::to_fixed(v, places); }

struct Watch {
  std::vector<sh::Vec3f> path, deaths_at;
  int deaths = 0, firing = 0;
  double run = 0;
  bool was_alive = false, seen = false;
  sh::Vec3f last;
};

// The map `name` from `read`'s packs, whole (`cells`: Quake's tree cells given as brushes, which
// Quake III Arena's rules trace).
std::shared_ptr<const br::Map> read_map(
    const std::function<bool(std::string_view, std::string&)>& read, const std::string& name,
    bool cells, std::string& error) {
  std::string file;
  if (!read("maps/" + name + ".bsp", file)) {
    error = "the host's packs hold no maps/" + name + ".bsp";
    return nullptr;
  }
  auto map = std::make_shared<br::Map>();
  const std::vector<uint8_t> bytes(file.begin(), file.end());
  if (!br::read_bsp(bytes, map.get(), &error)) return nullptr;
  if (cells && map->brushes.empty()) br::cells_as_brushes(*map);
  return map;
}

// The host's rules for `game`: Quake's program from its packs, or a module's own rules.
sv::RulesRunner host_rules(const std::string& game,
                           const std::function<bool(std::string_view, std::string&)>& read,
                           pg::Progs& progs, std::string& error) {
  if (game != "q1") {
    const sv::GameModule* m = sv::game_module(game);
    if (m == nullptr) {
      error = "this build holds no " + game;
      return {};
    }
    return m->make_rules(sv::ModuleRules{});
  }
  std::string bytes;
  if (!read("progs.dat", bytes)) {
    error = "the host's packs hold no progs.dat";
    return {};
  }
  if (!pg::load_progs(reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size(), progs, error,
                      pg::every_form()))
    return {};
  sv::QcServerOptions so;
  so.loop.max_edicts = 1024;
  std::unique_ptr<sv::QcServer> qc = sv::make_qc_server(progs, so, error);
  if (!qc) return {};
  return sv::qc_runner(std::move(qc));
}

void run(gl::Lab& lab) {
  const std::string host_files = lab.arg("host");
  if (lab.arg("pack").empty() || host_files.empty()) {
    lab.note(
        "No --pack or --host given: Quake III Arena's bots need their own bot folder and the "
        "host game's packs to play on, so no bot plays.");
    return;
  }
  const size_t comma = std::min(host_files.find(','), host_files.size());
  const auto host_read =
      lb::packs_reader(host_files.substr(0, comma),
                       comma < host_files.size() ? std::string_view(host_files).substr(comma + 1)
                                                 : std::string_view());
  const std::string name = lab.arg("map");
  std::string error;
  // The host's map as its server reads it (Quake's hulls), and whole for the guest match.
  std::string file;
  const std::shared_ptr<const br::Map> guest_map = read_map(host_read, name, true, error);
  auto bsp = std::make_unique<sv::BspMap>();
  sv::MapSpec spec;
  if (guest_map == nullptr || !host_read("maps/" + name + ".bsp", file) ||
      !sv::read_bsp_map(std::span(reinterpret_cast<const uint8_t*>(file.data()), file.size()), name,
                        bsp.get(), &spec, error)) {
    lab.fail(name + " does not read: " + error,
             "next: pass --host=<the game's packs, first at the bottom> and --map=<a map in them>. "
             "Skill: brush.");
    return;
  }
  const br::Map& host_map = bsp->map;
  const std::string game = host_map.family == br::Family::v38 ? "q2" : "q1";
  pg::Progs progs;  // Quake's program, kept while its rules run
  sv::RulesRunner r = host_rules(game, host_read, progs, error);
  if (!r) {
    lab.fail("the host's rules were not made: " + error,
             "next: read the reason above; Quake's needs its progs.dat in --host. Skill: progs.");
    return;
  }
  r.console("deathmatch 1");
  if (!r.start(spec, error)) {
    lab.fail("the host's rules did not start " + name + ": " + error,
             "next: read the reason above. Skill: shooter.");
    return;
  }
  sv::use_map_sets(*r, *bsp);
  bt::BotSeats seats;
  seats.seed = static_cast<uint32_t>(lab.arg_num("seed"));
  seats.guest_game = "q3";
  // The bots read their own folder and the host's map (its bot map is built from it).
  seats.guest_files.read = lb::packs_reader(lab.arg("pack"), host_files);
  auto gm = std::make_shared<sv::MapSpec>();
  gm->name = name;
  gm->brushes = guest_map;
  seats.guest_map = gm;
  const int bots = std::clamp(static_cast<int>(lab.arg_num("bots")), 1, 7);
  for (int i = 0; i < bots; i++) {
    bt::BotCall call;
    call.skill = i % 2 == 0 ? sb::AimSkill::expert : sb::AimSkill::average;
    const int slot = bt::bot_seats_add(seats, r, spec, call, 0, error);
    if (slot < 0) {
      std::string why = "bot " + std::to_string(i + 1) + " was not seated on " + name + ": ";
      why += error;
      for (const std::string& line : r->console) {
        why += ' ';
        why += line;
      }
      lab.fail(why, "next: read bot_seats_add (bots/bot_seats.cpp). Skill: bots.");
      return;
    }
    if (!seats.bots[static_cast<size_t>(slot)]->brain) {
      std::string said;
      for (const std::string& line : r->console) {
        said += line;
        said += ' ';
      }
      lab.fail("bot " + std::to_string(i + 1) + " plays without Quake III Arena's mind: " + said,
               "next: read q3_guest_open and q3_guest_seat (q3/server/q3_guest.cpp). Skill: bots.");
      return;
    }
  }
  const double seconds = lab.arg_num("seconds");
  const int frames = static_cast<int>(seconds * 1000 / bt::kPilotMsec);
  std::vector<Watch> watch(sh::kMaxClients + 1);
  const sh::RulesWorld& w = r->world;
  for (int frame = 0; frame < frames; frame++) {
    std::vector<sh::Packet> packets;
    bt::bot_seats_packets(seats, r, bt::kPilotMsec, packets);
    for (const sh::Packet& p : packets)
      if (p.client > 0 && p.client <= bots && (p.cmds[2].buttons & 1) != 0)
        watch[static_cast<size_t>(p.client)].firing++;
    r.frame(packets.data(), static_cast<int>(packets.size()));
    for (int slot = 1; slot <= bots; slot++) {
      Watch& o = watch[static_cast<size_t>(slot)];
      const sh::WorldEntity& e = w.entities[static_cast<size_t>(slot) + 1];
      const bool alive = w.clients[static_cast<size_t>(slot)].numbers.health > 0;
      if (o.was_alive && !alive) {
        o.deaths++;
        o.deaths_at.push_back(e.origin);
      }
      o.was_alive = alive;
      if (!alive) continue;
      if (o.seen && sh::length(e.origin - o.last) < 64) o.run += sh::length(e.origin - o.last);
      o.last = e.origin;
      o.seen = true;
      if (frame % 8 == 0) o.path.push_back(e.origin);
    }
  }

  gl::LabTable table{std::to_string(bots) + " Quake III Arena bots, " + fixed(seconds, 0) +
                         " s of deathmatch on " + name + " under " +
                         (game == "q1" ? "Quake's" : "Quake II's") + " rules",
                     {"bot", "frags", "deaths", "run (units)", "firing steps", "weapons at end"},
                     {}};
  double frags = 0, run_all = 0;
  int64_t firing = 0;
  for (int slot = 1; slot <= bots; slot++) {
    const Watch& o = watch[static_cast<size_t>(slot)];
    const sh::WorldClient& c = w.clients[static_cast<size_t>(slot)];
    const int carried = game == "q1" ? std::popcount(static_cast<uint32_t>(c.numbers.items) & 0xff)
                                     : std::popcount(static_cast<uint32_t>(c.numbers.carried));
    frags += c.numbers.frags;
    run_all += o.run;
    firing += o.firing;
    table.rows.push_back({c.name, fixed(c.numbers.frags, 0), std::to_string(o.deaths),
                          fixed(o.run, 0), std::to_string(o.firing), std::to_string(carried)});
    const std::string key = "bot." + std::to_string(slot);
    lab.metric(key + ".frags", c.numbers.frags, "frags");
    lab.metric(key + ".deaths", o.deaths, "deaths");
    lab.metric(key + ".run", o.run, "units");
  }
  lab.table(table);
  lab.metric("frags", frags, "frags");
  lab.metric("run", run_all, "units");
  lab.metric("firing", static_cast<double>(firing), "steps");

  lb::Plan plan = lb::plan_of(host_map);
  for (int slot = 1; slot <= bots; slot++) {
    const Watch& o = watch[static_cast<size_t>(slot)];
    const gl::Rgba colour = lb::kSeatColours[(slot - 1) % 8];
    for (size_t k = 1; k < o.path.size(); k++) {
      const sh::Vec3f a = o.path[k - 1], b = o.path[k];
      if (std::max(std::abs(a.x - b.x), std::abs(a.y - b.y)) > 400) continue;  // a teleport
      gl::draw_line(plan.picture, plan.px(a.x), plan.py(a.y), plan.px(b.x), plan.py(b.y), colour);
    }
    for (const sh::Vec3f d : o.deaths_at)
      gl::draw_ring(plan.picture, plan.px(d.x), plan.py(d.y), 5, colour);
    gl::draw_text(plan.picture, 8 + (slot - 1) * 110, 6, w.clients[static_cast<size_t>(slot)].name,
                  colour, 2);
  }
  lab.shot({"paths",
            std::to_string(bots) + " QUAKE III ARENA BOTS ON " + name + ", FROM ABOVE",
            "Every bot's place every eighth step of the match, seen from above on the map's floors "
            "(brighter is higher), and a ring where it died. The host's rules move them.",
            "trails over the map's floors, through its doors and up its lifts, not one room",
            {{"frags", fixed(frags, 0)}, {"run", fixed(run_all, 0)}}},
           plan.picture);

  if (run_all < 1000 * bots)
    lab.fail(
        "the bots hardly moved on " + name + " (" + fixed(run_all, 0) + " units)",
        "next: read q3_guest_mirror and q3_guest_think (q3/server/q3_guest.cpp). Skill: bots.");
  if (firing == 0)
    lab.fail("no bot fired a shot",
             "next: read the brain's weapon choice through q3_guest_weapon_key. Skill: bots.");
}

const gl::LabSpec kSpec{
    "se-q3-guest",
    gl::LabKind::drive,
    "game:shooters_edge",
    "Quake III Arena's bots as guests in Quake's or Quake II's deathmatch (cr_bots q3)",
    "bots",
    "Do Quake III Arena's own bots move, pick up, fire and frag under Quake's and Quake II's "
    "rules, with those games' bodies and weapons, on their maps?",
    {{"seconds", "120", "seconds of deathmatch"},
     {"bots", "4", "bots seated (1 to 7)"},
     {"seed", "7", "the seats' seed"},
     {"pack", "", "Quake III Arena's first pack (pak0.pk3): the bots' own folder"},
     {"host", "", "the host game's packs, a comma between them, the first at the bottom"},
     {"map", "dm2", "the host game's map"}},
    "--seconds=20",
    run,
};
GE_LAB(kSpec);

}  // namespace
