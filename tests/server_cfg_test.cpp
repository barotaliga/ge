// engine/server/config: a server's settings in layers. On one fixture (a base game, two mods, a
// profile in two of them, the command line, the server's console): a mod's server.cfg overrides
// only what it sets, the higher mod over the lower, the profile's winning copy over both, the
// command line over all, the console last; each value's file and line kept, and what it
// overrode; a mistake named at its file and line; a missing profile refused with where it looked.
//
// ge:summary Test: server.cfg in layers: base, mods, a profile, the command line, --explain
// ge:keywords test server-cfg layers base mod profile command-line explain history
// ge:skill net testing
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
#include "server/config.hpp"
#include "server/main.hpp"
#include "server/sample.hpp"

using namespace ge::server;

namespace {

using Files = std::map<std::string, std::string>;

const Files& fixture() {
  static const Files f = {
      {"base/server.cfg",
       "// the base game's\n"
       "sv_hostname \"Edge Base\"\n"
       "sv_maxclients 16\n"
       "sv_description \"the base game\"\n"
       "sv_motd \"welcome\"\n"},
      {"base/duel.cfg", "sv_maxclients 4\n"},
      {"arena/server.cfg", "sv_hostname \"Arena Night\"\nsv_map dm3\n"},
      {"arena/duel.cfg", "sv_maxclients 2\nsv_description \"one on one\"\n"},
      {"ctf/server.cfg", "sv_maxclients 16\nsv_maprotation \"ctf1 ctf2\"\n"},
  };
  return f;
}

void serve(ge::console::Console& con, const Files& files) {
  con.set_files(
      [&files](std::string_view name, std::string& out) {
        const auto it = files.find(std::string(name));
        if (it == files.end()) return false;
        out = it->second;
        return true;
      },
      [](std::string_view, std::string_view) { return false; });
}

// The `explain` line of `name` (its leading words up to the end of the line), or "".
std::string line_of(const std::string& text, const std::string& name) {
  size_t at = 0;
  while (at < text.size()) {
    const size_t end = text.find('\n', at);
    const std::string row = text.substr(at, end - at);
    if (row.compare(0, name.size() + 1, name + " ") == 0) return row;
    if (end == std::string::npos) break;
    at = end + 1;
  }
  return "";
}

// The row with its runs of spaces closed to one, so the test does not pin the column widths.
std::string squeezed(const std::string& row) {
  std::string out;
  for (char ch : row)
    if (ch != ' ' || out.empty() || out.back() != ' ') out += ch;
  return out;
}

struct Run {
  ge::console::Console con{true};
  ServerConfig config;
  ServerCfg cfg;
  std::string error;
  bool ok = false;
};

void configure(Run& r, const std::vector<std::string>& args, const Files& files = fixture()) {
  serve(r.con, files);
  r.ok = server_configure(r.con, args, r.config, r.cfg, sample_game(), r.error);
}

}  // namespace

TEST(server_cfg_layers_base_mods_profile_command_line) {
  Run r;
  configure(r, {"--mod=arena,ctf", "--cfg=duel", "--name=Friday"});
  CHECK(r.ok);
  CHECK(r.error.empty());
  CHECK(r.cfg.read == (std::vector<std::string>{"base/server.cfg", "arena/server.cfg",
                                                "ctf/server.cfg", "arena/duel.cfg"}));
  CHECK(r.config.hostname == "Friday");         // the command line over arena's
  CHECK(r.config.maxclients == 2);              // arena's profile over ctf and the base
  CHECK(r.config.description == "one on one");  // the profile over the base
  CHECK(r.config.motd == "welcome");            // only the base set it
  CHECK(r.config.map == "dm3");                 // the lower mod, untouched by the higher
  CHECK(r.config.maprotation == "ctf1 ctf2");   // the higher mod alone
  CHECK(r.config.mod == "arena,ctf");           // what it was started with
  CHECK(r.config.visibility == "lan");          // nobody set it
}

// How a dedicated server has always been started, and what an operator's cfg says.
TEST(server_cfg_map_names_the_map_the_server_starts_on) {
  for (const char* word : {"+map", "map"}) {
    Run r;
    configure(r, {word, "dm6", "+set", "sv_maxclients", "5"});
    CHECK_MSG(r.ok, r.error);
    CHECK_MSG(r.config.map == "dm6" && r.config.maxclients == 5, r.config.map);
    CHECK(!r.con.has_command("map"));  // the game's own word may take the name
  }
  Run r;
  configure(r, {}, {{"base/server.cfg", "sv_maxclients 5\nmap dm4\n"}});
  CHECK_MSG(r.ok && r.config.map == "dm4", r.error);
  Run none;
  configure(none, {"+map"});
  CHECK(!none.ok && none.error.find("map needs a name") != std::string::npos);
}

TEST(server_cfg_mod_overrides_only_what_it_sets) {
  Run r;
  configure(r, {"--mod=arena"});
  CHECK(r.ok);
  CHECK(r.config.hostname == "Arena Night");
  CHECK(r.config.maxclients == 16);
  CHECK(r.config.description == "the base game");
  CHECK(r.config.map == "dm3");
  Run base;
  configure(base, {});
  CHECK(base.config.hostname == "Edge Base");
  CHECK(base.config.map == "ring");  // the game's default
}

TEST(server_cfg_a_mod_switch_reads_the_layers_again_and_the_command_line_still_wins) {
  Run r;
  configure(r, {"--mod=arena", "--maxclients=12", "+set sv_motd \"tonight\""});
  CHECK(r.ok);
  CHECK(r.config.map == "dm3" && r.config.hostname == "Arena Night");
  // To ctf: arena's map and name leave with it; ctf's rotation comes; the flags still win.
  CHECK_MSG(server_switch_mods(r.con, r.cfg, r.config, {"ctf"}, r.error), r.error);
  CHECK(r.cfg.read == (std::vector<std::string>{"base/server.cfg", "ctf/server.cfg"}));
  CHECK(r.config.mod == "ctf");
  CHECK_MSG(r.config.map == "ring", r.config.map);  // arena's dm3 gone, the game's default back
  CHECK(r.config.hostname == "Edge Base");
  CHECK(r.config.maprotation == "ctf1 ctf2");
  CHECK(r.config.maxclients == 12);   // the command line over ctf's 16
  CHECK(r.config.motd == "tonight");  // a +command too
  // Back to the base game alone.
  CHECK(server_switch_mods(r.con, r.cfg, r.config, {}, r.error));
  CHECK(r.config.mod.empty() && r.config.maprotation.empty());
  CHECK(r.cfg.read == (std::vector<std::string>{"base/server.cfg"}));
  // A mod whose cfg refuses keeps the mods it had.
  Files bad = fixture();
  bad["broken/server.cfg"] = "sv_hostnam \"typo\"\n";
  Run b;
  configure(b, {"--mod=arena"}, bad);
  CHECK(b.ok);
  CHECK(!server_switch_mods(b.con, b.cfg, b.config, {"broken"}, b.error));
  CHECK_MSG(b.error.find("broken/server.cfg:1") != std::string::npos, b.error);
  CHECK_MSG(b.error.find("the mods stay arena") != std::string::npos, b.error);
  CHECK(b.config.mod == "arena" && b.config.hostname == "Arena Night");
}

TEST(server_cfg_explain_names_file_line_and_what_it_overrode) {
  Run r;
  configure(r, {"--mod=arena,ctf", "--cfg=duel", "--name=Friday"});
  CHECK(r.ok);
  r.con.execute("sv_motd \"tonight: duels\"");
  const std::string text = explain(r.con, r.cfg);
  CHECK(squeezed(line_of(text, "sv_hostname")) ==
        "sv_hostname \"Friday\" command line (over arena/server.cfg:1 \"Arena Night\")");
  CHECK(squeezed(line_of(text, "sv_maxclients")) ==
        "sv_maxclients \"2\" arena/duel.cfg:1 (over ctf/server.cfg:1 \"16\")");
  CHECK(
      squeezed(line_of(text, "sv_description")) ==
      "sv_description \"one on one\" arena/duel.cfg:2 (over base/server.cfg:4 \"the base game\")");
  CHECK(squeezed(line_of(text, "sv_motd")) ==
        "sv_motd \"tonight: duels\" console (over base/server.cfg:5 \"welcome\")");
  CHECK(squeezed(line_of(text, "sv_map")) ==
        "sv_map \"dm3\" arena/server.cfg:2 (over the fallback \"ring\")");
  CHECK(squeezed(line_of(text, "sv_visibility")) == "sv_visibility \"lan\" fallback");
  CHECK(squeezed(line_of(text, "sv_mod")) == "sv_mod \"arena,ctf\" --mod (over the fallback \"\")");
  // The same value set again still moves the owner: ctf owns 16 over the base's 16.
  const std::vector<ValueSource>& h = r.cfg.history.at("sv_maxclients");
  CHECK(h.size() == 3);
  CHECK(h[0].layer == Layer::base && h[1].layer == Layer::mod && h[2].layer == Layer::profile);
  CHECK(h[1].file == "ctf/server.cfg" && h[1].value == "16");
  // A prefix narrows it.
  const std::string net = explain(r.con, r.cfg, "net_");
  CHECK(!line_of(net, "net_port").empty());
  CHECK(line_of(net, "sv_hostname").empty());
}

TEST(server_cfg_refusals_name_where_and_next) {
  {
    Files f = fixture();
    f["ctf/server.cfg"] = "sv_maxclients 16\nsv_hostnam \"typo\"\n";
    Run r;
    configure(r, {"--mod=arena,ctf"}, f);
    CHECK(!r.ok);
    CHECK(r.error.find("ctf/server.cfg:2") != std::string::npos);
  }
  {
    Run r;
    configure(r, {"--mod=ctf", "--cfg=sniper"});
    CHECK(!r.ok);
    CHECK(r.error.find("profile 'sniper': no sniper.cfg in ctf, base") != std::string::npos);
    CHECK(r.error.find("Check the name") != std::string::npos);
  }
  {
    // sv_mod is the command line's to say: a cfg cannot change which cfgs were read.
    Files f = fixture();
    f["base/server.cfg"] = "sv_mod other\n";
    Run r;
    configure(r, {}, f);
    CHECK(!r.ok);
    CHECK(r.error.find("base/server.cfg:1") != std::string::npos);
  }
}

TEST(server_cfg_missing_files_are_skipped) {
  Run r;
  configure(r, {"--mod=nothing_here"}, Files{});
  CHECK(r.ok);
  CHECK(r.cfg.read.empty());
  CHECK(r.config.hostname == "server");
  CHECK(squeezed(line_of(explain(r.con, r.cfg), "sv_hostname")) ==
        "sv_hostname \"server\" fallback");
}

TEST(server_cfg_a_meta_cvar_fills_what_no_layer_set_and_explain_names_it) {
  // A meta declared in the base, switched on by a mod; the base's own value and the console's
  // keep theirs whatever the order (console/cvar.hpp § META-CVARS).
  const Files files = {
      {"base/server.cfg",
       "macro sv_quick 0 \"\" 1 \"sv_countdown 2; sv_intermission 3; sv_timeout 30\"\n"
       "sv_timeout 40\n"},
      {"arena/server.cfg", "sv_quick 1\n"},
  };
  Run r;
  configure(r, {"--mod=arena"}, files);
  CHECK_MSG(r.ok, r.error);
  r.con.execute("sv_intermission 9");
  std::string text = explain(r.con, r.cfg);
  CHECK_MSG(squeezed(line_of(text, "sv_countdown")) ==
                "sv_countdown \"2\" sv_quick 1 (over the fallback \"5\")",
            line_of(text, "sv_countdown"));
  CHECK(squeezed(line_of(text, "sv_timeout")) ==
        "sv_timeout \"40\" base/server.cfg:2 (over the fallback \"65\")");
  CHECK(squeezed(line_of(text, "sv_intermission")) ==
        "sv_intermission \"9\" console (over the fallback \"0\")");
  CHECK(r.config.countdown_s == 2 && r.config.timeout_s == 40 && r.config.intermission_s == 9);
  // Off: what it set goes back to the layers under it; the rest stays.
  r.con.execute("sv_quick 0");
  text = explain(r.con, r.cfg);
  CHECK(squeezed(line_of(text, "sv_countdown")) == "sv_countdown \"5\" fallback");
  CHECK(r.config.countdown_s == 5 && r.config.timeout_s == 40 && r.config.intermission_s == 9);
}

TEST(server_cfg_a_ports_own_file_overrides_server_cfg_and_the_command_line_still_wins) {
  // servers/<port>.cfg, the base game's then each mod's, after server.cfg and a profile.
  Files f = fixture();
  f["base/servers/27500.cfg"] = "sv_hostname \"Edge Duel\"\nsv_maxclients 2\n";
  f["arena/servers/27500.cfg"] = "sv_map dm6\n";
  f["base/servers/27501.cfg"] = "sv_hostname \"Edge FFA\"\n";
  Run r;
  configure(r, {"--port=27500", "--mod=arena", "--cfg=duel", "--motd=hi"}, f);
  CHECK_MSG(r.ok, r.error);
  CHECK(r.cfg.read ==
        (std::vector<std::string>{"base/server.cfg", "arena/server.cfg", "arena/duel.cfg",
                                  "base/servers/27500.cfg", "arena/servers/27500.cfg"}));
  CHECK(r.config.port == 27500);
  CHECK(r.config.hostname == "Edge Duel");  // the port's over arena's server.cfg
  CHECK(r.config.maxclients == 2);
  CHECK(r.config.map == "dm6");                 // the mod's port file over the mod's server.cfg
  CHECK(r.config.description == "one on one");  // only the profile set it
  CHECK(r.config.motd == "hi");                 // the command line over every file
  const std::string text = explain(r.con, r.cfg);
  CHECK_MSG(squeezed(line_of(text, "sv_hostname")) ==
                "sv_hostname \"Edge Duel\" base/servers/27500.cfg:1 (over arena/server.cfg:1 "
                "\"Arena Night\")",
            line_of(text, "sv_hostname"));
  CHECK(r.cfg.history.at("sv_map").back().layer == Layer::port);
  CHECK(std::string(layer_name(Layer::port)) == "port");
  // Another port reads its own file and none of 27500's.
  Run other;
  configure(other, {"--port=27501"}, f);
  CHECK(other.ok);
  CHECK(other.config.hostname == "Edge FFA" && other.config.maxclients == 16);
  // The command line's port spelled as a setting counts too, and a mod switch reads it again.
  Run set;
  configure(set, {"--mod=arena", "+set sv_port 27500"}, f);
  CHECK(set.ok);
  CHECK(set.config.hostname == "Edge Duel" && set.config.map == "dm6");
  CHECK(server_switch_mods(set.con, set.cfg, set.config, {}, set.error));
  CHECK(set.config.hostname == "Edge Duel" && set.config.map == "ring");
}

TEST(server_cfg_the_port_server_cfg_sets_picks_the_ports_file) {
  // No port on the command line: the one the files before set (or the game's default).
  Files f;
  f["base/server.cfg"] = "net_port 27555\n";
  f["base/servers/27555.cfg"] = "sv_hostname \"from 27555\"\n";
  f["base/servers/27600.cfg"] = "sv_hostname \"from the default\"\n";
  Run r;
  configure(r, {}, f);
  CHECK(r.ok);
  CHECK(r.config.hostname == "from 27555");
  f.erase("base/server.cfg");
  Run d;
  configure(d, {}, f);
  CHECK(d.ok);
  CHECK(d.config.hostname == "from the default");  // the sample game's 27600
}

// A game in a folder of the player's own (`--keep`): the server.cfg, a mod's and the port's file
// beside the game are read, then ours over each; `exec` finds ours first and theirs still; the
// console writes into ours; a mod switch keeps both.
TEST(server_cfg_a_second_folder_is_read_after_the_players_and_written_to) {
  namespace fs = std::filesystem;
  const fs::path top = fs::temp_directory_path() / "ge_server_cfg_keep";
  std::error_code ec;
  fs::remove_all(top, ec);
  const fs::path root = top / "game", keep = top / "game" / "se";
  const auto write = [](const fs::path& p, const std::string& text) {
    fs::create_directories(p.parent_path());
    std::ofstream(p, std::ios::binary) << text;
  };
  write(root / "base" / "server.cfg",
        "sv_hostname theirs\nsv_motd theirs\nsv_maxclients 6\nexec both.cfg\nexec lone.cfg\n");
  write(root / "base" / "both.cfg", "sv_description theirs\n");
  write(root / "base" / "lone.cfg", "sv_admin theirs\n");
  write(root / "base" / "servers" / "27650.cfg", "sv_maxclients 8\nsv_map theirs\n");
  write(root / "arena" / "server.cfg", "sv_motd arena\n");
  write(keep / "base" / "server.cfg", "sv_hostname ours\n");
  write(keep / "base" / "both.cfg", "sv_description ours\n");
  write(keep / "base" / "servers" / "27650.cfg", "sv_map ours\n");
  write(keep / "arena" / "server.cfg", "sv_password ours\n");
  const auto value = [](Run& r, const char* name) { return r.con.cvars().find(name)->value; };
  const auto both = [&](Run& r) {
    r.ok = server_configure(r.con,
                            {"--root=" + root.string(), "--keep=" + keep.string(), "--port=27650"},
                            r.config, r.cfg, sample_game(), r.error);
  };
  Run r;
  both(r);
  CHECK_MSG(r.ok, r.error);
  CHECK(value(r, "sv_hostname") == "ours" && r.config.motd == "theirs");
  CHECK(value(r, "sv_description") == "ours" && value(r, "sv_admin") == "theirs");
  CHECK(value(r, "sv_maxclients") == "8" && value(r, "sv_map") == "ours");
  CHECK(r.cfg.read.size() == 4);
  // `explain` tells the two files apart.
  const std::string row = line_of(explain(r.con, r.cfg), "sv_hostname");
  const size_t ours = row.find("game/se/base/server.cfg:1");
  const size_t theirs = row.find("game/base/server.cfg:1");
  CHECK_MSG(ours != std::string::npos && theirs != std::string::npos && ours < theirs, row);
  CHECK(kept_dir(r.config, "base") == keep / "base");
  CHECK(r.con.write_file("bans.cfg", "x\n"));
  CHECK(fs::exists(keep / "bans.cfg") && !fs::exists(root / "bans.cfg"));
  // A mod's pair, and both folders still there after the switch.
  CHECK_MSG(server_switch_mods(r.con, r.cfg, r.config, {"arena"}, r.error), r.error);
  CHECK(value(r, "sv_motd") == "arena" && value(r, "sv_password") == "ours");
  CHECK(value(r, "sv_hostname") == "ours");
  // No file of the player's, or none of ours: the other alone.
  fs::remove(root / "base" / "server.cfg");
  Run mine;
  both(mine);
  CHECK_MSG(mine.ok && value(mine, "sv_hostname") == "ours", mine.error);
  // The same folder named twice is one.
  Run one;
  one.ok = server_configure(one.con, {"--root=" + keep.string(), "--keep=" + keep.string()},
                            one.config, one.cfg, sample_game(), one.error);
  CHECK(one.ok && one.config.keep.empty() && one.cfg.read.size() == 1);
  CHECK(kept_dir(one.config, "base") == keep / "base");
  fs::remove_all(top, ec);
}
