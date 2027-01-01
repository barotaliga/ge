// The game CLI's masters (commands.hpp): the files of the shared servers folder
// (net/shared_servers.hpp) listed, added and taken out, so a player, or their agent, sets a master
// once and the game, its CLI, its servers and the hub all have it at their next start.
//
// ge:summary The game CLI's masters: the shared servers folder's files listed, added and removed
// ge:keywords gamecli masters master-server shared-servers servers-folder masters-add
// ge:keywords masters-remove announce hub rendezvous
// ge:skill agent-interface net
// ge:test tests/gamecli_masters_test.cpp
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

#include "cli/game/commands.hpp"
#include "core/json_write.hpp"
#include "net/shared_servers.hpp"

namespace ge::gamecli {

namespace fs = std::filesystem;
namespace gn = ge::net;
using core::json_arr;
using core::json_bool;
using core::json_obj;
using core::json_str;

namespace {

const char* kind_word(const gn::SharedServer& s) {
  if (s.kind == gn::SharedKind::hub) return "hub";
  if (s.kind == gn::SharedKind::rendezvous) return "rendezvous";
  return s.community ? "community" : "game";
}

std::string row_json(const gn::SharedServer& s) {
  return json_obj({{"name", json_str(s.name)},
                   {"address", json_str(s.address)},
                   {"type", json_str(kind_word(s))},
                   {"game", json_str(s.game)},
                   {"announce", json_bool(s.announce)},
                   {"ask", json_bool(s.ask)},
                   {"shipped", json_bool(s.shipped)},
                   {"file", json_str(s.file.string())}});
}

std::string row_text(const gn::SharedServer& s) {
  std::string line = s.name + "  " + s.address + "  " + kind_word(s);
  if (!s.game.empty()) line += "  " + s.game;
  if (s.shipped) line += "  shipped";
  if (s.announce) line += "  announced to";
  if (!s.ask) line += "  off";
  return line + "\n";
}

}  // namespace

std::string shared_folder(const Ctx& ctx) {
  if (ctx.has("shared-servers")) return ctx.flag("shared-servers");
  std::string data = ctx.spec.data_folder ? ctx.spec.data_folder(ctx) : std::string();
  if (data.empty()) data = prefs_dir(ctx.spec.prefs_org, ctx.spec.prefs_app);
  return gn::shared_servers_folder(data).string();
}

int cmd_masters(Ctx& ctx) {
  const std::string folder = shared_folder(ctx);
  const gn::SharedServers all = gn::read_shared_servers(folder, ctx.spec.masters.shipped);
  std::vector<std::string> rows, faults;
  std::string text;
  const std::string game = ctx.flag("game");
  for (const gn::SharedServer& s : all.all) {
    if (!game.empty() && !s.game.empty() && s.game != game) continue;
    rows.push_back(row_json(s));
    text += row_text(s);
  }
  for (const std::string& p : all.problems) {
    faults.push_back(json_str(p));
    text += p + "\n";
  }
  return answer(ctx,
                json_obj({{"folder", json_str(folder)},
                          {"masters", json_arr(rows)},
                          {"problems", json_arr(faults)}}),
                text, std::to_string(rows.size()) + " in " + folder,
                std::string(ctx.spec.cli) +
                    " masters add <host:port> adds one for the game, its servers and the hub");
}

int cmd_masters_add(Ctx& ctx) {
  const std::string cli(ctx.spec.cli);
  if (ctx.words.size() != 1)
    return refuse(ctx, 2, "masters add takes one address, host:port",
                  cli + " masters add master.example.org:27000");
  const std::string type = ctx.flag("type", "game");
  gn::SharedServer s;
  s.address = ctx.words[0];
  s.name = ctx.flag("name");
  s.game = ctx.flag("game");
  s.announce = ctx.has("announce");
  s.community = type == "community";
  if (type == "hub") s.kind = gn::SharedKind::hub;
  if (type == "rendezvous") s.kind = gn::SharedKind::rendezvous;
  if (type != "game" && type != "community" && type != "hub" && type != "rendezvous")
    return refuse(ctx, 2, "--type=" + type + " is not game, community, hub or rendezvous",
                  cli + " help masters add");
  // One that was taken out, or that the game ships: asked again, rather than kept twice.
  const std::string folder = shared_folder(ctx);
  for (const gn::SharedServer& o : gn::read_shared_servers(folder, ctx.spec.masters.shipped).all) {
    if (o.kind != s.kind || o.address != s.address || o.community != s.community || s.announce ||
        !s.name.empty() || (o.game != s.game && !s.game.empty()) || (o.ask && !o.shipped))
      continue;
    if (!o.ask && !ctx.has("dry-run")) {
      std::error_code ec;
      if (!fs::remove(o.file, ec))
        return refuse(ctx, 1, "could not remove " + o.file.string(), "delete the file by hand");
      bool ships = false;
      for (const gn::ShippedServer& g : ctx.spec.masters.shipped)
        ships = ships || (g.address == o.address && g.game == o.game && g.kind == o.kind);
      if (!ships) {
        s.game = o.game;
        break;
      }
    }
    return answer(ctx, row_json(o), row_text(o), "asked: " + s.address + " ships with the game",
                  cli + " masters lists them all");
  }
  std::string error;
  gn::SharedServer read = s;  // what the programs will make of it
  if (!gn::read_shared_server(gn::shared_server_text(s), read, error))
    return refuse(ctx, 1, s.address + ": " + error.substr(0, error.find("; next:")),
                  "write host:port");
  if (ctx.has("dry-run"))
    return answer(ctx, row_json(s), row_text(s), "would be kept (--dry-run: nothing written)", "");
  if (!gn::write_shared_server(folder, s, error))
    return refuse(ctx, 1, error.substr(0, error.find("; next:")),
                  "check --name, and that the folder can be written");
  return answer(
      ctx, row_json(s), row_text(s), "kept in " + s.file.string(),
      "programs that are running read it at their next start; " + cli + " servers asks it now");
}

int cmd_masters_remove(Ctx& ctx) {
  const std::string cli(ctx.spec.cli);
  if (ctx.words.size() != 1)
    return refuse(ctx, 2, "masters remove takes a name or an address", cli + " masters lists them");
  std::vector<std::string> gone;
  std::string text;
  const std::string folder = shared_folder(ctx), game = ctx.flag("game");
  for (gn::SharedServer& s : gn::read_shared_servers(folder, ctx.spec.masters.shipped).all) {
    if ((s.name != ctx.words[0] && s.address != ctx.words[0]) || !s.ask) continue;
    if (!game.empty() && s.game != game) continue;
    std::error_code ec;
    std::string error;
    if (s.shipped) {  // no file to take out: one that says it is switched off
      s.ask = s.shipped = false;
      s.name.clear();
      if (!gn::write_shared_server(folder, s, error))
        return refuse(ctx, 1, error.substr(0, error.find("; next:")),
                      "check that the folder can be written");
    } else if (!fs::remove(s.file, ec)) {
      return refuse(ctx, 1, "could not remove " + s.file.string(), "delete the file by hand");
    }
    gone.push_back(row_json(s));
    text += row_text(s);
  }
  if (gone.empty())
    return refuse(ctx, 1, "no master is called " + ctx.words[0], cli + " masters lists them");
  return answer(ctx, json_obj({{"removed", json_arr(gone)}}), text,
                std::to_string(gone.size()) + " removed");
}

}  // namespace ge::gamecli
