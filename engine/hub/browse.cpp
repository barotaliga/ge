// The hub's browse, defined: the game's server list stepped, its answers merged into the index.
//
// ge:summary The hub's browse defined: the server list's answers as records in the index
// ge:keywords hub browse merge status_of server-list refresh drop
// ge:skill net
// ge:test tests/hub_browse_test.cpp
#include "hub/browse.hpp"

#include <algorithm>
#include <iterator>
#include <string_view>
#include <utility>

#include "hub/api.hpp"
#include "net/master.hpp"

namespace ge::hub {

namespace gn = ge::net;

std::vector<std::string> browse_words(std::string_view text, std::vector<gn::Address>& out) {
  out.clear();
  std::vector<std::string> lines;
  size_t at = 0;
  while (at < text.size()) {
    size_t end = text.find_first_of(" ,\t", at);
    if (end == std::string_view::npos) end = text.size();
    const std::string_view word = text.substr(at, end - at);
    at = end + 1;
    if (word.empty()) continue;
    std::vector<gn::Address> one;
    std::string error;
    if (!gn::master_list(word, one, error)) {
      lines.push_back(std::string(word) + " left out, the others are asked: " + error);
      continue;
    }
    for (const gn::Address& a : one)
      if (std::find(out.begin(), out.end(), a) == out.end()) out.push_back(a);
  }
  return lines;
}

std::string browse_line(const Browse& b) {
  const gn::ServerListStats& s = b.list.stats;
  std::string line = "browse: " + std::to_string(s.master_asks) + " master asks, " +
                     std::to_string(s.master_replies) + " answered, " +
                     std::to_string(s.master_addresses) + " servers named; " +
                     std::to_string(s.queries) + " status asks, " + std::to_string(s.replies) +
                     " answered";
  if (s.master_asks > 0 && s.master_replies == 0)
    line +=
        "; no master has answered: next: check that this machine can send UDP out (a firewall, a "
        "VPN)";
  return line;
}

namespace {

// One of our own servers' record laid over its game's status answer: who plays on which side, the
// scores and the phase are the record's; the answer's keys stay, since they say which game it is.
void lay_over(gn::Status& s, const gn::Status& own) {
  s.players = own.players;
  s.teams = own.teams;
  for (size_t i = 0; i < s.teams.size(); i++)
    if (s.teams[i].colour == 0) s.teams[i].colour = team_rgb(s.teams[i].name, i);
  std::stable_sort(
      s.teams.begin(), s.teams.end(),
      [](const gn::StatusTeam& a, const gn::StatusTeam& b) { return a.score > b.score; });
  if (own.phase != gn::StatusPhase::unknown) s.phase = own.phase;
  if (own.time_left_s >= 0) s.time_left_s = own.time_left_s;
  if (!own.mode.empty()) s.mode = own.mode;
  for (const auto& [k, v] : own.keys) {
    if (s.keys.size() >= 24) break;
    const bool said =
        std::any_of(s.keys.begin(), s.keys.end(), [&k](const auto& had) { return had.first == k; });
    if (!said) s.keys.emplace_back(k, v);
  }
}

}  // namespace

void browse_init(Browse& b, const BrowseConfig& config, const gn::ServerQuery& query,
                 gn::Transport& socket, int64_t now_us) {
  b.config = config;
  gn::ServerListConfig lc;
  lc.masters = config.masters;
  lc.servers = config.servers;
  gn::server_list_init(b.list, lc, query, socket);
  b.next_refresh_us = now_us;
  b.stats = {};
  b.on = !config.masters.empty() || !config.servers.empty();
}

void browse_update(Browse& b, Poller& p, int64_t now_us, int64_t unix_s) {
  if (!b.on) return;
  if (now_us >= b.next_refresh_us) {
    gn::server_list_refresh(b.list, now_us);
    b.next_refresh_us = now_us + b.config.refresh_us;
    b.stats.refreshes++;
  }
  gn::server_list_update(b.list, now_us);
  const auto ours = [&](const HubNode& n) { return n.browsed && n.browsed_for == b.config.game; };
  auto held = std::count_if(p.nodes.begin(), p.nodes.end(), ours);
  for (size_t i = 0; i < b.list.entries.size(); i++) {
    const gn::ServerEntry& e = b.list.entries[i];
    if (!e.answered) continue;
    auto it = std::find_if(p.nodes.begin(), p.nodes.end(),
                           [&](const HubNode& n) { return n.address == e.address; });
    if (it == p.nodes.end()) {
      if (static_cast<int>(p.nodes.size()) >= p.config.max_nodes ||
          (b.config.max_nodes > 0 && held >= b.config.max_nodes))
        continue;
      HubNode n;
      n.address = e.address;
      n.kind = gn::NodeKind::game;
      n.first_us = now_us;
      n.browsed = true;
      n.browsed_for = b.config.game;
      n.both = b.config.ask_ours && std::find(b.config.servers.begin(), b.config.servers.end(),
                                              e.address) != b.config.servers.end();
      n.due_us = now_us;
      p.nodes.push_back(std::move(n));
      it = p.nodes.end() - 1;
      b.stats.added++;
      held++;
      p.serial++;
    }
    // The engine's own master lists it (its own record wins), or another game's browse read it.
    if (!ours(*it)) continue;
    if (it->heard_us >= e.heard_us && !it->own_new) {  // already taken
      // A match someone can watch here is asked again between the refreshes, so its Watch page
      // shows the scores the viewer plays; the others wait for the next refresh.
      if (!e.again && node_carried(*it) && now_us - e.heard_us >= p.config.busy_us)
        gn::server_list_requery(b.list, static_cast<int>(i));
      continue;
    }
    gn::Status s = status_of(e.info);
    if (it->own_us >= 0 &&
        now_us - it->own_us <= 3 * std::max(b.config.refresh_us, p.config.status_us))
      lay_over(s, it->own);
    // Some servers end their names with a mark that is a shape in the game's letters and no text:
    // a last byte whose loss leaves the text as it is goes, and the spaces before it.
    for (std::string text = plain_text(s.name); !s.name.empty();) {
      const std::string less = plain_text(s.name.substr(0, s.name.size() - 1));
      if (less != text && text.back() != ' ') break;
      s.name.pop_back();
      text = less;
    }
    const uint64_t h = record_hash(s);
    if (!it->have || h != it->record_hash) {
      it->changes++;
      b.stats.changes++;
      p.serial++;
    }
    bool ended = false;
    if (it->have) {
      // The match's start is known only when the hub saw its phase begin.
      const int64_t since = it->phase_us > it->first_us ? it->phase_us : -1;
      Results& kept = b.into ? *b.into : b.results;
      ended = results_see(kept, it->address, it->status, since, s, now_us, unix_s);
      if (ended) kept.kept.back().game = b.config.game;
    }
    if (!it->have || s.phase != it->status.phase || ended) it->phase_us = now_us;
    it->record_hash = h;
    it->status = std::move(s);
    it->relays = e.info.relays;
    it->hidden = !record_shown(p, it->status);
    it->have = !it->hidden;
    it->heard_us = now_us;
    it->own_new = false;
    b.stats.merged++;
  }
  poller_attach_broadcasts(p);  // a record taken here lost the broadcasts laid on it
  const size_t before = p.nodes.size();
  p.nodes.erase(std::remove_if(p.nodes.begin(), p.nodes.end(),
                               [&](const HubNode& n) {
                                 const int64_t last = n.heard_us >= 0 ? n.heard_us : n.first_us;
                                 return ours(n) && now_us - last > b.config.drop_us;
                               }),
                p.nodes.end());
  if (p.nodes.size() != before) {
    b.stats.dropped += before - p.nodes.size();
    p.serial++;
  }
}

}  // namespace ge::hub
