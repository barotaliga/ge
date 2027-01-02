// Tests: a client game module hosted beside Quake III Arena's client
// (games/q3/client/q3_cgame_host.hpp), with a small module written here instruction by instruction.
// At its start it prints, reads the screen's record and the game state, and registers a picture;
// each frame it asks for the newest snapshot and the server command it names, reads the game state
// again and draws one picture whose numbers are the records' words, so the test reads back what the
// module was told: the snapshot's time and entities, the screen's width, the command's words and
// the text it changed. A model the host says is missing has no handle; a call the host does not
// have stops the module with the call named; a file that is not a module is refused. The shared
// module helpers (games/q3/server/q3_module_core.hpp) are held here too: settings, the date, the
// entity text.
//
// ge:summary Tests: a hand-assembled client game module hosted over a hand-built server stream
// ge:keywords test q3 cgame cgame-host snapshot-record game-state-record server-command module-core
// ge:skill quakec shooter testing
#include <bit>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "console/cvar.hpp"
#include "quakec/qvm_asm.hpp"
#include "shooters_edge/games/q3/client/q3_cgame_draw.hpp"
#include "shooters_edge/games/q3/client/q3_cgame_host.hpp"

namespace {

namespace gp = ge::quakec;
namespace client = shooters_edge::client;
namespace net = shooters_edge::net;
namespace sv = shooters_edge::server;

// Where the module keeps the records it is handed.
constexpr int32_t kScreen = 1024, kState = 12400, kSnap = 32512, kNum = 86300, kTime = 86304,
                  kHandle = 86308, kLimit = 86328, kDataEnd = 86400;

void call(gp::QvmAsm& m, int32_t n) { m.op(gp::kOpConst, -(n + 1)).op(gp::kOpCall).op(gp::kOpPop); }
// A call whose answer is stored at `to`.
void call_into(gp::QvmAsm& m, int32_t n, int32_t to, const std::vector<int32_t>& args) {
  m.op(gp::kOpConst, to);
  for (size_t i = 0; i < args.size(); ++i)
    m.op(gp::kOpConst, args[i]).op(gp::kOpArg, static_cast<int32_t>(8 + 4 * i));
  m.op(gp::kOpConst, -(n + 1)).op(gp::kOpCall).op(gp::kOpStore4);
}
void word_arg(gp::QvmAsm& m, int32_t addr, int32_t slot) {
  m.op(gp::kOpConst, addr).op(gp::kOpLoad4).op(gp::kOpArg, 8 + 4 * slot);
}

std::vector<uint8_t> test_module(bool with_bad_call = false) {
  gp::QvmAsm m;
  m.data.assign(kDataEnd / 4, 0);
  const auto text = [&](std::string_view s) {
    const int32_t at = kDataEnd + static_cast<int32_t>(m.lit.size());
    m.lit.append(s);
    m.lit.push_back('\0');
    return at;
  };
  const int32_t hello = text("the test client game is here\n"), picture = text("gfx/2d/test"),
                model = text("models/missing.md3"), limit = text("fraglimit");
  m.bss = 4096;
  const auto when = [&](int32_t command) {
    m.op(gp::kOpLocal, 72).op(gp::kOpLoad4).op(gp::kOpConst, command);
    const int32_t skip = m.here();
    m.op(gp::kOpNe, 0);
    return skip;
  };
  const auto give = [&](int32_t value) { m.op(gp::kOpConst, value).op(gp::kOpLeave, 64); };
  m.op(gp::kOpEnter, 64);
  // The start: a line, the screen, the game state, a picture and a model registered.
  int32_t skip = when(0);
  m.op(gp::kOpConst, hello).op(gp::kOpArg, 8);
  call(m, 0);
  m.op(gp::kOpConst, kScreen).op(gp::kOpArg, 8);
  call(m, 49);
  m.op(gp::kOpConst, kState).op(gp::kOpArg, 8);
  call(m, 50);
  call_into(m, 39, kHandle, {picture});
  call_into(m, 37, kHandle + 4, {model});
  // A limit of the server's, printed.
  m.op(gp::kOpConst, limit).op(gp::kOpArg, 8).op(gp::kOpConst, kLimit).op(gp::kOpArg, 12);
  m.op(gp::kOpConst, 16).op(gp::kOpArg, 16);
  call(m, 6);
  m.op(gp::kOpConst, kLimit).op(gp::kOpArg, 8);
  call(m, 0);
  if (with_bad_call) call(m, 95);
  give(0);
  m.patch(skip, m.here());
  // A frame: the newest snapshot, its command, the state again, one picture of what was read.
  skip = when(3);
  m.op(gp::kOpConst, kNum).op(gp::kOpArg, 8).op(gp::kOpConst, kTime).op(gp::kOpArg, 12);
  call(m, 51);
  m.op(gp::kOpConst, kHandle + 8);
  word_arg(m, kNum, 0);
  m.op(gp::kOpConst, kSnap).op(gp::kOpArg, 12);
  m.op(gp::kOpConst, -(52 + 1)).op(gp::kOpCall).op(gp::kOpStore4);
  call_into(m, 53, kHandle + 12, {1});
  call_into(m, 7, kHandle + 16, {});
  m.op(gp::kOpConst, kState).op(gp::kOpArg, 8);
  call(m, 50);
  word_arg(m, kSnap + 8, 0);        // x: the snapshot's time
  word_arg(m, kSnap + 512, 1);      // y: its entities
  word_arg(m, kScreen + 11304, 2);  // w: the screen's width
  word_arg(m, kState + 4 * 5, 3);   // h: where text 5 starts
  word_arg(m, kHandle + 8, 4);      // s1: whether the snapshot was there
  word_arg(m, kHandle + 12, 5);     // t1: whether the command was handed over
  word_arg(m, kSnap + 53768, 6);    // s2: the snapshot's command
  word_arg(m, kHandle + 16, 7);     // t2: the command's words
  word_arg(m, kHandle, 8);          // the picture
  call(m, 46);
  give(0);
  m.patch(skip, m.here());
  give(0);
  m.op(gp::kOpPush).op(gp::kOpLeave, 64);
  return m.file();
}

net::Q3ServerStream test_stream() {
  net::Q3ServerStream st;
  st.game.strings[0] = "\\mapname\\q3dm17\\fraglimit\\20";
  st.game.client = 3;
  net::Q3Snapshot s;
  s.valid = true;
  s.message = 5;
  s.server_time = 1234;
  s.command_sequence = 1;
  s.entity_count = 2;
  s.first_entity = 0;
  st.entities[0].number = 7;
  st.entities[1].number = 9;
  st.entities_read = 2;
  st.snapshots[5] = s;
  st.newest = s;
  st.command_sequence = 1;
  st.commands[1] = "cs 5 \"a changed text\"";
  return st;
}

client::Q3CgameHost lend(ge::console::Cvars& cvars) {
  client::Q3CgameHost host;
  host.core.cvars = &cvars;
  host.has = [](std::string_view name) { return name.find("missing") == std::string_view::npos; };
  return host;
}

int32_t bits(float f) { return std::bit_cast<int32_t>(f); }

}  // namespace

TEST(a_file_that_is_not_a_module_or_has_no_settings_is_refused) {
  ge::console::Cvars cvars(false);
  client::Q3Cgame cg;
  std::string error;
  CHECK(!client::q3_cgame_load(cg, std::vector<uint8_t>(64, 7), lend(cvars), error));
  CHECK(!error.empty());
  CHECK(!client::q3_cgame_load(cg, test_module(), {}, error));
}

TEST(the_client_game_starts_reads_its_records_and_draws_what_it_was_told) {
  ge::console::Cvars cvars(false);
  client::Q3Cgame cg;
  std::string error;
  CHECK_MSG(client::q3_cgame_load(cg, test_module(), lend(cvars), error), error);
  const net::Q3ServerStream st = test_stream();
  client::Q3CgameFrame frame;
  CHECK_MSG(client::q3_cgame_start(cg, st, 5, 0, st.game.client, frame), cg.fault);
  CHECK(frame.printed.find("the test client game is here") != std::string::npos);
  CHECK(frame.printed.ends_with("20"));  // the server's limit, which the console does not hold
  CHECK(client::q3_cgame_name(cg, client::Q3CgameName::picture, 1) == "gfx/2d/test");
  CHECK(client::q3_cgame_name(cg, client::Q3CgameName::model, 1).empty());  // missing: no handle
  frame.clear();
  CHECK_MSG(client::q3_cgame_frame(cg, st, 1234, 50, true, frame), cg.fault);
  CHECK(frame.pictures.size() == 1);
  const client::Q3CgamePicture& p = frame.pictures[0];
  CHECK(bits(p.x) == 1234);  // the snapshot's time
  CHECK(bits(p.y) == 2);     // its entities
  CHECK(bits(p.w) == 640);   // the screen's width
  CHECK(bits(p.h) > 0);      // text 5 is there now, after the command changed it
  CHECK(bits(p.s1) == 1);    // the snapshot was handed over
  CHECK(bits(p.t1) == 1);    // so was the command
  CHECK(bits(p.s2) == 1);    // the command the snapshot names
  CHECK(bits(p.t2) == 3);    // cs, 5, the text
  CHECK(p.material == 1);
  CHECK(p.tint == ge::gen3::ScreenTint{});
  CHECK(st.game.strings[5].empty());  // the module's copy changed, not the stream's
  // With no art every picture is missing.
  client::Q3HudArt art;
  ge::ui::DrawList dl;
  dl.begin(640, 480);
  CHECK(client::draw_q3_cgame_2d(dl, art, client::q3_cgame_module(cg), frame.pictures) == 1);
  // A view with no world whose model the files lack draws nothing and is counted.
  client::Q3HudFigures figures;
  client::Q3CgameScene figure;
  figure.flags = 1, figure.w = 48, figure.h = 48;
  figure.things.emplace_back();
  frame.scenes.push_back(figure);
  CHECK(client::draw_q3_cgame_frame(dl, figures, art, client::q3_cgame_module(cg), frame) == 2);
}

TEST(a_snapshot_the_stream_no_longer_holds_is_not_handed_over) {
  ge::console::Cvars cvars(false);
  client::Q3Cgame cg;
  std::string error;
  CHECK_MSG(client::q3_cgame_load(cg, test_module(), lend(cvars), error), error);
  net::Q3ServerStream st = test_stream();
  client::Q3CgameFrame frame;
  CHECK(client::q3_cgame_start(cg, st, 5, 0, 0, frame));
  st.entities_read = 5000;  // its entities were overwritten since
  frame.clear();
  CHECK(client::q3_cgame_frame(cg, st, 1234, 50, true, frame));
  CHECK(bits(frame.pictures.at(0).s1) == 0);
}

// The server's next map, or the same one with its clock run back: the module of the last game is
// left behind and starts over, instead of stopping on a snapshot older than the one it holds.
TEST(the_servers_next_game_leaves_the_client_game_behind) {
  ge::console::Cvars cvars(false);
  client::Q3Cgame cg;
  std::string error;
  CHECK_MSG(client::q3_cgame_load(cg, test_module(), lend(cvars), error), error);
  net::Q3ServerStream st = test_stream();
  client::Q3CgameFrame frame;
  CHECK(client::q3_cgame_start(cg, st, 5, 0, 0, frame));
  CHECK(client::q3_cgame_frame(cg, st, 1234, 50, true, frame));
  CHECK(!client::q3_cgame_left_behind(cg, st));
  st.newest.server_time = 1300;
  CHECK(!client::q3_cgame_left_behind(cg, st));
  st.newest.server_time = 64;
  CHECK(client::q3_cgame_left_behind(cg, st));
  st.newest.server_time = 1300;
  st.game.strings[0] = "\\mapname\\q3dm1";
  CHECK(client::q3_cgame_left_behind(cg, st));
}

// cg_widehud: a module told a 4:3 screen 960 wide has its frame moved onto the 1280 one.
TEST(a_frame_drawn_for_a_four_by_three_screen_is_moved_to_the_wide_one_s_middle) {
  client::Q3CgameFrame f;
  f.pictures.resize(2);
  f.pictures[0].x = 900, f.pictures[0].w = 60;  // against the told screen's right edge
  f.pictures[1].x = 0, f.pictures[1].w = 960;   // across all of it: a fade
  f.scenes.resize(1);
  f.scenes[0].x = 10;
  client::q3_cgame_widen(f, 960, 1280);
  CHECK(f.pictures[0].x == 1060 && f.pictures[0].w == 60);
  CHECK(f.pictures[1].x == 0 && f.pictures[1].w == 1280);
  CHECK(f.scenes[0].x == 170);
  client::q3_cgame_widen(f, 1280, 1280);  // the same widths: as it is
  CHECK(f.pictures[0].x == 1060);
}

TEST(a_call_the_client_does_not_have_stops_the_module_with_it_named) {
  ge::console::Cvars cvars(false);
  client::Q3Cgame cg;
  std::string error;
  CHECK_MSG(client::q3_cgame_load(cg, test_module(true), lend(cvars), error), error);
  const net::Q3ServerStream st = test_stream();
  client::Q3CgameFrame frame;
  CHECK(!client::q3_cgame_start(cg, st, 5, 0, 0, frame));
  CHECK(cg.fault.find("call 95") != std::string::npos);
  CHECK(!client::q3_cgame_frame(cg, st, 1234, 50, true, frame));  // stopped for good
}

TEST(the_shared_helpers_answer_settings_the_date_and_the_entity_text) {
  ge::console::Cvars cvars(false);
  sv::Q3ModuleCore m;
  m.host.cvars = &cvars;
  m.host.date_seconds = 86400 * 365 + 3600 * 5 + 61;  // 1971-01-01 05:01:01
  m.vm.mem.assign(4096, 0);
  CHECK(sv::q3vm::register_setting(m, 0, "cg_test", "7") == 0);
  CHECK(sv::q3vm::setting_value(m, "cg_test") == "7");
  sv::q3vm::set_setting(m, "cg_test", "9");
  CHECK(sv::q3vm::setting_value(m, "cg_test") == "9");
  CHECK(sv::q3vm::tell_date(m, 64) == m.host.date_seconds);
  CHECK(sv::q3vm::take<int32_t>(m.vm.mem.data() + 64) == 1);   // seconds
  CHECK(sv::q3vm::take<int32_t>(m.vm.mem.data() + 72) == 5);   // hours
  CHECK(sv::q3vm::take<int32_t>(m.vm.mem.data() + 84) == 71);  // years since 1900
  m.entities = "{ \"classname\" \"worldspawn\" // a note\n }";
  std::string token;
  std::vector<std::string> tokens;
  while (sv::q3vm::next_token(m, token)) tokens.push_back(token);
  CHECK(tokens == std::vector<std::string>({"{", "classname", "worldspawn", "}"}));
  m.words = {"cmd", "a", "b c"};
  CHECK(sv::q3vm::word(m, 2) == "b c");
  CHECK(sv::q3vm::word(m, 5).empty());
  CHECK(sv::q3vm::words_after_first(m) == "a b c");
}

// The game's own spelling of a setting of ours reads in the game's values, and a module's default
// for it leaves the player's alone: read as nothing, "draw the screen" was 0 and a mod's HUD was
// blank.
TEST(a_setting_spelled_with_the_games_own_values_reads_in_them) {
  ge::console::Cvars cvars(false);
  cvars.add({.name = "scr_draw2d", .fallback = "2"});
  cvars.add({.name = "crosshair_size", .fallback = "1"});
  CHECK(cvars.add_mapped_synonym("cg_draw2D", "scr_draw2d", {{"0", "0"}, {"1", "2"}}));
  CHECK(cvars.add_scaled_synonym("cg_crosshairSize", "crosshair_size", 24));
  cvars.set("crosshair_size", "2", ge::console::Source::code);
  sv::Q3ModuleCore m;
  m.host.cvars = &cvars;
  CHECK(sv::q3vm::setting_value(m, "cg_draw2D") == "1");
  sv::q3vm::register_setting(m, 0, "cg_crosshairSize", "24");
  CHECK(sv::q3vm::setting_value(m, "cg_crosshairSize") == "48");
  cvars.set("scr_draw2d", "0", ge::console::Source::code);
  sv::q3vm::register_setting(m, 0, "cg_draw2D", "1");
  CHECK(sv::q3vm::setting_value(m, "cg_draw2D") == "0");
}

TEST(a_script_source_hands_out_its_tokens_through_the_preprocessor) {
  // A mod's menu file: an include, a define for all, a define of its own, a sum.
  const std::map<std::string, std::string> files = {
      {"ui/menudef.h", "#define ITEM_TYPE_TEXT 0\n"},
      {"ui/main.menu",
       "#include \"ui/menudef.h\"\n#define W 640\n"
       "menuDef { name \"main\" rect 0 0 W $evalint(W/2) type ITEM_TYPE_TEXT big BIG -1.5 }\n"}};
  sv::Q3ModuleCore m;
  m.host.read = [&files](std::string_view path, std::string& bytes) {
    const auto it = files.find(std::string(path));
    if (it == files.end()) return false;
    bytes = it->second;
    return true;
  };
  m.vm.mem.assign(8192, 0);
  CHECK(sv::q3vm::add_global_define(m, "BIG 7") == 1);
  CHECK(sv::q3vm::load_source(m, "ui/missing.menu") == 0);
  const int32_t h = sv::q3vm::load_source(m, "ui/main.menu");
  CHECK(h == 1);
  struct Seen {
    int32_t kind, sub, whole;
    float value;
    std::string text;
  };
  std::vector<Seen> seen;
  while (sv::q3vm::read_source_token(m, h, 1024) == 1) {
    const uint8_t* p = m.vm.mem.data() + 1024;
    seen.push_back({sv::q3vm::take<int32_t>(p), sv::q3vm::take<int32_t>(p + 4),
                    sv::q3vm::take<int32_t>(p + 8), sv::q3vm::take<float>(p + 12),
                    std::string(reinterpret_cast<const char*>(p + 16))});
  }
  CHECK_MSG(seen.size() == 16, std::to_string(seen.size()));
  CHECK(seen[0].kind == 4 && seen[0].text == "menuDef");  // a name
  CHECK(seen[3].kind == 1 && seen[3].text == "main");     // a text, its quotes gone
  CHECK(seen[7].kind == 3 && seen[7].whole == 640 && seen[7].sub == 0x1008);  // W
  CHECK(seen[8].kind == 3 && seen[8].whole == 320);                           // the sum
  CHECK(seen[10].whole == 0 && seen[12].whole == 7);  // the include's define, the global one
  CHECK(seen[13].kind == 5 && seen[13].text == "-");  // a mark, then the fraction
  CHECK(seen[14].kind == 3 && seen[14].sub == 0x0808 && seen[14].value == 1.5F);
  CHECK(sv::q3vm::source_file_and_line(m, h, 2048, 2176) == 1);
  CHECK(std::string(reinterpret_cast<const char*>(m.vm.mem.data() + 2048)) == "ui/main.menu");
  CHECK(sv::q3vm::free_source(m, h) == 1 && sv::q3vm::free_source(m, h) == 0);
  CHECK(sv::q3vm::read_source_token(m, h, 1024) == 0);
  CHECK(sv::q3vm::load_source(m, "ui/main.menu") == 1);  // the freed handle taken again
}

// A mod's server may ask for a setting its own client program keeps (OSP's osp_client): the one
// the program marks for servers is told to them, one it does not is not.
TEST(a_setting_the_mod_marks_for_servers_is_part_of_the_players_info) {
  ge::console::Cvars cvars(false);
  ge::gen3::ModuleCore core;
  core.host.cvars = &cvars;
  ge::gen3::hosted::register_setting(core, 0, "mod_client", "1008",
                                     ge::gen3::hosted::kModuleUserInfo);
  ge::gen3::hosted::register_setting(core, 0, "mod_own", "5", 1);
  const ge::console::Cvar* told = cvars.find("mod_client");
  const ge::console::Cvar* kept = cvars.find("mod_own");
  CHECK(told != nullptr && told->value == "1008");
  CHECK(told != nullptr && (told->flags & ge::console::kUserInfo) != 0);
  CHECK(kept != nullptr && (kept->flags & ge::console::kUserInfo) == 0);
}
