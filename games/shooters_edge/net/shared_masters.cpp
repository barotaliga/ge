// The masters the game's programs share, read (shared_masters.hpp).
//
// ge:summary The shared masters read: the shipped rows joined, those to ask and those to tell
// ge:keywords shared-masters shipped_masters announce_masters asked_masters
// ge:skill net shooter
// ge:test tests/shooters_edge_shared_masters_test.cpp
#include "shooters_edge/net/shared_masters.hpp"

#include <algorithm>
#include <optional>
#include <utility>

#include "net/master.hpp"
#include "shooters_edge/classic/protocol/masters.hpp"
#include "shooters_edge/net/net_module.hpp"

namespace shooters_edge::net {

namespace gn = ge::net;

namespace {

// Nothing until a program says where its data is.
std::optional<std::string>& data() {
  static std::optional<std::string> folder;
  return folder;
}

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

void set_shared_data(std::string folder) { data() = std::move(folder); }

std::string shared_data() { return data().value_or(""); }

std::span<const gn::ShippedServer> asked_shipped() {
  return data().has_value() ? shipped_masters() : std::span<const gn::ShippedServer>();
}

std::span<const gn::ShippedServer> shipped_masters() {
  static const std::vector<gn::ShippedServer> all = [] {
    std::vector<gn::ShippedServer> out;
    for (const NetModule* m : net_modules())
      out.insert(out.end(), m->asks.shipped.begin(), m->asks.shipped.end());
    return out;
  }();
  return all;
}

std::vector<std::string> announce_masters(std::string_view game, std::string_view setting) {
  if (shared_data().empty() || !gn::names_shared(setting)) return {};
  gn::SharedWant want;
  want.game = game;
  want.announce = true;
  return gn::shared_addresses(gn::read_shared_servers(gn::shared_servers_folder(shared_data())),
                              want);
}

std::vector<std::string> asked_masters(std::string_view game, std::string_view setting) {
  gn::SharedWant want;
  want.game = game;
  const gn::SharedServers all =
      gn::read_shared_servers(gn::shared_servers_folder(shared_data()), asked_shipped());
  std::vector<std::string> out;
  const auto add = [&out](std::string word) {
    if (std::find(out.begin(), out.end(), word) == out.end()) out.push_back(std::move(word));
  };
  for (std::string& word : words_of(setting))
    if (word != gn::kSharedWord) add(std::move(word));
  for (std::string& address : gn::shared_addresses(all, want)) add(std::move(address));
  return out;
}

bool program_masters(const NetModule* own, std::string_view setting,
                     const std::filesystem::path& folder, std::vector<gn::Address>& out,
                     std::vector<std::string>& said, std::string& error) {
  out.clear();
  gn::SharedWant want;
  want.community = own == nullptr;
  want.announce = true;
  if (own != nullptr) want.game = own->id;
  std::vector<std::string> shared;
  if (gn::names_shared(setting))
    shared = gn::shared_addresses(gn::read_shared_servers(folder), want);
  if (own == nullptr) {
    if (!gn::master_addresses(setting, shared, out, said, error)) return false;
    for (gn::Address& a : out)
      if (a.port == 0) a.port = gn::kMasterPort;
    return true;
  }
  // The game's own masters: a word without a port means its port, not the engine's.
  const auto keep = [&](std::string_view word) {
    gn::Address a;
    if (!ge::classic::protocol::resolve_master(word, own->asks.master_port, a)) return false;
    if (a.port == 0) a.port = own->asks.master_port;
    if (std::find(out.begin(), out.end(), a) == out.end()) out.push_back(a);
    return true;
  };
  for (const std::string& word : words_of(setting)) {
    if (word == gn::kSharedWord) {
      for (const std::string& address : shared)
        if (!keep(address))
          said.push_back("a master of the servers folder is left out: " + address +
                         " did not resolve");
    } else if (!keep(word)) {
      error = "'" + word + "' is not a master's address";
      return false;
    }
  }
  return true;
}

std::vector<std::string> servers_trace(const std::filesystem::path& folder) {
  if (folder.empty()) return {"There is no servers folder."};
  const gn::SharedServers all = gn::read_shared_servers(folder);
  std::vector<std::string> out;
  out.push_back("Servers folder " + folder.string() + ": " +
                (all.all.empty() ? std::string("no files.")
                                 : std::to_string(all.all.size()) + " files read."));
  for (const gn::SharedServer& s : all.all)
    out.push_back("  " + s.file.string() + ": " + s.address +
                  (s.game.empty() ? "" : " (" + s.game + ")") +
                  (!s.ask       ? ", switched off"
                   : s.announce ? ", listed there"
                                : ", only asked"));
  for (const std::string& p : all.problems) out.push_back("  " + p);
  return out;
}

}  // namespace shooters_edge::net
