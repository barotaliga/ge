// The sides' settings (sides.hpp), defined.
//
// ge:summary The game CLI's sides, defined: server and hub configs loaded, settings gathered
// ge:keywords gamecli take_scope load_side gather side-folders game-words port-cfg hub-cfg
// ge:skill agent-interface console
// ge:test tests/gamecli_sides_test.cpp
#include "cli/game/sides.hpp"

#include <algorithm>
#include <map>
#include <memory>
#include <set>
#include <utility>

#include "cli/game/commands.hpp"
#include "cli/game/config_ask.hpp"
#include "cli/game/player_config.hpp"
#include "console/cfg.hpp"
#include "console/lex.hpp"
#include "console/words.hpp"
#include "core/json_write.hpp"
#include "hub/config.hpp"
#include "hub/main.hpp"
#include "hub/spec.hpp"
#include "server/admin.hpp"
#include "server/config.hpp"
#include "server/main.hpp"
#include "server/order.hpp"

namespace ge::gamecli {

namespace fs = std::filesystem;
namespace con = ge::console;

namespace {

constexpr Side kSides[] = {Side::client, Side::server,  Side::tv, Side::proxy,
                           Side::hub,    Side::forward, Side::all};

// What a server's or a hub's settings are bound to, kept as long as the console.
struct ServerHeld {
  server::ServerConfig config;
  server::ServerCfg cfg;
  server::AdminFeatures admin;
  server::OrderFeatures order;
  server::Features features;
};

std::string port_file(const Ctx& ctx) {
  return ctx.has("port") ? "servers/" + ctx.flag("port") + ".cfg" : std::string();
}

// The base game's folder under the install, and under what the servers keep apart from it.
std::vector<fs::path> server_dirs(const Ctx& ctx) {
  const fs::path base = server_game(ctx)->base_dir;
  std::vector<fs::path> out;
  if (!ctx.places.keep.empty()) out.push_back(fs::path(ctx.places.keep) / base);
  out.push_back(fs::path(ctx.places.install) / base);
  return out;
}

void add_file(Player& p, const fs::path& path) {
  Player::File f;
  f.path = path;
  f.there = read_text(path, f.text);
  p.files.push_back(std::move(f));
}

bool load_server(Ctx& ctx, Player& p, bool run_config) {
  const server::ServerGame* game = server_game(ctx);
  if (game == nullptr) {
    refuse(ctx, 1, std::string(ctx.spec.title) + " has no dedicated server",
           std::string(ctx.spec.cli) + " help");
    return false;
  }
  auto held = std::make_shared<ServerHeld>();
  p.console = std::make_unique<con::Console>(true);
  p.held = held;
  p.console->set_sink([](std::string_view) {});
  const std::vector<fs::path> dirs = server_dirs(ctx);
  p.dir = dirs.front();
  // Read last, written first: the install's own file, then ours, then the port's two.
  const std::string port = port_file(ctx);
  for (const std::string& name : {std::string(con::kServerFile), port}) {
    if (name.empty()) continue;
    for (size_t k = dirs.size(); k-- > 0;) add_file(p, dirs[k] / name);
    p.written = p.files.size() - 1;
  }
  server::process_features(held->features, held->admin, held->order, *game);
  std::string error;
  std::vector<std::string> args;
  if (run_config) {
    args = {"--root=" + ctx.places.install};
    if (!ctx.places.keep.empty()) args.push_back("--keep=" + ctx.places.keep);
    if (ctx.has("port")) args.push_back("--port=" + ctx.flag("port"));
    for (std::string& w : con::tokenize(ctx.flag("args"))) args.push_back(std::move(w));
  } else {
    // Registered alone: a file with a mistake in it can then be looked at.
    args = {"--root=" + (p.dir / "no-such-folder").string()};
  }
  if (!server::server_configure(*p.console, args, held->config, held->cfg, *game, error,
                                &held->features)) {
    refuse(ctx, 1, "the server's settings do not read: " + error,
           "fix the line it names, then run this again");
    return false;
  }
  p.have_catalog = true;
  return true;
}

// A hub's own words: its `--cfg=` among `--args`, else the game's place for it, else the folder one
// is in, as the hub itself looks.
std::vector<std::string> hub_args(const Ctx& ctx) {
  std::vector<std::string> args = con::tokenize(ctx.flag("args"));
  if (hub::hub_cfg_path(args).empty() && !ctx.places.hub_cfg.empty())
    args.push_back("--cfg=" + ctx.places.hub_cfg);
  return args;
}

fs::path hub_file(const Ctx& ctx) {
  const std::string path = hub::hub_cfg_path(hub_args(ctx));
  return path.empty() ? fs::path("hub.cfg") : fs::path(path);
}

bool load_hub(Ctx& ctx, Player& p, bool run_config) {
  if (ctx.spec.hub == nullptr) {
    refuse(ctx, 1, std::string(ctx.spec.title) + " has no hub",
           std::string(ctx.spec.cli) + " help");
    return false;
  }
  auto held = std::make_shared<hub::HubOptions>();
  p.console = std::make_unique<con::Console>(false);
  p.held = held;
  p.console->set_sink([](std::string_view) {});
  const fs::path file = hub_file(ctx);
  p.dir = file.has_parent_path() ? file.parent_path() : fs::path(".");
  add_file(p, file);
  hub::bind_hub_console(*ctx.spec.hub, *p.console, *held);
  if (run_config) {
    std::vector<std::string> args = hub_args(ctx);
    if (!p.files[0].there)
      std::erase_if(args, [](const std::string& a) { return a.starts_with("--cfg="); });
    hub::read_hub_settings(*p.console, args);
  }
  p.have_catalog = true;
  return true;
}

// The names a console has before any program adds its own: on no side.
std::set<std::string> console_names() {
  const con::Console plain(false);
  std::set<std::string> out;
  for (const con::Cvar* v : plain.cvars().sorted()) out.insert(v->name);
  return out;
}

Setting setting_of(const con::Cvars& cvars, const con::Cvar& v) {
  Setting s{v.name, v.fallback, con::kind_name(v.kind), con::range_text(v), v.values, v.help, {},
            {},     {}};
  for (const con::Synonym& y : cvars.synonyms())
    if (y.target == &v && y.parts.empty()) s.names.push_back(y.name);
  return s;
}

void add_to(std::map<std::string, Setting>& all, Setting s, const char* side) {
  Setting& at = all.try_emplace(s.name, s).first->second;
  if (std::find(at.sides.begin(), at.sides.end(), side) == at.sides.end())
    at.sides.emplace_back(side);
  for (const std::string& n : s.names)
    if (std::find(at.names.begin(), at.names.end(), n) == at.names.end()) at.names.push_back(n);
}

// A command: `settings search` finds what a config can say, a setting or not. Its key keeps it
// apart from a setting of the same name.
void add_command(std::map<std::string, Setting>& all, const con::ReportCommand& c,
                 const char* side) {
  Setting s{c.name, "", kCommandKind, "", c.values, c.help, c.names, {}, {}};
  Setting& at = all.try_emplace(c.name + " ", std::move(s)).first->second;
  at.sides.emplace_back(side);
}

// One game's settings by name, on every side it has.
bool gather_one(Ctx& ctx, std::map<std::string, Setting>& all, std::string& note) {
  const std::set<std::string> plain = console_names();
  const bool elsewhere = ctx.side != Side::client && ctx.side != Side::all;
  ctx.side = Side::client;
  Player client;
  if (!load_player(ctx, client, false)) return false;
  if (!client.have_catalog && note.empty() && !elsewhere) note = no_catalog_note(ctx);
  for (const con::Cvar* v : client.console->cvars().sorted())
    add_to(all, setting_of(client.console->cvars(), *v),
           (v->flags & con::kServer) != 0 ? "server" : "client");
  const bool commands = ctx.command == "settings search";
  if (commands && !elsewhere)
    for (const con::ReportCommand& c : game_commands(ctx)) add_command(all, c, "client");
  if (server_game(ctx) != nullptr) {
    ctx.side = Side::server;
    Player server;
    if (!load_player(ctx, server, false)) return false;
    for (const con::Cvar* v : server.console->cvars().sorted())
      if (!plain.contains(v->name) || (v->flags & con::kServer) != 0)
        add_to(all, setting_of(server.console->cvars(), *v), "server");
    const con::Console none(false);
    if (commands)
      for (const auto& [name, c] : server.console->commands())
        if (!none.has_command(name)) add_command(all, {name, c.help, c.values, {}}, "server");
  }
  if (ctx.spec.hub != nullptr) {
    ctx.side = Side::hub;
    Player hub;
    if (!load_player(ctx, hub, false)) return false;
    for (const con::Cvar* v : hub.console->cvars().sorted())
      if (!plain.contains(v->name)) add_to(all, setting_of(hub.console->cvars(), *v), "hub");
  }
  for (const SideProgram& prog : ctx.spec.programs)
    for (const Flag& f : prog.flags) {
      // Apart for each program: the same word may do another thing on the next one.
      const std::string name = std::string("--") + f.name;
      Setting s{name, "", "flag", f.value, "", f.help, {}, {side_name(prog.side)}, {}};
      all.try_emplace(name + " " + side_name(prog.side), std::move(s));
    }
  return true;
}

}  // namespace

const char* side_name(Side side) {
  switch (side) {
    case Side::client:
      return "client";
    case Side::server:
      return "server";
    case Side::tv:
      return "tv";
    case Side::proxy:
      return "proxy";
    case Side::hub:
      return "hub";
    case Side::forward:
      return "forward";
    case Side::all:
      return "all";
  }
  return "?";
}

std::string side_flag(const Ctx& ctx) {
  std::string out = ctx.side == Side::client ? "" : std::string(" --side=") + side_name(ctx.side);
  if (!ctx.picked.empty() && ctx.picked != "all") out += " --game=" + ctx.picked;
  for (const char* flag : {"game", "port"})
    if (ctx.has(flag)) out += std::string(" --") + flag + "=" + ctx.flag(flag);
  return out;
}

const server::ServerCfg* server_cfg_of(const Player& p) {
  return &static_cast<const ServerHeld*>(p.held.get())->cfg;
}

const char* side_reader(const Ctx& ctx) {
  return ctx.side == Side::server ? "a server" : ctx.side == Side::hub ? "the hub" : "the game";
}

std::string side_takes(const Ctx& ctx, const std::string& line) {
  if (ctx.side == Side::server)
    return "a server reads it when it starts" +
           (line.empty() ? ""
                         : " (one that runs takes it with `" + std::string(ctx.spec.cli) +
                               " host send <port> " + line + "`)");
  if (ctx.side == Side::hub) return "the hub reads it when it starts: start it again";
  return "the game reads it at its next start" +
         (line.empty() ? "" : " (while it runs, type `" + line + "` in its console)");
}

int take_scope(Ctx& ctx) {
  const std::string help = std::string(ctx.spec.cli) + " help " + ctx.command;
  if (ctx.has("side")) {
    const std::string word = ctx.flag("side") == "forwarder" ? "forward" : ctx.flag("side");
    const auto* const at = std::find_if(std::begin(kSides), std::end(kSides),
                                        [&](Side s) { return word == side_name(s); });
    if (at == std::end(kSides))
      return refuse(ctx, 2,
                    "--side=" + word + " is none of client, server, tv, proxy, hub, forward, all",
                    help);
    ctx.side = *at;
  }
  const bool finds = ctx.command == "settings search" || ctx.command == "settings list";
  if (ctx.side == Side::all && !finds)
    return refuse(ctx, 2,
                  "--side=all is for finding settings: '" + ctx.command + "' takes one side", help);
  if (!finds && (ctx.side == Side::tv || ctx.side == Side::proxy || ctx.side == Side::forward))
    return refuse(ctx, 1,
                  std::string("the ") + side_name(ctx.side) +
                      " keeps no config: its settings are words on its command line",
                  std::string(ctx.spec.cli) + " settings list --side=" + side_name(ctx.side) +
                      " shows them, for where it is started");
  if (ctx.has("port") && ctx.side != Side::server)
    return refuse(ctx, 2, "--port names a server's own config", "add --side=server");
  if (const std::string port = ctx.flag("port"); ctx.has("port"))
    if (port.empty() || port.size() > 5 ||
        port.find_first_not_of("0123456789") != std::string::npos)
      return refuse(ctx, 2, "--port=" + port + " is no port (1..65535)", help);
  if (!ctx.has("game")) return 0;
  const std::string game = ctx.flag("game");
  // A word for a game is taken here: the game's own `--game`, a mod's folder, never sees it.
  const auto take = [&] {
    ctx.picked = game;
    ctx.flags.erase("game");
    return 0;
  };
  if (game == "all" && ctx.command == "settings search") return take();
  std::string names;
  for (const GameWord& g : ctx.spec.game_words) {
    if (game == g.word || game == g.value) {
      take();
      ctx.flags[g.flag] = g.value;
      return 0;
    }
    names += (names.empty() ? "" : ", ") + std::string(g.word);
  }
  for (const Flag& f : ctx.spec.flags)
    if (std::string_view(f.name) == "game" && game != "all") return 0;  // the mod's folder
  return refuse(ctx, 2, "no game is called '" + game + "'",
                names.empty() ? "leave --game out: there is one game" : "the games: " + names);
}

std::vector<fs::path> side_folders(const Ctx& ctx) {
  std::vector<fs::path> out;
  if (ctx.side == Side::hub) {
    const fs::path file = hub_file(ctx);
    return {file.has_parent_path() ? file.parent_path() : fs::path(".")};
  }
  for (const fs::path& d : server_dirs(ctx)) out.push_back(d);
  for (const fs::path& d : server_dirs(ctx)) out.push_back(d / "servers");
  return out;
}

bool load_side(Ctx& ctx, Player& p, bool run_config) {
  return ctx.side == Side::hub ? load_hub(ctx, p, run_config) : load_server(ctx, p, run_config);
}

bool gather(Ctx& ctx, std::vector<Setting>& out, std::string& note) {
  // Each game once, by its first word; "" the one `ctx` names.
  std::vector<std::pair<std::string, const GameWord*>> games;
  std::set<std::string> seen;
  const bool every = ctx.picked == "all" && !ctx.spec.game_words.empty();
  if (every)
    for (const GameWord& g : ctx.spec.game_words)
      if (seen.insert(g.value).second) games.emplace_back(g.word, &g);
  if (!every) games.emplace_back("", nullptr);
  for (const auto& [word, game] : games) {
    Ctx one = ctx;
    if (game != nullptr) {
      one.flags[game->flag] = game->value;
      one.located = false;
      one.locate_error.clear();
    }
    std::map<std::string, Setting> all;
    if (!gather_one(one, all, note)) {
      // A game that is not installed is left out of them all, and said.
      if (every) {
        note += (note.empty() ? "" : "; ") + word + " left out: " + one.locate_error;
        continue;
      }
      ctx.out = one.out;
      return false;
    }
    for (auto& [name, s] : all) {
      const auto same = std::find_if(out.begin(), out.end(), [&](const Setting& o) {
        return o.name == s.name && o.fallback == s.fallback && o.help == s.help &&
               o.sides == s.sides;
      });
      if (same == out.end()) {
        if (!word.empty()) s.games.push_back(word);
        out.push_back(std::move(s));
      } else if (!word.empty()) {
        same->games.push_back(word);
      }
    }
  }
  return true;
}

bool on_side(const Setting& s, Side side) {
  return side == Side::all ||
         std::find(s.sides.begin(), s.sides.end(), side_name(side)) != s.sides.end();
}

std::string found_json(const Ctx& ctx, const Setting& s) {
  return core::json_obj({{"name", core::json_str(s.name)},
                         {"default", core::json_str(s.fallback)},
                         {"kind", core::json_str(s.kind)},
                         {"range", core::json_str(s.range)},
                         {"values", core::json_str(s.values)},
                         {"help", core::json_str(s.help)},
                         {"names", core::json_strs(s.names)},
                         {"sides", core::json_strs(s.sides)},
                         {"games", ctx.picked == "all" ? core::json_strs(s.games) : "null"}});
}

std::string found_text(const Ctx& ctx, const Setting& s) {
  std::string in = s.kind == "flag" || s.kind == kCommandKind
                       ? (s.range.empty() ? s.kind : s.range)
                       : "default \"" + s.fallback + "\", " + s.range;
  if (ctx.side == Side::all || s.sides.size() > 1 || !on_side(s, ctx.side))
    in += (in.empty() ? "" : ", ") + sides_text(s);
  if (!s.games.empty()) {
    in += "; ";
    for (size_t k = 0; k < s.games.size(); ++k) in += (k == 0 ? "" : ", ") + s.games[k];
  }
  return s.name + (in.empty() ? "" : "  (" + in + ")") + "  " + s.help + "\n";
}

std::string sides_text(const Setting& s) {
  std::string out;
  for (size_t k = 0; k < s.sides.size(); ++k)
    out += (k == 0 ? "" : k + 1 == s.sides.size() ? " and " : ", ") + s.sides[k];
  return out;
}

}  // namespace ge::gamecli
