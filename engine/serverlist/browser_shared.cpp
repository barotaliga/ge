// The server browser page's shared half: the masters, hubs and rendezvous kept in the player's
// `servers/` folder (net/shared_servers.hpp), which the hub, the CLI and the servers read too. The
// page asks them beside its own settings, and what a player writes into those settings moves there
// at the next open, so it is written once and every program has it.
//
// ge:summary JOIN A GAME's masters, hubs and rendezvous from the servers folder, and moved in
// ge:keywords server-browser shared-servers servers-folder masters moved sb_masters sb_hubmasters
// ge:keywords sb_hubs one-file-per-master
// ge:skill net
// ge:test tests/serverlist_shared_test.cpp

#include <algorithm>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "net/master.hpp"
#include "net/shared_servers.hpp"
#include "serverlist/browser_state.hpp"

namespace ge::serverlist {
namespace {

struct Moved {
  std::string_view setting;
  net::SharedKind kind;
  bool community;
  std::string_view where;  // for the player
};

// sb_rendezvous stays where it is: a join through a rendezvous reads that setting too, so the
// folder's is only asked beside it.
constexpr Moved kMoved[] = {
    {"sb_masters", net::SharedKind::master, false, "servers/masters"},
    {"sb_hubmasters", net::SharedKind::master, true, "servers/masters"},
    {"sb_hubs", net::SharedKind::hub, false, "servers/hubs"},
};

std::vector<std::string> words_of(std::string_view text) {
  std::vector<std::string> out;
  for (size_t at = 0; at < text.size();) {
    const size_t end = std::min(text.find_first_of(" ,\t", at), text.size());
    if (end > at) out.emplace_back(text.substr(at, end - at));
    at = end + 1;
  }
  return out;
}

}  // namespace

std::filesystem::path ServerBrowser::State::servers_folder() const {
  return game.servers_folder.empty() ? net::shared_servers_folder(game.folder)
                                     : std::filesystem::path(game.servers_folder);
}

void ServerBrowser::State::open_shared() {
  shared = net::read_shared_servers({}, game.shipped);
  const std::filesystem::path folder = servers_folder();
  if (folder.empty()) return;
  for (const Moved& m : kMoved) {
    if (!game.moves_lists) break;
    const console::Cvar* v = other(m.setting);
    // A default (the game's or a settings pack's) is not the player's own list.
    if (v == nullptr || v->value.empty() || v->is_default()) continue;
    bool all = true;
    int count = 0;
    for (std::string& word : words_of(v->value)) {
      net::SharedServer s;
      s.kind = m.kind;
      s.community = m.community;
      const bool link = word.find("://") != std::string::npos;
      if (m.kind == net::SharedKind::master && !link && word.find(':') == std::string::npos)
        word += ':' + std::to_string(m.community ? net::kMasterPort : game.master_port);
      s.address = std::move(word);
      // One the game ships is asked already, and needs no file that would outlive it.
      const auto same = [&](const net::SharedServer& o) {
        return o.shipped && o.kind == s.kind && o.community == s.community &&
               o.address == s.address && o.game == game.id;
      };
      if (std::any_of(shared.all.begin(), shared.all.end(), same)) continue;
      std::string error;
      if (net::write_shared_server(folder, s, error)) {
        count++;
        continue;
      }
      all = false;
      say("Could not keep " + s.address + " in " + std::string(m.where) + ".");
    }
    if (!all) continue;
    put(m.setting, "");
    if (count == 0) continue;
    say(std::to_string(count) + (count == 1 ? " server list address" : " server list addresses") +
        " moved from " + std::string(m.setting) + " to " + std::string(m.where) +
        ", where the hub finds them too.");
  }
  shared = net::read_shared_servers(folder, game.shipped);
  for (const std::string& p : shared.problems) say(p.substr(0, p.find("; next:")) + ".");
}

std::vector<std::string> ServerBrowser::State::with_shared(std::string_view words,
                                                           net::SharedKind kind,
                                                           bool engines) const {
  std::vector<std::string> out = words_of(words);
  net::SharedWant want;
  want.kind = kind;
  want.game = game.id;
  want.community = engines;
  for (std::string& a : net::shared_addresses(shared, want)) out.push_back(std::move(a));
  return out;
}

bool ServerBrowser::State::ships(std::string_view word) const {
  return std::any_of(shared.all.begin(), shared.all.end(),
                     [&](const net::SharedServer& o) { return o.shipped && o.address == word; });
}

}  // namespace ge::serverlist
