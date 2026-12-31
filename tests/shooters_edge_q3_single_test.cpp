// Quake III Arena's single player (games/q3/server/q3_arenas.hpp, q3_podium.cpp): the arenas read
// from the packs, a map's limits and its bots joining at their times, the person's report and the
// winners' stand at the match's end, the winner's gesture and `abort_podium`.
//
// ge:summary Tests Quake III Arena's single player: arenas, limits, arena bots, postgame, podium
// ge:keywords q3 single-player arenas q3_ladder_start podium postgame abort_podium g_spskill test
// ge:skill bots shooter
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "bot/runs/pilot_run.hpp"
#include "check.hpp"
#include "console/cvar.hpp"
#include "gen3/text.hpp"
#include "shooters_edge/bots/bot_seats.hpp"
#include "shooters_edge/client/listen/lobby_room.hpp"
#include "shooters_edge/games/q3/defs/q3_trajectory.hpp"
#include "shooters_edge/games/q3/server/q3_arenas.hpp"
#include "shooters_edge/games/q3/server/q3_rules.hpp"
#include "shooters_edge/games/q3/server/q3_scenarios.hpp"
#include "shooters_edge/games/q3/server/q3_server.hpp"

namespace {

namespace gc = ge::classic;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;
namespace bt = shooters_edge::bots;
namespace cl = shooters_edge::client;

constexpr const char* kArenas = R"(// the ladder
{ map "hall" bots "rook gull" fraglimit 3 longname "The Hall" }
{ map "deck" timelimit 5 }
{ map "hall" bots "husk" }
)";
constexpr const char* kMore = R"({ map "Pit" special "training" bots "rook gull" })";
constexpr const char* kRoster = R"(
{ name Rook  aifile bots/rook_c.c }
{ name Gull  aifile bots/gull_c.c }
)";

bool read_file(std::string_view path, std::string& bytes) {
  if (path == "scripts/arenas.txt")
    bytes = kArenas;
  else if (path == "scripts/pit.arena")
    bytes = kMore;
  else if (path == "scripts/bots.txt")
    bytes = kRoster;
  else
    return false;
  return true;
}

std::vector<std::string> list_files(std::string_view dir, std::string_view ext) {
  if (dir == "scripts/" && ext == ".arena") return {"scripts/pit.arena"};
  return {};
}

// A mind that stands still: the hall has no bot files for the game's own minds.
struct Still : bt::BotBrain {
  sh::MoveCmd think(const sv::RulesRunner&, int, int msec, const sh::Vec3f*) override {
    sh::MoveCmd c;
    c.msec = static_cast<uint8_t>(msec);
    return c;
  }
};

}  // namespace

TEST(arenas_are_read_with_their_limits_and_their_bots_times) {
  const std::vector<sv::Q3Arena> arenas = sv::q3_arenas(read_file, list_files, "");
  CHECK(arenas.size() == size_t{4});
  const sv::Q3Arena* hall = sv::q3_arena_of(arenas, "HALL");
  CHECK(hall != nullptr && hall->longname == "The Hall");  // the first on the map
  CHECK(sv::q3_arena_limits(*hall) == std::vector<std::string>({"fraglimit 3", "timelimit 0"}));
  const sv::Q3Arena* deck = sv::q3_arena_of(arenas, "deck");
  CHECK(sv::q3_arena_limits(*deck) == std::vector<std::string>({"fraglimit 0", "timelimit 5"}));
  // An arena with no limit plays to ten frags.
  CHECK(sv::q3_arena_limits(arenas[2]) ==
        std::vector<std::string>({"fraglimit 10", "timelimit 0"}));
  CHECK(sv::q3_arena_of(arenas, "nowhere") == nullptr);

  const std::vector<sv::Q3ArenaBot> bots = sv::q3_arena_bots(*hall, 3);
  CHECK(bots.size() == size_t{2});
  CHECK(bots[0].words == "rook 3.000000 free 2000" && bots[0].join_ms == 2000);
  CHECK(bots[1].words == "gull 3.000000 free 3500" && bots[1].join_ms == 3500);
  // The training level holds its bots back ten seconds more.
  const std::vector<sv::Q3ArenaBot> trained = sv::q3_arena_bots(*sv::q3_arena_of(arenas, "pit"), 1);
  CHECK(trained.size() == size_t{2} && trained[0].join_ms == 12000 && trained[1].join_ms == 13500);
  CHECK(sv::q3_ladder_skill(0) == 1.0f && sv::q3_ladder_skill(7) == 5.0f &&
        sv::q3_ladder_skill(3) == 3.0f);
}

TEST(a_single_player_match_seats_its_arena_and_ends_on_the_winners_stand) {
  std::string error;
  std::shared_ptr<sv::Q3ScenarioHall> hall = sv::q3_scenario_hall(&error);
  CHECK_MSG(hall != nullptr, error);
  if (hall == nullptr) return;
  sv::MapSpec spec;
  spec.name = "hall";
  spec.entities = std::string(sv::q3_scenario_entities());
  spec.brushes = std::shared_ptr<const ge::bsp::Map>(hall, &hall->map);
  sv::Q3ServerOptions opt;
  opt.read = read_file;
  opt.list = list_files;
  std::unique_ptr<sv::Q3Server> made = sv::make_q3_server(opt);
  made->cvars.set("g_gametype", std::to_string(gc::kQ3GameSinglePlayer),
                  ge::console::Source::local);
  made->cvars.set("g_spSkill", "9", ge::console::Source::local);  // held to the ladder's 5
  sv::RulesRunner rules = sv::q3_runner(std::move(made));
  CHECK_MSG(rules.start(spec, error), error);
  sv::Q3Server& s = *sv::q3_of(rules);
  CHECK(s.game.set.game_type == gc::kQ3GameSinglePlayer);
  rules.connect(0, "Walker", false, false);
  cl::Room room;
  room.seats.stand_in = [](const sv::RulesRunner&, int) { return std::make_unique<Still>(); };
  room.lobby.phase = sv::LobbyPhase::match;
  cl::room_enter(room, rules, spec);

  // The arena's limits are the match's; its bots join two seconds in, then 1.5 seconds apart.
  const int32_t start = s.game.level.time;
  const auto run = [&](int ms) {
    for (int t = 0; t < ms; t += bt::kPilotMsec) {
      std::vector<sh::Packet> packets;
      cl::room_packets(room, rules, bt::kPilotMsec, packets);
      rules.frame(packets.data(), static_cast<int>(packets.size()));
    }
  };
  const auto in_match = [&](int slot) {
    return s.game.clients[slot].pers.connected == sv::Q3Connected::yes;
  };
  run(100);
  CHECK(s.game.set.frag_limit == 3);
  CHECK(s.game.set.time_limit == 0);
  CHECK(!in_match(1));
  // Yet both are seated from the start, connecting: every game reads their names and figures
  // with the level, so none is drawn in a stand-in's figure when it enters.
  for (int slot : {1, 2}) {
    CHECK(s.game.clients[slot].pers.connected == sv::Q3Connected::connecting);
    CHECK_MSG(!ge::gen3::info_get(s.game.config[size_t(sv::kQ3CsPlayers) + size_t(slot)], "model")
                   .empty(),
              s.game.config[size_t(sv::kQ3CsPlayers) + size_t(slot)]);
  }
  run(2000 - (s.game.level.time - start) + 200);
  CHECK(in_match(1));
  CHECK(!in_match(2));
  CHECK_MSG(ge::gen3::info_get(s.game.user_info[1], "name") == "Rook", s.game.user_info[1]);
  CHECK_MSG(ge::gen3::info_get(s.game.user_info[1], "skill") == "5.00", s.game.user_info[1]);
  // The announcer names it as it enters: its skin's sound, the model's for the default skin.
  const auto announced = [&](std::string_view sound) {
    for (const std::string& line : s.game.config)
      if (line == sound) return true;
    return false;
  };
  CHECK(announced("sound/player/announce/visor.wav"));
  run(1600);
  CHECK(in_match(2));
  CHECK(s.arena_bots.empty());

  // The match ends: the person's report and the stand, the first three on it.
  s.game.clients[2].ps.persistant[gc::kQ3PersScore] = 3;
  s.game.clients[1].ps.persistant[gc::kQ3PersScore] = 1;
  sv::q3_begin_intermission(s.game);
  run(100);
  CHECK_MSG(s.postgame.rfind("postgame 3 0 ", 0) == 0, s.postgame);
  CHECK_MSG(s.postgame.find(" 2 0 3") != std::string::npos, s.postgame);  // the winner first
  const sv::Q3Level& level = s.game.level;
  int stand = -1;
  for (int n = 0; n < level.entity_count; ++n)
    if (s.game.ents[n].in_use && s.game.ents[n].class_name == "podium") stand = n;
  CHECK(stand >= 0);
  if (stand < 0) return;
  const sh::Vec3f view = level.intermission_origin;
  const sh::Vec3f at = s.game.ents[stand].r.origin;
  // 80 along the view, then 70 down.
  sh::Vec3f want = view + sh::angle_vectors(level.intermission_angle).forward * 80.0f;
  want.z -= 70;
  CHECK_MSG(sh::length(at - want) < 0.01f, std::to_string(at.z) + " " + std::to_string(want.z));
  for (const int32_t figure : level.podium) CHECK(figure >= 0);
  const sv::Q3Ent& first = s.game.ents[level.podium[0]];
  CHECK(first.s.client == 2);
  CHECK(first.s.type == gc::kQ3KindPlayer);
  CHECK(first.s.legs_anim == gc::kQ3LegsIdle);
  CHECK(first.s.pos.base[2] > at.z + 70);  // on top

  // Two seconds in the winner gestures; `abort_podium` stands him again.
  run(2100);
  CHECK((first.s.torso_anim & ~gc::kQ3AnimToggle) == gc::kQ3TorsoGesture);
  const std::string_view abort[] = {"abort_podium"};
  CHECK(sv::q3_console_typed(s.game, abort));
  run(100);
  CHECK((first.s.torso_anim & ~gc::kQ3AnimToggle) != gc::kQ3TorsoGesture);
}
