// The server browser page's rows: the filter and sort read off the settings, the view of the
// list they give, forwarders kept or left out, the hidden count, the sort and the filters stepped
// and their words, and the text helpers the look uses.
//
// ge:summary The server browser page's rows, sort codes, filters and their words
// ge:keywords server-browser sort-codes filter-keys hidden-count printable-text busy-first
// ge:keywords as-found ping-under info-filter forwarders-shown
// ge:skill net ui
// ge:test tests/serverlist_server_browser_test.cpp

#include <algorithm>
#include <array>
#include <cstdlib>
#include <optional>
#include <ranges>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "serverlist/browser_state.hpp"

namespace ge::serverlist {
namespace {

using net::ServerColumn;

// The sort codes in the order LEFT and RIGHT walk them, each with its column and its word.
struct Code {
  char letter;
  ServerColumn column;
  std::string_view info;  // the info key of a key column
  std::string_view word;
};
constexpr std::array<Code, 10> kCodes = {{
    {'3', ServerColumn::ping, {}, "ping"},
    {'6', ServerColumn::players, {}, "players"},
    {'1', ServerColumn::name, {}, "name"},
    {'5', ServerColumn::map, {}, "map"},
    {'m', ServerColumn::mode, {}, "mode"},
    {'4', ServerColumn::game, {}, "game"},
    {'2', ServerColumn::address, {}, "address"},
    {'7', ServerColumn::key, "fraglimit", "frag limit"},
    {'8', ServerColumn::key, "timelimit", "time limit"},
    {'s', ServerColumn::skill, {}, "skill"},
}};

int code_at(char c) {
  for (size_t i = 0; i < kCodes.size(); ++i)
    if (kCodes[i].letter == c) return static_cast<int>(i);
  return -1;
}

void keep_on(ServerBrowser::State& st, const net::Address* was);
net::ServerFilter shown_filter(const ServerBrowser::State& st);
int answered_rows(const ServerBrowser::State& st);
int bound(const ServerBrowser::State& st);
std::string sort_text(const ServerBrowser::State& st);
std::string filters_text(const ServerBrowser& page, const ServerBrowser::State& st);

// The game's one-column sort: 1 to 5 by name, game, map, players (most first) or ping.
std::vector<net::ServerSortKey> own_keys(int32_t value) {
  constexpr std::array<ServerColumn, 5> by = {ServerColumn::name, ServerColumn::game,
                                              ServerColumn::map, ServerColumn::players,
                                              ServerColumn::ping};
  const bool minus = value < 0;
  const int col = std::min(5, std::abs(value));
  const bool most_first = by[static_cast<size_t>(col - 1)] == ServerColumn::players;
  return {{by[static_cast<size_t>(col - 1)], minus != most_first, {}},
          {ServerColumn::name, minus, {}}};
}

constexpr std::array<int, 5> kPingSteps = {0, 50, 100, 150, 250};

}  // namespace

// Every byte's printable form, worked out once: 0 drops it.
static const std::array<char, 256>& printable_map() {
  static const std::array<char, 256> map = [] {
    std::array<char, 256> m{};
    for (int b = 0; b < 256; ++b) {
      const int low = b & 0x7f;
      if (low >= 0x12 && low <= 0x1b)
        m[static_cast<size_t>(b)] = static_cast<char>('0' + low - 0x12);
      else if (low >= 0x20 && low != 0x7f)
        m[static_cast<size_t>(b)] = static_cast<char>(low);
    }
    return m;
  }();
  return map;
}

std::string printable(std::string_view text) {
  const std::array<char, 256>& map = printable_map();
  std::string out;
  out.reserve(text.size());
  for (const unsigned char b : text)
    if (const char c = map[b]; c != 0) out += c;
  return out;
}

std::vector<std::string> tokens_of(std::string_view text) {
  std::vector<std::string> out(1);
  for (const char c : text) {
    if (c == ' ' || c == ',' || c == ';') {
      if (!out.back().empty()) out.emplace_back();
    } else {
      out.back().push_back(c);
    }
  }
  if (out.back().empty()) out.pop_back();
  return out;
}

std::string capitals(std::string_view text) {
  std::string out(text);
  for (char& c : out)
    if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
  return out;
}

bool folded_equal(std::string_view a, std::string_view b) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); ++i) {
    const auto fold = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; };
    if (fold(a[i]) != fold(b[i])) return false;
  }
  return true;
}

std::string key_word(const net::ServerSortKey& key) {
  for (const Code& c : kCodes)
    if (c.column == key.column && (key.column != ServerColumn::key || c.info == key.key))
      return std::string(c.word);
  return net::server_column_name(key.column);
}

// Sort codes read left to right: a "-" turns every later code high to low; an unknown code stops.
static std::vector<net::ServerSortKey> codes_to_keys(std::string_view text) {
  std::vector<net::ServerSortKey> out;
  bool high_first = false;
  for (size_t i = 0; i < text.size(); ++i) {
    high_first = high_first || text[i] == '-';
    if (text[i] == '-') continue;
    const int at = code_at(text[i]);
    if (at < 0) return out;
    const Code& c = kCodes[static_cast<size_t>(at)];
    out.push_back({c.column, high_first, std::string(c.info)});
  }
  return out;
}

void ServerBrowser::State::read_choices() {
  if (std::exchange(keys_text, k.order) != k.order) keys = codes_to_keys(k.order);
  if (filter_text == k.hide.info) return;
  filter_text = k.hide.info;
  std::vector<std::string> unread;
  rules = net::parse_info_filter(filter_text, &unread);
  filter_fault = unread.empty() ? std::string() : unread.front();
}

namespace {
int bound(const ServerBrowser::State& st) {
  int b = st.k.hide.ping_cap;
  if (st.k.hide.slow && (st.k.hide.ping_cap == 0 || st.k.hide.slow_ms < st.k.hide.ping_cap))
    b = std::max(1, st.k.hide.slow_ms);
  return b;
}
}  // namespace

namespace {
net::ServerFilter shown_filter(const ServerBrowser::State& st) {
  net::ServerFilter f;
  f.max_ping_ms = bound(st);
  f.mode = st.k.hide.mode;
  f.game = st.k.hide.mod;
  f.hide_only_bots = st.k.hide.only_bots;
  f.hide_locked = st.k.hide.locked;
  f.info = st.rules;
  f.hide_silent = st.k.hide.silent;
  f.hide_not_empty = st.k.hide.busy;
  f.hide_empty = st.k.hide.empty;
  f.hide_full = st.k.hide.full;
  return f;
}
}  // namespace

// Order found: by entry, those that answered ahead of the silent, each kept in that order.
void found_order(const net::ServerList& list, std::vector<int>& rows) {
  std::ranges::sort(rows);
  std::ranges::stable_partition(
      rows, [&](int i) { return list.entries[static_cast<size_t>(i)].answered; });
}

void ServerBrowser::State::rank_shown() {
  read_choices();
  const net::ServerFilter filter = shown_filter(*this);
  net::server_list_view(list, filter, effective_keys(), rows);
  marks.drop_hidden(list, con, rows);
  read_friends();
  apply_search();
  if (own.column == 0) found_order(list, rows);
  group_rows();
  hidden_count = std::max(0, answered_rows(*this) - static_cast<int>(rows.size()));
  fold_matches();
  const int last = static_cast<int>(rows.size()) - 1;
  pick = std::min(pick, std::max(0, last));
}

namespace {
int answered_rows(const ServerBrowser::State& st) {
  const auto& all = st.list.entries;
  return static_cast<int>(std::count_if(all.begin(), all.end(), [&](const net::ServerEntry& e) {
    return !st.k.hide.silent || net::server_entry_stands(e);
  }));
}
}  // namespace

int ServerBrowser::State::pick_entry() const {
  if (rows.empty() || pick < 0 || pick >= static_cast<int>(rows.size())) return -1;
  return rows[static_cast<size_t>(pick)];
}

namespace {
void keep_on(ServerBrowser::State& st, const net::Address* was) {
  if (was == nullptr) return;
  for (size_t r = 0; r < st.rows.size(); ++r)
    if (st.list.entries[static_cast<size_t>(st.rows[r])].address == *was) {
      st.pick = static_cast<int>(r);
      return;
    }
  st.pick = 0;
}
}  // namespace

std::vector<net::ServerSortKey> ServerBrowser::State::effective_keys() const {
  if (own.column == 0) return {};
  return own.column != 99 ? own_keys(own.column) : keys;
}

namespace {
std::string sort_text(const ServerBrowser::State& st) {
  if (st.own.column == 0) return "as found";
  const std::vector<net::ServerSortKey> by = st.effective_keys();
  if (by.empty()) return "busy first";
  const auto said = [](const net::ServerSortKey& key) {
    return key_word(key) + (key.descending ? " (high to low)" : "");
  };
  return by.size() == 1 ? said(by[0]) : said(by[0]) + ", then " + said(by[1]);
}
}  // namespace

namespace {
std::string filters_text(const ServerBrowser& page, const ServerBrowser::State& st) {
  std::vector<std::string> said;
  if (st.k.hide.full && st.k.hide.empty)
    said.emplace_back("NOT FULL OR EMPTY");
  else if (st.k.hide.full)
    said.emplace_back("NOT FULL");
  else if (st.k.hide.empty)
    said.emplace_back("NOT EMPTY");
  if (st.k.hide.busy) said.emplace_back("EMPTY ONLY");
  if (!st.k.hide.silent) said.emplace_back("SILENT SHOWN");
  if (!st.k.hide.mode.empty()) said.push_back(capitals(st.k.hide.mode) + " ONLY");
  if (!st.k.hide.mod.empty()) said.push_back(capitals(st.k.hide.mod) + " ONLY");
  if (st.k.hide.only_bots) said.emplace_back("NOT ONLY BOTS");
  if (st.k.hide.locked) said.emplace_back("NOT LOCKED");
  if (bound(st) > 0) said.push_back("PING UNDER " + std::to_string(bound(st)));
  if (!st.rules.empty()) said.emplace_back("INFO FILTER");
  for (int i = 0; i < static_cast<int>(page.filters().size()); ++i)
    if (const std::string on = page.filter_words(i); !on.empty()) said.push_back(capitals(on));
  for (const SavedFilter& f : page.saved_filters())
    if (f.on) said.push_back(capitals(f.name));
  if (!page.search().empty()) said.push_back("SEARCH " + page.search());
  std::string out;
  for (const std::string& s : said) out += (out.empty() ? "" : ", ") + s;
  return out;
}
}  // namespace

void ServerBrowser::State::step_sort(int way) {
  State& st = *this;
  if (st.own.column != 99) {
    const int at = std::min(5, std::abs(st.own.column));
    if (at == 0)
      st.own.column = way > 0 ? 1 : 5;
    else
      st.own.column = (at - 1 + way + 5) % 5 + 1;
    return;
  }
  const std::string& was = st.k.order;
  const size_t lead = (!was.empty() && was[0] == '-') ? 1 : 0;
  const int at = lead < was.size() ? code_at(was[lead]) : -1;
  constexpr int n = static_cast<int>(kCodes.size());
  const int next = at < 0 ? (way > 0 ? 0 : n - 1) : (at + way + n) % n;
  const char front = kCodes[static_cast<size_t>(next)].letter;
  std::string text(1, front);
  for (const char c : was)
    if (c != front && c != '-') text.push_back(c);
  if (text.size() > 31) text.resize(31);
  st.put("sb_sortservers", text);
}

void ServerBrowser::State::flip_sort() {
  State& st = *this;
  if (st.own.column != 99) {
    st.own.column = -st.own.column;
    return;
  }
  const std::string& was = st.k.order;
  st.put("sb_sortservers", !was.empty() && was[0] == '-' ? was.substr(1) : "-" + was);
}

// Its whole order: nearest first after any other column, as the page starts.
bool ServerBrowser::sort_by(std::string_view word) {
  const bool turned = word.starts_with('-');
  std::string said(word.substr(turned ? 1 : 0));
  std::erase(said, ' ');
  for (const Code& c : kCodes) {
    std::string name(c.word);
    std::erase(name, ' ');
    if (!folded_equal(name, said)) continue;
    std::string order;
    if (c.column == ServerColumn::players)
      order = turned ? "63" : "";  // busy first, by people
    else
      order = std::string(turned ? "-" : "") + c.letter;
    if (c.column != ServerColumn::players && c.column != ServerColumn::ping && !turned)
      order += '3';
    st_->own.column = 99;
    st_->put("sb_sortservers", order);
    st_->rank_round_pick();
    return true;
  }
  return false;
}

std::vector<std::string> ServerBrowser::sort_columns() {
  std::vector<std::string> out;
  for (const Code& c : kCodes) {
    out.emplace_back(c.word);
    std::erase(out.back(), ' ');
  }
  return out;
}

void ServerBrowser::State::next_mode() {
  State& st = *this;
  std::set<std::string> seen;
  for (const net::ServerEntry& e : st.list.entries) {
    if (!e.answered) continue;
    std::string word = printable(e.info.mode);
    std::transform(word.begin(), word.end(), word.begin(),
                   [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; });
    if (!word.empty()) seen.insert(std::move(word));
  }
  const auto next = st.k.hide.mode.empty() ? seen.begin() : seen.upper_bound(st.k.hide.mode);
  st.put("sb_mode", next == seen.end() ? std::string() : *next);
}

void ServerBrowser::State::next_ping() {
  State& st = *this;
  int to = 0;
  for (const int step : kPingSteps)
    if (step > st.k.hide.ping_cap) {
      to = step;
      break;
    }
  st.put("sb_maxping", std::to_string(to));
}

std::string reach_words(const net::ServerEntry& e, const std::string& address) {
  std::ostringstream said;
  said << e.session;
  if (e.host_id != 0) said << '/' << e.host_id << '/' << e.tag;
  said << '@' << address;
  return said.str();
}

void ServerBrowser::State::rank_round_pick() {
  const int at = pick_entry();
  std::optional<net::Address> was;
  if (at >= 0) was = list.entries[static_cast<size_t>(at)].address;
  rank_shown();
  keep_on(*this, was ? &*was : nullptr);
}

bool ServerBrowser::refreshing() const {
  return st_->opened && !net::server_list_done(st_->list, st_->now_us);
}
bool ServerBrowser::hide_full() const { return st_->k.hide.full; }
bool ServerBrowser::hide_empty() const { return st_->k.hide.empty; }
std::string ServerBrowser::mode_shown() const { return st_->k.hide.mode; }
int ServerBrowser::ping_bound() const { return bound(*st_); }
const net::ServerList& ServerBrowser::list() const { return st_->list; }
const std::vector<int>& ServerBrowser::rows() const { return st_->rows; }
int ServerBrowser::selected() const { return st_->pick; }
std::string ServerBrowser::sort_words() const { return sort_text(*st_); }
std::string ServerBrowser::filter_label() const { return filters_text(*this, *st_); }
int ServerBrowser::hidden() const { return st_->hidden_count; }
std::string ServerBrowser::note() const {
  if (!st_->after_key.empty()) return st_->after_key;
  if (!st_->note.empty()) return st_->note;
  if (!st_->strangers.empty()) return "No server sends \"" + st_->strangers.front() + "\".";
  return st_->filter_fault;
}
std::string ServerBrowser::plain(std::string_view words) const {
  return printable(st_->plain_name(words));
}
int64_t ServerBrowser::clock_us() const { return st_->now_us; }
const std::string& ServerBrowser::address() const { return st_->address; }
const std::string& ServerBrowser::reach() const { return st_->reach; }
bool ServerBrowser::hide_on_join() const { return st_->k.keep.close_on_join != 0; }
const std::string& ServerBrowser::door() const { return st_->door; }
const std::vector<std::string>& ServerBrowser::problems() const { return st_->faults; }

}  // namespace ge::serverlist
