// scaling.cfg, defined: the settings bound, the file read and first written, the limits.
//
// ge:summary scaling.cfg defined: bind, read, the first file, the limits worked out
// ge:keywords server scaling scaling-cfg settings load_scale_cfg
// ge:skill net console
// ge:test tests/server_scale_config_test.cpp
#include "server/scale_config.hpp"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <string_view>
#include <utility>

#include "console/console.hpp"
#include "net/shared_servers.hpp"

namespace ge::server {

namespace cn = ge::console;
namespace fs = std::filesystem;

namespace {

constexpr const char* kHelpGames = "The games served, by name, a space between. \"\": every one.";
constexpr const char* kHelpServers = "The most servers running at once, every game's together.";
constexpr const char* kHelpCpu =
    "The most of this machine's processor the servers may use, in per cent. 0: all but one core.";
constexpr const char* kHelpMemory =
    "The most memory the servers may use, in megabytes. 0: half of what is free when they start.";
constexpr const char* kHelpClose =
    "How many seconds an extra server stays open with nobody on it. One empty server a game "
    "always stays.";
constexpr const char* kHelpIp = "The address the ports are opened on. \"\": every one.";

void text(cn::Console& con, const std::string& name, std::string* field, const char* help) {
  const std::string now = *field;
  con.cvars().bind({.name = name, .fallback = now, .help = help, .kind = cn::CvarKind::text},
                   field);
}

void integer(cn::Console& con, const std::string& name, int* field, double min, double max,
             const char* help) {
  const std::string now = std::to_string(*field);
  con.cvars().bind({.name = name,
                    .fallback = now,
                    .help = help,
                    .kind = cn::CvarKind::integer,
                    .min = min,
                    .max = max},
                   field);
}

void bind_host(cn::Console& con, ScaleSettings& s) {
  text(con, "scale_games", &s.games, kHelpGames);
  integer(con, "scale_max_servers", &s.max_servers, 1, 256, kHelpServers);
  integer(con, "scale_max_cpu", &s.max_cpu, 0, 100, kHelpCpu);
  integer(con, "scale_max_memory", &s.max_memory, 0, 16'777'216, kHelpMemory);
  con.cvars().bind({.name = "scale_close_after",
                    .fallback = "300",
                    .help = kHelpClose,
                    .kind = cn::CvarKind::number,
                    .min = 10,
                    .max = 86'400},
                   &s.close_after_s);
  text(con, "scale_ip", &s.ip, kHelpIp);
}

// A game's id as it stands in a setting's name.
bool good_id(const std::string& id) {
  return !id.empty() && std::all_of(id.begin(), id.end(), [](char c) {
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
  });
}

ScaleGameSettings* find(ScaleSettings& s, const std::string& id) {
  for (ScaleGameSettings& g : s.all)
    if (g.id == id) return &g;
  return nullptr;
}

// The file run on `con`; its first error with the line, "" when it read.
std::string run_file(cn::Console& con, const fs::path& path) {
  con.set_search_path({path.has_parent_path() ? path.parent_path() : fs::path(".")});
  con.set_sink([](std::string_view) {});
  con.exec_file(path.filename().string());
  con.run();
  for (const cn::Problem& p : con.problems()) {
    if (p.severity != cn::Problem::Severity::error) continue;
    return path.string() + " line " + std::to_string(p.where.line) + ": " + p.what +
           (p.next.empty() ? "" : " (" + p.next + ")");
  }
  return "";
}

}  // namespace

std::vector<std::string> scale_words(const std::string& line) {
  std::vector<std::string> out;
  std::string word;
  bool quoted = false, any = false;
  for (const char c : line) {
    if (c == '"') {
      quoted = !quoted;
      any = true;
    } else if (!quoted && (c == ' ' || c == '\t' || c == ',')) {
      if (any) out.push_back(std::move(word));
      word.clear();
      any = false;
    } else {
      word += c;
      any = true;
    }
  }
  if (any) out.push_back(std::move(word));
  return out;
}

ScaleSettings scale_defaults(const ServerGame& game) {
  ScaleSettings s;
  for (int i = 0; i < game.scale_count; i++) {
    const ScaleEntry& e = game.scale_games[i];
    s.all.push_back({e.id, e.title, e.args, e.port, 0, ""});
  }
  if (s.all.empty()) s.all.push_back({game.base_dir, game.title, "", game.default_port, 0, ""});
  return s;
}

void bind_scale_settings(cn::Console& con, ScaleSettings& s) {
  bind_host(con, s);
  for (ScaleGameSettings& g : s.all) {
    integer(con, "scale_port_" + g.id, &g.port, 0, 65535,
            "The one port this game is played on, however many servers it has.");
    integer(con, "scale_max_servers_" + g.id, &g.most, 0, 256,
            "The most servers of this game at once. 0: only the limit for all of them.");
    text(con, "scale_args_" + g.id, &g.args,
         "More words for this game's servers' command line, such as +set sv_maxclients 8. Never a "
         "password: put that in server.cfg.");
  }
}

bool load_scale_cfg(const std::string& path, const ServerGame& game, ScaleSettings& s,
                    std::string& error) {
  std::error_code ec;
  if (!fs::is_regular_file(path, ec)) {
    error = path + " is not there";
    return false;
  }
  // Read twice: first for the games it names, so that those the program has no row for have
  // settings to read into.
  ScaleSettings first = scale_defaults(game);
  {
    cn::Console con(false);
    bind_host(con, first);
    run_file(con, path);
  }
  ScaleSettings next = scale_defaults(game);
  for (const std::string& id : scale_words(first.games)) {
    if (find(next, id) != nullptr) continue;
    if (!good_id(id)) {
      error = path;
      error += ": scale_games: '";
      error += id;
      error += "' is not a game's name (small letters and digits)";
      return false;
    }
    next.all.push_back({id, id, "", 0, 0, ""});
  }
  cn::Console con(false);
  bind_scale_settings(con, next);
  error = run_file(con, path);
  std::vector<const ScaleGameSettings*> served;
  if (!error.empty()) return false;
  if (!scale_served(next, served, error)) {
    error.insert(0, path + ": ");
    return false;
  }
  s = std::move(next);
  return true;
}

bool scale_served(const ScaleSettings& s, std::vector<const ScaleGameSettings*>& out,
                  std::string& error) {
  out.clear();
  const std::vector<std::string> ids = scale_words(s.games);
  for (const ScaleGameSettings& g : s.all)
    if (ids.empty()) out.push_back(&g);
  for (const std::string& id : ids)
    for (const ScaleGameSettings& g : s.all)
      if (g.id == id && std::find(out.begin(), out.end(), &g) == out.end()) out.push_back(&g);
  for (size_t i = 0; i < out.size(); i++) {
    if (out[i]->port == 0) {
      error =
          "scale_games names " + out[i]->id + ", which has no port: set scale_port_" + out[i]->id;
      return false;
    }
    for (size_t k = 0; k < i; k++) {
      if (out[k]->port != out[i]->port) continue;
      error = "scale_port_" + out[k]->id + " and scale_port_" + out[i]->id + " are both " +
              std::to_string(out[i]->port) + ": give each game its own port";
      return false;
    }
  }
  return true;
}

ScaleLimits scale_limits(const ScaleSettings& s, const MachineSize& machine) {
  ScaleLimits l;
  l.most = s.max_servers;
  // One core is left for everything else; a machine of one gives three quarters of it.
  if (s.max_cpu > 0)
    l.cpu = machine.cores * s.max_cpu / 100.0;
  else
    l.cpu = machine.cores >= 2 ? machine.cores - 1 : machine.cores * 0.75;
  l.memory_mb = s.max_memory > 0 ? s.max_memory : std::max(machine.free_mb / 2, 64.0);
  l.close_after_us = static_cast<int64_t>(s.close_after_s * 1e6);
  return l;
}

std::string scale_cfg_path(const ServerGame& game) {
  if (game.data_folder == nullptr) return "";
  const fs::path folder = net::shared_servers_folder(game.data_folder());
  return folder.empty() ? "" : (folder / "scaling.cfg").string();
}

std::string scale_cfg_text(const ServerGame& game) {
  const ScaleSettings s = scale_defaults(game);
  std::string out =
      "// Servers that start when they are needed. Every game below has one port that always\n"
      "// answers. When people are on a game's server another one is opened behind the same port,\n"
      "// and it is closed again when nobody has been on it for a while. What a game plays (its\n"
      "// name, its maps, its password) is set in its own server.cfg, as for any server.\n"
      "//\n"
      "// A change to this file is taken while the servers run, and nobody is thrown out.\n\n";
  const auto line = [&out](const std::string& name, const std::string& value,
                           const std::string& help) {
    std::string said = "// " + help;
    for (size_t from = 0; said.size() - from > 96;) {  // folded at a space
      const size_t at = said.rfind(' ', from + 96);
      said.replace(at, 1, "\n// ");
      from = at + 1;
    }
    out += said + "\n" + name + " " + value + "\n\n";
  };
  std::string ids;
  for (const ScaleGameSettings& g : s.all) ids += (ids.empty() ? "" : " ") + g.id;
  line("scale_games", "\"" + ids + "\"", kHelpGames);
  line("scale_max_servers", std::to_string(s.max_servers), kHelpServers);
  line("scale_max_cpu", "0", kHelpCpu);
  line("scale_max_memory", "0", kHelpMemory);
  line("scale_close_after", "300", kHelpClose);
  for (const ScaleGameSettings& g : s.all) {
    out += "// " + g.title +
           ": its port, and the most servers it may have (0: only the limit "
           "for all)\n";
    out += "scale_port_" + g.id + " " + std::to_string(g.port) + "\n";
    out += "scale_max_servers_" + g.id + " 0\n";
    out += "// More words for its servers' command line; never a password.\n";
    out += "scale_args_" + g.id + " \"\"\n\n";
  }
  return out;
}

}  // namespace ge::server
