// Tests: the compiled-module server (games/shooters_edge/games/q1/server/qvm_server.hpp) and its
// adapter (games/shooters_edge/sim/qvm_program.hpp) driving the hand-assembled test mod: the map's
// start in the module's order (init's game data block, the entity text read token by token, an
// entity spawned per block), the loop calling the module's think through its export, start frame
// each frame, a client connecting (the connect print, the module's set-up of the player: model,
// box, spot, health) and moving on the loop, a client command the module answers and one it does
// not, the runner's table, a module that refuses to start, and two runs agreeing bit for bit; the
// module's own bots (bot frames at the packet rate, add_bot over the host's seat hook, a stored
// command walking the bot, the shown keys, removal, a full server) and the server's state carried
// to the next map.
//
// ge:summary Tests: a hand-assembled compiled module running a match on the module server
// ge:keywords test qvm server compiled-module game-data-block entity-token think connect
// ge:keywords client-command runner qvm_test_mod determinism
// ge:skill quakec shooter testing
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "bsp/read.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "quakec/layout.hpp"
#include "quakec/qvm_asm.hpp"
#include "shooter/server.hpp"
#include "shooters_edge/games/q1/server/mod_match.hpp"
#include "shooters_edge/games/q1/server/qvm_server.hpp"
#include "shooters_edge/games/q1/server/qvm_test_mod.hpp"
#include "shooters_edge/server/baseline_mod.hpp"

namespace sv = shooters_edge::server;
namespace sim = shooters_edge::sim;
namespace pg = ge::quakec;
namespace sh = ge::shooter;

namespace {

sv::MapSpec arena() {
  sv::MapSpec map;
  map.name = "arena";
  map.models = sv::arena_models();
  map.entities = sv::kBaselineArenaEntities;
  return map;
}

int blocks_in(const std::string& text) {
  int n = 0;
  for (char c : text) n += c == '{' ? 1 : 0;
  return n;
}

std::unique_ptr<sv::QvmServer> started(std::string& error) {
  auto s = sv::make_qvm_server(sv::qvm_test_mod(), {}, error);
  if (!s) return nullptr;
  if (!sv::qvm_load_map(*s, arena(), error)) return nullptr;
  return s;
}

int32_t word(sv::QvmServer& s, int32_t addr) { return pg::qvm_word(s.q.vm, addr); }

bool printed(const sv::QvmServer& s, const std::string& text, uint32_t to) {
  for (const sv::NetEvent& e : s.out.events)
    if (e.kind == sv::EventKind::print && e.text == text && (e.to & to) == to) return true;
  return false;
}

}  // namespace

TEST(the_map_starts_in_the_modules_order) {
  std::string error;
  auto s = started(error);
  CHECK_MSG(s != nullptr, error);
  const sim::QvmProgram& q = s->q;
  CHECK(q.data.entity_size == sv::kQvmTestEntitySize);
  CHECK(q.data.max_entities == sv::kQvmTestMaxEntities);
  CHECK(q.data.api == 16);
  CHECK(!q.references);
  CHECK(q.faults == 0);
  const int blocks = blocks_in(sv::kBaselineArenaEntities);
  CHECK(word(*s, sv::kQvmTestBlocks) == blocks);
  // One entity per block after the world's, from the first after the client slots.
  int spawned = 0;
  for (int e = 33; e < s->sv.num_edicts; e++)
    spawned += s->sv.edicts[static_cast<size_t>(e)].free ? 0 : 1;
  CHECK(spawned == blocks - 1);
  CHECK(word(*s, sv::kQvmTestFrames) == 1);  // the start frame before the load
  CHECK(s->models[1] == "maps/arena.bsp");
  CHECK(s->models.back() == "progs/player.mdl");
  CHECK(q.export_counts[sim::kQvmInit] == 1);
  CHECK(q.export_counts[sim::kQvmLoadEntities] == 1);
  CHECK(s->syscall_counts[3] >
        static_cast<int64_t>(blocks) * 2);  // a brace each way per block, and the end
  CHECK(s->syscall_counts[4] == blocks - 1);
  CHECK(s->world.map_name == "arena");
}

// A version 38 map (classic remix: Quake II's map under a classic mod's module) has brushes and
// no hulls: the module's server plays on its models' bounds and traces them through the brushes.
TEST(a_module_plays_on_a_map_of_brushes) {
  namespace br = ge::bsp;
  br::BrushWorld world;
  world.models.resize(1);
  const float lo[3] = {-512, -512, -16}, hi[3] = {512, 512, 0};
  world.models[0].push_back(br::box_brush(lo, hi, 1, "world/floor"));
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(br::write_brush_world(world, &bytes, &error), error);
  auto map = std::make_shared<br::Map>();
  CHECK_MSG(br::read_bsp(bytes, map.get(), &error), error);
  sv::MapSpec spec;
  spec.name = "hall";
  spec.brushes = map;
  spec.entities = sv::kBaselineArenaEntities;
  auto s = sv::make_qvm_server(sv::qvm_test_mod(), {}, error);
  CHECK_MSG(s != nullptr, error);
  CHECK_MSG(sv::qvm_load_map(*s, spec, error), error);
  CHECK(s->tracer != nullptr && s->sv.model_solids.size() == 2);
  CHECK(s->sv.models[1].mins.x == -512 && s->sv.models[1].maxs.z == 0);
  CHECK(s->models[1] == "maps/hall.bsp" && s->q.faults == 0);
}

TEST(the_loop_runs_the_modules_thinks_and_frames) {
  std::string error;
  auto s = started(error);
  CHECK_MSG(s != nullptr, error);
  constexpr int kFrames = 80;
  for (int f = 0; f < kFrames; f++) sv::qvm_frame(*s, nullptr, 0);
  CHECK(s->q.faults == 0);
  CHECK(word(*s, sv::kQvmTestFrames) > 1);
  CHECK(s->q.export_counts[sim::kQvmStartFrame] == word(*s, sv::kQvmTestFrames));
  // Every thinker thought about once each 0.1 s of the frames' time.
  const double seconds = s->sv.time - s->sv.set.start_time;
  for (int e = 33; e < s->sv.num_edicts; e++) {
    if (s->sv.edicts[static_cast<size_t>(e)].free) continue;
    const float thinks = sim::field_f(s->q, e, pg::kFFrags);
    CHECK_MSG(thinks >= static_cast<float>(seconds / 0.1) - 2 && thinks <= seconds / 0.1 + 1,
              "entity " + std::to_string(e) + " thought " + std::to_string(thinks) + " times in " +
                  std::to_string(seconds) + " s");
  }
}

TEST(a_client_connects_and_the_module_sets_it_up) {
  std::string error;
  auto s = started(error);
  CHECK_MSG(s != nullptr, error);
  sv::qvm_connect(*s, 0, "alice", false, false);
  CHECK(s->q.faults == 0);
  CHECK(printed(*s, "connected\n", 1u));
  const sh::Edict& p = s->sv.edicts[1];
  CHECK(!p.free);
  CHECK(p.origin.x == -416 && p.origin.y == 0 && p.origin.z == 24);
  CHECK(p.movetype == sh::kMovetypeWalk);
  CHECK(p.solid == sh::kSolidSlidebox);
  CHECK(p.maxs.z == 32 && p.mins.x == -16);
  CHECK(p.gravity == 1);
  CHECK(sim::field_f(s->q, 1, pg::kFColormap) == 1);
  CHECK(static_cast<size_t>(sim::field_f(s->q, 1, pg::kFModelindex)) == s->models.size() - 1);
  CHECK(sim::entity_text(s->q, 1, pg::kFModel) == "progs/player.mdl");
  CHECK(s->world.clients[0].active && s->world.clients[0].name == "alice");
  CHECK(s->world.clients[0].numbers.health == 100);
  // The player falls onto the floor under the loop's move as frames run.
  for (int f = 0; f < 40; f++) sv::qvm_frame(*s, nullptr, 0);
  CHECK(s->q.faults == 0);
  sv::qvm_disconnect(*s, 0);
  CHECK(s->sv.edicts[1].free);
  CHECK(!s->world.clients[0].active);
}

TEST(client_commands_go_to_the_module_first) {
  std::string error;
  auto s = started(error);
  CHECK_MSG(s != nullptr, error);
  sv::qvm_connect(*s, 2, "bob", false, false);
  CHECK(sv::qvm_client_command(*s, 2, "hello") == sv::CommandResult::mod);
  CHECK(printed(*s, "hi\n", 1u << 2));
  CHECK(sv::qvm_client_command(*s, 2, "bogus") == sv::CommandResult::bad);
  CHECK(printed(*s, "Bad user command: bogus\n", 1u << 2));
  CHECK(sv::qvm_client_command(*s, 2, "say hello all") == sv::CommandResult::server);
  CHECK(printed(*s, "bob: hello all\n", 1u << 2));
  sv::qvm_set_user_info(*s, 2, "team", "red");
  CHECK(sv::info_value(s->clients[2].userinfo, "team") == "red");
  CHECK(s->q.export_counts[sim::kQvmUserInfoChanged] == 2);
}

TEST(bot_frames_run_at_the_servers_packet_rate) {
  std::string error;
  auto s = started(error);
  CHECK_MSG(s != nullptr, error);
  const double from = s->sv.time;
  for (int f = 0; f < 154; f++) sv::qvm_frame(*s, nullptr, 0);
  const double seconds = s->sv.time - from;
  // At most one a server frame, 77 a second (the default `maxfps`), whether or not a bot plays.
  const int32_t bot_frames = word(*s, sv::kQvmTestBotFrames);
  CHECK_MSG(bot_frames >= static_cast<int32_t>(seconds * 77) - 2 &&
                bot_frames <= static_cast<int32_t>(seconds * 77) + 2,
            std::to_string(bot_frames) + " bot frames in " + std::to_string(seconds) + " s");
  CHECK(s->bot_frames == bot_frames);
  CHECK(s->q.faults == 0);
}

TEST(a_modules_bot_joins_walks_and_leaves) {
  std::string error;
  auto s = started(error);
  CHECK_MSG(s != nullptr, error);
  // The host's seat hook: it is asked before a slot is taken and told what clients would see.
  struct Seats {
    int taken = -1, left = -1;
    std::string userinfo, key, value;
  } seats;
  s->bot_ctx = &seats;
  s->bot_seat = [](void* ctx, sv::RulesCommon::BotSeat what, int slot, const std::string& key,
                   const std::string& value) {
    auto& t = *static_cast<Seats*>(ctx);
    if (what == sv::RulesCommon::BotSeat::take) {
      if (slot == 0) return false;  // the host keeps slot 0 for a client signing on
      t.taken = slot;
      t.userinfo = value;
    } else if (what == sv::RulesCommon::BotSeat::leave) {
      t.left = slot;
    } else {
      t.key = key;
      t.value = value;
    }
    return true;
  };
  sv::qvm_connect(*s, 2, "bob", false, false);
  CHECK(sv::qvm_client_command(*s, 2, "bot") == sv::CommandResult::mod);
  // Slot 0 is the host's, slot 2 bob's: the bot has slot 1, entity 2.
  CHECK(word(*s, sv::kQvmTestBot) == 2);
  CHECK(seats.taken == 1);
  CHECK(seats.userinfo.find("\\name\\testbot") != std::string::npos);
  CHECK(seats.userinfo.find("\\*bot\\1") != std::string::npos);
  CHECK(s->clients[1].active && s->clients[1].bot && s->clients[1].own_bot);
  CHECK(s->world.clients[1].active && s->world.clients[1].name == "testbot");
  // Put in server ran for it: on the start spot, walking, with health.
  const sh::Edict& b = s->sv.edicts[2];
  CHECK(!b.free && b.movetype == sh::kMovetypeWalk && b.health == 100);
  // Its stored command (forward, facing yaw 90: +y) moves it in the bot frames.
  for (int f = 0; f < 77; f++) sv::qvm_frame(*s, nullptr, 0);
  CHECK(s->q.faults == 0);
  CHECK_MSG(s->sv.edicts[2].origin.y > 20, std::to_string(s->sv.edicts[2].origin.y));
  CHECK(s->sv.edicts[2].v_angle.y == 90);
  // A key every client sees goes to the host; another does not.
  sv::qvm_set_bot_info(*s, 1, "k_nick", "tb");
  CHECK(seats.key.empty());
  sv::qvm_set_bot_info(*s, 1, "*skill", "7");
  CHECK(seats.key == "*skill" && seats.value == "7");
  CHECK(sv::info_value(s->clients[1].userinfo, "k_nick") == "tb");
  // A real client is no bot: the bot calls refuse it.
  sv::qvm_remove_bot(*s, 2);
  CHECK(s->clients[2].active);
  sv::qvm_remove_bot(*s, 1);
  CHECK(seats.left == 1);
  CHECK(!s->clients[1].active && s->sv.edicts[2].free);
}

TEST(a_full_server_adds_no_bot) {
  std::string error;
  sv::QvmServerOptions o;
  o.loop.maxclients = 2;
  auto s = sv::make_qvm_server(sv::qvm_test_mod(), o, error);
  CHECK_MSG(s != nullptr, error);
  CHECK_MSG(sv::qvm_load_map(*s, arena(), error), error);
  sv::qvm_connect(*s, 0, "alice", false, false);
  sv::qvm_connect(*s, 1, "bob", false, false);
  CHECK(sv::qvm_client_command(*s, 0, "bot") == sv::CommandResult::mod);
  CHECK(word(*s, sv::kQvmTestBot) == 0);  // add_bot answered 0
  CHECK(s->q.faults == 0);
}

TEST(the_servers_state_carries_to_the_next_map) {
  std::string error;
  auto a = started(error);
  CHECK_MSG(a != nullptr, error);
  auto b = sv::make_qvm_server(sv::qvm_test_mod(), {}, error);
  CHECK_MSG(b != nullptr, error);
  CHECK(sv::qvm_console(*a, "set k_mode 2"));
  CHECK(sv::qvm_console(*a, "localinfo 12 ghost"));
  CHECK(sv::qvm_console(*a, "serverinfo status Standby"));
  CHECK(sv::carry_server_state(*a, "qvm", *b, "qvm"));
  CHECK(b->cvars.find("k_mode") != nullptr && b->cvars.find("k_mode")->value == "2");
  CHECK(sv::info_value(b->localinfo, "12") == "ghost");
  CHECK(sv::info_value(b->serverinfo, "status") == "Standby");
  // Another program form keeps its own.
  auto c = sv::make_qvm_server(sv::qvm_test_mod(), {}, error);
  CHECK(!sv::carry_server_state(*a, "qvm", *c, "qc"));
  CHECK(c->cvars.find("k_mode") == nullptr);
}

TEST(the_console_sets_and_the_module_reads) {
  std::string error;
  auto s = started(error);
  CHECK_MSG(s != nullptr, error);
  CHECK(sv::qvm_console(*s, "fraglimit 25"));
  CHECK(s->cvars.find("fraglimit")->number == 25);
  CHECK(sv::qvm_console(*s, "serverinfo hostname tester"));
  CHECK(sv::info_value(s->serverinfo, "hostname") == "tester");
  CHECK(!sv::qvm_console(*s, "nonsense words"));
  // What a module reads about the server: its name and version as text, the rate cap.
  CHECK(s->cvars.find("version")->value == sv::QvmServerOptions{}.version);
  CHECK(s->cvars.find("sv_maxrate")->number > 0);
  CHECK(sv::qvm_console(*s, "floodprot 4 8 10"));
  CHECK(sv::info_value(s->localinfo, "floodprot") == "4 8 10");
  CHECK(sv::qvm_console(*s, "map dm4"));
  CHECK(s->pending_map == "dm4");
}

TEST(the_runner_table_is_the_modules) {
  std::string error;
  auto s = sv::make_qvm_server(sv::qvm_test_mod(), {}, error);
  CHECK_MSG(s != nullptr, error);
  const sv::RulesRunner r = sv::qvm_runner_over(*s);
  CHECK(std::string(r.calls->form) == "qvm");
  CHECK(sv::qvm_of(r) == s.get());
  CHECK(sv::qc_of(r) == nullptr);
  CHECK_MSG(r.start(arena(), error), error);
  r.connect(0, "carol", false, false);
  r.frame(nullptr, 0);
  CHECK(r->world.clients[0].active);
}

// The module's movetogoal (call 92) runs the progs' chase on its record: a player stood on the
// arena's floor (marked on the ground, as a monster's walk would) steps toward the world's origin,
// turning by its yaw speed, the coins drawn from the server's own stream, and two servers walk it
// to the same bits.
static sh::Vec3f chased(int calls, uint32_t& draws_after) {
  std::string error;
  auto s = started(error);
  if (!s) return {};
  sv::qvm_connect(*s, 0, "alice", false, false);
  for (int f = 0; f < 40; f++) sv::qvm_frame(*s, nullptr, 0);
  const pg::LayoutFields& F = pg::kMultiplayerLayout.f;
  sim::set_field_f(s->q, 1, F.yaw_speed, 20);
  s->sv.edicts[1].flags |= sh::kFlagOnGround;  // a walker
  sim::set_field_i(s->q, 1, F.goalentity, sim::entity_value(s->q, 0));
  sim::set_global_i(s->q, pg::kMultiplayerLayout.g.self, sim::entity_value(s->q, 1));
  const float dist = 8;
  int32_t args[2] = {92, 0};
  std::memcpy(&args[1], &dist, sizeof dist);
  for (int i = 0; i < calls; i++) sv::qvm_syscall(s.get(), s->q.vm, args);
  draws_after = s->rng.a;
  return s->q.faults == 0 ? s->sv.edicts[1].origin : sh::Vec3f{};
}

TEST(a_modules_movetogoal_runs_the_chase) {
  uint32_t a = 0, b = 0;
  const sh::Vec3f start = chased(0, a);
  CHECK(start.x == -416);
  const sh::Vec3f once = chased(12, a);
  CHECK_MSG(once.x > start.x + 40, "x " + std::to_string(once.x));
  CHECK(a != ge::core::make_rng(1).a);
  const sh::Vec3f twice = chased(12, b);
  CHECK_BITS(once.x, twice.x);
  CHECK_BITS(once.y, twice.y);
  CHECK(a == b);
}

TEST(a_module_with_no_game_data_block_is_refused) {
  pg::QvmAsm m;
  m.bss = 65536;
  m.op(pg::kOpEnter, 16).op(pg::kOpConst, 0).op(pg::kOpLeave, 16);
  m.op(pg::kOpPush).op(pg::kOpLeave, 16);
  std::string error;
  auto s = sv::make_qvm_server(m.file(), {}, error);
  CHECK_MSG(s != nullptr, error);
  CHECK(!sv::qvm_load_map(*s, arena(), error));
  CHECK_MSG(error.find("no game data block") != std::string::npos, error);
  CHECK(error.find("refused to start") != std::string::npos);
}

TEST(a_file_that_is_not_a_module_is_refused) {
  std::string error;
  const std::vector<uint8_t> junk(64, 7);
  CHECK(sv::make_qvm_server(junk, {}, error) == nullptr);
  CHECK_MSG(error.find("compiled module is refused") != std::string::npos, error);
}

TEST(two_runs_agree_bit_for_bit) {
  uint64_t hashes[2] = {};
  for (uint64_t& h : hashes) {
    std::string error;
    auto s = started(error);
    CHECK_MSG(s != nullptr, error);
    sv::qvm_connect(*s, 0, "alice", false, false);
    for (int f = 0; f < 60; f++) sv::qvm_frame(*s, nullptr, 0);
    h = sh::server_hash(s->sv);
  }
  CHECK(hashes[0] == hashes[1]);
}
