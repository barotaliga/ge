// The server browser page's rows: the filter and sort read off the settings, the view of the
// list they give, forwarders kept or left out, the hidden count, the sort and filter keys and
// their words, the keys and pointer of a frame, and the text helpers the look uses.
//
// ge:summary The server browser page's rows, sort codes, filter keys and their words, its input
// ge:keywords server-browser sort-codes filter-keys hidden-count printable-text busy-first
// ge:keywords as-found ping-under info-filter forwarders-shown browser-input
// ge:skill net ui
// ge:test tests/browser_server_browser_test.cpp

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

#include "browser/browser_state.hpp"
#include "ui/font.hpp"

namespace ge::browser {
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

bool press_buttons(ServerBrowser::State& st, BrowserInput& in);
bool press_list_keys(ServerBrowser::State& st, const BrowserInput& in);
int row_under(const ServerBrowser::State& st, ui::Vec2 at);
void join_picked(ServerBrowser::State& st);
void next_mode(ServerBrowser::State& st);
void next_ping(ServerBrowser::State& st);
void step_sort(ServerBrowser::State& st, int way);
void flip_sort(ServerBrowser::State& st);
void keep_on(ServerBrowser::State& st, const net::Address* was);
net::ServerFilter shown_filter(const ServerBrowser::State& st);
int answered_rows(const ServerBrowser::State& st);
bool is_forwarder(const ServerBrowser::State& st, const net::ServerEntry& e);
int bound(const ServerBrowser::State& st);
std::string sort_text(const ServerBrowser::State& st);
std::string filters_text(const ServerBrowser::State& st);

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
const std::array<char, 256>& printable_map() {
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

namespace {
// How many leading bytes of `text` stay within `room`: prefix widths grow with their length,
// so the first prefix that overflows ends the search.
size_t prefix_within(const ui::Font& font, float size, float tracking, std::string_view text,
                     float room) {
  const auto lengths = std::views::iota(size_t{0}, text.size() + 1);
  const auto over = std::ranges::partition_point(
      lengths, [&](size_t n) { return font.advance(text.substr(0, n), size, tracking) <= room; });
  return over == lengths.end() ? text.size() : std::max<size_t>(*over, 1) - 1;
}
}  // namespace

std::string cut_to(const ui::Font& face, float px, std::string_view words, float room,
                   float tracking) {
  std::string shown(words);
  if (face.advance(shown, px, tracking) > room) {
    const float before_dots = std::max(0.0f, room - face.advance("...", px, tracking));
    shown.resize(prefix_within(face, px, tracking, words, before_dots));
    shown += "...";
  }
  return shown;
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
std::vector<net::ServerSortKey> codes_to_keys(std::string_view text) {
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
bool is_forwarder(const ServerBrowser::State& st, const net::ServerEntry& e) {
  if (e.info.game == "qizmo") return true;
  return st.game.routes.is_forwarder != nullptr && st.game.routes.is_forwarder(e.info);
}
}  // namespace

namespace {
net::ServerFilter shown_filter(const ServerBrowser::State& st) {
  net::ServerFilter f;
  f.max_ping_ms = bound(st);
  f.mode = st.k.hide.mode;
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
  if (own.column == 0) found_order(list, rows);
  if (k.show.forwarders != 1) {
    const bool only_them = k.show.forwarders == 2;
    std::vector<int> kept;
    for (const int i : rows)
      if (is_forwarder(*this, list.entries[static_cast<size_t>(i)]) == only_them) kept.push_back(i);
    rows.swap(kept);
  }
  hidden_count = std::max(0, answered_rows(*this) - static_cast<int>(rows.size()));
  const int last = static_cast<int>(rows.size()) - 1;
  pick = std::min(pick, std::max(0, last));
}

namespace {
int answered_rows(const ServerBrowser::State& st) {
  net::ServerFilter only;
  only.hide_silent = st.k.hide.silent;
  std::vector<int> seen;
  net::server_list_view(st.list, only, net::ServerSort::ping, seen);
  return static_cast<int>(seen.size());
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
std::string filters_text(const ServerBrowser::State& st) {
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
  if (bound(st) > 0) said.push_back("PING UNDER " + std::to_string(bound(st)));
  if (!st.rules.empty()) said.emplace_back("INFO FILTER");
  std::string out;
  for (const std::string& s : said) out += (out.empty() ? "" : ", ") + s;
  return out;
}
}  // namespace

namespace {
void step_sort(ServerBrowser::State& st, int way) {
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
}  // namespace

namespace {
void flip_sort(ServerBrowser::State& st) {
  if (st.own.column != 99) {
    st.own.column = -st.own.column;
    return;
  }
  const std::string& was = st.k.order;
  st.put("sb_sortservers", !was.empty() && was[0] == '-' ? was.substr(1) : "-" + was);
}
}  // namespace

namespace {
void next_mode(ServerBrowser::State& st) {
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
}  // namespace

namespace {
void next_ping(ServerBrowser::State& st) {
  int to = 0;
  for (const int step : kPingSteps)
    if (step > st.k.hide.ping_cap) {
      to = step;
      break;
    }
  st.put("sb_maxping", std::to_string(to));
}
}  // namespace

namespace {

// What a click on a look's button stands for, as the key it presses.
bool BrowserInput::*button_key(Press p) {
  switch (p) {
    case Press::leave:
      return &BrowserInput::back;
    case Press::refresh:
      return &BrowserInput::refresh;
    case Press::join:
      return &BrowserInput::join;
    case Press::sort:
      return &BrowserInput::right;
    case Press::up:
      return &BrowserInput::up;
    case Press::down:
      return &BrowserInput::down;
    case Press::full:
      return &BrowserInput::full;
    case Press::empty:
      return &BrowserInput::empty;
    case Press::mode:
      return &BrowserInput::mode;
    case Press::ping:
      return &BrowserInput::ping;
    case Press::door:
      return nullptr;
  }
  return nullptr;
}

}  // namespace

// A click on a button becomes its key; a door answers at once (true).
namespace {
bool press_buttons(ServerBrowser::State& st, BrowserInput& in) {
  if (!in.click) return false;
  for (const LookButton& b : st.buttons) {
    if (!b.box.contains(in.pointer.x, in.pointer.y)) continue;
    in.click = false;
    if (b.press == Press::door) {
      st.door = b.door;
      return true;
    }
    in.*button_key(b.press) = true;
  }
  return false;
}
}  // namespace

// The filter and sort keys; true when one acted (the rows are built again round the server).
namespace {
bool press_list_keys(ServerBrowser::State& st, const BrowserInput& in) {
  const bool filters = in.full || in.empty || in.mode || in.ping;
  const bool order_keys = in.left || in.right || in.flip;
  if (!filters && !order_keys) return false;
  const int at = st.pick_entry();
  std::optional<net::Address> was;
  if (at >= 0) was = st.list.entries[static_cast<size_t>(at)].address;
  if (in.full) st.put("sb_hidefull", st.k.hide.full ? "0" : "1");
  if (in.empty) st.put("sb_hideempty", st.k.hide.empty ? "0" : "1");
  if (in.mode) next_mode(st);
  if (in.ping) next_ping(st);
  if (in.flip) flip_sort(st);
  if (!in.flip && (in.left || in.right)) step_sort(st, in.right ? 1 : -1);
  st.rank_shown();
  keep_on(st, was ? &*was : nullptr);
  return true;
}
}  // namespace

// The row under the pointer, -1 for none.
namespace {
int row_under(const ServerBrowser::State& st, ui::Vec2 at) {
  const int count = static_cast<int>(st.rows.size());
  for (size_t r = 0; r < st.row_boxes.size(); ++r)
    if (st.row_boxes[r].contains(at.x, at.y) && st.top + static_cast<int>(r) < count)
      return st.top + static_cast<int>(r);
  return -1;
}
}  // namespace

namespace {
void join_picked(ServerBrowser::State& st) {
  const net::ServerEntry& e = st.list.entries[static_cast<size_t>(st.pick_entry())];
  st.address = net::to_string(e.address);
  const bool behind_router = (e.from & net::kServerFromRendezvous) != 0 && !e.answered;
  st.reach = behind_router ? reach_words(e, st.address) : std::string();
  if (st.other("cl_reach") != nullptr) st.put("cl_reach", st.reach);
}
}  // namespace

std::string reach_words(const net::ServerEntry& e, const std::string& address) {
  std::ostringstream said;
  said << e.session;
  if (e.host_id != 0) said << '/' << e.host_id << '/' << e.tag;
  said << '@' << address;
  return said.str();
}

BrowserResult ServerBrowser::input(const BrowserInput& given) {
  State& st = *st_;
  BrowserInput in = given;
  if (press_buttons(st, in)) return BrowserResult::door;
  if (in.back) return BrowserResult::leave;
  if (in.refresh || press_list_keys(st, in)) {
    if (in.refresh && st.opened) refresh();
    return BrowserResult::none;
  }
  if (in.up != in.down && !st.rows.empty()) {
    const int last = static_cast<int>(st.rows.size()) - 1;
    st.pick = std::clamp(st.pick + (in.down ? 1 : -1), 0, last);
  }
  if (in.up || in.down) return BrowserResult::none;
  bool wants = in.join;
  if (in.moved || in.click) {
    const int under = row_under(st, in.pointer);
    if (under >= 0) st.pick = under;
    wants = under >= 0 ? wants || in.click : wants && !in.click;
  }
  if (!wants || st.pick_entry() < 0) return BrowserResult::none;
  join_picked(st);
  if (st.k.hops.find)
    route_join(st.address, false);
  else if (st.con != nullptr)
    st.con->append("connect " + st.address);
  return BrowserResult::join;
}

int ServerBrowser::first_row(int fits) {
  State& st = *st_;
  const int count = static_cast<int>(st.rows.size());
  fits = std::max(1, fits);
  if (st.pick < st.top) st.top = st.pick;
  if (st.pick >= st.top + fits) st.top = st.pick - fits + 1;
  st.top = std::clamp(st.top, 0, std::max(0, count - fits));
  return st.top;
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
std::string ServerBrowser::filter_label() const { return filters_text(*st_); }
int ServerBrowser::hidden() const { return st_->hidden_count; }
std::string ServerBrowser::note() const {
  return st_->note.empty() ? st_->filter_fault : st_->note;
}
int64_t ServerBrowser::clock_us() const { return st_->now_us; }
const std::string& ServerBrowser::address() const { return st_->address; }
const std::string& ServerBrowser::reach() const { return st_->reach; }
bool ServerBrowser::hide_on_join() const { return st_->k.keep.close_on_join != 0; }
const std::string& ServerBrowser::door() const { return st_->door; }
const std::vector<std::string>& ServerBrowser::problems() const { return st_->faults; }

void ServerBrowser::take_layout(std::vector<ui::Rect> rows, std::vector<LookButton> buttons) {
  st_->row_boxes = std::move(rows);
  st_->buttons = std::move(buttons);
  st_->faults.clear();
}

}  // namespace ge::browser
