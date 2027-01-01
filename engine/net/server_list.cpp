// The server list (net/server_list.hpp): the broadcast, the masters, the queries, the view.
//
// ge:summary The server list's refresh, queries, replies and view
// ge:keywords net server-list status-query master-server ping pacing view sort filter
// ge:skill net
// ge:test tests/net_server_list_test.cpp
#include "net/server_list.hpp"

#include <algorithm>
#include <memory>
#include <regex>

namespace ge::net {

namespace {

// Big enough for any UDP datagram: a master's list may come in one large one.
constexpr size_t kBuffer = 65536;

int find_entry(const ServerList& l, const Address& a) {
  for (size_t i = 0; i < l.entries.size(); i++)
    if (l.entries[i].address == a) return static_cast<int>(i);
  return -1;
}

int find_master(const ServerList& l, const Address& a) {
  for (size_t i = 0; i < l.config.masters.size(); i++)
    if (l.config.masters[i] == a) return static_cast<int>(i);
  return -1;
}

void send_status(ServerList& l, const Address& to, int64_t now_us) {
  uint8_t out[256];
  const size_t n = l.query.status(out, sizeof out);
  transport_send(*l.transport, to, out, n, now_us);
  l.stats.queries++;
}

// The first answer's own keys, then each pair of the second's whose key the first lacks.
void join_keys(ServerEntry& e) {
  ServerKeys& keys = e.info.keys;
  keys.resize(e.more.own_keys);
  for (const auto& pair : e.more.keys) {
    const bool said = std::any_of(keys.begin(), keys.end(),
                                  [&](const auto& own) { return own.first == pair.first; });
    if (!said) keys.push_back(pair);
  }
}

// Programs that sit on public servers as a player and say so by nothing but their name.
bool known_bot_name(std::string_view name) {
  std::string letters;
  for (const char c : name) {
    const char low = c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
    if (low >= 'a' && low <= 'z') letters += low;
  }
  return letters.starts_with("wallfly") || letters.starts_with("lamebot");
}

void ask_masters(ServerList& l, int64_t now_us) {
  if (l.query.master == nullptr) return;
  uint8_t out[256];
  const size_t n = l.query.master(out, sizeof out);
  for (size_t i = 0; i < l.masters.size(); i++) {
    ServerList::Master& m = l.masters[i];
    if (m.answered || m.tries >= l.config.master_tries) continue;
    if (m.asked_us >= 0 && now_us - m.asked_us < l.config.master_timeout_us) continue;
    transport_send(*l.transport, l.config.masters[i], out, n, now_us);
    m.tries++;
    m.asked_us = now_us;
    l.stats.master_asks++;
  }
}

// The queries due, one every `gap_us` round the list.
void send_queries(ServerList& l, int64_t now_us) {
  // A stall (a slow frame) does not save up a burst: at most a few gaps' worth at once.
  l.next_send_us = std::max(l.next_send_us, now_us - 4 * l.config.gap_us);
  int want = 0;
  for (ServerEntry& e : l.entries) {
    if (e.answered || e.silent) continue;
    want = std::max<int>(want, e.want);
    e.silent = e.tries >= l.config.tries && now_us - e.asked_us >= l.config.timeout_us;
  }
  for (; want >= 0; want--) {
    for (ServerEntry& e : l.entries) {
      if (l.next_send_us > now_us) return;
      if ((want > 0 && e.want != want) || (e.answered && !e.again) || e.tries >= l.config.tries)
        continue;
      if (e.asked_us >= 0 && now_us - e.asked_us < l.config.timeout_us) continue;
      send_status(l, e.address, now_us);
      e.tries++;
      e.asked_us = now_us;
      l.next_send_us += l.config.gap_us;
    }
  }
  // The second question goes out in what is left of the pace, so it holds no server's row back.
  if (l.query.more == nullptr) return;
  for (ServerEntry& e : l.entries) {
    if (l.next_send_us > now_us) return;
    if (!e.more.due || e.more.tries >= l.config.tries) continue;
    if (e.more.asked_us >= 0 && now_us - e.more.asked_us < l.config.timeout_us) continue;
    uint8_t out[256];
    const size_t n = l.query.more(out, sizeof out);
    transport_send(*l.transport, e.address, out, n, now_us);
    l.stats.more_queries++;
    e.more.tries++;
    e.more.asked_us = now_us;
    l.next_send_us += l.config.gap_us;
  }
}

void read_master(ServerList& l, int m, const uint8_t* data, size_t size, int64_t now_us) {
  std::vector<Address> got;
  if (l.query.read_master == nullptr || !l.query.read_master(data, size, got)) {
    l.stats.foreign++;
    return;
  }
  l.masters[static_cast<size_t>(m)].answered = true;
  l.stats.master_replies++;
  l.stats.master_addresses += got.size();
  for (const Address& a : got) server_list_add(l, a, kServerFromMaster, now_us);
  // A long list comes as several answers, and a master asked twice may answer twice.
  std::vector<Address>& all = l.masters[static_cast<size_t>(m)].got;
  for (const Address& a : got)
    if (std::find(all.begin(), all.end(), a) == all.end()) all.push_back(a);
}

// The game servers the engine's masters listed since the last call, each queried like any other.
void take_own(ServerList& l, int64_t now_us) {
  for (; l.own_taken < l.own.found.size(); l.own_taken++) {
    const MasterEntry& e = l.own.found[l.own_taken];
    if (e.kind != NodeKind::game) continue;
    l.stats.own_addresses++;
    server_list_add(l, e.address, kServerFromMaster, now_us);
  }
}

// `data` read as the second question's answer: true when it is one from a server that was asked.
bool read_second(ServerList& l, const Address& from, const uint8_t* data, size_t size) {
  if (l.query.more == nullptr || l.query.read_more == nullptr) return false;
  const int i = find_entry(l, from);
  if (i < 0) return false;
  ServerEntry& e = l.entries[static_cast<size_t>(i)];
  ServerKeys keys;
  if (e.more.asked_us < 0 || !l.query.read_more(data, size, keys)) return false;
  e.more.keys = std::move(keys);
  e.more.due = false;
  e.more.awaited = false;
  join_keys(e);
  l.stats.more_replies++;
  return true;
}

void read_reply(ServerList& l, const Address& from, const uint8_t* data, size_t size,
                int64_t now_us) {
  if (!l.config.own_masters.empty() && master_query_read(l.own, data, size, from, now_us)) {
    take_own(l, now_us);
    return;
  }
  const int m = find_master(l, from);
  if (m >= 0) {
    read_master(l, m, data, size, now_us);
    return;
  }
  ServerInfo info;
  if (!l.query.read_status(data, size, info)) {
    if (!read_second(l, from, data, size)) l.stats.foreign++;
    return;
  }
  int i = find_entry(l, from);
  if (i < 0 && l.lan_sent_us >= 0 && now_us - l.lan_sent_us <= l.config.lan_wait_us)
    i = server_list_add(l, from, kServerFromLan, now_us);  // a LAN server answering the broadcast
  if (i < 0) {
    l.stats.foreign++;  // a reply from a server this refresh never asked (or past `most`)
    return;
  }
  ServerEntry& e = l.entries[static_cast<size_t>(i)];
  int64_t sent = e.asked_us;
  if (sent < 0 && l.lan_sent_us >= 0 && now_us - l.lan_sent_us <= l.config.lan_wait_us) {
    e.from |= kServerFromLan;  // a kept one not asked yet: it answers the broadcast
    sent = l.lan_sent_us;
  }
  const bool first = !e.answered;
  if (l.query.more != nullptr && (first || e.again)) {
    e.more.due = true;
    e.more.awaited = first;  // a live update does not make the refresh run again
    e.more.tries = 0;
    e.more.asked_us = -1;
  }
  for (ServerPlayer& p : info.roster) {
    if (p.bot || p.spectator || !known_bot_name(p.name)) continue;
    p.bot = true;
    if (info.bots > 0) info.bots++;
  }
  if (info.bots == 0)
    info.bots = static_cast<int>(
        std::count_if(info.roster.begin(), info.roster.end(),
                      [](const ServerPlayer& p) { return p.bot && !p.spectator; }));
  e.answered = true;
  e.again = false;
  e.kept = false;
  e.silent = false;
  e.heard_us = now_us;
  e.info = std::move(info);
  e.more.own_keys = e.info.keys.size();
  if (!e.more.keys.empty()) join_keys(e);
  if (first && sent >= 0) e.ping_ms = static_cast<int>((now_us - sent + 999) / 1000);
  l.stats.replies++;
}

char fold(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; }

bool has(const std::string& text, const std::string& part) {
  if (part.empty()) return true;
  if (part.size() > text.size()) return false;
  for (size_t at = 0; at + part.size() <= text.size(); at++) {
    size_t k = 0;
    while (k < part.size() && fold(text[at + k]) == fold(part[k])) k++;
    if (k == part.size()) return true;
  }
  return false;
}

// -1, 0, 1 as `a` sorts before, with, after `b`, ASCII case folded.
int compare_text(const std::string& a, const std::string& b) {
  const size_t n = std::min(a.size(), b.size());
  for (size_t i = 0; i < n; i++) {
    const char x = fold(a[i]), y = fold(b[i]);
    if (x != y) return x < y ? -1 : 1;
  }
  return a.size() == b.size() ? 0 : a.size() < b.size() ? -1 : 1;
}

int compare_address(const Address& a, const Address& b) {
  if (a.family != b.family) return a.family < b.family ? -1 : 1;
  for (size_t i = 0; i < sizeof a.bytes; i++)
    if (a.bytes[i] != b.bytes[i]) return a.bytes[i] < b.bytes[i] ? -1 : 1;
  return a.port == b.port ? 0 : a.port < b.port ? -1 : 1;
}

}  // namespace

void server_list_init(ServerList& l, const ServerListConfig& config, const ServerQuery& query,
                      Transport& transport) {
  l = ServerList{};
  l.config = config;
  l.query = query;
  l.transport = &transport;
  l.buffer.resize(kBuffer);
  l.entries.reserve(std::min<size_t>(config.most, 256));
}

void server_list_refresh(ServerList& l, int64_t now_us) {
  l.entries.clear();
  l.refreshed_us = now_us;
  l.next_send_us = now_us;
  l.masters.assign(l.config.masters.size(), ServerList::Master{});
  l.lan_sent_us = -1;
  if (!l.config.lan.empty()) {
    for (const Address& a : l.config.lan) send_status(l, a, now_us);
    l.lan_sent_us = now_us;
  }
  ask_masters(l, now_us);
  l.own = MasterQuery{};
  l.own_taken = 0;
  if (!l.config.own_masters.empty()) {
    MasterQueryConfig c;
    c.masters = l.config.own_masters;
    c.protocol = l.query.protocol;
    c.kinds = kind_bit(NodeKind::game);
    c.ask_us = l.config.master_timeout_us;
    c.tries = l.config.master_tries;
    c.seed = static_cast<uint64_t>(now_us);
    master_query_start(l.own, c, now_us);
    master_query_update(l.own, *l.transport, now_us);
  }
  for (const Address& a : l.config.servers) server_list_add(l, a, kServerFromNamed, now_us);
  send_queries(l, now_us);
}

int server_list_add(ServerList& l, const Address& address, uint8_t from, int64_t) {
  const int i = find_entry(l, address);
  if (i >= 0) {
    l.entries[static_cast<size_t>(i)].from |= from;
    return i;
  }
  if (l.entries.size() >= l.config.most) {
    l.stats.dropped++;
    return -1;
  }
  ServerEntry e;
  e.address = address;
  e.from = from;
  if (from == kServerFromLan) {  // the broadcast was its query
    e.tries = 1;
    e.asked_us = l.lan_sent_us;
  }
  l.entries.push_back(std::move(e));
  return static_cast<int>(l.entries.size() - 1);
}

int server_list_keep(ServerList& l, const Address& address, uint8_t from, const ServerInfo& info,
                     int ping_ms, KeptStand stand, int64_t now_us) {
  const size_t had = l.entries.size();
  const int i = server_list_add(l, address, from, now_us);
  if (l.entries.size() == had) return i;
  ServerEntry& e = l.entries.back();
  e.info = info;
  e.ping_ms = ping_ms;
  e.more.own_keys = info.keys.size();
  e.kept = true;
  if (stand == KeptStand::holds) {
    e.answered = true;
  } else if (stand == KeptStand::quiet) {
    e.silent = true;
    e.tries = l.config.tries;
    e.asked_us = now_us - l.config.timeout_us;
  }
  return i;
}

int server_list_take_listed(ServerList& l, const Directory& d, int64_t now_us) {
  int added = 0;
  for (const DirectoryEntry& de : d.entries) {
    if (!(de.from & kFoundListed) || de.internet.family == Family::none) continue;
    const size_t had = l.entries.size();
    const int i = server_list_add(l, de.internet, kServerFromRendezvous, now_us);
    if (i < 0) continue;
    added += l.entries.size() > had ? 1 : 0;
    ServerEntry& e = l.entries[static_cast<size_t>(i)];
    e.session = de.advert.session;
    const bool sealed = (de.advert.flags & kAdvertSealed) != 0;
    e.host_id = sealed ? de.advert.host_id : 0;
    e.tag = sealed ? de.advert.tag : 0;
    if (e.answered) continue;  // its own answer says more than its advert
    e.info.name = de.advert.name;
    e.info.players = de.advert.seated;
    e.info.max_players = de.advert.max_players;
    e.info.locked = (de.advert.flags & kAdvertLocked) != 0;
    e.ping_ms = de.ping_ms;
  }
  return added;
}

void server_list_update(ServerList& l, int64_t now_us) {
  if (l.transport == nullptr || l.refreshed_us < 0) return;
  Address from;
  for (;;) {
    const int n = transport_receive(*l.transport, l.buffer.data(), l.buffer.size(), from, now_us);
    if (n < 0) break;
    read_reply(l, from, l.buffer.data(), static_cast<size_t>(n), now_us);
  }
  ask_masters(l, now_us);
  if (!l.config.own_masters.empty()) master_query_update(l.own, *l.transport, now_us);
  send_queries(l, now_us);
}

bool server_list_done(const ServerList& l, int64_t now_us) {
  if (l.refreshed_us < 0) return true;
  if (l.lan_sent_us >= 0 && now_us - l.lan_sent_us < l.config.lan_wait_us) return false;
  if (l.query.master != nullptr) {
    for (const ServerList::Master& m : l.masters) {
      if (m.answered) continue;
      if (m.tries < l.config.master_tries) return false;
      if (now_us - m.asked_us < l.config.master_timeout_us) return false;
    }
  }
  if (!l.config.own_masters.empty() && !l.own.done) return false;
  for (const ServerEntry& e : l.entries) {
    if (e.answered && !e.more.awaited) continue;
    const int tries = e.answered ? e.more.tries : e.tries;
    const int64_t asked = e.answered ? e.more.asked_us : e.asked_us;
    if (tries < l.config.tries) return false;
    if (now_us - asked < l.config.timeout_us) return false;
  }
  return true;
}

int server_list_answered(const ServerList& l) {
  int n = 0;
  for (const ServerEntry& e : l.entries) n += e.answered ? 1 : 0;
  return n;
}

const char* server_sort_name(ServerSort s) {
  switch (s) {
    case ServerSort::ping:
      return "ping";
    case ServerSort::players:
      return "players";
    case ServerSort::name:
      return "name";
    case ServerSort::map:
      return "map";
    case ServerSort::mode:
      return "mode";
  }
  return "?";
}

void server_list_view(const ServerList& l, const ServerFilter& filter, ServerSort sort,
                      std::vector<int>& rows) {
  rows.clear();
  for (size_t i = 0; i < l.entries.size(); i++) {
    const ServerEntry& e = l.entries[i];
    const ServerInfo& s = e.info;
    if (!(e.from & filter.from)) continue;
    if (filter.hide_silent && !server_entry_stands(e)) continue;
    if (filter.hide_full && s.max_players > 0 && people(s) >= s.max_players) continue;
    const bool empty = people(s) + s.spectators == 0;
    if (filter.hide_only_bots && empty && s.bots > 0) continue;
    if (filter.hide_empty && empty) continue;
    if (filter.hide_not_empty && !empty) continue;
    if (filter.max_ping_ms > 0 && (e.ping_ms < 0 || e.ping_ms > filter.max_ping_ms)) continue;
    if (!filter.mode.empty() && compare_text(s.mode, filter.mode) != 0) continue;
    if (!filter.game.empty() && compare_text(s.game, filter.game) != 0) continue;
    if (filter.hide_locked && s.locked) continue;
    if (!filter.name_has.empty() && !has(s.name, filter.name_has) && !has(s.map, filter.name_has) &&
        !has(s.mode, filter.name_has))
      continue;
    if (!filter.info.empty() && !info_filter_passes(filter.info, s.keys)) continue;
    rows.push_back(static_cast<int>(i));
  }
  auto before = [&](int ia, int ib) {
    const ServerEntry& a = l.entries[static_cast<size_t>(ia)];
    const ServerEntry& b = l.entries[static_cast<size_t>(ib)];
    int c = 0;
    switch (sort) {
      case ServerSort::ping: {
        const int pa = a.ping_ms < 0 ? 1 << 30 : a.ping_ms;
        const int pb = b.ping_ms < 0 ? 1 << 30 : b.ping_ms;
        c = pa == pb ? 0 : pa < pb ? -1 : 1;
        break;
      }
      case ServerSort::players:
        c = people(b.info) - people(a.info);
        break;
      case ServerSort::name:
        break;
      case ServerSort::map:
        c = compare_text(a.info.map, b.info.map);
        break;
      case ServerSort::mode:
        c = compare_text(a.info.mode, b.info.mode);
        break;
    }
    if (c == 0) c = compare_text(a.info.name, b.info.name);
    if (c == 0) c = compare_address(a.address, b.address);
    return c < 0;
  };
  std::sort(rows.begin(), rows.end(), before);
}

const char* server_column_name(ServerColumn c) {
  switch (c) {
    case ServerColumn::name:
      return "name";
    case ServerColumn::address:
      return "address";
    case ServerColumn::ping:
      return "ping";
    case ServerColumn::game:
      return "game";
    case ServerColumn::map:
      return "map";
    case ServerColumn::players:
      return "players";
    case ServerColumn::mode:
      return "mode";
    case ServerColumn::skill:
      return "skill";
    case ServerColumn::key:
      return "key";
    case ServerColumn::activity:
      return "activity";
  }
  return "?";
}

namespace {

const std::string* key_value(const ServerInfo& s, const std::string& key) {
  for (const auto& [k, v] : s.keys)
    if (k == key) return &v;
  return nullptr;
}

int compare_int(int a, int b) { return a == b ? 0 : a < b ? -1 : 1; }

// The activity's group: 0 playing and not full, 1 full, 2 empty.
int activity_group(const ServerInfo& s) {
  if (people(s) == 0) return 2;
  return s.max_players > 0 && people(s) >= s.max_players ? 1 : 0;
}

int compare_column(const ServerEntry& a, const ServerEntry& b, const ServerSortKey& k) {
  const ServerInfo &x = a.info, &y = b.info;
  switch (k.column) {
    case ServerColumn::name:
      return compare_text(x.name, y.name);
    case ServerColumn::address:
      return compare_address(a.address, b.address);
    case ServerColumn::ping:
      return compare_int(a.ping_ms, b.ping_ms);
    case ServerColumn::game:
      return compare_text(x.game, y.game);
    case ServerColumn::map:
      return compare_text(x.map, y.map);
    case ServerColumn::players:
      return compare_int(people(x), people(y));
    case ServerColumn::mode:
      return compare_text(x.mode, y.mode);
    case ServerColumn::skill:
      return compare_int(x.skill, y.skill);
    case ServerColumn::key: {
      const std::string* va = key_value(x, k.key);
      const std::string* vb = key_value(y, k.key);
      return compare_text(va != nullptr ? *va : std::string(), vb != nullptr ? *vb : std::string());
    }
    case ServerColumn::activity: {
      const int ga = activity_group(x), gb = activity_group(y);
      if (ga != gb) return compare_int(ga, gb);
      return ga == 1 ? compare_int(people(y), people(x)) : compare_int(a.ping_ms, b.ping_ms);
    }
  }
  return 0;
}

}  // namespace

void server_list_view(const ServerList& l, const ServerFilter& filter,
                      const std::vector<ServerSortKey>& keys, std::vector<int>& rows) {
  server_list_view(l, filter, ServerSort::ping, rows);
  static const std::vector<ServerSortKey> kActivity = {{ServerColumn::activity, false, {}}};
  const std::vector<ServerSortKey>& by = keys.empty() ? kActivity : keys;
  std::stable_sort(rows.begin(), rows.end(), [&](int ia, int ib) {
    const ServerEntry& a = l.entries[static_cast<size_t>(ia)];
    const ServerEntry& b = l.entries[static_cast<size_t>(ib)];
    const bool sa = a.ping_ms < 0, sb = b.ping_ms < 0;  // the silent last, whatever the order
    if (sa != sb) return sb;
    for (const ServerSortKey& k : by) {
      const int c = compare_column(a, b, k);
      if (c != 0) return k.descending ? c > 0 : c < 0;
    }
    return compare_address(a.address, b.address) < 0;
  });
}

void server_list_requery(ServerList& l, int index) {
  if (index < 0 || static_cast<size_t>(index) >= l.entries.size()) return;
  ServerEntry& e = l.entries[static_cast<size_t>(index)];
  if (!e.answered) return;  // still being asked by the refresh
  e.again = true;
  e.tries = 0;
  e.asked_us = -1;
}

struct InfoPattern {
  std::regex re;
};

std::vector<InfoRule> parse_info_filter(std::string_view text, std::vector<std::string>* problems) {
  std::vector<std::string> words;
  for (size_t i = 0; i < text.size();) {
    while (i < text.size() && (text[i] == ' ' || text[i] == '\t')) i++;
    if (i >= text.size()) break;
    std::string w;
    if (text[i] == '"') {
      i++;
      while (i < text.size() && text[i] != '"') w += text[i++];
      if (i < text.size()) i++;
    } else {
      while (i < text.size() && text[i] != ' ' && text[i] != '\t') w += text[i++];
    }
    words.push_back(std::move(w));
  }
  std::vector<InfoRule> out;
  for (const std::string& w : words) {
    const size_t eq = w.find('=');
    const std::string key = w.empty()
                                ? std::string()
                                : w.substr(1, eq == std::string::npos ? std::string::npos : eq - 1);
    if (w.empty() || (w[0] != '+' && w[0] != '-') || key.empty()) {
      if (problems) problems->push_back("The server filter's word " + w + " isn't +key or -key.");
      continue;
    }
    InfoRule r;
    r.show = w[0] == '+';
    r.key = key;
    if (eq != std::string::npos) r.pattern = w.substr(eq + 1);
    if (!r.pattern.empty() && r.pattern[0] == '*') r.pattern.clear();
    if (!r.pattern.empty()) {
      try {
        r.compiled = std::make_shared<const InfoPattern>(
            InfoPattern{std::regex(r.pattern, std::regex::icase)});
      } catch (const std::regex_error&) {
        if (problems)
          problems->push_back("The server filter's pattern " + r.pattern + " can't be read.");
        continue;
      }
    }
    out.push_back(std::move(r));
  }
  return out;
}

bool info_filter_passes(const std::vector<InfoRule>& rules,
                        const std::vector<std::pair<std::string, std::string>>& keys) {
  for (const InfoRule& r : rules) {
    if (r.key == "*") return r.show;
    const std::string* value = nullptr;
    for (const auto& [k, v] : keys)
      if (k == r.key) value = &v;
    if (value == nullptr) continue;
    bool match = false;
    if (r.compiled == nullptr)
      match = !value->empty();
    else
      match = std::regex_search(*value, r.compiled->re);
    if (match) return r.show;
  }
  return rules.empty() || !rules.back().show;
}

namespace {

std::vector<std::string_view> split_on(std::string_view text, char sep) {
  std::vector<std::string_view> out;
  size_t at = 0;
  while (true) {
    const size_t next = text.find(sep, at);
    out.push_back(text.substr(at, next == std::string_view::npos ? text.npos : next - at));
    if (next == std::string_view::npos) return out;
    at = next + 1;
  }
}

// A field kept on one line: tabs and line ends become spaces.
std::string one_line(std::string_view text) {
  std::string out(text);
  for (char& c : out)
    if (c == '\t' || c == '\n' || c == '\r') c = ' ';
  return out;
}

bool read_int(std::string_view text, int& out) {
  if (text.empty() || text.size() > 9) return false;
  bool negative = text.front() == '-';
  if (negative) text.remove_prefix(1);
  if (text.empty()) return false;
  int v = 0;
  for (const char c : text) {
    if (c < '0' || c > '9') return false;
    v = v * 10 + (c - '0');
  }
  out = negative ? -v : v;
  return true;
}

}  // namespace

std::string server_list_cache_text(const ServerList& l) {
  std::string out;
  for (const ServerEntry& e : l.entries) {
    if (!e.answered) continue;
    out += to_string(e.address) + '\t' + std::to_string(e.ping_ms) + '\t' +
           std::to_string(e.info.players) + '\t' + std::to_string(e.info.max_players) + '\t' +
           one_line(e.info.name) + '\t' + one_line(e.info.map) + '\t' + one_line(e.info.game) +
           '\t' + one_line(e.info.mode) + '\n';
  }
  return out;
}

int server_list_read_cache(ServerList& l, std::string_view text, int* bad) {
  int read = 0, wrong = 0;
  for (std::string_view line : split_on(text, '\n')) {
    if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
    if (line.empty()) continue;
    const std::vector<std::string_view> f = split_on(line, '\t');
    Address a;
    if (!parse_address(std::string(f[0]), a)) {
      wrong++;
      continue;
    }
    ServerInfo info;
    int ping = -1;
    if (f.size() != 1 && (f.size() != 8 || !read_int(f[1], ping) || !read_int(f[2], info.players) ||
                          !read_int(f[3], info.max_players))) {
      wrong++;
      continue;
    }
    const int i = server_list_add(l, a, kServerFromCache, 0);
    if (i < 0) break;
    read++;
    if (f.size() == 1) continue;
    ServerEntry& e = l.entries[static_cast<size_t>(i)];
    info.name = std::string(f[4]);
    info.map = std::string(f[5]);
    info.game = std::string(f[6]);
    info.mode = std::string(f[7]);
    e.info = std::move(info);
    e.ping_ms = ping;
    e.answered = true;
  }
  if (bad != nullptr) *bad = wrong;
  return read;
}

std::string address_lines(const std::vector<Address>& addresses) {
  std::string out;
  for (const Address& a : addresses) out += to_string(a) + '\n';
  return out;
}

std::vector<Address> parse_address_lines(std::string_view text) {
  std::vector<Address> out;
  for (std::string_view line : split_on(text, '\n')) {
    while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.remove_suffix(1);
    Address a;
    if (!line.empty() && parse_address(std::string(line), a)) out.push_back(a);
  }
  return out;
}

}  // namespace ge::net
