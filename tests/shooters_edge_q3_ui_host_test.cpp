// Tests: a menu module hosted beside Quake III Arena's client (games/q3/client/q3_ui_host.hpp),
// with a small module written here instruction by instruction. It answers its version; at its start
// it prints, reads the screen's record and registers a picture; a key handed in is kept; each
// refresh reads the client's record, the key's name and binding, runs a console line, takes the
// keys and draws one picture whose numbers are what it read, so the test reads back what it was
// told. A module answering another version is refused; a call the host does not have stops it.
//
// ge:summary Tests: a hand-assembled Quake III Arena menu module hosted: keys in, a page out
// ge:keywords test q3 ui ui-host menu-module client-state key-binding key-name
// ge:skill quakec shooter testing
#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
#include "console/cvar.hpp"
#include "gen3/keys.hpp"
#include "quakec/qvm_asm.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/games/q3/client/q3_hosted_menus.hpp"
#include "shooters_edge/games/q3/client/q3_ui_host.hpp"
#include "ui/draw.hpp"
#include "vfs/search.hpp"
#include "vfs/zip.hpp"

namespace {

namespace gp = ge::quakec;
namespace client = shooters_edge::client;

// Where the module keeps what it is handed.
constexpr int32_t kScreen = 1024, kClient = 12400, kKey = 15500, kDown = 15504, kHandle = 15508,
                  kSound = 15512, kName = 15520, kBind = 15540, kMouseX = 15580, kMouseY = 15584,
                  kDataEnd = 15600;

void call_args(gp::QvmAsm& m, int32_t n, const std::vector<int32_t>& args) {
  for (size_t i = 0; i < args.size(); ++i)
    m.op(gp::kOpConst, args[i]).op(gp::kOpArg, static_cast<int32_t>(8 + 4 * i));
  m.op(gp::kOpConst, -(n + 1)).op(gp::kOpCall).op(gp::kOpPop);
}
void word_arg(gp::QvmAsm& m, int32_t addr, int32_t slot) {
  m.op(gp::kOpConst, addr).op(gp::kOpLoad4).op(gp::kOpArg, 8 + 4 * slot);
}
// The entry's argument `i` (after the command) kept at `to`.
void keep_arg(gp::QvmAsm& m, int32_t i, int32_t to) {
  m.op(gp::kOpConst, to).op(gp::kOpLocal, 76 + 4 * i).op(gp::kOpLoad4).op(gp::kOpStore4);
}

std::vector<uint8_t> test_module(int32_t version = 6, bool with_bad_call = false,
                                 bool with_setting = false, const char* runs = "map q3dm17\n",
                                 float cursor_wide = 0) {
  gp::QvmAsm m;
  m.data.assign(kDataEnd / 4, 0);
  const auto text = [&](std::string_view s) {
    const int32_t at = kDataEnd + static_cast<int32_t>(m.lit.size());
    m.lit.append(s);
    m.lit.push_back('\0');
    return at;
  };
  const int32_t hello = text("the test menus are here\n"), picture = text("menu/art/test"),
                line = text(runs), click = text("sound/misc/menu1.wav"), map_name = text("mapname"),
                mouse_x = text("test_x"), mouse_y = text("test_y");
  m.bss = 4096;
  const auto when = [&](int32_t command) {
    m.op(gp::kOpLocal, 72).op(gp::kOpLoad4).op(gp::kOpConst, command);
    const int32_t skip = m.here();
    m.op(gp::kOpNe, 0);
    return skip;
  };
  const auto give = [&](int32_t value) { m.op(gp::kOpConst, value).op(gp::kOpLeave, 64); };
  m.op(gp::kOpEnter, 64);
  int32_t skip = when(0);  // the version
  give(version);
  m.patch(skip, m.here());
  skip = when(1);  // the start: a line, the screen, a picture
  call_args(m, 1, {hello});
  call_args(m, 43, {kScreen});
  m.op(gp::kOpConst, kHandle);
  m.op(gp::kOpConst, picture).op(gp::kOpArg, 8);
  m.op(gp::kOpConst, -(20 + 1)).op(gp::kOpCall).op(gp::kOpStore4);
  m.op(gp::kOpConst, kSound);  // a click registered
  m.op(gp::kOpConst, click).op(gp::kOpArg, 8);
  m.op(gp::kOpConst, -(31 + 1)).op(gp::kOpCall).op(gp::kOpStore4);
  if (with_bad_call) call_args(m, 95, {});
  give(0);
  m.patch(skip, m.here());
  skip = when(3);  // a key: kept, and the click heard
  keep_arg(m, 0, kKey);
  keep_arg(m, 1, kDown);
  word_arg(m, kSound, 0);
  m.op(gp::kOpConst, 0).op(gp::kOpArg, 12);
  m.op(gp::kOpConst, -(32 + 1)).op(gp::kOpCall).op(gp::kOpPop);
  give(0);
  m.patch(skip, m.here());
  skip = when(4);  // the mouse moved: a cursor that stops at the top and the left, told by settings
  for (const auto& [arg, at, name] : {std::array{76, kMouseX, mouse_x}, {80, kMouseY, mouse_y}}) {
    m.op(gp::kOpConst, at).op(gp::kOpConst, at).op(gp::kOpLoad4);
    m.op(gp::kOpLocal, arg).op(gp::kOpLoad4).op(gp::kOpAdd).op(gp::kOpStore4);
    m.op(gp::kOpConst, at).op(gp::kOpLoad4).op(gp::kOpConst, 0);
    const int32_t inside = m.here();
    m.op(gp::kOpGei, 0);
    m.op(gp::kOpConst, at).op(gp::kOpConst, 0).op(gp::kOpStore4);
    m.patch(inside, m.here());
    m.op(gp::kOpConst, name).op(gp::kOpArg, 8);
    m.op(gp::kOpConst, at).op(gp::kOpLoad4).op(gp::kOpCvif).op(gp::kOpArg, 12);
    m.op(gp::kOpConst, -(6 + 1)).op(gp::kOpCall).op(gp::kOpPop);
  }
  give(0);
  m.patch(skip, m.here());
  skip = when(5);  // a refresh
  call_args(m, 44, {kClient});
  word_arg(m, kKey, 0);
  m.op(gp::kOpConst, kName).op(gp::kOpArg, 12).op(gp::kOpConst, 16).op(gp::kOpArg, 16);
  m.op(gp::kOpConst, -(33 + 1)).op(gp::kOpCall).op(gp::kOpPop);
  if (with_setting) {  // the map's name as a setting, in the binding's place
    call_args(m, 5, {map_name, kBind, 32});
  } else {
    word_arg(m, kKey, 0);
    m.op(gp::kOpConst, kBind).op(gp::kOpArg, 12).op(gp::kOpConst, 32).op(gp::kOpArg, 16);
    m.op(gp::kOpConst, -(34 + 1)).op(gp::kOpCall).op(gp::kOpPop);
  }
  call_args(m, 12, {0, line});
  call_args(m, 41, {2});
  word_arg(m, kKey, 0);             // x: the key
  word_arg(m, kClient, 1);          // y: how far the connection is
  word_arg(m, kScreen + 11304, 2);  // w: the screen's width
  word_arg(m, kDown, 3);            // h: whether it went down
  word_arg(m, kName, 4);            // s1: its name's first letters
  word_arg(m, kBind, 5);            // t1: its binding's first letters
  word_arg(m, kClient + 8, 6);      // s2: the player's number
  m.op(gp::kOpConst, 0).op(gp::kOpArg, 36);
  word_arg(m, kHandle, 8);  // the picture
  m.op(gp::kOpConst, -(27 + 1)).op(gp::kOpCall).op(gp::kOpPop);
  if (cursor_wide > 0) {  // the cursor, last: `cursor_wide` by 32
    const int32_t wide = std::bit_cast<int32_t>(cursor_wide), high = std::bit_cast<int32_t>(32.0F);
    call_args(m, 27, {0, 0, wide, high, 0, 0, 0, 0, 1});
  }
  give(0);
  m.patch(skip, m.here());
  give(0);
  m.op(gp::kOpPush).op(gp::kOpLeave, 64);
  return m.file();
}

client::Q3UiHost lend(ge::console::Cvars& cvars) {
  client::Q3UiHost host;
  host.core.cvars = &cvars;
  host.binding = [](int32_t key) {
    return key == ge::gen3::kKeyyUp ? std::string("+forward") : std::string();
  };
  return host;
}

int32_t bits(float f) { return std::bit_cast<int32_t>(f); }
int32_t word_of(std::string_view s) {
  int32_t w = 0;
  std::memcpy(&w, s.data(), 4);
  return w;
}

}  // namespace

TEST(a_module_of_another_version_or_no_settings_is_refused) {
  ge::console::Cvars cvars(false);
  client::Q3Ui u;
  std::string error;
  CHECK(!client::q3_ui_load(u, test_module(5), lend(cvars), error));
  CHECK(error.find("version 5") != std::string::npos);
  CHECK(!client::q3_ui_load(u, test_module(), {}, error));
  CHECK(client::q3_ui_load(u, test_module(4), lend(cvars), error));  // the version before
}

TEST(the_menus_start_take_a_key_and_draw_what_they_were_told) {
  ge::console::Cvars cvars(false);
  client::Q3Ui u;
  std::string error;
  CHECK_MSG(client::q3_ui_load(u, test_module(), lend(cvars), error), error);
  client::Q3CgameFrame frame;
  CHECK_MSG(client::q3_ui_start(u, 1000, frame), u.fault);
  CHECK(frame.printed.find("the test menus are here") != std::string::npos);
  CHECK(client::q3screen::name_of(*client::q3_ui_module(u), client::Q3CgameName::picture, 1) ==
        "menu/art/test");
  frame.clear();
  CHECK(client::q3_ui_key(u, ge::gen3::kKeyyUp, true, frame));
  CHECK_MSG(client::q3_ui_refresh(u, 1500, frame), u.fault);
  CHECK(frame.pictures.size() == 1);
  const client::Q3CgamePicture& p = frame.pictures.at(0);
  CHECK(bits(p.x) == ge::gen3::kKeyyUp);
  CHECK(bits(p.y) == 1);  // not connected
  CHECK(bits(p.w) == 640);
  CHECK(bits(p.h) == 1);
  CHECK(bits(p.s1) == word_of("UPAR"));
  CHECK(bits(p.t1) == word_of("+for"));
  CHECK(p.material == 1);
  CHECK(frame.console == std::vector<std::string>({"map q3dm17\n"}));
  CHECK(u.catcher == 2);
}

TEST(a_match_being_played_is_what_the_client_record_says) {
  ge::console::Cvars cvars(false);
  client::Q3Ui u;
  std::string error;
  shooters_edge::net::Q3GameState game;
  game.strings[0] = "\\mapname\\q3dm17";
  client::Q3UiHost host = lend(cvars);
  host.told = &game.strings;
  host.client = 3;
  CHECK(client::q3_ui_load(u, test_module(6, false, true), host, error));
  client::Q3CgameFrame frame;
  CHECK(client::q3_ui_start(u, 1000, frame));
  CHECK(client::q3_ui_refresh(u, 1500, frame));
  CHECK(bits(frame.pictures.at(0).y) == 8);   // in the match
  CHECK(bits(frame.pictures.at(0).s2) == 3);  // as player 3
  // The server's settings are what it told, the console holding none; with no match, the console's.
  CHECK(bits(frame.pictures.at(0).t1) == word_of("q3dm"));
  client::q3_ui_match(u, nullptr, 0);
  frame.clear();
  CHECK(client::q3_ui_refresh(u, 1600, frame));
  CHECK(bits(frame.pictures.at(0).y) == 1);
  CHECK((bits(frame.pictures.at(0).t1) & 0xff) == 0);  // an empty text
}

TEST(a_call_the_client_does_not_have_stops_the_menus_with_it_named) {
  ge::console::Cvars cvars(false);
  client::Q3Ui u;
  std::string error;
  CHECK(client::q3_ui_load(u, test_module(6, true), lend(cvars), error));
  client::Q3CgameFrame frame;
  CHECK(!client::q3_ui_start(u, 1000, frame));
  CHECK(u.fault.find("call 95") != std::string::npos);
  CHECK(!client::q3_ui_refresh(u, 1500, frame));  // stopped for good
}

TEST(the_window_hosts_a_mod_folders_menus_never_the_base_games) {
  namespace cc = ge::classic::content;
  const shooters_edge::menu::HostedMenus& hooks = client::q3_hosted_menus();
  ge::console::Console con;
  cc::SearchPath path;
  std::string why;
  CHECK_MSG(ge::vfs::add_archive(&path.vfs, "pak0.pk3",
                                 ge::vfs::write_stored_zip({{"vm/ui.qvm", test_module()}}),
                                 "baseq3", &why),
            why);
  CHECK(hooks.start({.files = &path, .console = &con}) == nullptr);  // the game's own: our pages
  CHECK_MSG(ge::vfs::add_archive(&path.vfs, "mod.pk3",
                                 ge::vfs::write_stored_zip({{"vm/ui.qvm", test_module()},
                                                            {"sound/misc/menu1.wav", {'R', 'I'}}}),
                                 "arena", &why),
            why);
  const std::shared_ptr<void> menus = hooks.start({.files = &path, .console = &con});
  CHECK(menus != nullptr);
  const auto said = [&con](std::string_view words) {
    for (const std::string& line : con.output())
      if (line.find(words) != std::string::npos) return true;
    return false;
  };
  CHECK(said("the test menus are here"));
  CHECK(said("The mod's own menus are shown."));
  hooks.open(menus.get(), false);
  ge::ui::DrawList list;
  list.begin(800, 600);
  hooks.draw(menus.get(), list, 800, 600, 1.0);  // started again at the window's size
  CHECK(hooks.update(menus.get(), ge::ui::MenuInput{.up = true}, 0.016));  // still up
  // The key's click (down and up: two), by its name in the sound folder, taken once.
  std::vector<std::string> heard;
  hooks.take_sounds(menus.get(), heard);
  CHECK(heard.size() == 2 && !heard.empty() && heard[0] == "misc/menu1.wav");
  hooks.take_sounds(menus.get(), heard);
  CHECK(heard.empty());
  // The broken module: the reason told, and no menus (our own pages show).
  cc::SearchPath broken;
  CHECK_MSG(ge::vfs::add_archive(&broken.vfs, "mod.pk3",
                                 ge::vfs::write_stored_zip({{"vm/ui.qvm", test_module(6, true)}}),
                                 "arena", &why),
            why);
  CHECK(hooks.start({.files = &broken, .console = &con}) == nullptr);
  CHECK(said("The mod's own menus stopped"));
}

// The cursor a mod's menus draw is where the window's pointer is, wherever it was before: on pages
// kept 4:3 in the middle of a wide window, and on pages stretched over it.
TEST(a_mods_cursor_follows_the_windows_pointer) {
  namespace cc = ge::classic::content;
  const shooters_edge::menu::HostedMenus& hooks = client::q3_hosted_menus();
  for (const float cursor_wide : {32.0F, 48.0F}) {
    ge::console::Console con;
    cc::SearchPath path;
    std::string why;
    CHECK_MSG(
        ge::vfs::add_archive(&path.vfs, "mod.pk3",
                             ge::vfs::write_stored_zip(
                                 {{"vm/ui.qvm", test_module(6, false, false, "", cursor_wide)}}),
                             "arena", &why),
        why);
    const std::shared_ptr<void> menus = hooks.start({.files = &path, .console = &con});
    CHECK(menus != nullptr);
    hooks.open(menus.get(), false);
    ge::ui::DrawList list;
    list.begin(1200, 600);
    hooks.draw(menus.get(), list, 1200, 600, 1.0);
    const auto at = [&](float x, float y) {
      ge::ui::MenuInput in;
      in.pointer_x = x, in.pointer_y = y, in.pointer_moved = true;
      hooks.update(menus.get(), in, 0.016);
      const auto told = [&con](std::string_view name) {
        const ge::console::Cvar* c = con.cvars().find(name);
        return c != nullptr ? c->number : -1;
      };
      return std::pair(told("test_x"), told("test_y"));
    };
    const bool stretched = cursor_wide > 32;
    CHECK(at(600, 300) == std::pair(320.0, 240.0));  // the first motion: already in the middle
    CHECK(at(300, 0) == std::pair(stretched ? 160.0 : 80.0, 0.0));
    CHECK(at(1200, 600) == std::pair(640.0, 480.0));
    hooks.open(menus.get(), false);
    CHECK(at(600, 150) == std::pair(320.0, 120.0));
  }
}

TEST(a_mods_list_of_servers_is_our_server_browser) {
  namespace cc = ge::classic::content;
  const shooters_edge::menu::HostedMenus& hooks = client::q3_hosted_menus();
  for (const char* line : {"localservers\n", "globalservers 0 68\n"}) {
    ge::console::Console con;
    int opened = 0;
    con.add_command("menu_servers", "",
                    [&](ge::console::Console&, const ge::console::Args&) { ++opened; });
    cc::SearchPath path;
    std::string why;
    CHECK_MSG(ge::vfs::add_archive(
                  &path.vfs, "mod.pk3",
                  ge::vfs::write_stored_zip({{"vm/ui.qvm", test_module(6, false, false, line)}}),
                  "arena", &why),
              why);
    const std::shared_ptr<void> menus = hooks.start({.files = &path, .console = &con});
    CHECK(menus != nullptr);
    hooks.open(menus.get(), false);
    ge::ui::DrawList list;
    list.begin(640, 480);
    hooks.draw(menus.get(), list, 640, 480, 1.0);
    con.run();
    CHECK(opened == 1);
  }
}

// A sound the files lack is warned of and gets handle 0, which plays the game's default sound;
// one the files hold gets its own handle.
TEST(a_missing_sound_is_warned_of_and_plays_the_default) {
  client::Q3ScreenModule m;
  client::Q3CgameFrame frame;
  m.out = &frame;
  m.has = [](std::string_view name) { return name == "sound/misc/menu1.wav"; };
  const int32_t here =
      client::q3screen::name_handle(m, client::Q3CgameName::sound, "sound/misc/menu1.wav");
  CHECK(here == 1);
  CHECK(client::q3screen::name_handle(m, client::Q3CgameName::sound, "sound/mod/gone.wav") == 0);
  CHECK(frame.printed == "^3WARNING: could not find sound/mod/gone.wav - using default\n");
  CHECK(client::q3screen::name_of(m, client::Q3CgameName::sound, 0) == client::kQ3DefaultSound);
  CHECK(client::q3screen::name_of(m, client::Q3CgameName::picture, 0).empty());
  m.out = nullptr;
}
