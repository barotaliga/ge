// Quake III Arena's bots: its row of the bots' module table answers for its rules, its arsenal
// reads the game's weapons and items, its rules' entities reach the loop's pool the bots read, and
// bots seated on its rules walk, pick up and fight on the recorded matches' hall.
//
// ge:summary Tests Quake III Arena's bots: module row, arsenal, pool, roster, addbot, a match
// ge:keywords q3 q3-bots bot-module q3_arsenal bot-seats pool mirror_pool jump-pad pad_launch
// ge:skill bots shooter
#include <algorithm>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "gen3/text.hpp"
#include "shooterbots/item_tables.hpp"
#include "shooterbots/nav.hpp"
#include "shooters_edge/bots/bot_module.hpp"
#include "shooters_edge/bots/bot_seats.hpp"
#include "shooters_edge/bots/pilot_run.hpp"
#include "shooters_edge/client/lobby_room.hpp"
#include "shooters_edge/q3/bots/q3_arsenal.hpp"
#include "shooters_edge/q3/defs/q3_trajectory.hpp"
#include "shooters_edge/q3/server/q3_bot_roster.hpp"
#include "shooters_edge/q3/server/q3_scenarios.hpp"
#include "shooters_edge/q3/server/q3_server.hpp"

namespace {

namespace gc = ge::classic;
namespace sb = ge::shooterbots;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;
namespace bt = shooters_edge::bots;
namespace cl = shooters_edge::client;

struct Hall {
  std::shared_ptr<sv::Q3ScenarioHall> hall;
  sv::MapSpec spec;
  sv::RulesRunner rules;
};

// A roster of our own, as a pack's bots.txt is written.
constexpr const char* kRoster = R"(// two bots
{
name  Rook
funname  "Rook the Bold"
model  "keel/default"
aifile  bots/rook_c.c
color1  2
}
{
name  Gull
aifile  bots/gull_c.c
}
{
name  Husk
}
)";

std::unique_ptr<Hall> started(bool take_view = true) {
  auto h = std::make_unique<Hall>();
  std::string error;
  h->hall = sv::q3_scenario_hall(&error);
  CHECK_MSG(h->hall != nullptr, error);
  h->spec.name = "hall";
  h->spec.entities = std::string(sv::q3_scenario_entities());
  h->spec.brushes = std::shared_ptr<const ge::brush::Map>(h->hall, &h->hall->map);
  sv::Q3ServerOptions opt;
  opt.clients_take_view = take_view;
  opt.read = [](std::string_view path, std::string& bytes) {
    if (path != "scripts/bots.txt") return false;
    bytes = kRoster;
    return true;
  };
  h->rules = sv::q3_runner(sv::make_q3_server(opt));
  CHECK_MSG(h->rules.start(h->spec, error), error);
  return h;
}

TEST(the_bots_module_table_answers_for_quake_iii_arenas_rules) {
  const std::unique_ptr<Hall> h = started();
  const bt::BotModule* m = bt::bot_module_of(h->rules);
  CHECK(m != nullptr);
  CHECK(std::string(m->id) == std::string("q3"));
  const sh::MoveSettings move = m->nav_move(h->rules);
  CHECK(move.maxspeed == 320.f);
  CHECK(move.friction == 6.f);
}

TEST(quake_iii_arenas_arsenal_reads_its_weapons_and_items) {
  const bt::BotArsenal& a = bt::q3_arsenal();
  CHECK(a.weapons.size() == size_t{9});  // the gauntlet to the BFG10K
  const bt::BotWeapon* rail = bt::weapon_row(a, 1 << gc::kQ3Railgun);
  CHECK(rail != nullptr &&
        rail->number == static_cast<int>(gc::kQ3Railgun));  // the impulse that asks for it
  CHECK(a.launcher == 1 << gc::kQ3RocketLauncher);
  const sb::ItemRow* rl = sb::item_row(a.tables->items, "weapon_rocketlauncher", 0);
  CHECK(rl != nullptr && rl->weapon == 1 << gc::kQ3RocketLauncher);
  const sb::ItemRow* slugs = sb::item_row(a.tables->items, "ammo_slugs", 0);
  CHECK(slugs != nullptr &&
        a.item_ammo(slugs->kind) == gc::kQ3Railgun - 1);  // the railgun's own rounds
  const sb::ItemRow* mega = sb::item_row(a.tables->items, "item_health_mega", 0);
  CHECK(mega != nullptr && mega->kind == sb::ItemKind::mega);
  const sb::ItemRow* red = sb::item_row(a.tables->items, "item_armor_body", 0);
  CHECK(red != nullptr && red->kind == sb::ItemKind::armor3);
}

TEST(quake_iii_arenas_entities_reach_the_pool_the_bots_read) {
  const std::unique_ptr<Hall> h = started();
  h->rules.connect(1, "Visor", false, true);
  h->rules.frame(nullptr, 0);
  const sv::Q3Server& s = *sv::q3_of(h->rules);
  const gc::Q3PlayerState& ps = s.game.clients[1].ps;
  const sh::Edict& e = h->rules->sv.edicts[2];  // slot 1's
  CHECK(!e.free);
  CHECK(e.origin.x == ps.origin[0]);
  CHECK(e.origin.y == ps.origin[1]);
  CHECK(h->rules->sv.clients[1].active);
  CHECK(h->rules->sv.clients[1].bot);
  CHECK(h->rules->sv.world_trace != nullptr);
  // The map stops a line through the floor.
  const sh::HullTrace t =
      h->rules->sv.world_trace(h->rules->sv.world_ctx, gc::q3_vec(ps.origin), {}, {},
                               gc::q3_vec(ps.origin) - sh::Vec3f{0, 0, 4096});
  CHECK(t.fraction < 1);
  CHECK(t.ent == 0);
}

// The hall's jump pad names its landing (a `target_position` up in the air): the nav has a way
// from inside the pad to a floor out of it, toward where it throws.
TEST(the_nav_flies_a_jump_pad_to_where_it_throws) {
  const std::unique_ptr<Hall> h = started();
  bt::BotSeats seats;
  std::string error;
  CHECK_MSG(bt::bot_seats_add(seats, h->rules, h->spec, sb::AimSkill::expert, 0, error) > 0, error);
  CHECK(seats.nav != nullptr);
  const sb::NavGraph& g = seats.nav->graph;
  const ge::brush::Model& pad = h->hall->map.models[1];
  const auto in_pad = [&](sh::Vec3f o) {
    return o.x + 16 > pad.mins[0] && o.x - 16 < pad.maxs[0] && o.y + 16 > pad.mins[1] &&
           o.y - 16 < pad.maxs[1];
  };
  const sh::Vec3f mid{(pad.mins[0] + pad.maxs[0]) * 0.5f, (pad.mins[1] + pad.maxs[1]) * 0.5f, 0};
  const sh::Vec3f toward = sh::Vec3f{300, 0, 0} - mid;  // the target's place across
  int thrown = 0;
  for (const sb::NavNode& n : g.nodes) {
    if (!in_pad(n.origin)) continue;
    for (int32_t k = n.first_link; k < n.first_link + n.links; k++) {
      const sb::NavLink& l = g.links[static_cast<size_t>(k)];
      const sh::Vec3f to = g.nodes[static_cast<size_t>(l.to)].origin;
      if (!l.teleport || in_pad(to)) continue;
      thrown += (to.x - mid.x) * toward.x + (to.y - mid.y) * toward.y > 0;
    }
  }
  CHECK(thrown > 0);
}

TEST(bots_seated_on_quake_iii_arenas_rules_walk_pick_up_and_fight) {
  const std::unique_ptr<Hall> h = started();
  bt::BotSeats seats;
  std::string error;
  for (int i = 0; i < 3; i++)
    CHECK_MSG(bt::bot_seats_add(seats, h->rules, h->spec, sb::AimSkill::expert, 0, error) > 0,
              error);
  const sv::Q3Server& s = *sv::q3_of(h->rules);
  const sh::Vec3f start = gc::q3_vec(s.game.clients[1].ps.origin);
  float moved = 0;
  const int frames = 40 * 1000 / bt::kPilotMsec;  // 40 s
  for (int f = 0; f < frames; f++) {
    std::vector<sh::Packet> packets;
    bt::bot_seats_packets(seats, h->rules, bt::kPilotMsec, packets);
    h->rules.frame(packets.data(), static_cast<int>(packets.size()));
    const sh::Vec3f at = gc::q3_vec(s.game.clients[1].ps.origin);
    moved = std::max(moved, sh::length(at - start));
  }
  CHECK(moved > 200);
  int64_t pickups = 0, shots = 0;
  int score = 0;
  for (int slot = 1; slot <= 3; slot++) {
    pickups += seats.bots[static_cast<size_t>(slot)]->fighter.stats.pickups;
    shots += seats.bots[static_cast<size_t>(slot)]->fighter.stats.shots;
    score += s.game.clients[slot].ps.persistant[gc::kQ3PersScore];
  }
  CHECK(pickups > 0);
  CHECK(shots > 0);
  CHECK(score != 0);
}

// The window's own server: the rules as it makes them (its clients keep their view), a map of
// brushes the bots walk, `addbot` taken as a match, and two bots seated through its room fight.
TEST(the_windows_room_seats_bots_on_quake_iii_arenas_rules) {
  const std::unique_ptr<Hall> h = started(false);
  CHECK(bt::bot_seats_walk(h->rules, h->spec));
  CHECK(bt::bot_seats_match(h->rules));
  cl::Room room;
  room.lobby.phase = sv::LobbyPhase::match;
  std::string error;
  for (int i = 0; i < 2; i++)
    CHECK_MSG(cl::room_add_bot(room, h->rules, h->spec, sb::AimSkill::expert, error) > 0, error);
  const sv::Q3Server& s = *sv::q3_of(h->rules);
  const sh::Vec3f start = gc::q3_vec(s.game.clients[1].ps.origin);
  float moved = 0;
  for (int f = 0; f < 20 * 1000 / bt::kPilotMsec; f++) {
    std::vector<sh::Packet> packets;
    cl::room_packets(room, h->rules, bt::kPilotMsec, packets);
    h->rules.frame(packets.data(), static_cast<int>(packets.size()));
    moved = std::max(moved, sh::length(gc::q3_vec(s.game.clients[1].ps.origin) - start));
  }
  CHECK(moved > 200);
  CHECK(room.seats.bots[1]->fighter.stats.shots + room.seats.bots[2]->fighter.stats.shots > 0);
}

// `addbot` on the game's own rules: a roster name and a skill of 1 to 5, the player info the bot
// joins with (its fun name, the skill, the handicap below 4: 90 at 3, its model on both sides), a
// team and a name to play under; unknown names, a bot with no character file, `bot_enable 0` and no
// name at all are refused; `botlist` prints the roster.
TEST(addbot_seats_a_quake_iii_arena_bot_by_name_and_skill) {
  const std::unique_ptr<Hall> h = started(false);
  sv::Q3Server& s = *sv::q3_of(h->rules);
  CHECK(sv::q3_roster_of(s).size() == size_t{3});
  bt::BotCall call;
  std::string error;
  CHECK_MSG(bt::bot_seats_call(h->rules, "rook 3", call, error), error);
  CHECK(call.name == "Rook the Bold");
  CHECK(call.skill == sb::AimSkill::average);
  cl::Room room;
  room.lobby.phase = sv::LobbyPhase::match;
  const int slot = cl::room_add_bot(room, h->rules, h->spec, call, error);
  CHECK_MSG(slot > 0, error);
  const std::string& info = s.game.user_info[slot];
  CHECK_MSG(info.find("\\name\\Rook the Bold") != std::string::npos, info);
  CHECK_MSG(info.find("\\skill\\3.00") != std::string::npos, info);
  CHECK_MSG(info.find("\\handicap\\90") != std::string::npos, info);
  CHECK_MSG(info.find("\\model\\keel/default") != std::string::npos, info);
  CHECK_MSG(info.find("\\color1\\2") != std::string::npos, info);
  CHECK(s.game.clients[slot].pers.max_health == 90);
  CHECK(room.seats.bots[static_cast<size_t>(slot)]->name == "Rook the Bold");
  // No skill: 4, an expert with no handicap; a team and a name to play under.
  CHECK_MSG(bt::bot_seats_call(h->rules, "GULL \"\" blue 0 Pip", call, error), error);
  CHECK(call.skill == sb::AimSkill::expert);
  CHECK(call.name == "Pip");
  bool team = false, handicap = false;
  for (const auto& [key, value] : call.info) {
    team = team || (key == "team" && value == "blue");
    handicap = handicap || key == "handicap";
  }
  CHECK(team && !handicap);
  // Any number is the skill, the handicap following it.
  CHECK_MSG(bt::bot_seats_call(h->rules, "rook 1.5", call, error), error);
  CHECK(call.skill == sb::AimSkill::novice);
  CHECK_MSG(bt::bot_seats_call(h->rules, "rook 7", call, error), error);
  CHECK(call.skill == sb::AimSkill::expert);
  CHECK(!bt::bot_seats_call(h->rules, "nobody", call, error));
  CHECK_MSG(error == "^1Error: Bot 'nobody' not defined", error);
  CHECK(!bt::bot_seats_call(h->rules, "husk", call, error));
  CHECK_MSG(error == "^1Error: bot has no aifile specified", error);
  CHECK(!bt::bot_seats_call(h->rules, "", call, error));
  CHECK(error.starts_with("Usage: Addbot <botname>"));
  h->rules.console("bot_enable 0");  // a setting of the server's start: the next map takes it
  CHECK(bt::bot_seats_call(h->rules, "rook", call, error));
  CHECK_MSG(h->rules.start(h->spec, error), error);
  CHECK(!bt::bot_seats_call(h->rules, "rook", call, error));
  CHECK(error.empty());  // passed over in silence
  const std::vector<std::string> list = sv::q3_bot_list(sv::q3_roster_of(s));
  CHECK(list.size() == size_t{4});
  CHECK(list[0].starts_with("^1name             model"));
  CHECK_MSG(
      list[1].starts_with("Rook             keel/default     bots/rook_c.c        Rook the Bold"),
      list[1]);
}

// `bot_minplayers` on the window's room: every ten seconds the rules ask for one bot more, picked
// from the roster bots not yet playing (one with no character file never), until the count is
// reached; set lower, they let the lowest seat's bot go a count at a time.
TEST(bot_minplayers_fills_the_room_and_lets_bots_go) {
  const std::unique_ptr<Hall> h = started(false);
  CHECK(!bt::bot_seats_wanted(h->rules));
  h->rules.console("bot_minplayers 2");
  CHECK(bt::bot_seats_wanted(h->rules));
  cl::Room room;
  room.lobby.phase = sv::LobbyPhase::match;
  room.map = &h->spec;
  auto run = [&](int seconds) {
    for (int f = 0; f < seconds * 1000 / bt::kPilotMsec; f++) {
      std::vector<sh::Packet> packets;
      cl::room_packets(room, h->rules, bt::kPilotMsec, packets);
      h->rules.frame(packets.data(), static_cast<int>(packets.size()));
    }
  };
  run(5);
  CHECK(bt::bot_seats_count(room.seats) == 0);  // the first count comes at ten seconds
  run(30);
  CHECK(bt::bot_seats_count(room.seats) == 2);
  for (const std::string& line : room.lobby.said)
    CHECK_MSG(line.find("could not join") == std::string::npos, line);
  std::vector<std::string> names;
  for (const auto& b : room.seats.bots)
    if (b) names.push_back(b->name);
  CHECK(names.size() == size_t{2} && names[0] != names[1]);  // Rook the Bold and Gull, never Husk
  h->rules.console("bot_minplayers 1");
  run(12);
  CHECK(bt::bot_seats_count(room.seats) == 1);
  h->rules.console("bot_minplayers 0");
  run(12);
  CHECK(bt::bot_seats_count(room.seats) == 1);  // 0 fills nothing and lets none go
}

// `addbot`'s delay: the bot connects at once (its name and figure known to every game from then
// on) and enters the world once that many milliseconds of the level have passed, in any game type.
TEST(addbot_with_a_delay_connects_at_once_and_enters_when_it_is_due) {
  const std::unique_ptr<Hall> h = started(false);
  cl::Room room;
  room.lobby.phase = sv::LobbyPhase::match;
  room.map = &h->spec;
  bt::BotCall call;
  std::string error;
  CHECK_MSG(bt::bot_seats_call(h->rules, "rook 3 free 1500", call, error), error);
  CHECK(!call.later && call.begin_ms == 1500);
  const int slot = cl::room_add_bot(room, h->rules, h->spec, call, error);
  CHECK_MSG(slot >= 0, error);
  sv::Q3Server& s = *sv::q3_of(h->rules);
  const auto state = [&] { return s.game.clients[slot].pers.connected; };
  auto run = [&](int ms) {
    for (int f = 0; f < ms / bt::kPilotMsec; f++) {
      std::vector<sh::Packet> packets;
      cl::room_packets(room, h->rules, bt::kPilotMsec, packets);
      h->rules.frame(packets.data(), static_cast<int>(packets.size()));
    }
  };
  CHECK(bt::bot_seats_count(room.seats) == 1);
  CHECK(state() == sv::Q3Connected::connecting);
  CHECK_MSG(ge::gen3::info_get(s.game.user_info[slot], "name") == "Rook the Bold",
            s.game.user_info[slot]);
  run(1000);
  CHECK(state() == sv::Q3Connected::connecting);
  run(1000);
  CHECK(state() == sv::Q3Connected::yes);
  CHECK_MSG(bt::bot_seats_call(h->rules, "gull 4 free 0", call, error), error);
  CHECK(call.begin_ms == 0);  // no delay: in the world at once
  // Sixteen wait at most: the seventeenth enters at once, and the console says so.
  s.console.clear();
  for (int n = 0; n < sv::kQ3BeginQueue; n++) s.begin_at[16 + n] = s.game.level.time + 60000;
  CHECK(sv::q3_bots_waiting(s) == sv::kQ3BeginQueue);
  const int last = slot + 1;
  sv::q3_seat_bot(s, last, "Gull", {}, 5000);
  CHECK(s.begin_at[last] == 0);
  CHECK(std::find(s.console.begin(), s.console.end(), "^3Unable to delay spawn") !=
        s.console.end());
}

// A level's start reads the bots' and arenas' lists and says how many it found; a full server
// turns a bot away in the game's own words.
TEST(the_lists_read_are_counted_and_a_full_server_turns_a_bot_away) {
  const std::unique_ptr<Hall> h = started(false);
  sv::Q3Server& s = *sv::q3_of(h->rules);
  const std::vector<std::string> said = s.console;  // the server's console, as the rules print
  const auto has = [&said](const std::string& line) {
    return std::find(said.begin(), said.end(), line) != said.end();
  };
  CHECK(has("3 bots parsed") && has("0 arenas parsed"));
  CHECK(has("^1file not found: scripts/arenas.txt") && !has("^1file not found: scripts/bots.txt"));
  h->rules.console("sv_maxclients 1");
  std::string error;
  CHECK_MSG(h->rules.start(h->spec, error), error);
  cl::Room room;
  room.lobby.phase = sv::LobbyPhase::match;
  room.map = &h->spec;
  bt::BotCall call;
  CHECK_MSG(bt::bot_seats_call(h->rules, "rook", call, error), error);
  CHECK(cl::room_add_bot(room, h->rules, h->spec, call, error) < 0);
  CHECK_MSG(error.starts_with("^1Unable to add bot.  All player slots are in use.\n^1Start"),
            error);
}

}  // namespace
