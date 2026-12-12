// The server browser page: the list's config from the cvars, the keys, the table drawn
// (servers_page.hpp).
//
// - THE COLUMNS (`sb_show<column>` 0 or 1): the name always, then the address (`sb_showaddress`,
//   0), the mode, the game folder (`sb_showgamedir`, 0), the map (`sb_showmap`, 1), the players
//   (`sb_showplayers`, 1), the frag and time limits (`sb_showfraglimit`, `sb_showtimelimit`, 0),
//   the ping (`sb_showping`, 1) and the skill; the optional ones left out first when the name
//   would be squeezed. `sb_status` 0 drops the footer's two lines about the selected server.
// - THE SORT (`sb_sortservers`, "32"): column codes read left to right, the first that tells two
//   servers apart deciding: 1 name, 2 address, 3 ping, 4 game folder, 5 map, 6 players, 7 frag
//   limit, 8 time limit, and our own m mode and s skill; a `-` sorts the codes after it high to
//   low;
//   "" sorts the playing and not full first, then the full, then the empty. LEFT and RIGHT put a
//   column's code in front of the rest, the one already in front turned round.
//
// ge:summary The server browser page's settings: its cvars, sort, filters and opening the list
// ge:keywords server-browser servers page cvars settings sort filter open master
// ge:skill ui net
// ge:test tests/shooters_edge_servers_page_test.cpp
#include "shooters_edge/menu/servers_page.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string_view>
#include <utility>

#include "console/console.hpp"
#include "net/rendezvous.hpp"
#include "shooters_edge/menu/servers_page_internal.hpp"
#include "ui/font.hpp"

namespace shooters_edge::menu {

using namespace detail::servers_page;

namespace {

// Whether `w` is a web address (`http://` or `https://`, any case).
bool web_address(std::string_view w) {
  const auto starts = [&w](std::string_view p) {
    if (w.size() < p.size()) return false;
    for (size_t i = 0; i < p.size(); ++i)
      if (std::tolower(static_cast<unsigned char>(w[i])) != p[i]) return false;
    return true;
  };
  return starts("http://") || starts("https://");
}

}  // namespace

namespace {

namespace ui = ge::ui;
namespace gn = ge::net;

constexpr int32_t kPingBounds[] = {0, 50, 100, 150, 250};  // P steps through them

// The columns LEFT and RIGHT put first, in order, with their codes in `sb_sortservers`.
struct SortCode {
  char code;
  gn::ServerColumn column;
  const char* key;  // ServerColumn::key's info key
  const char* word;
};
constexpr SortCode kSortCodes[] = {{'3', gn::ServerColumn::ping, "", "ping"},
                                   {'6', gn::ServerColumn::players, "", "players"},
                                   {'1', gn::ServerColumn::name, "", "name"},
                                   {'5', gn::ServerColumn::map, "", "map"},
                                   {'m', gn::ServerColumn::mode, "", "mode"},
                                   {'4', gn::ServerColumn::game, "", "game"},
                                   {'2', gn::ServerColumn::address, "", "address"},
                                   {'7', gn::ServerColumn::key, "fraglimit", "frag limit"},
                                   {'8', gn::ServerColumn::key, "timelimit", "time limit"},
                                   {'s', gn::ServerColumn::skill, "", "skill"}};

const SortCode* sort_code(char c) {
  for (const SortCode& k : kSortCodes)
    if (k.code == c) return &k;
  return nullptr;
}

}  // namespace

namespace detail::servers_page {

std::vector<std::string> split_words(const std::string& text) {
  std::vector<std::string> out;
  size_t at = 0;
  while (at < text.size()) {
    while (at < text.size() && (text[at] == ' ' || text[at] == ',' || text[at] == ';')) at++;
    size_t end = at;
    while (end < text.size() && text[end] != ' ' && text[end] != ',' && text[end] != ';') end++;
    if (end > at) out.push_back(text.substr(at, end - at));
    at = end;
  }
  return out;
}

std::string upper(std::string s) {
  for (char& c : s) c = static_cast<char>(c >= 'a' && c <= 'z' ? c - 'a' + 'A' : c);
  return s;
}

// Text a server sent, made printable: the classic high-bit "gold" letters folded to plain ones,
// control bytes dropped.
std::string printable(const std::string& s) {
  std::string out;
  out.reserve(s.size());
  for (char ch : s) {
    auto c = static_cast<unsigned char>(ch & 0x7f);
    if (c >= 0x12 && c <= 0x1b) c = static_cast<unsigned char>('0' + (c - 0x12));
    if (c < 0x20 || c == 0x7f) continue;
    out += static_cast<char>(c);
  }
  return out;
}

}  // namespace detail::servers_page

ServersPage::~ServersPage() {
  gn::close_transport(own_);
  gn::close_transport(route_own_);
  gn::close_transport(listing_own_);
}

void ServersPage::add_cvars(ge::console::Console& con) {
  con.cvars().bind({.name = "sb_lan",
                    .fallback = "1",
                    .flags = ge::console::kArchive,
                    .help = "Whether JOIN A GAME looks for servers on the LAN, by a broadcast.",
                    .kind = ge::console::CvarKind::boolean,
                    .values = "0: no; 1: yes (the default)",
                    .related = "sb_masters"},
                   &lan_);
  con.cvars().bind(
      {.name = "sb_masters",
       .fallback = "",
       .flags = ge::console::kArchive,
       .help = "The masters JOIN A GAME asks for their servers, beside those the loaded game's own "
               "server lists name.",
       .kind = ge::console::CvarKind::text,
       .values = "\"\": none of your own (the default); TEXT: host:port words with spaces between",
       .related = "sb_servers sb_mastercache"},
      &masters_);
  con.cvars().bind(
      {.name = "sb_hubmasters",
       .fallback = "",
       .flags = ge::console::kArchive,
       .help = "The community masters JOIN A GAME asks: the ones our own servers announce "
               "themselves to (sv_master), a hub's.",
       .kind = ge::console::CvarKind::text,
       .values = "\"\": none (the default); TEXT: host:port words with spaces between (port "
                 "27900 when none is given)"},
      &hub_masters_);
  con.cvars().bind(
      {.name = "sb_rendezvous",
       .fallback = "",
       .flags = ge::console::kArchive,
       .help = "The rendezvous whose list JOIN A GAME reads: the matches our own servers and "
               "windows list there (sv_visibility listed), even behind a home router.",
       .kind = ge::console::CvarKind::text,
       .values = "\"\": none (the default); TEXT: host:port (port 3478 when none is given)",
       .related = "sb_masters sv_visibility"},
      &rendezvous_);
  con.cvars().bind({.name = "sb_servers",
                    .fallback = "",
                    .flags = ge::console::kArchive,
                    .help = "The servers JOIN A GAME always asks, your favourites.",
                    .kind = ge::console::CvarKind::text,
                    .values = "\"\": none (the default); TEXT: host:port words with spaces between",
                    .related = "sb_masters"},
                   &servers_);
  con.cvars().bind({.name = "sb_hidefull",
                    .fallback = "0",
                    .flags = ge::console::kArchive,
                    .help = "Whether JOIN A GAME hides the servers with every slot taken (F).",
                    .kind = ge::console::CvarKind::boolean,
                    .values = "0: shows them (the default); 1: hides them",
                    .related = "sb_hideempty"},
                   &hide_full_);
  con.cvars().bind({.name = "sb_hideempty",
                    .fallback = "0",
                    .flags = ge::console::kArchive,
                    .help = "Whether JOIN A GAME hides the servers nobody is playing on (E).",
                    .kind = ge::console::CvarKind::boolean,
                    .values = "0: shows them (the default); 1: hides them",
                    .related = "sb_hidenotempty sb_hidefull"},
                   &hide_empty_);
  con.cvars().bind(
      {.name = "sb_mode",
       .fallback = "",
       .flags = ge::console::kArchive,
       .help = "The one mode JOIN A GAME shows (M steps through those the servers name).",
       .kind = ge::console::CvarKind::text,
       .values = "\"\": every mode (the default); TEXT: a mode, such as ffa, team, duel or coop",
       .related = "sb_info_filter"},
      &mode_);
  con.cvars().bind({.name = "sb_maxping",
                    .fallback = "0",
                    .flags = ge::console::kArchive,
                    .help = "The highest ping JOIN A GAME shows, in milliseconds (P).",
                    .kind = ge::console::CvarKind::integer,
                    .min = 0,
                    .max = 999,
                    .values = "0: any ping (the default); 1-999: hide servers slower than this",
                    .related = "sb_showping"},
                   &max_ping_);
  using ge::console::CvarKind;
  const auto flag = [&](const char* name, const char* fallback, const char* help,
                        const char* values, bool* field) {
    con.cvars().bind({.name = name,
                      .fallback = fallback,
                      .flags = ge::console::kArchive,
                      .help = help,
                      .kind = CvarKind::boolean,
                      .values = values},
                     field);
  };
  const auto number = [&](const char* name, const char* fallback, const char* help,
                          const char* values, int32_t lo, int32_t hi, int32_t* field) {
    con.cvars().bind({.name = name,
                      .fallback = fallback,
                      .flags = ge::console::kArchive,
                      .help = help,
                      .kind = CvarKind::integer,
                      .min = static_cast<double>(lo),
                      .max = static_cast<double>(hi),
                      .values = values},
                     field);
  };
  flag("sb_hidenotempty", "0", "Whether JOIN A GAME hides the servers somebody is on.",
       "0: shows them (the default); 1: only the empty servers are listed", &hide_not_empty_);
  flag("sb_hidedead", "1", "Whether JOIN A GAME hides the servers that didn't answer.",
       "0: lists them with no ping; 1: hides them (the default)", &hide_dead_);
  flag("sb_hidehighping", "0", "Whether JOIN A GAME hides the servers above sb_pinglimit.",
       "0: shows them (the default); 1: hides them", &hide_high_);
  number("sb_pinglimit", "80",
         "The ping above which sb_hidehighping hides a server, in milliseconds.",
         "80: the default; 0-999: that many milliseconds", 0, 999, &ping_limit_);
  con.cvars().bind(
      {.name = "sb_info_filter",
       .fallback = "",
       .flags = ge::console::kArchive,
       .help = "Words on the servers' own settings that show or hide them in JOIN A GAME.",
       .kind = CvarKind::text,
       .values =
           "\"\": every server (the default); TEXT: +key or -key words, each with =pattern if "
           "you like, such as +map=dm or -*gamedir=fortress",
       .related = "sb_mode"},
      &info_filter_);
  flag("sb_showaddress", "0", "Whether JOIN A GAME shows each server's address.",
       "0: no (the default); 1: yes", &show_address_);
  flag("sb_showping", "1", "Whether JOIN A GAME shows each server's ping.",
       "0: no; 1: yes (the default)", &show_ping_);
  flag("sb_showgamedir", "0", "Whether JOIN A GAME shows the game folder each server runs.",
       "0: no (the default); 1: yes", &show_game_);
  flag("sb_showmap", "1", "Whether JOIN A GAME shows each server's map.",
       "0: no; 1: yes (the default)", &show_map_);
  flag("sb_showplayers", "1", "Whether JOIN A GAME shows each server's players and slots.",
       "0: no; 1: yes (the default)", &show_players_);
  flag("sb_showfraglimit", "0", "Whether JOIN A GAME shows each server's frag limit.",
       "0: no (the default); 1: yes", &show_fl_);
  flag("sb_showtimelimit", "0", "Whether JOIN A GAME shows each server's time limit.",
       "0: no (the default); 1: yes", &show_tl_);
  flag("sb_status", "1", "Whether JOIN A GAME shows the selected server's facts and players.",
       "0: no; 1: yes (the default)", &status_);
  con.cvars().bind(
      {.name = "sb_sortservers",
       .fallback = "32",
       .flags = ge::console::kArchive,
       .help = "How JOIN A GAME sorts its servers: column codes, the first that differs deciding.",
       .kind = CvarKind::text,
       .values =
           "\"\": the busy servers first; TEXT: codes 1 name, 2 address, 3 ping, 4 game, 5 map, "
           "6 players, 7 frag limit, 8 time limit, m mode, s skill, a - before the ones to "
           "sort high to low (32, the default: by ping, then address)",
       .related = "sb_showping"},
      &sort_servers_);
  number("sb_inforetries", "3", "How many times JOIN A GAME asks a server before giving it up.",
         "3: the default; 1-10: that many queries", 1, 10, &info_retries_);
  number("sb_infotimeout", "1000", "How long JOIN A GAME waits for a server before asking again.",
         "1000: the default; 100-10000: that many milliseconds", 100, 10000, &info_timeout_);
  number("sb_infospersec", "100", "How many servers JOIN A GAME asks a second.",
         "100: the default; 10-1000: that many queries a second", 10, 1000, &infos_per_s_);
  number("sb_masterretries", "3", "How many times JOIN A GAME asks a master for its servers.",
         "3: the default; 1-10: that many asks", 1, 10, &master_retries_);
  number("sb_mastertimeout", "1000", "How long JOIN A GAME waits for a master before asking again.",
         "1000: the default; 100-10000: that many milliseconds", 100, 10000, &master_timeout_);
  con.cvars().bind({.name = "sb_liveupdate",
                    .fallback = "2",
                    .flags = ge::console::kArchive,
                    .help = "How often JOIN A GAME asks the selected server again, so its players "
                            "and scores stay current.",
                    .kind = CvarKind::number,
                    .min = 0,
                    .max = 60,
                    .values = "0: never; 2: every 2 seconds (the default); 1-60: that many seconds",
                    .related = "sb_status"},
                   &live_update_);
  number("sb_autohide", "1", "Whether joining a server from JOIN A GAME closes the menu.",
         "0: the menu stays open; 1: it closes (the default); 2: it closes too", 0, 2, &autohide_);
  flag("sb_colorservers", "0",
       "Whether JOIN A GAME colours each server: grey when locked, green when very near.",
       "0: no (the default); 1: grey for a password or a cheat guard, green under 30 ms",
       &colour_servers_);
  flag("sb_findroutes", "0",
       "Whether JOIN A GAME looks for faster routes to the servers through forwarders.",
       "0: no (the default); 1: yes, and joining goes the fastest way", &find_routes_);
  number("sb_showproxies", "1", "Whether JOIN A GAME lists the forwarders among the servers.",
         "0: hidden; 1: listed (the default); 2: only the forwarders", 0, 2, &show_proxies_);
  con.cvars().bind({.name = "sb_ignore_proxy",
                    .fallback = "",
                    .flags = ge::console::kArchive,
                    .help = "Forwarders JOIN A GAME leaves out of its routes.",
                    .kind = CvarKind::text,
                    .values = "\"\": none (the default); TEXT: addresses, or parts of them, with "
                              "spaces between",
                    .related = "sb_findroutes"},
                   &ignore_proxy_);
  number("sb_proxinfopersec", "10", "How many forwarders JOIN A GAME asks a second.",
         "10: the default; 1-100: that many a second", 1, 100, &prox_per_s_);
  number("sb_proxretries", "3", "How many times JOIN A GAME asks a forwarder for its servers.",
         "3: the default; 1-10: that many asks", 1, 10, &prox_retries_);
  number("sb_proxtimeout", "1000",
         "How long JOIN A GAME waits for a forwarder before asking again.",
         "1000: the default; 100-10000: that many milliseconds", 100, 10000, &prox_timeout_);
  con.add_command(
      "connectbr",
      "connectbr <host>[:port]: Joins a server by the fastest route the server browser found.",
      [this](ge::console::Console& c, const ge::console::Args& a) {
        if (a.size() < 2)
          c.print("connectbr: name a server (connectbr 192.168.1.20)");
        else
          connect_by_route(c, a[1], false);
      });
  con.set_command_related("connectbr", "connect observebr");
  con.add_command(
      "observebr",
      "observebr <host>[:port]: Watches a server by the fastest route the server browser found.",
      [this](ge::console::Console& c, const ge::console::Args& a) {
        if (a.size() < 2)
          c.print("observebr: name a server (observebr 192.168.1.20)");
        else
          connect_by_route(c, a[1], true);
      });
  con.set_command_related("observebr", "connectbr");
  flag("sb_listcache", "0",
       "Whether JOIN A GAME keeps its list between sessions, shown at once the next time.",
       "0: no (the default); 1: yes, in sb/servers.txt in the game's folder", &list_cache_);
  flag("sb_mastercache", "1",
       "Whether each master's last list is kept, asked when the master is silent.",
       "0: no; 1: yes (the default), in sb/cache in the game's folder", &master_cache_);
  flag("sb_autoupdate", "1", "Whether JOIN A GAME looks for servers again each time it opens.",
       "0: the last list stays until you press R; 1: yes (the default)", &autoupdate_);
  con_ = &con;
  // What a player reads next after each of these (the Related line in their help).
  constexpr std::pair<const char*, const char*> kRelated[] = {
      {"sb_autohide", "sb_autoupdate"},
      {"sb_autoupdate", "sb_autohide sb_listcache"},
      {"sb_findroutes", "cl_proxyaddr sb_ignore_proxy"},
      {"sb_hidedead", "sb_hideempty sb_hidefull"},
      {"sb_inforetries", "sb_infotimeout sb_infospersec"},
      {"sb_infotimeout", "sb_inforetries"},
      {"sb_listcache", "sb_mastercache"},
      {"sb_mastercache", "sb_listcache sb_masters"},
      {"sb_masterretries", "sb_mastertimeout sb_masters"},
      {"sb_mastertimeout", "sb_masterretries"},
      {"sb_proxinfopersec", "sb_proxretries"},
      {"sb_proxretries", "sb_proxtimeout"},
      {"sb_proxtimeout", "sb_proxretries"},
      {"sb_showaddress", "sb_showmap sb_showping"},
      {"sb_showfraglimit", "sb_showtimelimit"},
      {"sb_showgamedir", "sb_showmap"},
      {"sb_showmap", "sb_showplayers"},
      {"sb_showping", "sb_maxping"},
      {"sb_showtimelimit", "sb_showfraglimit"},
      {"sb_status", "sb_liveupdate"},
      {"sb_colorservers", "sb_maxping"},
      {"sb_infospersec", "sb_inforetries"},
      {"sb_hidenotempty", "sb_hidedead sb_showplayers"},
      {"sb_hubmasters", "sv_master sb_mastercache"},
      {"sb_showplayers", "sb_hidenotempty sb_showping"},
      {"sb_showproxies", "sb_findroutes"},
  };
  for (const auto& [word, related] : kRelated) con.set_related(word, related);
}

namespace {

// Quake II's `ui_sortservers` as keys: one column either way, ties by the name the same way.
std::vector<gn::ServerSortKey> game_sort_keys(int32_t v) {
  if (v == 0) return {};  // the order found: `update` puts the rows back in the list's order
  constexpr gn::ServerColumn kColumn[] = {gn::ServerColumn::name, gn::ServerColumn::game,
                                          gn::ServerColumn::map, gn::ServerColumn::players,
                                          gn::ServerColumn::ping};
  const bool back = v < 0;
  const gn::ServerColumn c = kColumn[std::clamp(std::abs(v), 1, 5) - 1];
  std::vector<gn::ServerSortKey> keys = {
      {c, c == gn::ServerColumn::players ? !back : back, {}}};  // its players run most first
  if (c != gn::ServerColumn::name) keys.push_back({gn::ServerColumn::name, back, {}});
  return keys;
}

}  // namespace

// The servers asked a second: `sb_infospersec`, or Quake II's `ui_pingrate` while it is bound.
int32_t ServersPage::ping_rate() const {
  if (game_ping_rate < 0) return infos_per_s_;
  if (game_ping_rate > 0) return std::min(game_ping_rate, 100);
  const ge::console::Cvar* rate = con_ != nullptr ? con_->cvars().find("rate") : nullptr;
  const int32_t bytes = rate != nullptr ? std::atoi(rate->value.c_str()) : 15000;
  return std::clamp(bytes / 450, 1, 100);  // a reply's 450 bytes in the player's rate
}

void ServersPage::read_settings() {
  if (game_sort != game_sort_seen_) {
    game_sort_seen_ = game_sort;
    sort_seen_ = "\x01";  // read again below
  }
  if (sort_servers_ != sort_seen_) {
    sort_seen_ = sort_servers_;
    sort_keys_.clear();
    if (game_sort != kNoGameSort) sort_keys_ = game_sort_keys(game_sort);
    bool down = false;
    for (const char c : game_sort != kNoGameSort ? std::string() : sort_servers_) {
      if (c == '-') {
        down = true;
        continue;
      }
      const SortCode* k = sort_code(c);
      if (k == nullptr) break;  // an unknown code ends the sort
      sort_keys_.push_back({k->column, down, k->key});
    }
  }
  if (info_filter_ != info_seen_) {
    info_seen_ = info_filter_;
    std::vector<std::string> problems;
    info_rules_ = gn::parse_info_filter(info_filter_, &problems);
    info_problem_ = problems.empty() ? "" : problems.front();
  }
}

bool ServersPage::sorted_by(gn::ServerColumn c) const {
  return !sort_keys_.empty() && sort_keys_.front().column == c;
}

std::string ServersPage::sort_words() const {
  if (game_sort == 0) return "as found";  // Quake II's ui_sortservers 0
  if (sort_keys_.empty()) return "busy first";
  std::string out;
  for (size_t i = 0; i < sort_keys_.size() && i < 2; i++) {
    const gn::ServerSortKey& k = sort_keys_[i];
    const char* word = gn::server_column_name(k.column);
    for (const SortCode& c : kSortCodes)
      if (c.column == k.column && k.key == c.key) word = c.word;
    if (i > 0) out += ", then ";
    out += word;
    if (k.descending) out += " (high to low)";
  }
  return out;
}

void ServersPage::sort_step(int dir) {
  if (game_sort != kNoGameSort) {  // Quake II's columns in turn, its setting left as it is
    const int32_t at = std::abs(game_sort);
    game_sort = ((at == 0 ? (dir > 0 ? 0 : 1) : at) - 1 + dir + 5) % 5 + 1;
    return;
  }
  // The code in front now, and the next or last in LEFT and RIGHT's order.
  const std::string& text = sort_servers_;
  const size_t lead = !text.empty() && text[0] == '-' ? 1 : 0;
  int at = -1;
  constexpr int kN = static_cast<int>(std::size(kSortCodes));
  for (int i = 0; i < kN; i++)
    if (lead < text.size() && kSortCodes[i].code == text[lead]) at = i;
  const char next = kSortCodes[((at < 0 ? (dir > 0 ? -1 : 0) : at) + dir + kN) % kN].code;
  std::string rest;
  for (const char c : text)
    if (c != next && c != '-') rest += c;
  std::string out(1, next);
  out += rest;
  if (out.size() > 31) out.resize(31);
  set_cvar("sb_sortservers", out);
}

void ServersPage::set_cvar(std::string_view name, const std::string& value) {
  if (con_ != nullptr) {
    con_->cvars().set(name, value, ge::console::Source::local);
    return;
  }
  if (name == "sb_hidefull") hide_full_ = value == "1";
  if (name == "sb_hideempty") hide_empty_ = value == "1";
  if (name == "sb_mode") mode_ = value;
  if (name == "sb_maxping") max_ping_ = std::atoi(value.c_str());
  if (name == "sb_sortservers") sort_servers_ = value;
}

bool ServersPage::filter_key(char letter) {
  if (letter == 'f') {
    set_cvar("sb_hidefull", hide_full_ ? "0" : "1");
  } else if (letter == 'e') {
    set_cvar("sb_hideempty", hide_empty_ ? "0" : "1");
  } else if (letter == 'm') {
    // The next of the modes the answers name, A to Z, then every mode again.
    std::vector<std::string> modes;
    for (const gn::ServerEntry& e : list_.entries) {
      if (!e.answered || e.info.mode.empty()) continue;
      std::string m = printable(e.info.mode);
      for (char& c : m) c = static_cast<char>(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
      if (std::find(modes.begin(), modes.end(), m) == modes.end()) modes.push_back(m);
    }
    std::sort(modes.begin(), modes.end());
    const auto it = std::upper_bound(modes.begin(), modes.end(), mode_);
    set_cvar("sb_mode", mode_.empty()       ? (modes.empty() ? "" : modes.front())
                        : it == modes.end() ? ""
                                            : *it);
  } else if (letter == 'd' && game_sort != kNoGameSort) {
    game_sort = -game_sort;  // Quake II's sort turned round, its setting left as it is
  } else if (letter == 'd') {
    // The sort turned round: a - in front, or the one there taken away.
    std::string t = sort_servers_;
    if (!t.empty() && t[0] == '-')
      t.erase(0, 1);
    else
      t.insert(0, "-");
    set_cvar("sb_sortservers", t);
  } else if (letter == 'p') {
    int32_t next = kPingBounds[0];
    for (const int32_t b : kPingBounds)
      if (b > max_ping_) {
        next = b;
        break;
      }
    set_cvar("sb_maxping", std::to_string(next));
  } else {
    return false;
  }
  return true;
}

int ServersPage::effective_ping() const {
  int bound = max_ping_;
  if (hide_high_ && (bound <= 0 || ping_limit_ < bound)) bound = std::max(1, ping_limit_);
  return bound;
}

std::string ServersPage::filter_words() const {
  std::string out;
  const auto add = [&](const std::string& w) { out += (out.empty() ? "" : ", ") + w; };
  if (hide_full_ && hide_empty_)
    add("NOT FULL OR EMPTY");
  else if (hide_full_)
    add("NOT FULL");
  else if (hide_empty_)
    add("NOT EMPTY");
  if (hide_not_empty_) add("EMPTY ONLY");
  if (!hide_dead_) add("SILENT SHOWN");
  if (!mode_.empty()) add(upper(mode_) + " ONLY");
  const int bound = effective_ping();
  if (bound > 0) add("PING UNDER " + std::to_string(bound));
  if (!info_rules_.empty()) add("INFO FILTER");
  return out;
}

bool ServersPage::open(std::string* why) {
  note_.clear();
  if (!has_query()) {
    note_ = "this game names no server protocol";
    if (why) *why = note_;
    return false;
  }
  gn::Transport* t = borrowed_;
  if (t == nullptr) {
    if (own_.kind == gn::TransportKind::none) {
      std::string error;
      if (!gn::open_udp_transport(own_, gn::ipv4(0, 0, 0, 0, 0), &error)) {
        note_ = "the browser's socket did not open: " + error +
                ". Check that the computer is on a network.";
        if (why) *why = note_;
        return false;
      }
    }
    t = &own_;
  }
  config_ = gn::ServerListConfig{};
  // Names resolved once here, when the player opens the page; a name that does not resolve is
  // left out and said in the footer.
  std::vector<std::string> masters = split_words(masters_);
  masters.insert(masters.end(), install_masters_.begin(), install_masters_.end());
  std::vector<std::string> servers = split_words(servers_);
  bool lan = lan_, hub = true, book = true;
  const bool sourced = !sources_.empty();
  if (sourced) {  // one open's sources in place of the configured ones
    masters.clear();
    servers.clear();
    lan = hub = book = false;
    for (const std::string& w : std::exchange(sources_, {})) {
      const std::string low = ge::console::lower(w);
      if (low == "favorites://") {
        book = true;
      } else if (low == "broadcast://") {
        lan = true;
      } else if (low.rfind("quake2://", 0) == 0) {
        servers.push_back(w.substr(9));
      } else if (low.rfind("file:///", 0) == 0) {
        // A list of addresses in the game's files, one a line; none there lists nothing.
        if (const std::optional<std::string> text =
                read_file_ ? read_file_(w.substr(8)) : std::nullopt) {
          std::string words = *text;
          std::replace_if(
              words.begin(), words.end(),
              [](char c) { return c == '\n' || c == '\r' || c == '\t'; }, ' ');
          for (const std::string& line : split_words(words)) servers.push_back(line);
        }
      } else if (const size_t at = w.find_first_not_of("+-0123456789");
                 at != std::string::npos && web_address(std::string_view(w).substr(at))) {
        masters.push_back(w);
      } else if (con_ != nullptr) {
        con_->print("Ignoring invalid master URL: " + w);
      }
    }
  }
  if (lan) {
    for (uint32_t p = lan_first_; p <= lan_last_; p++)
      config_.lan.push_back(borrowed_ != nullptr
                                ? gn::sim_broadcast(static_cast<uint16_t>(p))
                                : gn::ipv4(255, 255, 255, 255, static_cast<uint16_t>(p)));
  }
  auto resolve = [&](const std::string& text, uint16_t port, std::vector<gn::Address>& into) {
    gn::Address a;
    if (gn::parse_address(text, a)) {
      // already an address (an IPv4 or a simulated node)
    } else if (std::string error; !gn::resolve_ipv4(text, port, a, &error)) {
      if (note_.empty()) note_ = error;
      return;
    }
    if (std::find(into.begin(), into.end(), a) == into.end()) into.push_back(a);
  };
  web_lists_.clear();
  for (const std::string& m : masters) {
    // A web list: `http://...`, `+http://...` (6-byte records) or `+<n>http://...`.
    std::string_view w = m;
    int record = 0;
    if (!w.empty() && (w[0] == '+' || w[0] == '-')) {
      w.remove_prefix(1);
      int n = 0;
      bool digits = false;
      while (!w.empty() && w[0] >= '0' && w[0] <= '9' && n < 100000) {
        n = n * 10 + (w[0] - '0');
        digits = true;
        w.remove_prefix(1);
      }
      record = digits ? n : 6;
      if (record < 6 || !web_address(w)) {
        if (con_ != nullptr) con_->print("Ignoring invalid master URL: " + m);
        continue;
      }
    }
    if (web_address(w)) {
      web_lists_.push_back({.url = std::string(w), .record = record, .fetch = {}, .over = true});
      continue;
    }
    resolve(m, master_port_, config_.masters);
  }
  if (query_.protocol != 0 && hub)
    for (const std::string& m : split_words(hub_masters_))
      resolve(m, gn::kMasterPort, config_.own_masters);
  // The rendezvous's list, on a socket of its own (a directory reads every datagram it gets).
  listing_ = false;
  std::vector<gn::Address> rendezvous;
  if (query_.listing != 0 && hub && !rendezvous_.empty())
    resolve(rendezvous_, gn::kRendezvousPort, rendezvous);
  gn::Transport* lt = listing_borrowed_;
  if (!rendezvous.empty() && lt == nullptr) {
    if (listing_own_.kind == gn::TransportKind::none &&
        !gn::open_udp_transport(listing_own_, gn::ipv4(0, 0, 0, 0, 0), nullptr)) {
      if (note_.empty()) note_ = "the rendezvous's socket did not open";
    } else {
      lt = &listing_own_;
    }
  }
  if (!rendezvous.empty() && lt != nullptr) {
    gn::DirectoryConfig dc;
    dc.protocol = query_.listing;
    dc.rendezvous = rendezvous[0];  // no LAN: the list's broadcast is the page's own
    dc.seed = static_cast<uint64_t>(now_us_) * 2654435761u + 7u;
    gn::directory_init(listing_dir_, dc, *lt);
    listing_ = true;
  }
  for (const std::string& s : servers) resolve(s, lan_first_, config_.servers);
  // The address book a game keeps (Quake II's `adr0`, `adr1`, ...): read in order until one is
  // not registered, the empty ones skipped.
  for (int k = 0; con_ != nullptr && book; k++) {
    const ge::console::Cvar* adr = con_->cvars().find("adr" + std::to_string(k));
    if (adr == nullptr) break;
    for (const std::string& s : split_words(adr->value)) resolve(s, lan_first_, config_.servers);
  }
  config_.tries = info_retries_;
  config_.timeout_us = int64_t{info_timeout_} * 1000;
  config_.gap_us = 1000000 / std::max(1, ping_rate());
  config_.master_tries = master_retries_;
  config_.master_timeout_us = int64_t{master_timeout_} * 1000;
  const bool first = !inited_ || list_.transport != t;
  if (first) gn::server_list_init(list_, config_, query_, *t);
  list_.config = config_;
  inited_ = true;
  read_settings();
  // sb_listcache: the first open of a session shows the kept list, asked again only when
  // sb_autoupdate says so.
  const bool from_cache = first && list_cache_ && read_list_cache();
  if ((first && !from_cache) || autoupdate_ || sourced)
    refresh();
  else
    build_rows();
  return true;
}

}  // namespace shooters_edge::menu
