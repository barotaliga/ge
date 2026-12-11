// LAB `se-q3-bots`: THE SHARED BOTS IN A QUAKE III ARENA FREE FOR ALL, seated on its own rules as
// a server seats them (bots/bot_seats.hpp, through the game's row of the bots' module table): its
// arsenal, its move for the nav, its view. `--bots` of them play `--seconds` on the recorded
// matches' hall or, with `--pack` and `--map`, on one of the game's own maps from the player's
// pack, or with `--addbot` the bots it names (as `addbot` takes them, a comma between bots: `sarge
// 5,doom 3`), read from the pack's own roster and played by the shared bots, not the game's own
// brain (`se-q3-brain`). The table is the scoreboard with each bot's pickups,
// firing steps and the weapon most in its hand; the pictures are the map from above with every
// bot's path and every death, and the time each weapon was in hand. Every number is deterministic.
//
// ge:summary Lab: the shared bots in a Quake III Arena free for all on its own rules
// ge:keywords lab q3 bots se-q3-bots free-for-all bot-seats arsenal nav q3dm17 frags pickups
// ge:keywords plan-view paths deaths real-map pk3 addbot roster
// ge:skill bots shooter labs
// ge:test tests/shooters_edge_q3_bots_test.cpp
#include <algorithm>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "core/num_text.hpp"
#include "lab/lab.hpp"
#include "lab/raster.hpp"
#include "shooters_edge/bots/bot_seats.hpp"
#include "shooters_edge/bots/pilot_run.hpp"
#include "shooters_edge/q3/defs/q3_arms.hpp"
#include "shooters_edge/q3/defs/q3_trajectory.hpp"
#include "shooters_edge/q3/labs/q3_lab_maps.hpp"
#include "shooters_edge/q3/server/q3_server.hpp"

namespace {

namespace gc = ge::classic;
namespace gl = ge::lab;
namespace sh = ge::shooter;
namespace sb = ge::shooterbots;
namespace sv = shooters_edge::server;
namespace bt = shooters_edge::bots;
namespace lb = shooters_edge::labs;

// A player's name without the game's colour marks (a caret and the character after it).
std::string plain(const std::string& name) {
  std::string out;
  for (size_t i = 0; i < name.size(); i++) {
    if (name[i] == '^' && i + 1 < name.size()) {
      i++;
      continue;
    }
    out += name[i];
  }
  return out;
}

std::string fixed(double v, int places) { return ge::core::num::to_fixed(v, places); }

struct Watch {
  double held_s[gc::kQ3WeaponCount] = {};  // by weapon: time in hand while alive
  int deaths = 0;
  bool was_alive = false;
  std::vector<sh::Vec3f> path, deaths_at;
};

void run(gl::Lab& lab) {
  sv::MapSpec spec;
  if (!lb::match_map(lab, spec)) return;
  sv::Q3ServerOptions opt;
  opt.clients_take_view = true;  // as the window's server holds a view
  if (!lab.arg("pack").empty()) opt.read = lb::pack_reader(lab.arg("pack"));
  sv::RulesRunner r = sv::q3_runner(sv::make_q3_server(opt));
  std::string error;
  if (!r.start(spec, error)) {
    lab.fail("Quake III Arena's rules did not start " + spec.name + ": " + error,
             "Read the reason above. Skill: shooter.");
    return;
  }
  sv::Q3Server& game = *sv::q3_of(r);
  std::vector<std::string> named;  // `--addbot`'s bots, each as `addbot` takes it
  for (std::string_view rest = lab.arg("addbot"); !rest.empty();) {
    const size_t comma = std::min(rest.find(','), rest.size());
    named.emplace_back(rest.substr(0, comma));
    rest.remove_prefix(std::min(comma + 1, rest.size()));
  }
  const int bots = named.empty() ? std::clamp(static_cast<int>(lab.arg_num("bots")), 1, 7)
                                 : std::min(static_cast<int>(named.size()), 7);
  bt::BotSeats seats;
  seats.seed = 7;
  for (int i = 0; i < bots; i++) {
    bt::BotCall call;
    call.skill = i % 2 == 0 ? sb::AimSkill::expert : sb::AimSkill::average;
    if (!named.empty() && !bt::bot_seats_call(r, named[static_cast<size_t>(i)], call, error)) {
      lab.fail("addbot " + named[static_cast<size_t>(i)] + " was refused: " + error,
               "Name a bot of the pack's scripts/bots.txt (botlist lists them). Skill: bots.");
      return;
    }
    // The shared bots play them here: without a character file no own brain is made
    // (`se-q3-brain` plays the game's own).
    std::erase_if(call.info, [](const auto& kv) { return kv.first == "characterfile"; });
    if (bt::bot_seats_add(seats, r, spec, call, 0, error) < 0) {
      lab.fail("bot " + std::to_string(i + 1) + " was not seated on " + spec.name + ": " + error,
               "Read bot_seats_add (bots/bot_seats.cpp) and the game's row of the bots' module "
               "table (q3/bots/q3_module.cpp). Skill: bots.");
      return;
    }
  }
  const double seconds = lab.arg_num("seconds");
  const int frames = static_cast<int>(seconds * 1000 / bt::kPilotMsec);
  const double dt = bt::kPilotMsec / 1000.0;
  std::vector<Watch> watch(sh::kMaxClients);
  for (int frame = 0; frame < frames; frame++) {
    std::vector<sh::Packet> packets;
    bt::bot_seats_packets(seats, r, bt::kPilotMsec, packets);
    r.frame(packets.data(), static_cast<int>(packets.size()));
    for (int slot = 1; slot <= bots; slot++) {
      Watch& w = watch[static_cast<size_t>(slot)];
      const gc::Q3PlayerState& ps = game.game.clients[slot].ps;
      const bool alive = ps.stats[gc::kQ3StatHealth] > 0;
      if (w.was_alive && !alive) {
        w.deaths++;
        w.deaths_at.push_back(gc::q3_vec(ps.origin));
      }
      w.was_alive = alive;
      if (!alive) continue;
      if (ps.weapon > 0 && ps.weapon < gc::kQ3WeaponCount) w.held_s[ps.weapon] += dt;
      if (frame % 8 == 0) w.path.push_back(gc::q3_vec(ps.origin));
    }
  }

  gl::LabTable table{
      std::to_string(bots) + " bots, " + fixed(seconds, 0) + " s of free for all on " + spec.name,
      {"bot", "score", "deaths", "pickups", "firing steps", "switches", "most in hand"},
      {}};
  int64_t pickups = 0, shots = 0;
  double score = 0, alive = 0, past_start = 0;
  for (int slot = 1; slot <= bots; slot++) {
    const Watch& w = watch[static_cast<size_t>(slot)];
    const bt::SeatBot& b = *seats.bots[static_cast<size_t>(slot)];
    const gc::Q3PlayerState& ps = game.game.clients[slot].ps;
    int most = gc::kQ3Gauntlet;
    for (int k = 1; k < gc::kQ3WeaponCount; k++) {
      if (w.held_s[k] > w.held_s[most]) most = k;
      alive += w.held_s[k];
      if (k != gc::kQ3Gauntlet && k != gc::kQ3Machinegun) past_start += w.held_s[k];
    }
    const int points = ps.persistant[gc::kQ3PersScore];
    score += points;
    pickups += b.fighter.stats.pickups;
    shots += b.fighter.stats.shots;
    table.rows.push_back(
        {plain(b.name), std::to_string(points), std::to_string(w.deaths),
         std::to_string(b.fighter.stats.pickups), std::to_string(b.fighter.stats.shots),
         std::to_string(b.fighter.stats.switches), std::string(gc::q3_arm(most).name)});
    const std::string key = "bot." + plain(b.name);
    lab.metric(key + ".score", points, "frags");
    lab.metric(key + ".deaths", w.deaths, "deaths");
    lab.metric(key + ".pickups", static_cast<double>(b.fighter.stats.pickups), "items");
    lab.metric(key + ".firing", static_cast<double>(b.fighter.stats.shots), "steps");
  }
  lab.table(table);
  lab.metric("score", score, "frags");
  lab.metric("pickups", static_cast<double>(pickups), "items");
  lab.metric("firing", static_cast<double>(shots), "steps");
  lab.metric("past-the-start-weapons", alive > 0 ? past_start / alive : 0, "share");
  if (seats.nav != nullptr) {
    const sb::NavGraph& g = seats.nav->graph;
    lab.metric("nav.nodes", static_cast<double>(g.nodes.size()), "nodes");
    for (const sb::NavKind k : {sb::NavKind::walk, sb::NavKind::drop, sb::NavKind::jump})
      lab.metric(std::string("nav.links.") + sb::nav_kind_name(k),
                 static_cast<double>(g.counts.by_kind[static_cast<int>(k)]), "links");
  }

  // The time each weapon was in hand, all bots: a bar each, longest the picture's width.
  double held[gc::kQ3WeaponCount] = {}, longest = 0;
  for (int k = 1; k < gc::kQ3GrapplingHook; k++) {
    for (int slot = 1; slot <= bots; slot++) held[k] += watch[static_cast<size_t>(slot)].held_s[k];
    longest = std::max(longest, held[k]);
    lab.metric(std::string("held.") + std::string(gc::q3_arm(k).name), held[k], "s");
  }
  constexpr int kBarW = 520, kLabelW = 150, kRowH = 26;
  gl::Picture bars = gl::create_picture(
      kLabelW + kBarW + 90, 40 + kRowH * (gc::kQ3GrapplingHook - 1), gl::Rgba{16, 20, 28, 255});
  gl::draw_text(bars, 10, 10, "SECONDS IN HAND, ALL BOTS", gl::Rgba{230, 230, 230, 255}, 2);
  for (int k = 1; k < gc::kQ3GrapplingHook; k++) {
    const int y = 40 + (k - 1) * kRowH;
    const double w = longest > 0 ? kBarW * held[k] / longest : 0;
    gl::draw_text(bars, 10, y + 6, gc::q3_arm(k).name, gl::Rgba{200, 200, 200, 255}, 1);
    gl::fill_rect(bars, kLabelW, y + 3, w, kRowH - 8, gl::Rgba{90, 160, 230, 255});
    gl::draw_text(bars, kLabelW + w + 6, y + 6, fixed(held[k], 0), gl::Rgba{200, 200, 200, 255}, 1);
  }
  lab.shot(
      {"weapons",
       "WEAPONS IN HAND",
       "The seconds every bot spent alive with each weapon in hand, all bots together.",
       "time on the weapons the map lays down, not only the machinegun a bot starts with",
       {{"past the start's weapons", fixed(alive > 0 ? 100 * past_start / alive : 0, 0) + "%"}}},
      bars);

  // The map from above: each bot's path in its colour and a ring where it died.
  lb::Plan plan = lb::plan_of(*spec.brushes);
  for (int slot = 1; slot <= bots; slot++) {
    const Watch& w = watch[static_cast<size_t>(slot)];
    const gl::Rgba colour = lb::kSeatColours[(slot - 1) % 8];
    for (size_t k = 1; k < w.path.size(); k++) {
      const sh::Vec3f a = w.path[k - 1], b = w.path[k];
      if (std::max(std::abs(a.x - b.x), std::abs(a.y - b.y)) > 400) continue;  // a teleport
      gl::draw_line(plan.picture, plan.px(a.x), plan.py(a.y), plan.px(b.x), plan.py(b.y), colour);
    }
    for (const sh::Vec3f d : w.deaths_at)
      gl::draw_ring(plan.picture, plan.px(d.x), plan.py(d.y), 5, colour);
    gl::draw_text(plan.picture, 8 + (slot - 1) * 80, 6,
                  plain(seats.bots[static_cast<size_t>(slot)]->name), colour, 2);
  }
  lab.shot({"paths",
            std::to_string(bots) + " BOTS ON " + spec.name + ", FROM ABOVE",
            "Every bot's place every eighth step of the match, seen from above on the map's "
            "floors (brighter is higher), and a ring where it died.",
            "trails over the map's floors and up its jump pads to the platforms, not a few "
            "rooms; no trail stuck along one wall",
            {{"score", fixed(score, 0)}, {"pickups", std::to_string(pickups)}}},
           plan.picture);

  if (pickups == 0)
    lab.fail("no bot took an item on " + spec.name,
             "Read item_of with the game's arsenal (shooterbots/knowledge.cpp, "
             "q3/bots/q3_arsenal.cpp). Skill: bots.");
  if (shots == 0)
    lab.fail("no bot fired a shot",
             "Read choose_weapon and the trigger in shooterbots/fighter.cpp, and q3_read in "
             "q3/bots/q3_arsenal.cpp. Skill: bots.");
}

const gl::LabSpec kSpec{
    "se-q3-bots",
    gl::LabKind::drive,
    "game:shooters_edge",
    "the shared bots in a Quake III Arena free for all, seated on its own rules",
    "bots",
    "Do the bots walk, ride the jump pads, pick up, switch to and fire Quake III Arena's weapons "
    "and score frags on its maps under its own rules?",
    {{"seconds", "120", "seconds of free for all"},
     {"bots", "4", "bots seated (1 to 7)"},
     {"pack", "", "a pack of the game's (pak0.pk3) to read --map from (none: the hall)"},
     {"map", "q3dm17", "the map played with --pack"},
     {"addbot", "", "bots by name from the pack's roster, as addbot takes them (sarge 5,doom 3)"}},
    "--seconds=20",
    run,
};
GE_LAB(kSpec);

}  // namespace
