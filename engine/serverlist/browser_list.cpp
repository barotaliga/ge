// The server browser page's list: where the servers come from at each open (the configured
// sources or one open's words), the sockets, the web lists, the clock and each frame's steps,
// the hook run when a refresh is over, and the routes through
// forwarders with the join that takes them.
//
// ge:summary JOIN A GAME's asking side: sources, sockets, web lists, the clock, routes
// ge:keywords server-browser web-master-list binary-master-list servers-txt
// ge:keywords f_sbrefreshdone address-book route-join cl_proxyaddr cl_reach page-clock
// ge:skill net ui
// ge:test tests/serverlist_server_browser_test.cpp

#include <algorithm>
#include <array>
#include <iterator>
#include <numeric>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "net/sim_network.hpp"
#include "net/udp_socket.hpp"
#include "serverlist/browser_state.hpp"

namespace ge::serverlist {
namespace {
net::Transport* list_socket(ServerBrowser::State& st);
void lan_ports(const ServerBrowser::State& st, net::ServerListConfig& cfg);
void meet_rendezvous(ServerBrowser::State& st);
void pace_list(const ServerBrowser::State& st, net::ServerListConfig& cfg);
void step_web(ServerBrowser::State& st);
void ask_again(ServerBrowser::State& st, bool pressed);
void refresh_hook(ServerBrowser::State& st);
void start_routes(ServerBrowser::State& st);
void step_routes(ServerBrowser::State& st);
int entry_for(const ServerBrowser::State& st, std::string_view typed);
forward::Route best(const ServerBrowser::State& st, int index);
}  // namespace
namespace {

constexpr int kRecordLimit = 100000;
constexpr size_t kWebMost = 1048575;

std::string folded(std::string_view text) {
  std::string out(text);
  for (char& c : out)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return out;
}

bool web_address(std::string_view word) {
  const std::string low = folded(word.substr(0, 8));
  return low.starts_with("http://") || low.starts_with("https://");
}

// What one open asks, gathered before any name is resolved.
struct Plan {
  std::vector<std::string> masters, servers;
  std::vector<HttpListing> web;
  bool lan = false, community = false, book = false;
};

// A master word that is a list on the web; false (and said) for a broken one.
bool web_word(ServerBrowser::State& st, const std::string& word, std::vector<HttpListing>& into) {
  if (web_address(word)) {
    into.push_back({word, 0, {}, false});
    return true;
  }
  if (word.empty() || (word[0] != '+' && word[0] != '-')) return false;
  size_t at = 1;
  int size = 0;
  bool digits = false;
  while (at < word.size() && word[at] >= '0' && word[at] <= '9' && size < kRecordLimit) {
    size = size * 10 + (word[at] - '0');
    digits = true;
    ++at;
  }
  if (!digits) size = 6;
  if (size < 6 || !web_address(std::string_view(word).substr(at))) {
    st.say("Ignoring invalid master URL: " + word);
    return true;
  }
  into.push_back({word.substr(at), size, {}, false});
  return true;
}

enum class WordKind : uint8_t { book, lan, server, file, web };

WordKind kind_of(std::string_view word) {
  const std::string low = folded(word);
  if (low == "favorites://") return WordKind::book;
  if (low == "broadcast://") return WordKind::lan;
  if (low.starts_with("quake2://")) return WordKind::server;
  if (low.starts_with("file:///")) return WordKind::file;
  return WordKind::web;
}

// A file's words, its line breaks and tabs read as spaces: each one a server.
void file_servers(const ServerBrowser::State& st, const std::string& name, Plan& plan) {
  if (!st.game.read) return;
  const std::optional<std::string> text = st.game.read(name);
  if (!text) return;
  std::string flat;
  flat.reserve(text->size());
  for (const char c : *text) flat += (c == '\n' || c == '\r' || c == '\t') ? ' ' : c;
  const std::vector<std::string> got = tokens_of(flat);
  plan.servers.insert(plan.servers.end(), got.begin(), got.end());
}

// The part after any leading plus, minus and digits.
std::string_view past_sign(std::string_view word) {
  const size_t at = word.find_first_not_of("+-0123456789");
  return at == std::string_view::npos ? std::string_view() : word.substr(at);
}

// Words given for the next open alone, standing in for the player's settings.
void plan_from_words(ServerBrowser::State& st, Plan& plan) {
  for (const std::string& word : st.sources) switch (kind_of(word)) {
      case WordKind::book:
        plan.book = true;
        break;
      case WordKind::lan:
        plan.lan = true;
        break;
      case WordKind::server:
        plan.servers.push_back(word.substr(9));
        break;
      case WordKind::file:
        file_servers(st, word.substr(8), plan);
        break;
      case WordKind::web:
        if (!web_address(past_sign(word)) || !web_word(st, word, plan.web))
          st.say("Ignoring invalid master URL: " + word);
        break;
    }
}

void plan_from_settings(ServerBrowser::State& st, Plan& plan) {
  plan.lan = st.k.from.lan;
  plan.community = true;
  plan.book = true;
  plan.masters = st.with_shared(st.k.from.masters, net::SharedKind::master);
  plan.masters.insert(plan.masters.end(), st.game.masters.begin(), st.game.masters.end());
  plan.servers = tokens_of(st.k.from.servers);
}

void add_once(std::vector<net::Address>& to, const net::Address& a) {
  if (std::find(to.begin(), to.end(), a) == to.end()) to.push_back(a);
}

// A word as an address: one already numeric (or simulated) as it is, a name by the resolver.
bool resolve_word(ServerBrowser::State& st, const std::string& word, uint16_t port,
                  net::Address& out) {
  if (net::parse_address(word, out)) return true;
  std::string why;
  if (net::resolve_ipv4(word, port, out, &why)) return true;
  if (st.note.empty()) st.note = why;
  return false;
}

void resolve_all(ServerBrowser::State& st, const std::vector<std::string>& words, uint16_t port,
                 std::vector<net::Address>& to) {
  for (const std::string& w : words) {
    net::Address a;
    if (resolve_word(st, w, port, a)) add_once(to, a);
  }
}

// The servers the player's settings (or an open's words) name, each with the word it came from.
void name_servers(ServerBrowser::State& st, const std::vector<std::string>& words) {
  for (const std::string& w : words) {
    net::Address a;
    if (resolve_word(st, w, st.game.lan_first, a)) st.named.push_back({a, w});
  }
}

int32_t asks_a_second(const ServerBrowser::State& st) { return st.k.pace.per_second; }

double http_wait(const ServerBrowser::State& st) {
  const console::Cvar* c = st.other("cl_http_timeout");
  return c == nullptr ? 15.0 : std::max(1.0, c->number);
}

// A web list's answer read as addresses: a line each, or packed records.
std::vector<net::Address> web_addresses(const HttpListing& w) {
  const std::vector<uint8_t>& body = w.fetch.body;
  if (w.record == 0)
    return net::parse_address_lines(
        std::string_view(reinterpret_cast<const char*>(body.data()), body.size()));
  std::vector<net::Address> out;
  const auto step = static_cast<size_t>(w.record);
  for (size_t at = 0; at + step <= body.size(); at += step) {
    const uint16_t port = static_cast<uint16_t>((body[at + 4] << 8) | body[at + 5]);
    out.push_back(net::ipv4(body[at], body[at + 1], body[at + 2], body[at + 3], port));
  }
  return out;
}

}  // namespace

ServerBrowser::ServerBrowser() : st_(std::make_unique<State>()) {}

ServerBrowser::~ServerBrowser() {
  net::close_transport(st_->list_own);
  net::close_transport(st_->dir_own);
  net::close_transport(st_->routes.own);
  net::close_transport(st_->wait.own);
}

void ServerBrowser::use_sources(std::vector<std::string> words) {
  st_->sources = std::move(words);
  st_->sources_given = true;
}

// The list's own socket, opened once; null (and the note) when it will not open.
namespace {
net::Transport* list_socket(ServerBrowser::State& st) {
  if (st.game.list_net != nullptr) return st.game.list_net;
  if (st.list_own_open) return &st.list_own;
  std::string why;
  st.list_own_open = net::open_udp_transport(st.list_own, net::ipv4(0, 0, 0, 0, 0), &why);
  if (st.list_own_open) return &st.list_own;
  st.note =
      "the browser's socket did not open: " + why + ". Check that the computer is on a network.";
  return nullptr;
}
}  // namespace

namespace {
void lan_ports(const ServerBrowser::State& st, net::ServerListConfig& cfg) {
  for (uint32_t port = st.game.lan_first; port <= st.game.lan_last; ++port) {
    const auto p = static_cast<uint16_t>(port);
    cfg.lan.push_back(st.game.list_net ? net::sim_broadcast(p) : net::ipv4(255, 255, 255, 255, p));
  }
}
}  // namespace

// A directory read off the named rendezvous, for a game that lists its matches there.
namespace {
void meet_rendezvous(ServerBrowser::State& st) {
  st.dir_on = false;
  net::Address meet;
  if (st.game.query.listing == 0) return;
  const std::vector<std::string> named =  // one is read: the player's setting, else the folder's
      st.with_shared(st.k.from.rendezvous, net::SharedKind::rendezvous);
  if (named.empty() || !resolve_word(st, named.front(), 3478, meet)) return;
  net::Transport* via = st.game.rendezvous_net;
  if (via == nullptr) {
    if (!st.dir_own_tried) {
      st.dir_own_tried = true;
      std::string why;
      const bool up = net::open_udp_transport(st.dir_own, net::ipv4(0, 0, 0, 0, 0), &why);
      if (!up && st.note.empty()) st.note = "the rendezvous's socket did not open";
    }
    if (st.dir_own.kind != net::TransportKind::none) via = &st.dir_own;
  }
  if (via == nullptr) return;
  net::DirectoryConfig dc;
  dc.seed = static_cast<uint64_t>(st.now_us) * 2654435761ull + 7;
  dc.rendezvous = meet;
  dc.protocol = st.game.query.listing;
  net::directory_init(st.dir, dc, *via);
  st.dir_on = true;
}
}  // namespace

namespace {
void pace_list(const ServerBrowser::State& st, net::ServerListConfig& cfg) {
  cfg.master_timeout_us = int64_t{st.k.pace.master_wait_ms} * 1000;
  cfg.master_tries = st.k.pace.master_tries;
  cfg.gap_us = std::max<int64_t>(1, 1000000 / std::max(1, asks_a_second(st)));
  cfg.timeout_us = int64_t{st.k.pace.server_wait_ms} * 1000;
  cfg.tries = st.k.pace.server_tries;
}
}  // namespace

bool ServerBrowser::open(const BrowserGame& game) {
  State& st = *st_;
  st.game = game;
  st.quick = {};
  st.marks.filters = game.filters;
  st.open_known();
  st.open_shared();
  st.note.clear();
  if (game.query.status == nullptr) {
    st.note = "this game names no server protocol";
    return false;
  }
  net::Transport* on = list_socket(st);
  if (on == nullptr) return false;
  const bool given = std::exchange(st.sources_given, false);
  Plan plan;
  st.words_given = given;
  (given ? plan_from_words : plan_from_settings)(st, plan);
  st.sources.clear();

  net::ServerListConfig cfg;
  if (plan.lan) lan_ports(st, cfg);
  st.web = std::move(plan.web);
  st.masters.clear();
  st.own_masters.clear();
  st.named.clear();
  std::vector<std::string> asked;
  for (std::string& word : plan.masters)
    if (!web_word(st, word, st.web)) asked.push_back(std::move(word));
  const std::vector<net::Resolved> found = net::resolve_ipv4_all(asked, game.master_port);
  for (size_t i = 0; i < asked.size(); i++) {
    if (found[i].ok)
      add_once(st.masters, found[i].address);
    else if (st.note.empty() && !st.ships(asked[i]))  // the player's own, which they can put right
      st.note = found[i].error;
  }
  st.name_hubs(plan.community ? st.with_shared(st.k.from.hubs, net::SharedKind::hub)
                              : std::vector<std::string>{});
  st.community = plan.community;
  st.lists = static_cast<int>(asked.size() + st.web.size() + st.hubs.size());
  if (plan.community && game.query.protocol != 0) {
    const std::vector<std::string> ours =
        st.with_shared(st.k.from.hubmasters, net::SharedKind::master, true);
    st.lists += static_cast<int>(ours.size());
    resolve_all(st, ours, net::kMasterPort, st.own_masters);
  }
  if (plan.community)
    meet_rendezvous(st);
  else
    st.dir_on = false;
  name_servers(st, plan.servers);
  for (int n = 0; plan.book; ++n) {
    const console::Cvar* slot = st.other("adr" + std::to_string(n));
    if (slot == nullptr) break;
    name_servers(st, tokens_of(slot->value));
  }
  st.keep_named();
  pace_list(st, cfg);
  const bool fresh = !st.list_started || st.list_on != on;
  if (fresh) net::server_list_init(st.list, cfg, game.query, *on);
  if (!fresh) st.list.config = cfg;
  st.list_started = true;
  st.list_on = on;
  st.read_choices();

  const bool first = !std::exchange(st.opened, true);
  if (first || st.k.keep.reopen || given)
    ask_again(st, false);
  else
    st.rank_shown();
  return true;
}

void ServerBrowser::refresh() { ask_again(*st_, true); }

namespace {
void ask_again(ServerBrowser::State& st, bool pressed) {
  st.choose_sources(pressed);
  st.listed_us = st.now_us;
  st.framed = false;
  net::server_list_refresh(st.list, st.now_us);
  st.lay_known();
  if (st.dir_on) net::directory_refresh(st.dir, st.now_us);
  net::HttpOptions how;
  how.user_agent = st.game.name;
  how.redirects = 0;
  how.most_bytes = kWebMost;
  how.stall_s = http_wait(st);
  for (HttpListing& w : st.web) {
    if (w.going || !st.source_asked(w.url, pressed)) continue;
    net::http_start(w.fetch, w.url, how, static_cast<double>(st.now_us) / 1e6);
    w.going = true;
  }
  st.hook_ran = false;
  st.routes.finding = st.routes.ready = st.routes.started = false;
  st.routes.table = {};
  st.pick = 0;
  st.top = 0;
  st.rank_shown();
}
}  // namespace

void ServerBrowser::frame(double seconds) {
  State& st = *st_;
  st.carry += seconds * 1e6;
  const auto whole = static_cast<int64_t>(st.carry);
  st.now_us += whole;
  st.carry -= static_cast<double>(whole);
  st.step_wait();
  if (!st.opened) return;
  st.read_choices();
  st.since_asked += seconds;
  const bool over = net::server_list_done(st.list, st.now_us);
  if (st.k.pace.live_s >= 1 && st.since_asked >= st.k.pace.live_s && over && st.pick_entry() >= 0) {
    net::server_list_requery(st.list, st.pick_entry());
    st.since_asked = 0;
  }
  step_web(st);
  st.step_hubs();
  if (st.dir_on) {
    net::directory_update(st.dir, st.now_us);
    net::server_list_take_listed(st.list, st.dir, st.now_us);
  }
  st.ask_first();
  net::server_list_update(st.list, st.now_us);
  st.feed_known();
  refresh_hook(st);
  step_routes(st);
  st.step_quick(*this);
  st.framed = true;
  const int at = st.pick_entry();
  const net::Address was =
      at >= 0 ? st.list.entries[static_cast<size_t>(at)].address : net::Address{};
  st.rank_shown();
  if (at >= 0)
    for (size_t r = 0; r < st.rows.size(); ++r)
      if (st.list.entries[static_cast<size_t>(st.rows[r])].address == was)
        st.pick = static_cast<int>(r);
}

namespace {
void step_web(ServerBrowser::State& st) {
  const double now_s = static_cast<double>(st.now_us) / 1e6;
  for (HttpListing& w : st.web) {
    if (!w.going || !net::http_step(w.fetch, now_s)) continue;
    w.going = false;
    const bool came = w.fetch.state == net::HttpState::done && w.fetch.status < 400;
    if (!came) {
      const std::string why = w.fetch.state == net::HttpState::done
                                  ? net::http_status_text(w.fetch.status)
                                  : w.fetch.error;
      st.say("[HTTP] Failed to fetch '" + w.url + "': " + why);
      continue;
    }
    const int64_t today_s = st.unix_s();
    if (!st.words_given) st.known.source_answered(w.url, today_s);
    for (const net::Address& a : web_addresses(w)) {
      if (st.learns(a)) st.known.named(a, today_s);
      net::server_list_add(st.list, a, net::kServerFromMaster, st.now_us);
    }
  }
}
}  // namespace

namespace {
void refresh_hook(ServerBrowser::State& st) {
  if (st.hook_ran || !net::server_list_done(st.list, st.now_us)) return;
  st.hook_ran = true;
  if (st.con == nullptr || st.con->aliases().count("f_sbrefreshdone") == 0) return;
  st.con->append("f_sbrefreshdone");
}
}  // namespace

namespace {
void start_routes(ServerBrowser::State& st) {
  net::Transport* via = st.game.forwarder_net;
  if (via == nullptr && st.game.list_net == nullptr) {
    if (!st.routes.own_tried) {
      st.routes.own_tried = true;
      std::string why;
      net::open_udp_transport(st.routes.own, net::ipv4(0, 0, 0, 0, 0), &why);
    }
    if (st.routes.own.kind != net::TransportKind::none) via = &st.routes.own;
  }
  if (via == nullptr) return;
  st.routes.started = st.routes.finding = true;
  st.routes.finder.tries = st.k.hops.tries;
  st.routes.finder.timeout_us = int64_t{st.k.hops.wait_ms} * 1000;
  st.routes.finder.gap_us = std::max<int64_t>(1, 1000000 / std::max(1, st.k.hops.per_second));
  forward::route_finder_start(st.routes.finder, st.game.routes, *via, st.list, st.now_us);
}
}  // namespace

namespace {
void step_routes(ServerBrowser::State& st) {
  if (!st.k.hops.find || st.game.routes.ask == nullptr || !st.opened) return;
  if (!st.routes.started && net::server_list_done(st.list, st.now_us)) start_routes(st);
  if (!st.routes.finding) return;
  forward::route_finder_update(st.routes.finder, st.now_us);
  if (!forward::route_finder_done(st.routes.finder, st.now_us)) return;
  st.routes.table = forward::route_finder_table(st.routes.finder, st.list);
  st.routes.finding = false;
  st.routes.ready = true;
  if (std::exchange(st.routes.told, true)) return;
  int nearer = 0;
  for (const int i : st.rows) nearer += best(st, i).forwarders.empty() ? 0 : 1;
  st.after_key = nearer == 0   ? "No way is faster than the straight one."
                 : nearer == 1 ? "One server is nearer by another way."
                               : std::to_string(nearer) + " servers are nearer by another way.";
}
}  // namespace

namespace {
forward::Route best(const ServerBrowser::State& st, int index) {
  if (!st.routes.ready || index < 0 || index >= static_cast<int>(st.list.entries.size())) return {};
  return forward::best_route(st.routes.table, st.list.entries[static_cast<size_t>(index)].address);
}
}  // namespace

std::string ServerBrowser::latency_text(int index) const {
  if (const std::optional<forward::Route> way = route_to(index); way && !way->forwarders.empty())
    return "*" + std::to_string(way->ping_ms);
  const int ms = st_->list.entries[static_cast<size_t>(index)].ping_ms;
  return ms >= 0 ? std::to_string(ms) : std::string("-");
}

std::optional<forward::Route> ServerBrowser::route_to(int index) const {
  forward::Route r = best(*st_, index);
  if (!r.found) return std::nullopt;
  return r;
}

std::string ServerBrowser::route_words(int index) const {
  const forward::Route way = best(*st_, index);
  if (!st_->k.hops.find || !way.found || way.forwarders.empty()) return {};
  std::string said = std::to_string(way.ping_ms) + " through ";
  for (size_t i = 0; i < way.forwarders.size(); i++) {
    const auto& all = st_->list.entries;
    const auto hop = std::find_if(all.begin(), all.end(), [&](const net::ServerEntry& e) {
      return e.address == way.forwarders[i];
    });
    if (i > 0) said += " and ";
    said += hop == all.end() || hop->info.name.empty() ? net::to_string(way.forwarders[i])
                                                       : st_->plain_name(hop->info.name);
  }
  return way.direct_ms < 0 ? said : said + ", " + std::to_string(way.direct_ms) + " straight";
}

std::string ServerBrowser::path_summary() const {
  const State& st = *st_;
  if (!st.k.hops.find) return {};
  constexpr std::array<std::string_view, 3> kPlain = {"FINDING ROUTES", "NO ROUTE FOUND",
                                                      "DIRECT IS BEST"};
  const forward::Route way = best(st, st.pick_entry());
  const size_t stage = !st.routes.ready ? 0 : !way.found ? 1 : way.forwarders.empty() ? 2 : 3;
  if (stage < kPlain.size()) return std::string(kPlain[stage]);
  const size_t legs = way.forwarders.size();
  std::ostringstream said;
  said << "ROUTE " << legs << (legs > 1 ? " HOPS " : " HOP ") << way.ping_ms << " MS";
  return said.str();
}

bool ServerBrowser::settled() const {
  const State& st = *st_;
  if (!st.opened) return true;
  if (!st.framed || !net::server_list_done(st.list, st.now_us)) return false;
  if (st.dir_on && !net::directory_done(st.dir, st.now_us)) return false;
  for (const HttpListing& w : st.web)
    if (w.going) return false;
  for (const HubListing& h : st.hubs)
    if (h.going || h.reading.valid()) return false;
  const bool routes = st.k.hops.find && st.game.routes.ask != nullptr;
  return !routes || (st.routes.started ? !st.routes.finding : st.list.entries.empty());
}

BrowserSources ServerBrowser::sources() const {
  const State& st = *st_;
  BrowserSources s;
  s.masters = static_cast<int>(st.masters.size());
  s.community = static_cast<int>(st.own_masters.size());
  s.web = static_cast<int>(st.web.size());
  s.hubs = static_cast<int>(st.hubs.size());
  s.named = static_cast<int>(st.named.size() + st.game.also.size());
  s.lists = st.lists;
  const auto came = [](const net::HttpFetch& f) {
    return f.state == net::HttpState::idle || (f.state == net::HttpState::done && f.status < 400);
  };
  // One that answered a moment ago is not asked again: what it named is in the index.
  s.lists_heard = static_cast<int>(st.masters.size() - st.list.config.masters.size() +
                                   st.own_masters.size() - st.list.config.own_masters.size());
  for (const auto& m : st.list.masters) s.lists_heard += m.answered ? 1 : 0;
  for (const auto& m : st.list.own.masters) s.lists_heard += m.total >= 0 ? 1 : 0;
  for (const HttpListing& w : st.web) s.lists_heard += came(w.fetch) ? 1 : 0;
  for (const HubListing& h : st.hubs) s.lists_heard += came(h.fetch) ? 1 : 0;
  s.lan = !st.list.config.lan.empty();
  if (st.dir_on) s.rendezvous = net::to_string(st.dir.config.rendezvous);
  return s;
}

bool ServerBrowser::asks_masters() const {
  return !st_->masters.empty() || !st_->own_masters.empty() || !st_->web.empty();
}

// The list entry a typed target names: by its parsed address, or by its printed one as typed;
// the last that matches.
namespace {
int entry_for(const ServerBrowser::State& st, std::string_view typed) {
  const bool has_port = typed.find(':') != std::string_view::npos;
  const std::string full =
      has_port ? std::string(typed) : std::string(typed) + ":" + std::to_string(st.game.lan_first);
  net::Address parsed;
  const bool readable = net::parse_address(full, parsed);
  const auto names_it = [&](const net::ServerEntry& e) {
    return (readable && e.address == parsed) || net::to_string(e.address) == typed;
  };
  const auto& all = st.list.entries;
  const auto last = std::find_if(all.rbegin(), all.rend(), names_it);
  return last == all.rend() ? -1 : static_cast<int>(std::distance(last, all.rend())) - 1;
}
}  // namespace

// What the console reads about a route before the join, and the chain the forwarders make.
static std::vector<std::string> route_story(const forward::Route& way, std::string_view typed,
                                            std::string& chain) {
  if (!way.found) return {"No route found, trying to connect directly..."};
  if (way.forwarders.empty()) return {"Direct route is the best route, connecting directly..."};
  std::vector<std::string> hops(way.forwarders.size());
  std::transform(way.forwarders.begin(), way.forwarders.end(), hops.begin(),
                 [](const net::Address& a) { return net::to_string(a); });
  chain = std::accumulate(
      std::next(hops.begin()), hops.end(), hops.front(),
      [](std::string all, const std::string& h) { return std::move(all.append("@").append(h)); });
  const std::string ms = std::to_string(way.ping_ms) + " ms";
  std::ostringstream tail;
  tail << "Connecting using " << hops.size() << (hops.size() > 1 ? " proxies" : " proxy")
       << " with best ping " << ms;
  std::vector<std::string> said(hops.size() + 3);
  said.front() = "Shortest path length: " + ms;
  for (size_t i = 0; i < hops.size(); ++i) said[i + 1] = "  " + hops[i];
  said[hops.size() + 1] = "  " + std::string(typed);
  said.back() = tail.str();
  return said;
}

void ServerBrowser::route_join(std::string_view target, bool watch) {
  State& st = *st_;
  std::string chain;
  for (const std::string& line : route_story(best(st, entry_for(st, target)), target, chain))
    st.say(line);
  if (st.other("cl_proxyaddr") != nullptr) st.put("cl_proxyaddr", chain);
  // A game that can watch has a command for it; one that reads a setting gets the setting.
  const bool observes = watch && st.con != nullptr && st.con->has_command("observe");
  if (watch && !observes && st.other("spectator") != nullptr) st.put("spectator", "1");
  if (st.con != nullptr) st.con->append((observes ? "observe " : "connect ") + std::string(target));
}

}  // namespace ge::serverlist
