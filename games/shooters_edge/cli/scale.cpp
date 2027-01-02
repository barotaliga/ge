// The player CLI's servers on demand (scale.hpp).
//
// ge:summary secli scale, scale init and scale check, defined
// ge:keywords secli scale init check status scaling-cfg scaling-state on-demand hosting
// ge:skill shooter agent-interface
// ge:test tests/shooters_edge_cli_scale_test.cpp
#include "shooters_edge/cli/scale.hpp"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#include "core/json_tree.hpp"
#include "core/json_write.hpp"
#include "core/replace_file.hpp"
#include "net/shared_servers.hpp"
#include "server/scale_config.hpp"
#include "server/scale_run.hpp"
#include "shooters_edge/cli/spec_internal.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/net/scale_games.hpp"

namespace shooters_edge::cli {
namespace {

namespace fs = std::filesystem;
namespace gc = ge::gamecli;
namespace gs = ge::server;
using ge::core::json_arr;
using ge::core::json_num;
using ge::core::json_obj;
using ge::core::json_str;
using ge::core::JsonNode;
using namespace detail::spec;

constexpr double kFreshS = 30;  // the state is written every second or so; older: its program died

// The file named, else the one `sesv --scale` reads by itself.
std::string cfg_of(const gc::Ctx& ctx) {
  if (!ctx.words.empty()) return ctx.words[0];
  return (ge::net::shared_servers_folder(data_folder(ctx)) / "scaling.cfg").string();
}

const gs::ServerGame* scaled() {
  const net::NetModule* m = net::home_net_module();
  return m != nullptr ? &net::scaled_server_game(m->server_game()) : nullptr;
}

std::string start_words(const std::string& cfg) { return "sesv --scale=\"" + cfg + "\""; }

int cmd_init(gc::Ctx& ctx) {
  const gs::ServerGame* game = scaled();
  if (game == nullptr)
    return gc::refuse(ctx, 1, "this build has no server", "use one with the classic games");
  const std::string cfg = cfg_of(ctx);
  std::error_code ec;
  const bool there = fs::exists(cfg, ec);
  if (!there) {
    fs::create_directories(fs::path(cfg).parent_path(), ec);
    std::string why;
    if (!ge::core::replace_file(cfg, gs::scale_cfg_text(*game), &why,
                                ge::core::FileGuard::kOwnerOnly))
      return gc::refuse(ctx, 1, why, "name a file in a folder that can be written");
  }
  return gc::answer(
      ctx, json_obj({{"cfg", json_str(cfg)}, {"written", ge::core::json_bool(!there)}}), "",
      there ? cfg + " is there already and was left as it is"
            : "wrote " + cfg + ", every setting with what it does",
      "read it, change what the host wants, then secli scale check \"" + cfg + "\"");
}

int cmd_check(gc::Ctx& ctx) {
  const gs::ServerGame* game = scaled();
  if (game == nullptr)
    return gc::refuse(ctx, 1, "this build has no server", "use one with the classic games");
  const std::string cfg = cfg_of(ctx);
  std::error_code ec;
  if (!fs::exists(cfg, ec))
    return gc::refuse(ctx, 1, cfg + " is not there", "secli scale init \"" + cfg + "\" writes it");
  gs::ScaleSettings set = gs::scale_defaults(*game);
  std::vector<const gs::ScaleGameSettings*> games;
  std::string error;
  if (!gs::load_scale_cfg(cfg, *game, set, error) || !gs::scale_served(set, games, error))
    return gc::refuse(ctx, 1, error, "correct it in " + cfg + " and check it again");
  std::vector<std::string> rows;
  std::string text;
  for (const gs::ScaleGameSettings* g : games) {
    rows.push_back(json_obj({{"id", json_str(g->id)},
                             {"title", json_str(g->title)},
                             {"port", json_num(g->port)},
                             {"keep_warm", json_num(g->keep_warm)},
                             {"tv_ports", json_str(g->tv_ports)},
                             {"tv_web_ports", json_str(g->tv_web_ports)},
                             {"forward_port", json_num(g->forward_port)},
                             {"proxy_port", json_num(g->proxy_port)}}));
    text += g->id + "  " + g->title + ", port " + std::to_string(g->port) +
            (g->talk == nullptr || g->keep_warm != 0 ? ", one server always runs" : "");
    if (!g->tv_ports.empty()) text += ", TVs on " + g->tv_ports;
    if (!g->tv_web_ports.empty()) text += ", their pages on " + g->tv_web_ports;
    if (g->forward_port != 0) text += ", a forwarder on " + std::to_string(g->forward_port);
    if (g->proxy_port != 0) text += ", a proxy on " + std::to_string(g->proxy_port);
    text += "\n";
  }
  const bool hub = set.hub != nullptr && set.hub_on != 0;
  if (hub) text += "hub  its pages on port " + std::to_string(set.hub_port) + "\n";
  const bool tv = set.demo_tv != nullptr && set.demo_tv_port != 0;
  if (tv) {
    text += "recordings' TV  port " + std::to_string(set.demo_tv_port);
    if (set.demo_tv_web_port != 0)
      text += ", its page on port " + std::to_string(set.demo_tv_web_port);
    text += "\n";
  }
  return gc::answer(ctx,
                    json_obj({{"cfg", json_str(cfg)},
                              {"games", json_arr(rows)},
                              {"hub_port", json_num(hub ? set.hub_port : 0)},
                              {"demo_tv_port", json_num(tv ? set.demo_tv_port : 0)},
                              {"max_players", json_num(set.max_players)},
                              {"max_servers", json_num(set.max_servers)}}),
                    text, cfg + " reads well", start_words(cfg));
}

double number(const JsonNode& of, const char* key) {
  const JsonNode* n = of.find(key);
  return n != nullptr ? n->number() : 0;
}
bool yes(const JsonNode& of, const char* key) {
  const JsonNode* n = of.find(key);
  return n != nullptr && n->boolean;
}
std::string words(const JsonNode& of, const char* key) {
  const JsonNode* n = of.find(key);
  return n != nullptr ? n->text : std::string();
}
std::string whole(double v) { return std::to_string(static_cast<long long>(v)); }

std::string server_line(const JsonNode& s) {
  std::string line = "    #" + whole(number(s, "slot")) + "  ";
  if (!yes(s, "ready")) return line + "starting\n";
  line += whole(number(s, "people")) + "/" + whole(number(s, "seats")) + " people on " +
          words(s, "map");
  if (number(s, "bots") > 0) line += ", " + whole(number(s, "bots")) + " bots";
  if (number(s, "tv_port") > 0) line += ", its TV on " + whole(number(s, "tv_port"));
  if (yes(s, "match")) line += ", in a match";
  if (yes(s, "ending")) line += ", ending";
  return line + "\n";
}

std::string game_text(const JsonNode& g) {
  std::string text =
      words(g, "id") + "  " + words(g, "title") + ", port " + whole(number(g, "port"));
  if (yes(g, "asleep")) text += ": asleep, a server starts when somebody joins";
  if (number(g, "waiting") > 0) text += ", " + whole(number(g, "waiting")) + " waiting to join";
  text += "\n";
  if (const JsonNode* servers = g.find("servers"))
    for (const JsonNode& s : servers->items) text += server_line(s);
  if (!words(g, "why_no_more").empty())
    text += "    No more are started: " + words(g, "why_no_more") + ".\n";
  if (!words(g, "trouble").empty()) text += "    " + words(g, "trouble") + "\n";
  return text;
}

int cmd_status(gc::Ctx& ctx) {
  const std::string cfg = cfg_of(ctx);
  std::ifstream in(gs::scale_state_path(cfg), std::ios::binary);
  const std::string all{std::istreambuf_iterator<char>(in), {}};
  std::error_code ec;
  const std::string next = fs::exists(cfg, ec)
                               ? start_words(cfg)
                               : "secli scale init \"" + cfg + "\", then " + start_words(cfg);
  JsonNode state;
  std::string why;
  if (all.empty() || !ge::core::parse_json(all, state, why))
    return gc::refuse(ctx, 1, "no servers on demand run from " + cfg, next);
  const double now =
      std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count();
  const double age = now - number(state, "written");
  if (age > kFreshS)
    return gc::refuse(
        ctx, 1, "the servers of " + cfg + " ended without a word " + whole(age) + " seconds ago",
        next);
  std::string text;
  if (const JsonNode* games = state.find("games"))
    for (const JsonNode& g : games->items) text += game_text(g);
  if (number(state, "hub_port") > 0)
    text += "hub  http://localhost:" + whole(number(state, "hub_port")) + "/\n";
  if (number(state, "demo_tv_port") > 0)
    text += "recordings' TV  port " + whole(number(state, "demo_tv_port")) + "\n";
  if (number(state, "max_players") > 0)
    text += whole(number(state, "places")) + " of " + whole(number(state, "max_players")) +
            " places for players\n";
  char used[160];
  std::snprintf(used, sizeof used, "%s of %s servers, %.0f%% of a core of %.0f%%, %.0f of %.0f MB",
                whole(number(state, "servers")).c_str(),
                whole(number(state, "max_servers")).c_str(), number(state, "cores") * 100,
                number(state, "max_cores") * 100, number(state, "memory_mb"),
                number(state, "max_memory_mb"));
  return gc::answer(
      ctx, ge::core::dump_json(state), text,
      std::string(used) +
          (yes(state, "draining") ? "; each ends as it empties, and no more are started" : ""));
}

}  // namespace

std::vector<gc::Command> scale_commands() {
  return {{"scale", "[scaling.cfg]",
           "the servers started as people come (`sesv --scale`), as they stand now: each game's "
           "port, its servers and who is on them, what is used, why no more start",
           "scale --json", "shooters_edge", cmd_status},
          {"scale init", "[scaling.cfg]",
           "the settings of servers started as people come written out, each with what it does: "
           "which games, their ports, TVs, forwarder, proxy and hub, the most servers, processor "
           "and memory; starts nothing and leaves a file that is there alone",
           "scale init", "shooters_edge", cmd_init},
          {"scale check", "[scaling.cfg]",
           "that file read as `sesv --scale` reads it: what would be served on which port, or the "
           "line that is wrong",
           "scale check", "shooters_edge", cmd_check}};
}

}  // namespace shooters_edge::cli
