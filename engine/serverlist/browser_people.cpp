// The server browser page's people and places the player knows: favourites (the servers sb_servers
// and the address book name), friends (sb_friends) and the last joined, which stand first in the
// list; a full server waited for, asked by itself until there is a place; and what is known of a
// server before a join: its status record, what it needs, whether it can be watched.
//
// ge:summary JOIN A GAME's favourites, friends, recent servers first, waiting for a slot, facts
// ge:keywords server-browser favourite friends sb_friends recent server-group wait-for-a-slot
// ge:keywords take_opened facts map-missing needs watchable status-record
// ge:skill net ui
// ge:test tests/serverlist_people_test.cpp

#include <algorithm>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/search_words.hpp"
#include "net/udp_socket.hpp"
#include "serverlist/browser_state.hpp"

namespace ge::serverlist {
namespace {

constexpr size_t kRecentShown = 5;
constexpr int64_t kSecondUs = 1000000;
constexpr int64_t kWaitAskUs = int64_t{5} * kSecondUs, kWaitAskLateUs = 10 * kSecondUs;
constexpr int64_t kWaitLateUs = int64_t{5} * 60 * kSecondUs,
                  kWaitEndsUs = int64_t{30} * 60 * kSecondUs;

std::vector<std::string> friend_names(std::string_view kept) {
  std::vector<std::string> out;
  while (!kept.empty()) {
    const size_t end = std::min(kept.find(';'), kept.size());
    std::string_view name = kept.substr(0, end);
    while (!name.empty() && name.front() == ' ') name.remove_prefix(1);
    while (!name.empty() && name.back() == ' ') name.remove_suffix(1);
    if (!name.empty()) out.emplace_back(name);
    kept.remove_prefix(std::min(end + 1, kept.size()));
  }
  return out;
}

std::string with(const std::vector<std::string>& words, std::string_view between) {
  std::string out;
  for (const std::string& w : words) out.append(out.empty() ? "" : between).append(w);
  return out;
}

}  // namespace

std::string ServerBrowser::State::plain_name(std::string_view name) const {
  return game.words.plain ? game.words.plain(name) : std::string(name);
}

void ServerBrowser::State::read_friends() {
  if (friends_text == k.from.friends) return;
  friends_text = k.from.friends;
  friends.clear();
  for (const std::string& f : friend_names(friends_text)) friends.push_back(core::plain_letters(f));
}

bool ServerBrowser::State::is_named(const net::Address& a) const {
  return std::any_of(named.begin(), named.end(), [&](const Named& n) { return n.address == a; });
}

void ServerBrowser::State::keep_named() {
  maps_had.clear();
  if (words_given) return;
  std::vector<net::Address> gone;
  for (const KeptServer& s : known.servers())
    if (s.favourite && !is_named(s.address)) gone.push_back(s.address);
  for (const net::Address& a : gone) known.set_favourite(a, false);
  for (const Named& n : named) known.set_favourite(n.address, true);
}

void ServerBrowser::State::find_recent() {
  recent.clear();
  for (const KeptServer& s : known.servers())
    if (s.joins > 0) recent.emplace_back(s.joined_s, s.address);
  std::sort(recent.begin(), recent.end(),
            [](const auto& a, const auto& b) { return a.first > b.first; });
  if (recent.size() > kRecentShown) recent.resize(kRecentShown);
}

void ServerBrowser::State::group_rows() {
  if (!friends.empty()) read_cards(list.entries.size());
  groups.assign(list.entries.size(), ServerGroup::others);
  for (const int row : rows) {
    const auto i = static_cast<size_t>(row);
    const net::Address& a = list.entries[i].address;
    if (is_named(a) && !words_given)
      groups[i] = ServerGroup::favourites;
    else if (!friends.empty() && friend_on(cards[i], friends) >= 0)
      groups[i] = ServerGroup::friends;
    else if (std::any_of(recent.begin(), recent.end(),
                         [&](const auto& r) { return r.second == a; }))
      groups[i] = ServerGroup::recent;
  }
  std::stable_sort(rows.begin(), rows.end(), [&](int a, int b) {
    return groups[static_cast<size_t>(a)] < groups[static_cast<size_t>(b)];
  });
}

namespace {
// Two answers of one match: the machine, the words and the people are the same. People come and
// go between two answers, so most of them is enough.
bool one_match(const net::ServerEntry& a, const net::ServerEntry& b) {
  net::Address other = b.address;
  other.port = a.address.port;
  const net::ServerInfo &x = a.info, &y = b.info;
  if (!(other == a.address) || x.name != y.name || x.map != y.map || x.game != y.game ||
      x.max_players != y.max_players || x.roster.empty() || y.roster.empty())
    return false;
  const auto on = std::count_if(x.roster.begin(), x.roster.end(), [&](const auto& p) {
    return std::any_of(y.roster.begin(), y.roster.end(),
                       [&](const auto& q) { return p.name == q.name; });
  });
  return on * 2 > static_cast<std::ptrdiff_t>(std::max(x.roster.size(), y.roster.size()));
}
}  // namespace

// The rows of one match made one, where the first of them stood: at the game's own port when it
// answers there, else at the lowest, so the row stays the same as pings change. A favourite is a
// row of its own.
void ServerBrowser::State::fold_ports() {
  ports.clear();
  std::map<std::pair<std::string, int>, std::vector<size_t>> met;  // by name and slots
  std::vector<int> kept;
  const auto entry = [&](int i) -> const net::ServerEntry& {
    return list.entries[static_cast<size_t>(i)];
  };
  const auto first = [&](int i) {
    const uint16_t port = entry(i).address.port;
    return port == game.lan_first ? 0 : int{port};
  };
  for (const int i : rows) {
    const net::ServerEntry& e = entry(i);
    if (e.info.roster.empty() || groups[static_cast<size_t>(i)] == ServerGroup::favourites) {
      kept.push_back(i);
      continue;
    }
    std::vector<size_t>& same = met[{e.info.name, e.info.max_players}];
    const auto at = std::find_if(same.begin(), same.end(),
                                 [&](size_t at_row) { return one_match(entry(kept[at_row]), e); });
    if (at == same.end()) {
      same.push_back(kept.size());
      kept.push_back(i);
      continue;
    }
    int& row = kept[*at];
    std::vector<net::Address> others = std::move(ports[row]);
    ports.erase(row);
    const int gone = first(i) < first(row) ? std::exchange(row, i) : i;
    others.push_back(entry(gone).address);
    ports[row] = std::move(others);
  }
  rows = std::move(kept);
}

std::vector<net::Address> ServerBrowser::other_ports(int index) const {
  const auto at = st_->ports.find(index);
  if (at == st_->ports.end()) return {};
  std::vector<net::Address> all = at->second;
  std::sort(all.begin(), all.end(), [](const auto& a, const auto& b) { return a.port < b.port; });
  return all;
}

ServerGroup ServerBrowser::group(int index) const {
  const auto i = static_cast<size_t>(index);
  return index >= 0 && i < st_->groups.size() ? st_->groups[i] : ServerGroup::others;
}

bool ServerBrowser::is_favourite(int index) const {
  return st_->is_named(st_->list.entries[static_cast<size_t>(index)].address);
}

void ServerBrowser::toggle_favourite(int index) {
  State& st = *st_;
  const net::Address a = st.list.entries.at(static_cast<size_t>(index)).address;
  if (!st.is_named(a)) {
    const std::string word = net::to_string(a);
    st.named.push_back({a, word});
    st.put("sb_servers", st.k.from.servers.empty() ? word : st.k.from.servers + " " + word);
    st.known.set_favourite(a, true);
  } else {
    const auto names_it = [&](const std::string& word) {
      return std::any_of(st.named.begin(), st.named.end(),
                         [&](const State::Named& n) { return n.address == a && n.word == word; });
    };
    std::vector<std::string> left = tokens_of(st.k.from.servers);
    std::erase_if(left, names_it);
    st.put("sb_servers", with(left, " "));
    for (int n = 0;; n++) {
      const std::string slot = "adr" + std::to_string(n);
      const console::Cvar* c = st.other(slot);
      if (c == nullptr) break;
      std::vector<std::string> words = tokens_of(c->value);
      if (std::erase_if(words, names_it) > 0) st.put(slot, with(words, " "));
    }
    std::erase_if(st.named, [&](const State::Named& n) { return n.address == a; });
    st.known.set_favourite(a, false);
  }
  st.rank_round_pick();
}

std::vector<int> ServerBrowser::friends_on(int index) const {
  std::vector<int> out;
  const auto& roster = st_->list.entries.at(static_cast<size_t>(index)).info.roster;
  for (size_t p = 0; p < roster.size(); p++)
    if (is_friend(roster[p].name)) out.push_back(static_cast<int>(p));
  return out;
}

bool ServerBrowser::is_friend(std::string_view name) const {
  st_->read_friends();
  const auto& all = st_->friends;
  return !all.empty() &&
         std::find(all.begin(), all.end(), core::plain_letters(st_->plain_name(name))) != all.end();
}

void ServerBrowser::toggle_friend(std::string_view name) {
  State& st = *st_;
  std::string plain = st.plain_name(name);
  std::erase_if(plain, [](char c) { return c == ';' || c == '"'; });
  std::vector<std::string> all = friend_names(st.k.from.friends);
  const std::string letters = core::plain_letters(plain);
  if (letters.find_first_not_of(' ') == std::string::npos) return;
  if (std::erase_if(all, [&](const std::string& f) { return core::plain_letters(f) == letters; }) ==
      0)
    all.push_back(plain);
  st.put("sb_friends", with(all, "; "));
  st.rank_round_pick();
}

// A FULL SERVER WAITED FOR.

void ServerBrowser::wait_for(int index) {
  State& st = *st_;
  const net::ServerEntry& e = st.list.entries.at(static_cast<size_t>(index));
  State::Wait& w = st.wait;
  net::Transport* via = st.game.wait_net;
  if (via == nullptr && st.game.list_net == nullptr) {
    if (!w.own_open) {
      std::string why;
      w.own_open = net::open_udp_transport(w.own, net::ipv4(0, 0, 0, 0, 0), &why);
      if (!w.own_open) st.after_key = "The server can't be waited for: " + why + ".";
    }
    if (w.own_open) via = &w.own;
  }
  if (via == nullptr) return;
  net::ServerListConfig c;
  c.servers = {e.address};
  c.tries = 1;
  c.timeout_us = kWaitAskUs;
  net::server_list_init(w.list, c, st.game.query, *via);
  w.since_us = st.now_us;
  w.asked_us = -1;
  w.opened.reset();
  w.on =
      WaitingFor{e.address, st.plain_name(e.info.name), 0, net::people(e.info), e.info.max_players};
}

void ServerBrowser::State::step_wait() {
  if (!wait.on) return;
  const int64_t waited = now_us - wait.since_us;
  wait.on->seconds = static_cast<int>(waited / kSecondUs);
  if (waited >= kWaitEndsUs) {
    wait.on.reset();
    return;
  }
  const int64_t every = waited < kWaitLateUs ? kWaitAskUs : kWaitAskLateUs;
  if (wait.asked_us < 0 || now_us - wait.asked_us >= every) {
    wait.asked_us = now_us;
    net::server_list_refresh(wait.list, now_us);
  }
  net::server_list_update(wait.list, now_us);
  if (wait.list.entries.empty() || !wait.list.entries[0].answered) return;
  const net::ServerInfo& s = wait.list.entries[0].info;
  wait.on->people = net::people(s);
  wait.on->slots = s.max_players;
  if (net::people(s) >= s.max_players) return;
  wait.opened = wait.on->address;
  wait.on.reset();
}

std::optional<WaitingFor> ServerBrowser::waiting() const { return st_->wait.on; }
void ServerBrowser::stop_waiting() { st_->wait.on.reset(); }
std::optional<net::Address> ServerBrowser::take_opened() {
  return std::exchange(st_->wait.opened, std::nullopt);
}

// WHAT IS KNOWN BEFORE A JOIN.

bool ServerBrowser::State::lacks_map(const std::string& map) const {
  if (!game.has_map || map.empty()) return false;
  const auto [it, is_new] = maps_had.try_emplace(map, true);
  if (is_new) it->second = game.has_map(map);
  return !it->second;
}

std::string ServerBrowser::State::watch_words(const net::ServerEntry& e) const {
  if (game.watch) return game.watch(with_relays(e), e.address);
  if (con == nullptr || !con->has_command("observe")) return {};
  return (k.hops.find ? "observebr " : "observe ") + net::to_string(e.address);
}

bool ServerBrowser::can_watch() const {
  return st_->game.watch != nullptr || (st_->con != nullptr && st_->con->has_command("observe"));
}

bool ServerBrowser::knows_routes() const { return st_->game.routes.ask != nullptr; }

net::Status ServerBrowser::record(int index) const {
  const net::ServerEntry& e = st_->list.entries.at(static_cast<size_t>(index));
  net::Status s = net::status_of(e.info);
  if (const auto hub = st_->hub_words.find(net::address_hash(e.address));
      hub != st_->hub_words.end())
    s.streams = hub->second.streams;
  return s;
}

ServerFacts ServerBrowser::facts(int index) const {
  const State& st = *st_;
  const net::ServerEntry& e = st.list.entries.at(static_cast<size_t>(index));
  ServerFacts f;
  f.locked = e.info.locked;
  f.full = full_house(e);
  f.map_missing = st.lacks_map(e.info.map);
  if (st.game.needs) f.needs = st.game.needs(e.info);
  f.watchable = !st.watch_words(e).empty();
  return f;
}

}  // namespace ge::serverlist
