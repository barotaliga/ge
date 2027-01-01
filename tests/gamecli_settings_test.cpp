// The game CLI's settings: the cvar catalog written and read back, the player's config changed
// through it (clamped, refused by tier, saved as the game saves it), and a dedicated server's
// server.cfg rewritten line by line.
//
// ge:summary Tests the game CLI's settings: the catalog, config.cfg set/get/reset, server.cfg
// ge:keywords test gamecli catalog catalog_text read_catalog settings-set settings-get
// ge:keywords settings-reset server-set server-settings config-cfg json-write series-config
// ge:skill agent-interface testing
#include <filesystem>
#include <fstream>
#include <sstream>

#include "check.hpp"
#include "cli/game/gamecli.hpp"
#include "console/catalog.hpp"
#include "console/cfg.hpp"
#include "core/json_read.hpp"
#include "core/json_write.hpp"
#include "temp_dir.hpp"

namespace fs = std::filesystem;
using namespace ge::console;
namespace gc = ge::gamecli;

namespace {

fs::path fresh(const char* name) {
  const fs::path p = fs::temp_directory_path() / name;
  std::error_code ec;
  fs::remove_all(p, ec);
  fs::create_directories(p, ec);
  return p;
}

std::string slurp(const fs::path& p) {
  std::ifstream f(p, std::ios::binary);
  std::ostringstream s;
  s << f.rdbuf();
  return s.str();
}

void write(const fs::path& p, const std::string& text) {
  fs::create_directories(p.parent_path());
  std::ofstream(p, std::ios::binary) << text;
}

// The game's settings as a game registers them.
void game_cvars(Cvars& v) {
  v.add({.name = "sensitivity",
         .fallback = "3",
         .flags = kArchive,
         .help = "mouse speed",
         .kind = CvarKind::number,
         .min = 0.1,
         .max = 20,
         .values = "0.1..20: that much (3 the default)"});
  v.add({.name = "name",
         .fallback = "player",
         .flags = kArchive | kUserInfo,
         .help = "your name\tin the game",
         .kind = CvarKind::text});
  v.add({.name = "cl_run",
         .fallback = "1",
         .flags = kArchive,
         .help = "always run",
         .kind = CvarKind::boolean});
  v.add({.name = "sv_gravity",
         .fallback = "800",
         .flags = kServer | kServerInfo,
         .help = "the fall",
         .kind = CvarKind::integer,
         .min = 0,
         .max = 4000});
}

fs::path g_settings;  // the toy game's settings folder, set by each test
fs::path g_series;    // a series' one config ("": none)
fs::path g_own;       // the game's own config ("": none)
fs::path g_first;     // a config read before them all ("": none)
fs::path g_keep;      // where the servers keep what they write ("": the install)

bool toy_locate(const gc::Ctx&, gc::Places& out, std::string&) {
  out.install = g_settings.parent_path().string();
  out.keep = g_keep.string();
  out.settings = g_settings.string();
  out.series = g_series.string();
  out.own = g_own.string();
  if (!g_first.empty()) out.first = {g_first.string()};
  out.logs = (g_settings.parent_path() / "logs").string();
  out.state = (g_settings.parent_path() / "state").string();
  return true;
}

gc::Spec toy() {
  gc::Spec s;
  s.game = "toy";
  s.title = "Toy";
  s.cli = "toy_cli";
  s.locate = toy_locate;
  return s;
}

int run(const gc::Spec& s, const std::vector<std::string>& args, std::string& out) {
  return gc::run(s, args, out, ".");
}

// A settings folder holding the toy game's catalog and a config.
fs::path with_catalog(const char* name) {
  const fs::path root = fresh(name);
  g_settings = root / "settings";
  g_series.clear();
  g_own.clear();
  g_first.clear();
  g_keep.clear();
  Cvars v;
  game_cvars(v);
  write(g_settings / kCatalogFile, catalog_text(v));
  write(g_settings / kConfigFile,
        "unbindall\nbind w +forward\nseta sensitivity \"5\"\nseta name \"Ann\"\n");
  return root;
}

}  // namespace

TEST(catalog_round_trip) {
  Cvars a;
  game_cvars(a);
  a.set("made", "1", Source::local, true, kArchive);  // created: left out
  const std::string text = catalog_text(a);
  CHECK(text.find("made") == std::string::npos);
  std::vector<CatalogEntry> got;
  std::string error;
  CHECK_MSG(read_catalog(text, got, error), error);
  CHECK(got.size() + 1 == a.size());  // all but the created one
  Cvars b;
  add_catalog(b, got);
  for (const char* n : {"sensitivity", "name", "cl_run", "sv_gravity"}) {
    const Cvar* x = a.find(n);
    const Cvar* y = b.find(n);
    CHECK(y != nullptr);
    if (x == nullptr || y == nullptr) continue;
    CHECK(x->fallback == y->fallback);
    CHECK(x->flags == y->flags);
    CHECK(x->kind == y->kind);
    CHECK_BITS(y->min, x->min);
    CHECK_BITS(y->max, x->max);
  }
  CHECK(b.find("name")->help == "your name in the game");  // the tab kept on its line
  CHECK(b.find("sensitivity")->values == "0.1..20: that much (3 the default)");
  // A catalog written before the values (seven fields) still reads, with none.
  CHECK_MSG(read_catalog("cl_run\tboolean\tA.......\t1\t-\t-\talways run\n", got, error), error);
  CHECK(got.size() == 1 && got[0].values.empty());
  // A damaged line is refused with its number.
  CHECK(!read_catalog("// head\nsensitivity\tnumber\n", got, error));
  CHECK(error.find("line 2") != std::string::npos);
  CHECK(!read_catalog("x\tcolour\tA.......\t1\t-\t-\thelp\n", got, error));
}

TEST(json_write_escapes) {
  CHECK(ge::core::json_str("a\"b\\c\n") == "\"a\\\"b\\\\c\\n\"");
  CHECK(ge::core::json_obj({{"k", ge::core::json_num(3)}}) == "{\"k\":3}");
}

TEST(settings_set_get_reset) {
  const fs::path root = with_catalog("ge_gamecli_settings");
  const gc::Spec s = toy();
  std::string out;
  CHECK(run(s, {"settings", "set", "sensitivity", "4.5"}, out) == 0);
  std::string cfg = slurp(g_settings / kConfigFile);
  CHECK_MSG(cfg.find("\nsensitivity \"4.5\"") != std::string::npos, cfg);
  CHECK(cfg.find("bind w \"+forward\"") != std::string::npos ||
        cfg.find("bind w +forward") != std::string::npos);
  CHECK(cfg.find("\nseta name \"Ann\"") != std::string::npos);  // the rest kept
  // Clamped to the range, as the game would.
  CHECK(run(s, {"settings", "set", "sensitivity", "99", "--json"}, out) == 0);
  ge::core::FlatJson j;
  std::string error;
  CHECK_MSG(ge::core::read_flat(out, j, error), error + out);
  CHECK(j["result.value"].text == "20");
  CHECK(j["result.before"].text == "4.5");
  // get: the row.
  CHECK(run(s, {"settings", "get", "sensitivity", "--json"}, out) == 0);
  CHECK(ge::core::read_flat(out, j, error));
  CHECK(j["result.value"].text == "20");
  CHECK(j["result.default"].text == "3");
  CHECK(j["result.tier"].text == "player");
  CHECK(j["result.help"].text == "mouse speed");
  // Refusals: an unknown name (the nearest named), a server's setting, a usage error.
  CHECK(run(s, {"settings", "set", "sensitivty", "2"}, out) == 1);
  CHECK(out.find("sensitivity") != std::string::npos);
  CHECK(run(s, {"settings", "set", "sv_gravity", "100", "--json"}, out) == 1);
  CHECK(ge::core::read_flat(out, j, error));
  CHECK(j["ok"].boolean == false);
  CHECK(j["next"].text.find("server set sv_gravity") != std::string::npos);
  CHECK(run(s, {"settings", "set", "sensitivity"}, out) == 2);
  // A word for a number is refused, never read as 0 and clamped; the value stays as it was.
  CHECK(run(s, {"settings", "set", "sensitivity", "abc", "--json"}, out) == 2);
  CHECK(ge::core::read_flat(out, j, error));
  CHECK(j["error"].text.find("takes a number") != std::string::npos);
  CHECK(run(s, {"settings", "get", "sensitivity", "--json"}, out) == 0);
  CHECK(ge::core::read_flat(out, j, error));
  CHECK(j["result.value"].text == "20");
  // list --changed: the two moved off their defaults.
  CHECK(run(s, {"settings", "list", "--changed", "--json"}, out) == 0);
  CHECK(ge::core::read_flat(out, j, error, true));
  CHECK(j.count("result.settings.1.name") == 1 && j.count("result.settings.2.name") == 0);
  // reset: back to the default, and autoexec.cfg named when it sets it too.
  write(g_settings / kAutoexecFile, "sensitivity 7\n");
  CHECK(run(s, {"settings", "reset", "sensitivity", "--json"}, out) == 0);
  CHECK(ge::core::read_flat(out, j, error));
  CHECK(j["result.value"].text == "3");
  CHECK(j["next"].text.find("autoexec.cfg") != std::string::npos);
  ge::test::clear_dir(root);
}

TEST(settings_without_a_catalog) {
  const fs::path root = fresh("ge_gamecli_nocatalog");
  g_settings = root / "settings";
  const gc::Spec s = toy();
  std::string out;
  // No catalog and no config: the value is kept unchecked, and the answer says so.
  CHECK(run(s, {"settings", "set", "anything", "on", "--json"}, out) == 0);
  CHECK(out.find("\"checked\":false") != std::string::npos);
  CHECK(slurp(g_settings / kConfigFile).find("seta anything \"on\"") != std::string::npos);
  CHECK(run(s, {"settings", "get", "anything"}, out) == 0);
  ge::test::clear_dir(root);
}

namespace {

void* no_create(const ge::server::ServerConfig&, std::string&) { return nullptr; }

constexpr ge::server::GameRule kRules[] = {{"fraglimit", "frags that end a match"}};

}  // namespace

TEST(server_settings_and_set) {
  const fs::path root = with_catalog("ge_gamecli_server");
  ge::server::ServerGame game;
  game.binary = "toy_server";
  game.title = "Toy";
  game.base_dir = "base";
  game.default_map = "start";
  game.rules = kRules;
  game.rule_count = 1;
  game.create = no_create;
  gc::Spec s = toy();
  s.server_game = &game;
  write(root / "base" / kServerFile,
        "// the base\nsv_hostname \"Old\"\nset fraglimit 30\nsv_maxclients 6\n");
  std::string out;
  CHECK_MSG(run(s, {"server", "settings", "sv_host", "--json"}, out) == 0, out);
  ge::core::FlatJson j;
  std::string error;
  CHECK(ge::core::read_flat(out, j, error, true));
  CHECK(j["result.settings.0.value"].text == "Old");
  CHECK(j["result.settings.0.from"].text.find("server.cfg:2") != std::string::npos);
  // Each line rewritten in place; a new one added at the end; the rest kept.
  CHECK(run(s, {"server", "set", "sv_hostname", "Friday frags"}, out) == 0);
  CHECK(run(s, {"server", "set", "fraglimit", "50"}, out) == 0);
  CHECK(run(s, {"server", "set", "sv_motd", "hi"}, out) == 0);
  CHECK(run(s, {"server", "set", "sv_maxclients", "many"}, out) == 2);  // a word for a number
  const std::string cfg = slurp(root / "base" / kServerFile);
  CHECK_MSG(cfg ==
                "// the base\nsv_hostname \"Friday frags\"\nfraglimit \"50\"\nsv_maxclients 6\n"
                "sv_motd \"hi\"\n",
            cfg);
  CHECK(run(s, {"server", "set", "sensitivity", "2"}, out) == 1);  // a player's, not the server's
  CHECK(run(s, {"server", "set", "sv_motd", "a\"b"}, out) == 2);
  // The game keeps what its servers write in a folder of ours: the install's server.cfg is read and
  // left alone, ours is written and wins, and a hosted server is told of it.
  g_keep = root / "se";
  CHECK_MSG(run(s, {"server", "set", "sv_hostname", "Kept"}, out) == 0, out);
  CHECK(slurp(root / "base" / kServerFile) == cfg);
  CHECK(slurp(g_keep / "base" / kServerFile) == "sv_hostname \"Kept\"\n");
  CHECK(run(s, {"server", "settings", "sv_host", "--json"}, out) == 0);
  CHECK(ge::core::read_flat(out, j, error, true));
  CHECK(j["result.settings.0.value"].text == "Kept");
  CHECK_MSG(run(s, {"server", "settings", "sv_motd"}, out) == 0 && out.find("\"hi\"") < out.size(),
            out);
  CHECK_MSG(run(s, {"server", "check"}, out) == 0 && out.find("set only") < out.size(), out);
  s.server = "toy_server";
  CHECK_MSG(run(s, {"host", "--dedicated", "--dry-run"}, out) == 0, out);
  CHECK_MSG(out.find("--keep=" + fs::absolute(g_keep).string()) != std::string::npos, out);
  ge::test::clear_dir(root);
}

TEST(settings_check_and_format) {
  const fs::path root = with_catalog("ge_gamecli_cfg_tidy");
  gc::Spec s = toy();
  write(g_settings / kConfigFile,
        "seta sensitivity \"50\"\nsensitvity 4\nbind w +forward\ncl_run 1\n");
  std::string out;
  CHECK_MSG(run(s, {"settings", "check", "--json"}, out) == 1, out);
  ge::core::FlatJson j;
  std::string error;
  CHECK_MSG(ge::core::read_flat(out, j, error, true), error);
  CHECK(j["result.findings.0.line"].text == "1");
  CHECK(j["result.findings.0.next"].text.find("0.1..20") != std::string::npos);
  CHECK(j["result.findings.1.next"].text.find("did you mean 'sensitivity'") != std::string::npos);
  // Formatted pretty and written: the same settings, in sections, a fixed order, commented.
  CHECK_MSG(run(s, {"settings", "format", "--pretty", "--write"}, out) == 0, out);
  const std::string cfg = slurp(g_settings / kConfigFile);
  CHECK_MSG(cfg.find("cl_run           \"1\"  // Always run. (Default: 1).\n") != std::string::npos,
            cfg);  // aligned, the help beside
  CHECK(cfg.find("seta sensitivity \"50\" // Mouse speed.") != std::string::npos);
  CHECK(cfg.find("\n\n// BINDS - ") != std::string::npos);
  CHECK_MSG(run(s, {"settings", "format", "--pretty", "--json"}, out) == 0, out);
  CHECK(out.find("\"changed\":false") != std::string::npos);
  // --defaults: the player's other settings too, each at its default; only with --pretty.
  CHECK_MSG(run(s, {"settings", "format", "--pretty", "--defaults"}, out) == 0, out);
  CHECK_MSG(out.find("seta sensitivity \"50\" ") != std::string::npos, out);
  CHECK(out.size() > cfg.size());
  CHECK(run(s, {"settings", "format", "--defaults"}, out) == 2);
  ge::test::clear_dir(root);
}

// `settings import`: a classic config read through the game's layer (`Spec::add_game_layer`) and
// written in our names, printed or saved to a new file (never over the one it read).
void toy_layer(const gc::Ctx&, ge::console::Console& con) {
  con.cvars().add_scaled_synonym("m_speed", "sensitivity", 10);
  con.cvars().add_synonym("cl_alwaysrun", "cl_run");
}

TEST(settings_import_writes_a_classic_config_in_our_names) {
  const fs::path root = with_catalog("ge_gamecli_import");
  gc::Spec s = toy();
  s.add_game_layer = toy_layer;
  const fs::path old = root / "old.cfg";
  write(old, "bind w +forward\nseta m_speed 45\ncl_alwaysrun 0\nseta name \"Ann\"\n");
  std::string out;
  CHECK_MSG(run(s, {"settings", "import", old.string()}, out) == 0, out);
  CHECK_MSG(out.find("seta sensitivity \"4.5\"\ncl_run \"0\"\n") != std::string::npos, out);
  const fs::path made = root / "ours.cfg";
  CHECK_MSG(
      run(s, {"settings", "import", old.string(), "--write=" + made.string(), "--json"}, out) == 0,
      out);
  CHECK_MSG(out.find("-> sensitivity") != std::string::npos, out);
  CHECK(slurp(made).find("cl_run \"0\"") != std::string::npos);
  CHECK(slurp(old).find("m_speed") != std::string::npos);  // the original left alone
  CHECK(run(s, {"settings", "import", old.string(), "--write=" + old.string()}, out) == 2);
  CHECK(run(s, {"settings", "import"}, out) == 2);
  ge::test::clear_dir(root);
}

// A game of a series: the series' one config read first, the game's own file over it; a change to
// a name the game's file sets goes there, any other to the series'.
TEST(settings_of_a_series_go_to_the_series_config_or_the_games_own) {
  const fs::path root = with_catalog("ge_gamecli_series");
  g_series = root / "data" / "settings" / kConfigFile;
  write(g_series, "unbindall\nbind w +forward\nseta sensitivity \"5\"\nseta cl_run \"0\"\n");
  write(g_settings / kConfigFile, "seta cl_run \"1\"\n");  // the game's own meaning
  const gc::Spec s = toy();
  std::string out;
  CHECK(run(s, {"settings", "get", "cl_run", "--json"}, out) == 0);
  CHECK_MSG(out.find("\"value\":\"1\"") != std::string::npos, out);
  CHECK(run(s, {"settings", "set", "sensitivity", "4"}, out) == 0);
  CHECK_MSG(out.find(g_series.string()) != std::string::npos, out);
  std::string series = slurp(g_series), own = slurp(g_settings / kConfigFile);
  CHECK_MSG(series.find("\nsensitivity \"4\"") != std::string::npos, series);
  CHECK(series.find("seta cl_run \"0\"") != std::string::npos);  // the series' own value
  CHECK(series.find("bind w") != std::string::npos);
  CHECK_MSG(own == "seta cl_run \"1\"\n", own);  // the other file not written at all
  CHECK(run(s, {"settings", "set", "cl_run", "0"}, out) == 0);
  own = slurp(g_settings / kConfigFile);
  CHECK_MSG(own == "cl_run \"0\"\n", own);
  // Back to the default: written there, since without the line the series' value would stand.
  CHECK(run(s, {"settings", "reset", "cl_run"}, out) == 0);
  own = slurp(g_settings / kConfigFile);
  CHECK_MSG(own == "cl_run \"1\"\n", own);
  // The game's own config, over both: read, and changed where it names the setting.
  g_own = root / "data" / "config.toy.cfg";
  write(g_own, "sensitivity \"9\"\n");
  CHECK(run(s, {"settings", "get", "sensitivity", "--json"}, out) == 0);
  CHECK_MSG(out.find("\"value\":\"9\"") != std::string::npos, out);
  CHECK(run(s, {"settings", "set", "sensitivity", "8"}, out) == 0);
  CHECK(slurp(g_own) == "sensitivity \"8\"\n");
  CHECK(slurp(g_series) == series);
  // The check reads every one of them.
  write(g_series, series + "sensitvity 4\n");
  CHECK(run(s, {"settings", "check", "--json"}, out) == 1);
  CHECK_MSG(out.find("sensitvity") != std::string::npos, out);
  CHECK_MSG(out.find("config.toy.cfg") != std::string::npos, out);
  g_series.clear();
  g_own.clear();
  ge::test::clear_dir(root);
}

// A config read before the others: its value shows until a later one sets the name, and a change
// goes to a later one, the file itself left as it was.
TEST(settings_of_a_config_read_first_are_shown_and_never_written) {
  const fs::path root = with_catalog("ge_gamecli_first");
  g_first = root / "games" / "toy.cfg";
  write(g_first, "cl_run \"0\"\nsensitivity \"2\"\n");
  const gc::Spec s = toy();
  std::string out;
  CHECK(run(s, {"settings", "get", "cl_run", "--json"}, out) == 0);
  CHECK_MSG(out.find("\"value\":\"0\"") != std::string::npos, out);
  CHECK(run(s, {"settings", "get", "sensitivity", "--json"}, out) == 0);
  CHECK_MSG(out.find("\"value\":\"5\"") != std::string::npos, out);  // config.cfg wins
  CHECK(run(s, {"settings", "reset", "cl_run"}, out) == 0);
  CHECK(slurp(g_settings / kConfigFile).find("cl_run \"1\"") != std::string::npos);
  CHECK(slurp(g_first) == "cl_run \"0\"\nsensitivity \"2\"\n");
  g_first.clear();
  ge::test::clear_dir(root);
}

// Only the one setting changes: the binds, a line another tier refuses, a line nothing here
// knows, comments and spacing all come back as they were.
TEST(settings_set_leaves_every_other_byte_alone) {
  const fs::path root = with_catalog("ge_gamecli_one_line");
  const std::string head =
      "// mine\nbind  w +forward\nseta sv_gravity \"200\"  // the server's\n\n";
  const std::string tail =
      "game_only_word 1 2\nseta name \"Ann\"\nalias a \"b;  c\"";  // no last break
  write(g_settings / kConfigFile, head + "seta sensitivity \"5\" // slow\n" + tail);
  const gc::Spec s = toy();
  std::string out;
  CHECK(run(s, {"settings", "set", "sensitivity", "6"}, out) == 0);
  std::string cfg = slurp(g_settings / kConfigFile);
  CHECK_MSG(cfg == head + "sensitivity \"6\" // slow\n" + tail, cfg);
  CHECK(run(s, {"settings", "reset", "sensitivity"}, out) == 0);
  cfg = slurp(g_settings / kConfigFile);
  CHECK_MSG(cfg == head + tail, cfg);
  CHECK(run(s, {"settings", "set", "cl_run", "off"}, out) == 0);
  cfg = slurp(g_settings / kConfigFile);
  CHECK_MSG(cfg == head + tail + "\ncl_run \"0\"\n", cfg);
  ge::test::clear_dir(root);
}

// The game's own spellings reach their settings, and a word that is no value is refused.
TEST(settings_by_the_games_names_and_values_refused) {
  const fs::path root = with_catalog("ge_gamecli_names");
  gc::Spec s = toy();
  s.add_game_layer = toy_layer;
  s.add_cvars = [](Console& con) {
    con.cvars().add({.name = "hud_style",
                     .fallback = "classic",
                     .flags = kArchive,
                     .help = "The status bar's look.",
                     .kind = CvarKind::text,
                     .values = "classic, compact: that look (classic the default)"});
  };
  std::string out;
  CHECK_MSG(run(s, {"settings", "set", "m_speed", "45"}, out) == 0, out);
  CHECK(out.find("m_speed: \"50\" -> \"45\"") != std::string::npos);
  std::string cfg = slurp(g_settings / kConfigFile);
  CHECK_MSG(cfg.find("\nsensitivity \"4.5\"\n") != std::string::npos, cfg);
  CHECK(run(s, {"settings", "get", "cl_alwaysrun"}, out) == 0);
  CHECK(run(s, {"settings", "set", "cl_run", "maybe"}, out) == 2);
  CHECK(run(s, {"settings", "set", "hud_style", "nosuch"}, out) == 2);
  CHECK(run(s, {"settings", "set", "hud_style", "compact"}, out) == 0);
  CHECK(run(s, {"settings", "set", "m_speed", "fast"}, out) != 0);
  const std::string after = slurp(g_settings / kConfigFile);
  CHECK_MSG(after == cfg + "hud_style \"compact\"\n", after);
  ge::test::clear_dir(root);
}

// A CLI that serves several games: the server's settings go to the game the command names.
TEST(server_set_writes_the_named_games_server_cfg) {
  const fs::path root = with_catalog("ge_gamecli_server_of");
  gc::Spec s = toy();
  s.server = "toy_server";
  s.server_game_of = [](const gc::Ctx&) -> const ge::server::ServerGame* {
    static ge::server::ServerGame game;
    game.binary = "toy_server";
    game.title = "Toy two";
    game.base_dir = "two";
    game.default_map = "start";
    game.default_port = 27910;
    game.create = no_create;
    return &game;
  };
  std::string out;
  CHECK_MSG(run(s, {"server", "set", "sv_motd", "hi"}, out) == 0, out);
  CHECK(slurp(root / "two" / kServerFile) == "sv_motd \"hi\"\n");
  // Its dedicated server is hosted on that game's own port, the window's on the CLI's.
  CHECK_MSG(run(s, {"host", "--dedicated", "--dry-run"}, out) == 0, out);
  CHECK_MSG(out.find("27910") != std::string::npos, out);
  ge::test::clear_dir(root);
}

// ... and a running server is asked in the named game's protocol, on its port.
TEST(a_server_is_asked_as_the_named_games) {
  const fs::path root = with_catalog("ge_gamecli_asks_of");
  gc::Spec s = toy();
  std::string out;
  CHECK(run(s, {"rcon", "127.0.0.1", "status"}, out) == 1);
  CHECK_MSG(out.find("has no remote console") != std::string::npos, out);
  s.asks_of = [](const gc::Ctx&) {
    gc::Asks two;
    two.default_port = 27910;
    two.rcon = [](std::string_view, std::string_view, uint8_t*, size_t) -> size_t { return 0; };
    two.read_rcon = [](const uint8_t*, size_t, std::string&) { return false; };
    return two;
  };
  CHECK(run(s, {"server", "info"}, out) == 2);
  CHECK_MSG(out.find("192.168.1.20:27910") != std::string::npos, out);
  CHECK(run(s, {"rcon", "127.0.0.1", "status"}, out) == 1);
  CHECK_MSG(out.find("no remote console password") != std::string::npos, out);
  ge::test::clear_dir(root);
}

TEST(one_game_alone_is_changed_where_games_share_a_config) {
  with_catalog("ge_gamecli_one_game");
  gc::Spec s = toy();
  std::string out;
  CHECK(run(s, {"settings", "set", "sensitivity", "5", "--one-game"}, out) == 2);
  s.add_game_layer = [](const gc::Ctx&, Console& c) { c.cvars().set_scope("q1"); };
  CHECK(run(s, {"settings", "set", "sensitivity", "5"}, out) == 0);
  CHECK_MSG(out.find("every game here reads this config") != std::string::npos, out);
  CHECK(run(s, {"settings", "set", "sensitivity", "7", "--one-game"}, out) == 0);
  CHECK_MSG(out.find("every game here") == std::string::npos, out);
  const std::string text = slurp(g_settings / "config.cfg");
  CHECK_MSG(text.find("q1:sensitivity \"7\"") != std::string::npos, text);
  CHECK_MSG(text.find("sensitivity \"5\"") != std::string::npos, text);
  CHECK(run(s, {"settings", "get", "sensitivity"}, out) == 0);
  CHECK_MSG(out.find("\"7\"") != std::string::npos, out);
  CHECK(run(s, {"settings", "reset", "sensitivity", "--one-game"}, out) == 0);
  CHECK(slurp(g_settings / "config.cfg").find("q1:") == std::string::npos);
  CHECK(run(s, {"settings", "get", "sensitivity"}, out) == 0);
  CHECK_MSG(out.find("\"5\"") != std::string::npos, out);
}
