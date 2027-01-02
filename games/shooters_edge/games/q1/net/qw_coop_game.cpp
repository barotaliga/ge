// The dedicated coop server (qw_coop_game.hpp).
//
// ge:summary The dedicated coop server: the campaign, its companions, the door, the status
// ge:keywords dedicated-coop coop-server sv_coop campaign status
// ge:skill net shooter
// ge:test tests/shooters_edge_coop_server_test.cpp
#include "shooters_edge/games/q1/net/qw_coop_game.hpp"

#include <algorithm>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

#include "shooter/server.hpp"
#include "shooters_edge/classic/coop.hpp"
#include "shooters_edge/classic/glyph_caption.hpp"
#include "shooters_edge/games/q1/client/qw_adapter.hpp"
#include "shooters_edge/games/q1/net/qw_coop.hpp"
#include "shooters_edge/games/q1/net/qw_game.hpp"
#include "shooters_edge/profiles/game_profile.hpp"

namespace shooters_edge::net {

namespace {

namespace gs = ge::server;
namespace cl = shooters_edge::client;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;

std::string rule(const gs::ServerConfig& c, const char* name, const char* fallback) {
  const auto it = c.rules.find(name);
  return it == c.rules.end() || it->second.empty() ? std::string(fallback) : it->second;
}

// The classic remix is a match's: a server that asks for it over the campaign is told it is not on.
void say_no_remix(CoopGame& g, const gs::ServerConfig& now, bool was_on) {
  if (was_on || std::atoi(rule(now, "cr_enabled", "0").c_str()) == 0) return;
  g.said.emplace_back(
      "Classic remix plays in matches only: this co-op campaign stays the game's own. Set sv_coop "
      "0 "
      "for a remixed match.");
}

// The map `name` read into `g.next`: from the folder, else the supply.
bool read_ahead(void* ctx, const std::string& name, std::string& error) {
  CoopGame& g = *static_cast<CoopGame*>(ctx);
  if (g.supply != nullptr) {
    g.next = g.supply(name);
    if (!g.next) error = "There is no map called " + name + ".";
  } else {
    g.next = cl::load_named_map(g.files, name, error);
  }
  if (!g.next) g.said.push_back(error);
  return g.next != nullptr;
}

// The campaign's map loader.
bool load_map(void* ctx, const std::string& name, sv::MapSpec& out, std::string& error) {
  CoopGame& g = *static_cast<CoopGame*>(ctx);
  if ((!g.next || g.next->name != name) && !read_ahead(ctx, name, error)) return false;
  g.map = std::move(g.next);
  out = g.map->spec;
  return true;
}

// The campaign moved maps: the map's sets.
void entered(CoopGame& g) {
  if (g.entered == g.campaign.history.size() || !g.campaign.server) return;
  g.entered = g.campaign.history.size();
  if (g.map && g.map->from_file) sv::use_map_sets(*g.campaign.server, g.map->bsp);
}

}  // namespace

CoopGame::~CoopGame() {
  if (door != nullptr) qw_coop().close(door);
  campaign.server = {};  // its views into the map go before the map does
}

bool coop_asked(const gs::ServerConfig& c) {
  return std::atoi(rule(c, "sv_coop", "0").c_str()) != 0;
}

std::string coop_hint(const gs::ServerConfig& c) {
  const bool meant = std::atoi(rule(c, "coop", "0").c_str()) != 0 ||
                     std::atoi(rule(c, "deathmatch", "1").c_str()) == 0;
  if (!meant || coop_asked(c)) return {};
  return "This is a match, with no monsters: deathmatch and coop don't start the campaign here. "
         "To play it together, set sv_coop to 1 and start the server again.";
}

std::unique_ptr<CoopGame> coop_open(const gs::ServerConfig& c, std::string& error,
                                    const ge::quakec::Progs* program, CoopMapSupply supply) {
  auto g = std::make_unique<CoopGame>();
  g->settings = c;
  g->seed = c.seed;
  g->supply = supply;
  say_no_remix(*g, c, false);
  g->program = program;
  const bool start_map = c.map.empty() || c.map == "arena";  // the default: the profile's start
  g->first_map = start_map ? std::string("start") : c.map;
  bool registered = false;
  if (program == nullptr) {
    if (!cl::open_game_dir(c.root, kGameFolder, g->files, error)) return nullptr;
    if (!cl::load_programs(cl::qw_adapter(), g->files, "", g->content, error)) return nullptr;
    if (g->content.campaign == nullptr) {
      error = "sv_coop: the game folder " + g->files.folder +
              " holds no single-player program. Put the game's packs there (--root), or "
              "set sv_coop 0 for a match.";
      return nullptr;
    }
    g->program = g->content.campaign;
    registered = g->content.registered;
    if (start_map) g->first_map = g->content.first_map;
  }
  sv::CampaignOptions co;
  co.server.seed = c.seed;
  co.server.loop.max_edicts = 1024;
  co.server.loop.maxclients = cl::kPartyMost + 1;  // eight players: what a browser reads
  co.load = load_map;
  co.read_ahead = read_ahead;
  co.load_ctx = g.get();
  co.server.model_bounds = &cl::search_path_model_bounds;
  co.server.model_ctx = &g->files;
  co.server.localized = cl::localized_text(g->files);
  co.registered = registered;
  co.episodes = g->content.episodes;
  co.settings = {"deathmatch 0",
                 "coop 1",
                 "skill " + rule(c, "skill", "1"),
                 "sv_friendlyfire " + rule(c, "sv_friendlyfire", "0"),
                 "sv_friendlyfire_push " + rule(c, "sv_friendlyfire_push", "0"),
                 "sv_episodes_in_order " + rule(c, "sv_episodes_in_order", "0"),
                 "sv_episodes_done " + rule(c, "sv_episodes_done", "0")};
  for (const ge::classic::CoopSetting& s : ge::classic::kCoopSettings)  // both games' (coop.hpp)
    co.settings.push_back(std::string(s.name) + " " + rule(c, s.name, s.fallback));
  if (c.cheats != 0 || rule(c, "cheats", "0") == "1") co.settings.emplace_back("sv_cheats 1");
  if (!sv::campaign_new_game(g->campaign, *g->program, co, g->first_map, error)) return nullptr;
  g->entered = g->campaign.history.size();
  if (g->map && g->map->from_file) sv::use_map_sets(*g->campaign.server, g->map->bsp);
  return g;
}

bool coop_serve(CoopGame& g, ge::net::Transport& port, std::string& error) {
  const cl::CampaignDoor& d = qw_coop();
  g.door = d.open(&g.campaign, port, g.settings.hostname, g.seed, cl::kPartyMost + 1, nullptr,
                  nullptr, error);
  return g.door != nullptr && qw_coop_settings(g.door, g.settings, error);
}

bool coop_configured(CoopGame& g, const ge::server::ServerConfig& c, std::string& error) {
  if (g.door != nullptr && !qw_coop_settings(g.door, c, error)) return false;
  if (c.cheats != g.settings.cheats && g.campaign.server)
    g.campaign.server.console(c.cheats != 0 ? "sv_cheats 1" : "sv_cheats 0");
  say_no_remix(g, c, std::atoi(rule(g.settings, "cr_enabled", "0").c_str()) != 0);
  g.settings = c;
  return true;
}

void coop_frame(CoopGame& g) {
  if (!g.campaign.server) return;
  std::string error;
  if (!sv::campaign_frame(g.campaign, nullptr, 0, error)) {
    g.failed = error;
    return;
  }
  if (!g.campaign.server) return;
  sv::RulesCommon& now = *g.campaign.server;
  now.out.all.clear();
  for (auto& one : now.out.one) one.clear();
  sv::clear_frame(now.out);
  entered(g);
}

void coop_net_frame(CoopGame& g, int64_t now_us) {
  if (!g.campaign.server || g.door == nullptr) return;
  std::string error;
  if (!qw_coop().frame(g.door, nullptr, 0, now_us, error)) {
    g.failed = error;
    return;
  }
  entered(g);
}

int coop_seated(const CoopGame& g) { return g.door != nullptr ? qw_coop().joined(g.door) : 0; }

uint64_t coop_hash(const CoopGame& g) {
  return g.campaign.server ? sh::server_hash(g.campaign.server->sv) : 0;
}

bool coop_console(CoopGame& g, const std::string& line) {
  std::string answer;
  if (g.door != nullptr && qw_coop().admin(g.door, line, answer)) {
    for (size_t at = 0; at < answer.size();) {
      const size_t end = std::min(answer.find('\n', at), answer.size());
      g.said.push_back(answer.substr(at, end - at));
      at = end + 1;
    }
    return true;
  }
  if (!g.campaign.server) return false;
  const size_t before = g.campaign.server->console.size();
  if (g.campaign.server.console(line)) return true;
  g.campaign.server->console.resize(before);  // its own "Unknown command": the caller says so
  return false;
}

void coop_console_lines(CoopGame& g, std::vector<std::string>& out) {
  for (std::string& line : g.said) out.push_back(std::move(line));
  g.said.clear();
  if (!g.campaign.server) return;
  const std::vector<std::string>& lines = g.campaign.server->console;
  if (g.told_map != g.campaign.history.size() || g.told > lines.size()) {
    g.told_map = g.campaign.history.size();
    g.told = 0;
  }
  for (; g.told < lines.size(); g.told++) out.push_back(ge::classic::plain_log(lines[g.told]));
}

std::string coop_status(const CoopGame& g) {
  std::string out = "map=" + (g.campaign.server ? g.campaign.server->map_name : std::string("-"));
  if (!g.failed.empty()) out += " (no change: " + g.failed + ")";
  const ge::console::Cvar* skill =
      g.campaign.server ? g.campaign.server->cvars.find("skill") : nullptr;
  out += " coop=1 skill=" + (skill ? skill->value : std::string("?"));
  out += " joined=" + std::to_string(g.door != nullptr ? qw_coop().joined(g.door) : 0);
  if (g.door == nullptr) out += " offline";
  return out;
}

}  // namespace shooters_edge::net
