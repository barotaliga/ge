// Tests: a mod's own compiled rules run on Quake III Arena's server
// (games/q3/server/q3_mod_host.hpp), with a small module written here instruction by instruction:
// at the map's start it tells the server where its entities and clients live, prints, sets a
// numbered text and links an entity it names; it lets the first player in and refuses the second
// with its own words; each frame it writes the level time into its entity; the console's lines are
// its own; a player's typed line asks the server for a call it does not have, which stops the match
// with the call named. A file that is not a module is refused with the reason, and the game module
// table hands a mod folder's rules over (or, when they do not load, says so and keeps ours), and
// only a mod folder's own file is taken for them, never the base game's.
//
// ge:summary Tests: a hand-assembled game module playing as the rules on Quake III Arena's server
// ge:keywords test q3 q3-mod-host qagame module-host locate-game-data mirror refusal bad-call
// ge:skill quakec shooter testing
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "quakec/qvm_asm.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/games/q3/net/q3_packs.hpp"
#include "shooters_edge/games/q3/server/q3_mod_host.hpp"
#include "shooters_edge/games/q3/server/q3_scenarios.hpp"
#include "shooters_edge/games/q3/server/q3_server.hpp"
#include "shooters_edge/server/game_module.hpp"
#include "vfs/search.hpp"
#include "vfs/zip.hpp"

namespace {

namespace gp = ge::quakec;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;

// The module's memory: its texts below kEnts, its entities, then its clients.
constexpr int32_t kEnts = 1024, kEntSize = 528, kEntCount = 16, kMarker = 9;
constexpr int32_t kClients = kEnts + 64 * kEntSize, kClientSize = 600;
constexpr int32_t kDataEnd = kClients + 64 * kClientSize;
constexpr int32_t kInUse = 520, kClass = 524, kConnectedAt = 468, kTrTime = 16, kFlags = 8,
                  kSvFlags = 424, kBroadcast = 0x20;

struct Texts {
  int32_t hello, hall, marker, full, scripts, bot, hello_bots, thought;
};
constexpr int32_t kListAt = kDataEnd + 8192, kListSize = 14;  // where a folder is listed
// Its bot's slot, the line its player was sent and its command (all zero).
constexpr int32_t kBotAt = kListAt + 64, kHeardAt = kListAt + 128, kCommandAt = kListAt + 256;

// A call to the server's call `n` with the arguments already placed.
void call(gp::QvmAsm& m, int32_t n) { m.op(gp::kOpConst, -(n + 1)).op(gp::kOpCall).op(gp::kOpPop); }

// The test module. Its entry is (command, a0, a1, a2); frame 32, so they sit at 40, 44, 48, 52.
std::vector<uint8_t> test_module() {
  gp::QvmAsm m;
  m.data.assign(kDataEnd / 4, 0);
  const auto text = [&](std::string_view s) {
    const int32_t at = kDataEnd + static_cast<int32_t>(m.lit.size());
    m.lit.append(s);
    m.lit.push_back('\0');
    return at;
  };
  const Texts t{text("the test mod's rules are here\n"),
                text("Mod Hall"),
                text("mod_marker"),
                text("No room for you here."),
                text("scripts"),
                text(".bot"),
                text("hello bots\n"),
                text("the bot thought\n")};
  m.bss = 65536;
  const int32_t marker = kEnts + kMarker * kEntSize;
  const auto when = [&](int32_t command) {  // the branch past this command's part, to patch
    m.op(gp::kOpLocal, 40).op(gp::kOpLoad4).op(gp::kOpConst, command);
    const int32_t skip = m.here();
    m.op(gp::kOpNe, 0);
    return skip;
  };
  const auto give = [&](int32_t value) { m.op(gp::kOpConst, value).op(gp::kOpLeave, 32); };
  m.op(gp::kOpEnter, 32);
  // The map's start: where everything lives, a line, the map's title, the entity linked.
  int32_t skip = when(0);
  m.op(gp::kOpConst, kEnts).op(gp::kOpArg, 8).op(gp::kOpConst, kEntCount).op(gp::kOpArg, 12);
  m.op(gp::kOpConst, kEntSize).op(gp::kOpArg, 16).op(gp::kOpConst, kClients).op(gp::kOpArg, 20);
  m.op(gp::kOpConst, kClientSize).op(gp::kOpArg, 24);
  call(m, 15);
  m.op(gp::kOpConst, t.hello).op(gp::kOpArg, 8);
  call(m, 0);
  m.op(gp::kOpConst, 3).op(gp::kOpArg, 8).op(gp::kOpConst, t.hall).op(gp::kOpArg, 12);
  call(m, 18);
  m.op(gp::kOpConst, marker).op(gp::kOpConst, kMarker).op(gp::kOpStore4);
  m.op(gp::kOpConst, marker + kInUse).op(gp::kOpConst, 1).op(gp::kOpStore4);
  m.op(gp::kOpConst, marker + kClass).op(gp::kOpConst, t.marker).op(gp::kOpStore4);
  m.op(gp::kOpConst, marker + kSvFlags).op(gp::kOpConst, kBroadcast).op(gp::kOpStore4);
  m.op(gp::kOpConst, marker).op(gp::kOpArg, 8);
  call(m, 30);
  give(0);
  m.patch(skip, m.here());
  // A player asks in: the second is refused; the first is taken (his slot marked connected).
  skip = when(2);
  m.op(gp::kOpLocal, 44).op(gp::kOpLoad4).op(gp::kOpConst, 1);
  const int32_t not_second = m.here();
  m.op(gp::kOpNe, 0);
  give(t.full);
  m.patch(not_second, m.here());
  m.op(gp::kOpLocal, 44).op(gp::kOpLoad4).op(gp::kOpConst, kClientSize).op(gp::kOpMuli);
  m.op(gp::kOpConst, kClients + kConnectedAt).op(gp::kOpAdd).op(gp::kOpConst, 2).op(gp::kOpStore4);
  give(0);
  m.patch(skip, m.here());
  // A player's command: a line printed.
  skip = when(7);
  m.op(gp::kOpConst, t.thought).op(gp::kOpArg, 8);
  call(m, 0);
  give(0);
  m.patch(skip, m.here());
  // The bots' frame: the line its bot's player was sent printed, its command run, and the first
  // entity it is shown written into the marker's flags.
  skip = when(10);
  m.op(gp::kOpConst, kBotAt).op(gp::kOpLoad4).op(gp::kOpArg, 8);
  m.op(gp::kOpConst, kHeardAt).op(gp::kOpArg, 12).op(gp::kOpConst, 64).op(gp::kOpArg, 16);
  call(m, 210);
  m.op(gp::kOpConst, kHeardAt).op(gp::kOpArg, 8);
  call(m, 0);
  m.op(gp::kOpConst, kBotAt).op(gp::kOpLoad4).op(gp::kOpArg, 8);
  m.op(gp::kOpConst, kCommandAt).op(gp::kOpArg, 12);
  call(m, 211);
  m.op(gp::kOpConst, marker + kFlags);
  m.op(gp::kOpConst, kBotAt).op(gp::kOpLoad4).op(gp::kOpArg, 8);
  m.op(gp::kOpConst, 0).op(gp::kOpArg, 12);
  m.op(gp::kOpConst, -(209 + 1)).op(gp::kOpCall).op(gp::kOpStore4);
  give(0);
  m.patch(skip, m.here());
  // A frame: the level time written into the entity.
  skip = when(8);
  m.op(gp::kOpConst, marker + kTrTime).op(gp::kOpLocal, 44).op(gp::kOpLoad4).op(gp::kOpStore4);
  give(0);
  m.patch(skip, m.here());
  // The console: every line is the module's. Each lists the scripts folder's bot files into a
  // short buffer and prints the first two names packed there, and where a third would be.
  skip = when(9);
  m.op(gp::kOpConst, t.scripts).op(gp::kOpArg, 8).op(gp::kOpConst, t.bot).op(gp::kOpArg, 12);
  m.op(gp::kOpConst, kListAt).op(gp::kOpArg, 16).op(gp::kOpConst, kListSize).op(gp::kOpArg, 20);
  call(m, 38);
  for (const int32_t at : {kListAt, kListAt + 6, kListAt + 13}) {
    m.op(gp::kOpConst, at).op(gp::kOpArg, 8);
    call(m, 0);
  }
  // Then a bot asked for, its slot kept, and a line sent to everyone.
  m.op(gp::kOpConst, kBotAt).op(gp::kOpConst, -(34 + 1)).op(gp::kOpCall).op(gp::kOpStore4);
  m.op(gp::kOpConst, -1).op(gp::kOpArg, 8).op(gp::kOpConst, t.hello_bots).op(gp::kOpArg, 12);
  call(m, 17);
  give(1);
  m.patch(skip, m.here());
  // A player's typed line: a call the server does not have.
  skip = when(6);
  call(m, 77);
  give(0);
  m.patch(skip, m.here());
  give(0);
  m.op(gp::kOpPush).op(gp::kOpLeave, 32);
  return m.file();
}

sv::MapSpec hall_spec() {
  static const std::shared_ptr<sv::Q3ScenarioHall> hall = [] {
    std::string error;
    std::shared_ptr<sv::Q3ScenarioHall> made = sv::q3_scenario_hall(&error);
    CHECK_MSG(made != nullptr, error);
    return made;
  }();
  sv::MapSpec spec;
  spec.name = "hall";
  spec.entities = std::string(sv::q3_scenario_entities());
  spec.brushes = std::shared_ptr<const ge::bsp::Map>(hall, &hall->map);
  return spec;
}

// What the server lends the module: its settings, no files.
sv::Q3ModHost lend(sv::Q3Server& s) {
  sv::Q3ModHost host;
  host.cvars = &s.cvars;
  return host;
}

// The rules' runner with the test module taken as its rules.
sv::RulesRunner modded() {
  sv::RulesRunner r = sv::q3_runner(sv::make_q3_server({}));
  sv::Q3Server& s = *sv::q3_of(r);
  const std::vector<uint8_t> file = test_module();
  std::string error;
  CHECK_MSG(sv::q3_mod_take(s.game, file, lend(s), error), error);
  return r;
}

bool said(const sv::RulesRunner& r, std::string_view line) {
  for (const std::string& l : sv::q3_of(r)->console)
    if (l.find(line) != std::string::npos) return true;
  return false;
}

}  // namespace

TEST(a_file_that_is_not_a_module_is_refused_with_the_reason) {
  sv::RulesRunner r = sv::q3_runner(sv::make_q3_server({}));
  sv::Q3Server& s = *sv::q3_of(r);
  const std::vector<uint8_t> junk(64, 7);
  std::string error;
  CHECK(!sv::q3_mod_take(s.game, junk, lend(s), error));
  CHECK(!error.empty());
  CHECK(s.game.module == nullptr);
  CHECK(!sv::q3_mod_take(s.game, test_module(), {}, error));  // no settings lent
}

TEST(the_module_starts_the_map_and_its_world_is_the_rules_record) {
  sv::RulesRunner r = modded();
  std::string error;
  CHECK_MSG(r.start(hall_spec(), error), error);
  const sv::Q3Server& s = *sv::q3_of(r);
  const sv::Q3Game& g = s.game;
  CHECK(g.fault.empty());
  CHECK(said(r, "the test mod's rules are here"));
  CHECK(g.config[3] == "Mod Hall");
  CHECK(g.level.entity_count == kEntCount);
  const sv::Q3Ent& e = g.ents[kMarker];
  CHECK(e.in_use);
  CHECK(e.class_name == "mod_marker");
  CHECK(e.s.number == kMarker);
  CHECK(e.r.linked);
  CHECK(e.s.pos.time == s.time_ms);  // the settling frames' last time
  CHECK(!g.ents[kMarker + 1].in_use);
  CHECK(s.cvars.find("bot_enable") != nullptr && s.cvars.find("bot_enable")->value == "1");
}

// A bot the module adds: seated in the server's first free slot, sent the module's lines, its
// command run as its player's, shown what a client would be, let in again by a new map as a bot,
// and let go by a kick.
TEST(a_bot_the_module_adds_sits_hears_thinks_sees_and_leaves) {
  sv::RulesRunner r = sv::q3_runner(sv::make_q3_server({}));
  sv::Q3Server& s = *sv::q3_of(r);
  sv::Q3ModHost host = lend(s);
  host.seat_bot = [&s] { return sv::q3_take_bot_slot(s); };
  host.free_bot = [&s](int32_t slot) { sv::q3_give_back_bot_slot(s, slot); };
  std::string error;
  CHECK_MSG(sv::q3_mod_take(s.game, test_module(), std::move(host), error), error);
  CHECK_MSG(r.start(hall_spec(), error), error);
  CHECK(!said(r, "hello bots"));
  const std::vector<std::string_view> words = {"addbot"};
  CHECK(sv::q3_console_typed(s.game, words));
  CHECK(s.clients[0].active && s.clients[0].bot && s.clients[0].own_bot);
  for (const int32_t from = s.time_ms; s.time_ms == from;) r.frame(nullptr, 0);
  CHECK(said(r, "hello bots"));
  CHECK(said(r, "the bot thought"));
  CHECK_MSG(s.game.ents[kMarker].s.flags == kMarker, std::to_string(s.game.ents[kMarker].s.flags));
  CHECK_MSG(r.start(hall_spec(), error), error);  // a new map: the bot comes along as a bot
  CHECK(s.clients[0].own_bot);
  CHECK(s.game.clients[0].pers.connected == sv::Q3Connected::yes);
  CHECK(r.console("kick all"));
  CHECK(!s.clients[0].active && !s.clients[0].own_bot);
  CHECK(sv::q3_take_bot_slot(s) == 0);  // the slot is free again
}

TEST(the_module_lets_players_in_or_refuses_them_in_its_own_words) {
  sv::RulesRunner r = modded();
  std::string error;
  CHECK_MSG(r.start(hall_spec(), error), error);
  r.connect(0, "Ana", false, false);
  r.connect(1, "Ben", false, false);
  const sv::Q3Server& s = *sv::q3_of(r);
  CHECK(s.game.clients[0].pers.connected == sv::Q3Connected::yes);
  CHECK(s.game.clients[1].pers.connected == sv::Q3Connected::no);
  CHECK(said(r, "Slot 1 was refused: No room for you here."));
  sh::Packet packet{};
  r.frame(&packet, 0);
  CHECK(s.game.ents[kMarker].s.pos.time == s.time_ms);
}

// A folder listed to the module: each name with its zero, packed while they fit.
TEST(the_module_is_told_a_folders_files_as_many_as_its_buffer_holds) {
  sv::RulesRunner r = sv::q3_runner(sv::make_q3_server({}));
  sv::Q3Server& s = *sv::q3_of(r);
  sv::Q3ModHost host = lend(s);
  std::string asked;
  host.list = [&asked](std::string_view dir, std::string_view ext) {
    asked = std::string(dir) + " " + std::string(ext);
    return std::vector<std::string>{"a.bot", "bb.bot", "ccc.bot"};
  };
  std::string error;
  CHECK_MSG(sv::q3_mod_take(s.game, test_module(), std::move(host), error), error);
  CHECK_MSG(r.start(hall_spec(), error), error);
  const std::vector<std::string_view> words = {"list"};
  CHECK(sv::q3_console_typed(s.game, words));
  CHECK_MSG(asked == "scripts .bot", asked);
  // The three prints, before the frame takes them as console lines: the third finds nothing.
  CHECK_MSG(s.game.printed == "a.botbb.bot", s.game.printed);  // 6 + 7 bytes of 14
}

TEST(the_console_is_the_modules_and_a_call_it_lacks_stops_the_match) {
  sv::RulesRunner r = modded();
  std::string error;
  CHECK_MSG(r.start(hall_spec(), error), error);
  r.connect(0, "Ana", false, false);
  const sv::Q3Server& s = *sv::q3_of(r);
  const std::vector<std::string_view> words = {"anything", "at", "all"};
  CHECK(sv::q3_console_typed(sv::q3_of(r)->game, words));
  r.client_command(0, "dance");
  CHECK(s.game.fault.find("call 77") != std::string::npos);
}

TEST(the_game_module_table_hands_a_mod_folders_rules_to_quake_iii_arena) {
  const sv::GameModule* q3 = sv::game_module("q3");
  CHECK(q3 != nullptr && q3->mod_rules != nullptr);
  if (q3 == nullptr || q3->mod_rules == nullptr) return;
  CHECK(std::string_view(q3->mod_rules) == "vm/qagame.qvm");
  const std::vector<uint8_t> file = test_module();
  sv::ModuleRules opt;
  opt.module = file;
  sv::RulesRunner r = q3->make_rules(opt);
  CHECK(sv::q3_of(r)->game.module != nullptr);
  std::string error;
  CHECK_MSG(r.start(hall_spec(), error), error);
  CHECK(said(r, "the test mod's rules are here"));
  // A file that is not a module: the game's own rules play, and the console says why.
  const std::vector<uint8_t> junk(64, 7);
  opt.module = junk;
  sv::RulesRunner own = q3->make_rules(opt);
  CHECK(sv::q3_of(own)->game.module == nullptr);
  CHECK(said(own, "the game's own rules play"));
  CHECK_MSG(own.start(hall_spec(), error), error);
  CHECK(said(own, "gamedate: "));
}

TEST(only_a_mod_folders_rules_are_taken_never_the_base_games) {
  namespace cc = ge::classic::content;
  const auto pack = [](std::string_view body) {
    return ge::vfs::write_stored_zip(
        {{"vm/qagame.qvm", std::vector<uint8_t>(body.begin(), body.end())}});
  };
  cc::SearchPath path;
  std::string why;
  CHECK_MSG(ge::vfs::add_archive(&path.vfs, "pak6.pk3", pack("base"), "baseq3", &why), why);
  std::vector<uint8_t> found;
  CHECK(!cc::mod_file(path, "vm/qagame.qvm", "baseq3", found));
  CHECK(!cc::mod_file(path, "vm/qagame.qvm", "BaseQ3", found));  // any letter case
  CHECK_MSG(ge::vfs::add_archive(&path.vfs, "mod.pk3", pack("mod"), "arena", &why), why);
  CHECK(cc::mod_file(path, "vm/qagame.qvm", "baseq3", found));
  CHECK(std::string(found.begin(), found.end()) == "mod");
}

TEST(team_arenas_folder_plays_its_game_on_our_rules_unless_its_own_module_is_handed_over) {
  CHECK(shooters_edge::net::q3_team_arena_folder("missionpack"));
  CHECK(shooters_edge::net::q3_team_arena_folder(
      "/games/q3/MissionPack/"));  // a path, any letter case
  CHECK(!shooters_edge::net::q3_team_arena_folder("baseq3"));
  CHECK(!shooters_edge::net::q3_team_arena_folder("arena"));
  CHECK(!shooters_edge::net::q3_team_arena_folder(""));
  const sv::GameModule* q3 = sv::game_module("q3");
  if (q3 == nullptr) return;
  sv::ModuleRules opt;
  opt.folder = "/games/q3/missionpack";
  const sv::RulesRunner ours = q3->make_rules(opt);
  CHECK(sv::q3_of(ours)->game.module == nullptr);
  CHECK(sv::q3_of(ours)->game.set.team_arena);  // its items, weapons and game types
  // `sv_packrules 1`: the server hands the pack's own module over, and it plays the game.
  const std::vector<uint8_t> file = test_module();
  opt.module = file;
  const sv::RulesRunner its_own = q3->make_rules(opt);
  CHECK(sv::q3_of(its_own)->game.module != nullptr);
  CHECK(!sv::q3_of(its_own)->game.set.team_arena);
  opt.module = {};
  opt.folder = "/games/q3/baseq3";
  CHECK(!sv::q3_of(q3->make_rules(opt))->game.set.team_arena);
}
