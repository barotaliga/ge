// The server browser page's list: where the servers come from at each open (the configured
// sources or one open's words), the sockets, the web lists, the clock and each frame's steps,
// the files kept between sessions, the hook run when a refresh is over, and the routes through
// forwarders with the join that takes them.
//
// ge:summary JOIN A GAME's asking side: sources, sockets, web lists, kept files, the clock, routes
// ge:keywords server-browser web-master-list binary-master-list sb-cache servers-txt
// ge:keywords f_sbrefreshdone address-book route-join cl_proxyaddr cl_reach page-clock
// ge:skill net ui
// ge:test tests/browser_server_browser_test.cpp

#include <algorithm>
#include <array>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <numeric>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "browser/browser_state.hpp"
#include "net/sim_network.hpp"
#include "net/udp_socket.hpp"

namespace ge::browser {
namespace {
net::Transport* list_socket(ServerBrowser::State& st);
void lan_ports(const ServerBrowser::State& st, net::ServerListConfig& cfg);
void meet_rendezvous(ServerBrowser::State& st);
void pace_list(const ServerBrowser::State& st, net::ServerListConfig& cfg);
bool read_kept_list(ServerBrowser::State& st);
void step_web(ServerBrowser::State& st);
void write_caches(ServerBrowser::State& st);
void keep_master_lists(const ServerBrowser::State& st);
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
  std::vector<WebList> web;
  bool lan = false, community = false, book = false;
};

// A master word that is a list on the web; false (and said) for a broken one.
bool web_word(ServerBrowser::State& st, const std::string& word, std::vector<WebList>& into) {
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
  const std::vector<std::string> got = split_words(flat);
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
  plan.masters = split_words(st.k.from.masters);
  plan.masters.insert(plan.masters.end(), st.game.masters.begin(), st.game.masters.end());
  plan.servers = split_words(st.k.from.servers);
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

std::filesystem::path kept_dir(const ServerBrowser::State& st) {
  return std::filesystem::path(st.game.folder) / "sb";
}

std::filesystem::path master_file(const ServerBrowser::State& st, const net::Address& a) {
  std::string name = net::to_string(a);
  std::replace(name.begin(), name.end(), '.', '_');
  std::replace(name.begin(), name.end(), ':', '_');
  return kept_dir(st) / "cache" / (name + ".txt");
}

std::optional<std::string> slurp(const std::filesystem::path& path) {
  std::ifstream in(path, std::ios::binary);
  if (!in) return std::nullopt;
  std::ostringstream all;
  all << in.rdbuf();
  return all.str();
}

bool spill(const std::filesystem::path& path, const std::string& text) {
  std::error_code ignored;
  if (path.has_parent_path()) std::filesystem::create_directories(path.parent_path(), ignored);
  std::FILE* file = std::fopen(path.string().c_str(), "wb");
  if (file == nullptr) return false;
  const bool all = std::fwrite(text.data(), 1, text.size(), file) == text.size();
  return std::fclose(file) == 0 && all;
}

int32_t asks_a_second(const ServerBrowser::State& st) {
  if (st.own.pace < 0) return st.k.pace.per_second;
  if (st.own.pace > 0) return std::min<int32_t>(st.own.pace, 100);
  const console::Cvar* rate = st.other("rate");
  const double r = rate != nullptr ? rate->number : 15000;
  return std::clamp(static_cast<int32_t>(r / 450), 1, 100);
}

double http_wait(const ServerBrowser::State& st) {
  const console::Cvar* c = st.other("cl_http_timeout");
  return c == nullptr ? 15.0 : std::max(1.0, c->number);
}

// A web list's answer read as addresses: a line each, or packed records.
std::vector<net::Address> web_addresses(const WebList& w) {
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
  if (st.game.query.listing == 0 || st.k.from.rendezvous.empty()) return;
  if (!resolve_word(st, st.k.from.rendezvous, 3478, meet)) return;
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

// The kept list on a first open; true when it gave servers.
namespace {
bool read_kept_list(ServerBrowser::State& st) {
  const std::optional<std::string> text = slurp(kept_dir(st) / "servers.txt");
  int bad = 0;
  const int got = text ? net::server_list_read_cache(st.list, *text, &bad) : 0;
  st.say(got > 0   ? "Successfully read " + std::to_string(got) + " servers"
         : bad > 0 ? std::string("Corrupted data")
                   : std::string("No servers read"));
  st.skip_list_write = got > 0;
  return got > 0;
}
}  // namespace

bool ServerBrowser::open(const BrowserGame& game) {
  State& st = *st_;
  st.game = game;
  st.note.clear();
  if (game.query.status == nullptr) {
    st.note = "this game names no server protocol";
    return false;
  }
  net::Transport* on = list_socket(st);
  if (on == nullptr) return false;
  const bool given = std::exchange(st.sources_given, false);
  Plan plan;
  (given ? plan_from_words : plan_from_settings)(st, plan);
  st.sources.clear();

  net::ServerListConfig cfg;
  if (plan.lan) lan_ports(st, cfg);
  st.web = std::move(plan.web);
  for (const std::string& word : plan.masters) {
    net::Address a;
    if (!web_word(st, word, st.web) && resolve_word(st, word, game.master_port, a))
      add_once(cfg.masters, a);
  }
  st.community = plan.community;
  if (plan.community && game.query.protocol != 0)
    resolve_all(st, split_words(st.k.from.hubmasters), 27900, cfg.own_masters);
  if (plan.community)
    meet_rendezvous(st);
  else
    st.dir_on = false;
  resolve_all(st, plan.servers, game.lan_first, cfg.servers);
  for (int n = 0; plan.book; ++n) {
    const console::Cvar* slot = st.other("adr" + std::to_string(n));
    if (slot == nullptr) break;
    resolve_all(st, split_words(slot->value), game.lan_first, cfg.servers);
  }
  pace_list(st, cfg);
  const bool fresh = !st.list_started || st.list_on != on;
  if (fresh) net::server_list_init(st.list, cfg, game.query, *on);
  if (!fresh) st.list.config = cfg;
  st.list_started = true;
  st.list_on = on;
  st.read_choices();

  const bool first = !std::exchange(st.opened, true);
  const bool from_cache = first && st.k.keep.list && !game.folder.empty() && read_kept_list(st);
  if ((first && !from_cache) || st.k.keep.reopen || given)
    refresh();
  else
    st.build_rows();
  return true;
}

void ServerBrowser::refresh() {
  State& st = *st_;
  net::server_list_refresh(st.list, st.now_us);
  if (st.dir_on) net::directory_refresh(st.dir, st.now_us);
  net::HttpOptions how;
  how.user_agent = st.game.name;
  how.redirects = 0;
  how.most_bytes = kWebMost;
  how.stall_s = http_wait(st);
  for (WebList& w : st.web) {
    net::http_start(w.fetch, w.url, how, static_cast<double>(st.now_us) / 1e6);
    w.going = true;
  }
  if (!st.game.folder.empty())
    for (const net::Address& m : st.list.config.masters) {
      const std::optional<std::string> kept = slurp(master_file(st, m));
      if (!kept) continue;
      for (const net::Address& a : net::parse_address_lines(*kept))
        net::server_list_add(st.list, a, net::kServerFromCache, st.now_us);
    }
  st.cache_written = false;
  st.hook_ran = false;
  st.routes.finding = st.routes.ready = st.routes.started = false;
  st.routes.table = {};
  st.pick = 0;
  st.top = 0;
  st.build_rows();
}

void ServerBrowser::frame(double seconds) {
  State& st = *st_;
  st.carry += seconds * 1e6;
  const auto whole = static_cast<int64_t>(st.carry);
  st.now_us += whole;
  st.carry -= static_cast<double>(whole);
  if (!st.opened) return;
  st.read_choices();
  st.since_asked += seconds;
  const bool over = net::server_list_done(st.list, st.now_us);
  if (st.k.pace.live_s >= 1 && st.since_asked >= st.k.pace.live_s && over && st.pick_entry() >= 0) {
    net::server_list_requery(st.list, st.pick_entry());
    st.since_asked = 0;
  }
  step_web(st);
  if (st.dir_on) {
    net::directory_update(st.dir, st.now_us);
    net::server_list_take_listed(st.list, st.dir, st.now_us);
  }
  net::server_list_update(st.list, st.now_us);
  write_caches(st);
  refresh_hook(st);
  step_routes(st);
  const int at = st.pick_entry();
  const net::Address was =
      at >= 0 ? st.list.entries[static_cast<size_t>(at)].address : net::Address{};
  st.build_rows();
  if (at >= 0)
    for (size_t r = 0; r < st.rows.size(); ++r)
      if (st.list.entries[static_cast<size_t>(st.rows[r])].address == was)
        st.pick = static_cast<int>(r);
}

namespace {
void step_web(ServerBrowser::State& st) {
  const double now_s = static_cast<double>(st.now_us) / 1e6;
  for (WebList& w : st.web) {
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
    for (const net::Address& a : web_addresses(w))
      net::server_list_add(st.list, a, net::kServerFromMaster, st.now_us);
  }
}
}  // namespace

namespace {
void keep_master_lists(const ServerBrowser::State& st) {
  const size_t n = std::min(st.list.masters.size(), st.list.config.masters.size());
  for (size_t m = 0; m < n; ++m) {
    const net::ServerList::Master& asked = st.list.masters[m];
    if (asked.answered)
      spill(master_file(st, st.list.config.masters[m]), net::address_lines(asked.got));
  }
}
}  // namespace

namespace {
void write_caches(ServerBrowser::State& st) {
  if (st.cache_written || !net::server_list_done(st.list, st.now_us)) return;
  st.cache_written = true;
  const bool skip = std::exchange(st.skip_list_write, false);
  if (st.game.folder.empty()) return;
  if (st.k.keep.masters) keep_master_lists(st);
  if (!st.k.keep.list || skip) return;
  const std::filesystem::path target = kept_dir(st) / "servers.txt";
  const std::string text = net::server_list_cache_text(st.list);
  st.say(spill(target, text) ? std::string("Wrote server list contents to disk")
                             : "Couldn't write " + target.string() + ".");
}
}  // namespace

namespace {
void refresh_hook(ServerBrowser::State& st) {
  if (st.hook_ran || !net::server_list_done(st.list, st.now_us)) return;
  st.hook_ran = true;
  if (st.con == nullptr || st.con->aliases().count("f_sbrefreshdone") == 0) return;
  const console::Cvar* triggers = st.other("tp_triggers");
  if (triggers == nullptr || triggers->on()) st.con->append("f_sbrefreshdone");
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
  const std::vector<std::string> skip = split_words(st.k.hops.skip);
  std::erase_if(st.routes.finder.asked, [&](const forward::RouteFinder::Asked& a) {
    const std::string printed = net::to_string(a.forwarder);
    return std::any_of(skip.begin(), skip.end(), [&](const std::string& part) {
      return printed.find(part) != std::string::npos;
    });
  });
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
}
}  // namespace

namespace {
forward::Route best(const ServerBrowser::State& st, int index) {
  if (!st.routes.ready || index < 0 || index >= static_cast<int>(st.list.entries.size())) return {};
  return forward::best_route(st.routes.table, st.list.entries[static_cast<size_t>(index)].address);
}
}  // namespace

std::string ServerBrowser::ping_words(int index) const {
  if (const std::optional<forward::Route> way = route_to(index); way && !way->forwarders.empty())
    return "*" + std::to_string(way->ping_ms);
  const int ms = st_->list.entries[static_cast<size_t>(index)].ping_ms;
  return ms >= 0 ? std::to_string(ms) : std::string("-");
}

std::optional<forward::Route> ServerBrowser::route_to(int index) const {
  const forward::Route r = best(*st_, index);
  if (!r.found) return std::nullopt;
  return r;
}

std::string ServerBrowser::route_words() const {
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

bool ServerBrowser::asks_anywhere() const {
  const net::ServerListConfig& c = st_->list.config;
  return !c.lan.empty() || !c.masters.empty() || !c.own_masters.empty() || !st_->web.empty();
}

bool ServerBrowser::asks_masters() const {
  const net::ServerListConfig& c = st_->list.config;
  return !c.masters.empty() || !c.own_masters.empty() || !st_->web.empty();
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
std::vector<std::string> route_story(const forward::Route& way, std::string_view typed,
                                     std::string& chain) {
  if (!way.found) return {"No route found, trying to connect directly..."};
  if (way.forwarders.empty()) return {"Direct route is the best route, connecting directly..."};
  std::vector<std::string> hops(way.forwarders.size());
  std::transform(way.forwarders.begin(), way.forwarders.end(), hops.begin(),
                 [](const net::Address& a) { return net::to_string(a); });
  chain = std::accumulate(std::next(hops.begin()), hops.end(), hops.front(),
                          [](std::string all, const std::string& h) { return all + "@" + h; });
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
  if (watch && st.other("spectator") != nullptr) st.put("spectator", "1");
  if (st.con != nullptr) st.con->append("connect " + std::string(target));
}

}  // namespace ge::browser
