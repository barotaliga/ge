// Classic remix on a dedicated server (M18u13c): `sesv` reads the cr_ settings as its rules and
// the other game's install from its fs_basedir_<id>, plays the other game's map on its own rules
// wearing the other game's things, and tells every client the remix in its server info.
//
// ge:summary Tests classic remix on a dedicated server: cr_ rules, fs_basedir_<id>, the server info
// ge:keywords test remix dedicated-server sesv fs_basedir fs_basegame remix_rules open_server_remix
// ge:skill shooter testing
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "bsp/write.hpp"
#include "check.hpp"
#include "net/sim_network.hpp"
#include "net/status.hpp"
#include "server/main.hpp"
#include "server/server.hpp"
#include "shooter/hull.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/remix/remix_dedicated.hpp"
#include "shooters_edge/games/q1/net/qw_client.hpp"
#include "shooters_edge/games/q1/net/qw_game.hpp"
#include "shooters_edge/games/q1/net/qw_game_internal.hpp"
#include "shooters_edge/games/q2/net/q2_game.hpp"
#include "shooters_edge/games/q2/net/q2_game_internal.hpp"
#include "temp_dir.hpp"
#include "vfs/pak.hpp"

namespace cl = shooters_edge::client;
namespace se = shooters_edge::net;
namespace br = ge::bsp;
namespace fs = std::filesystem;
namespace gs = ge::server;
namespace gn = ge::net;

namespace {

using Files = std::vector<std::pair<std::string, std::vector<uint8_t>>>;

void write_pack(const fs::path& p, const Files& files) {
  std::vector<uint8_t> b;
  std::string error;
  CHECK_MSG(ge::vfs::write_pak(files, &b, &error), error);
  fs::create_directories(p.parent_path());
  std::ofstream f(p, std::ios::binary);
  f.write(reinterpret_cast<const char*>(b.data()), static_cast<std::streamsize>(b.size()));
}

// A floor with a start on it, in the family of brushes.
std::vector<uint8_t> brush_hall() {
  br::BrushWorld world;
  world.models.resize(1);
  const float lo[3] = {-512, -512, -16}, hi[3] = {512, 512, 0};
  world.models[0].push_back(br::box_brush(lo, hi, ge::shooter::kSqSolid, "world/floor"));
  br::Entity start;
  start.pairs = {{"classname", "info_player_deathmatch"}, {"origin", "0 0 24"}};
  world.entities.push_back(start);
  std::vector<uint8_t> bsp;
  std::string error;
  CHECK_MSG(br::write_brush_world(world, &bsp, &error), error);
  return bsp;
}

// The classic family's sample map.
std::vector<uint8_t> hull_halls() {
  std::vector<uint8_t> bsp;
  std::string error;
  CHECK_MSG(br::write_bsp(br::sample_fixture(), br::Family::v29, &bsp, &error), error);
  return bsp;
}

// Two full installs side by side: Quake's (`halls` its own map) and Quake II's (`q2hall`).
struct Installs {
  fs::path root = fs::temp_directory_path() / "ge_se_remix_dedicated";
  fs::path q1 = root / "quake", q2 = root / "quake2";
  Installs() {
    ge::test::clear_dir(root);
    const ge::classic::content::Profile& one = ge::classic::content::q1_profile();
    const ge::classic::content::Profile* two = ge::classic::content::find_profile("q2");
    CHECK(two != nullptr);
    write_pack(q1 / one.base_dir / "pak0.pak", {{"maps/halls.bsp", hull_halls()}});
    write_pack(q1 / one.base_dir / "pak1.pak", {{std::string(one.full_game), {1}}});
    if (two == nullptr) return;
    write_pack(q2 / two->base_dir / "pak0.pak",
               {{"maps/q2hall.bsp", brush_hall()}, {std::string(two->full_game), brush_hall()}});
  }
  ~Installs() { fs::remove_all(root); }
};

}  // namespace

// Every cr_ setting a server takes explains itself, the player's own cr_menu left out, with the
// game served and each game's install; the window's defaults hold for a rule left unset.
TEST(the_server_takes_every_cr_setting_but_the_menu) {
  bool basegame = false, basedir = false, items = false, menu = false;
  for (const gs::GameRule& r : cl::remix_rules()) {
    CHECK_MSG(r.help != nullptr && r.values != nullptr, r.name);
    basegame = basegame || std::string(r.name) == "fs_basegame";
    basedir = basedir || std::string(r.name) == "fs_basedir_q2";
    items = items || std::string(r.name) == "cr_items";
    menu = menu || std::string(r.name) == "cr_menu";
  }
  CHECK(basegame && basedir && items && !menu);
  CHECK(cl::is_remix_rule("cr_physics") && !cl::is_remix_rule("fraglimit"));
  const cl::RemixSettings s = cl::remix_of_rules({{"cr_enabled", "1"}, {"cr_items", "q2"}});
  CHECK(s.enabled && s.items == "q2" && s.expansions && s.balance.strong_min == 1);
  CHECK(!cl::remix_of_rules({}).enabled);
}

// Off, with the reason in the game's words, until the other game's fs_basedir_<id> names its full
// game; the served game's own setting is not the other's.
TEST(the_server_s_remix_says_why_it_stays_off) {
  const Installs in;
  cl::RemixFiles r;
  std::map<std::string, std::string> rules = {{"cr_enabled", "1"}};
  const std::string q1 = in.q1.string(), base(ge::classic::content::q1_profile().base_dir);
  CHECK(cl::open_server_remix(r, {}, "q1", q1, base, false).empty());
  std::string line = cl::open_server_remix(r, rules, "q1", q1, base, false);
  CHECK_MSG(!r.state.on && line.find("fs_basedir") != std::string::npos, line);
  rules["fs_basedir_q1"] = q1;  // the served game's own install: still no other game
  line = cl::open_server_remix(r, rules, "q1", q1, base, false);
  CHECK_MSG(!r.state.on && line.find("other classic game") != std::string::npos, line);
  // Shooter's Edge's own items (`cr_items se`) need no other: told, and in the rules.
  rules["cr_items"] = "se";
  line = cl::open_server_remix(r, rules, "q1", q1, base, false);
  CHECK_MSG(!r.state.on && r.ours != nullptr && line.find("Shooter's Edge's") != std::string::npos,
            line);
  const std::vector<std::string> ours = cl::server_remix_lines(r);
  CHECK(std::find(ours.begin(), ours.end(), "serverinfo cr_items se") != ours.end());
  CHECK(std::find(ours.begin(), ours.end(), "set arsenal_by_row 1") != ours.end());
  rules.erase("cr_items");
  rules["fs_basedir_q2"] = in.q1.string();  // not Quake II
  line = cl::open_server_remix(r, rules, "q1", q1, base, false);
  CHECK_MSG(!r.state.on && line.find("fs_basedir_q2") != std::string::npos, line);
  rules["fs_basedir_q2"] = in.q2.string();
  rules["cr_items"] = "q2";
  line = cl::open_server_remix(r, rules, "q1", q1, base, false);
  CHECK_MSG(r.state.on && r.state.other == "q2" && r.worn != nullptr, line);
  const std::vector<std::string> lines = cl::server_remix_lines(r);
  bool told = false;
  for (const std::string& l : lines) told = told || l == "serverinfo cr_items q2";
  CHECK(told);
}

// The rules a window hands the server it starts are that server's remix, as its player set it.
TEST(a_window_s_remix_is_the_server_s_it_starts) {
  const Installs in;
  ge::console::Cvars window{true};
  cl::RemixSettings mine;
  cl::bind_remix(window, &mine);
  window.set("cr_enabled", "1", ge::console::Source::local);
  window.set("cr_items", "q2", ge::console::Source::local);
  window.set("cr_physics", "q2", ge::console::Source::local);
  const std::vector<cl::KnownGame> games = {{"q1", in.q1.string(), cl::Edition::full},
                                            {"q2", in.q2.string(), cl::Edition::full}};
  std::map<std::string, std::string> rules;
  for (const auto& [name, value] : cl::hosted_remix(window, "q1", games)) {
    CHECK_MSG(cl::is_remix_rule(name), name);
    rules[name] = value;
  }
  CHECK(!rules.contains("cr_menu") && !rules.contains("fs_basedir_q1"));
  CHECK(rules["fs_basedir_q2"] == in.q2.string());
  cl::RemixFiles r;
  const std::string base(ge::classic::content::q1_profile().base_dir);
  const std::string line = cl::open_server_remix(r, rules, "q1", in.q1.string(), base, false);
  CHECK_MSG(r.state.on && r.worn != nullptr && r.physics != nullptr, line);
}

// QuakeWorld's server plays Quake II's map on Quake's rules with Quake II's weapons, and a client
// joining reads the remix from the server info.
TEST(sesv_plays_the_other_game_s_map_and_tells_its_remix) {
  const Installs in;
  gs::ServerConfig c;
  c.hostname = "Remix Night";
  c.map = "q2hall";
  c.maxclients = 8;
  c.seed = 1;
  c.root = in.q1.string();
  c.rules = {{"cr_enabled", "1"}, {"cr_items", "q2"}, {"fs_basedir_q2", in.q2.string()}};
  gn::LinkConditions lan;
  gn::SimNetwork net = gn::make_sim_network(c.seed, lan);
  gn::Transport server_port, client_port;
  gn::open_sim_transport(server_port, net, gn::sim_address(0, 27500));
  gn::open_sim_transport(client_port, net, gn::sim_address(1, 27001));
  gs::Server s;
  std::string error;
  CHECK_MSG(gs::server_open(s, se::qw_game(), c, &server_port, nullptr, error), error);
  if (s.state == nullptr) return;
  CHECK_MSG(gs::server_status(s).find("map=q2hall") != std::string::npos, gs::server_status(s));
  std::vector<std::string> said;
  s.game->console_lines(s.state, said);
  bool on = false;
  for (const std::string& l : said) on = on || l.find("Classic remix is on") != std::string::npos;
  CHECK(on);
  se::QwClientEnd client;
  se::ClientConfig cc;
  cc.name = "visitor";
  cc.files = {"skins/base.pcx"};
  se::client_start(client, client_port, gn::sim_address(0, 27500), cc, 0);
  for (int f = 0; f < 400 && client.serverinfo.empty(); f++) {
    gn::sim_advance(net, s.now_us);
    se::client_tick(client, s.now_us);
    gs::server_frame(s);
  }
  CHECK_MSG(client.serverinfo.find("\\cr_enabled\\1") != std::string::npos, client.serverinfo);
  CHECK_MSG(client.serverinfo.find("\\cr_items\\q2") != std::string::npos, client.serverinfo);
  gs::server_close(s);
}

// Quake II's server plays Quake's map on Quake II's rules, its cells made brushes; the remix is
// told, and without it the map is none of Quake II's.
TEST(sesv_q2_plays_quake_s_map_on_quake_ii_s_rules) {
  const Installs in;
  gs::ServerConfig c;
  c.map = "halls";
  c.maxclients = 4;
  c.seed = 1;
  c.root = in.q2.string();
  gs::Server off;
  std::string error;
  CHECK(!gs::server_open(off, se::q2_game(), c, nullptr, nullptr, error));
  c.rules = {{"cr_enabled", "1"}, {"cr_items", "q1"}, {"fs_basedir_q1", in.q1.string()}};
  gs::Server s;
  error.clear();
  CHECK_MSG(gs::server_open(s, se::q2_game(), c, nullptr, nullptr, error), error);
  if (s.state == nullptr) return;
  gn::Status st;
  s.game->fill_status(s.state, st);
  CHECK_MSG(st.map == "halls", st.map);
  for (int f = 0; f < 20; f++) gs::server_frame(s);
  gs::server_close(s);
}

namespace {

// The value of a setting the running rules hold.
std::string held(const ge::console::Cvars& cvars, const char* name) {
  const ge::console::Cvar* v = cvars.find(name);
  return v != nullptr ? v->value : "missing";
}

bool any(const std::vector<std::string>& lines, const char* part) {
  for (const std::string& l : lines)
    if (l.find(part) != std::string::npos) return true;
  return false;
}

}  // namespace

// The cr_ rules typed while Quake's server runs: the movement at once and back again, the items
// with the next map, each said; the other game's map plays from then on.
TEST(cr_rules_typed_on_a_running_quake_server_take_effect) {
  namespace qw = shooters_edge::net::detail::qw_game;
  const Installs in;
  gs::ServerConfig c;
  c.map = "halls";
  c.maxclients = 4;
  c.seed = 1;
  c.root = in.q1.string();
  c.rules = {{"fs_basedir_q2", in.q2.string()}};
  gn::SimNetwork net = gn::make_sim_network(1, gn::LinkConditions{});
  gn::Transport port;
  gn::open_sim_transport(port, net, gn::sim_address(0, 27500));
  gs::Server s;
  std::string error;
  CHECK_MSG(gs::server_open(s, se::qw_game(), c, &port, nullptr, error), error);
  if (s.state == nullptr) return;
  qw::Game& g = qw::of(s.state);
  std::vector<std::string> said;
  const auto take = [&](const char* rule, const char* value) {
    c.rules[rule] = value;
    said.clear();
    se::qw_game().console_lines(s.state, said);
    said.clear();
    CHECK_MSG(qw::configured(s.state, c, error), error);
    se::qw_game().console_lines(s.state, said);
  };
  const std::string own_speed = held(g.rules->cvars, "sv_maxspeed");
  take("cr_enabled", "1");
  CHECK(any(said, "Classic remix is on"));
  take("cr_physics", "q2");
  CHECK_MSG(held(g.rules->cvars, "sv_maxspeed") == "300", held(g.rules->cvars, "sv_maxspeed"));
  take("cr_items", "q2");
  CHECK(any(said, "cr_items takes effect on the next map") && g.remix.worn == nullptr);
  CHECK(se::qw_game().console(s.state, "map q2hall"));
  for (int f = 0; f < 20; f++) gs::server_frame(s);
  CHECK(g.map->name == "q2hall" && g.remix.worn != nullptr);
  CHECK(held(g.rules->cvars, "sv_maxspeed") == "300");
  take("cr_physics", "");
  CHECK_MSG(held(g.rules->cvars, "sv_maxspeed") == own_speed, held(g.rules->cvars, "sv_maxspeed"));
  // Off: this map goes on with its items, the next is the game's own.
  take("cr_enabled", "0");
  CHECK(se::qw_game().console(s.state, "map halls"));
  for (int f = 0; f < 20; f++) gs::server_frame(s);
  CHECK(g.map->name == "halls" && g.remix.worn == nullptr && !g.remix.state.on);
  gs::server_close(s);
}

// The same on Quake II's server, whose rules live through its maps.
TEST(cr_rules_typed_on_a_running_quake_ii_server_take_effect) {
  namespace q2 = shooters_edge::net::detail::q2_game;
  const Installs in;
  gs::ServerConfig c;
  c.map = "q2hall";
  c.maxclients = 4;
  c.seed = 1;
  c.root = in.q2.string();
  c.rules = {{"fs_basedir_q1", in.q1.string()}};
  gn::SimNetwork net = gn::make_sim_network(1, gn::LinkConditions{});
  gn::Transport port;
  gn::open_sim_transport(port, net, gn::sim_address(0, 27910));
  gs::Server s;
  std::string error;
  CHECK_MSG(gs::server_open(s, se::q2_game(), c, &port, nullptr, error), error);
  if (s.state == nullptr) return;
  q2::Game& g = *static_cast<q2::Game*>(s.state);
  const auto take = [&](const char* rule, const char* value) {
    c.rules[rule] = value;
    CHECK_MSG(q2::configured(s.state, c, error), error);
  };
  take("cr_enabled", "1");
  take("cr_physics", "q1");
  CHECK(held(g.rules->cvars, "sv_physics") == "q1");
  take("cr_items", "q1");
  CHECK(g.remix.looks == nullptr && g.remix.arms == nullptr);
  CHECK(se::q2_game().console(s.state, "map halls"));
  for (int f = 0; f < 20; f++) gs::server_frame(s);
  CHECK(g.map->name == "halls" && g.remix.wears_items());
  CHECK(held(g.rules->cvars, "sv_wear") == "q1" && held(g.rules->cvars, "sv_physics") == "q1");
  take("cr_enabled", "0");
  CHECK(held(g.rules->cvars, "sv_physics").empty());
  CHECK(se::q2_game().console(s.state, "map q2hall"));
  for (int f = 0; f < 20; f++) gs::server_frame(s);
  CHECK(g.map->name == "q2hall" && !g.remix.wears_items());
  CHECK(held(g.rules->cvars, "sv_wear").empty());
  gs::server_close(s);
}
