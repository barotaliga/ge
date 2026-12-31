// The words read into terms, a server into its card, and one held against the other.
//
// ge:summary Server search: the words' places, figures and marks read, and a server matched
// ge:keywords server-search term card figure compare setting friend
// ge:skill net
// ge:test tests/serverlist_server_search_test.cpp
#include "serverlist/server_search.hpp"

#include <algorithm>
#include <charconv>
#include <limits>
#include <optional>

#include "net/server_record.hpp"

namespace ge::serverlist {

namespace {

using core::plain_letters;
using Kind = ServerTerm::Kind;
using Figure = ServerTerm::Figure;
using Mark = ServerTerm::Mark;

constexpr uint16_t bit(int f) { return static_cast<uint16_t>(1u << f); }
constexpr uint16_t kAnywhere = bit(kServerFieldCount) - 1;
constexpr int64_t kLeast = std::numeric_limits<int64_t>::min();
constexpr int64_t kMost = std::numeric_limits<int64_t>::max();

struct Place {
  std::string_view word;
  uint16_t fields;
};
constexpr Place kPlaces[] = {
    {"name", bit(kServerName)},       {"map", bit(kServerMap) | bit(kServerMapTitle)},
    {"mode", bit(kServerMode)},       {"mod", bit(kServerMod)},
    {"player", bit(kServerPlayers)},  {"team", bit(kServerTeams)},
    {"address", bit(kServerAddress)}, {"country", bit(kServerCountry)}};

struct FigureWord {
  std::string_view word;
  Figure figure;
};
constexpr FigureWord kFigures[] = {{"ping", Figure::ping},           {"players", Figure::people},
                                   {"people", Figure::people},       {"bots", Figure::bots},
                                   {"free", Figure::free},           {"watchers", Figure::watchers},
                                   {"spectators", Figure::watchers}, {"left", Figure::left}};

struct MarkWord {
  std::string_view word;
  Mark mark;
};
constexpr MarkWord kMarks[] = {
    {"favourite", Mark::favourite}, {"favorite", Mark::favourite},  {"fav", Mark::favourite},
    {"recent", Mark::recent},       {"empty", Mark::empty},         {"full", Mark::full},
    {"locked", Mark::locked},       {"warmup", Mark::warmup},       {"playing", Mark::playing},
    {"watchable", Mark::watchable}, {"downloads", Mark::downloads}, {"bots", Mark::bots}};

template <class Table>
auto row_of(const Table& table, std::string_view word) -> decltype(&table[0]) {
  for (const auto& row : table)
    if (row.word == word) return &row;
  return nullptr;
}

std::optional<int64_t> whole(std::string_view s) {
  int64_t n = 0;
  const auto [end, bad] = std::from_chars(s.data(), s.data() + s.size(), n);
  if (bad != std::errc() || end != s.data() + s.size()) return std::nullopt;
  return n;
}

struct Span {
  int64_t low = kLeast, high = kMost;
};

// "<40", ">=2", "=3" or "3" as the figures it lets by.
std::optional<Span> read_span(std::string_view s) {
  const char op = s.empty() ? '\0' : s[0];
  const bool sign = op == '<' || op == '>' || op == '=';
  if (sign) s.remove_prefix(1);
  const bool with = sign && s.starts_with('=');
  if (with) s.remove_prefix(1);
  const auto n = whole(s);
  if (!n || *n == kLeast || *n == kMost) return std::nullopt;
  const int64_t apart = with ? 0 : 1;
  if (op == '<') return Span{kLeast, *n - apart};
  if (op == '>') return Span{*n + apart, kMost};
  return Span{*n, *n};
}

bool compares(std::string_view s) { return s[0] == '<' || s[0] == '>' || s[0] == '='; }

// `10.0.0.1:27500`, `[::1]:1`: what stands before the colon is a host and no place.
bool a_host(std::string_view place) {
  return place.empty() || place.front() == '[' || place.find('.') != std::string_view::npos ||
         place.find_first_not_of("0123456789") == std::string_view::npos;
}

// A setting is asked for with or without the star some games put before their own.
std::string_view bare(std::string_view key) { return key.starts_with('*') ? key.substr(1) : key; }

// False: half typed, nothing is asked yet.
bool read_term(const core::SearchWord& w, ServerTerm& t) {
  t.leave_out = w.leave_out;
  t.text = w.text;
  if (a_host(w.place)) {
    t.text = w.whole;
    t.fields = kAnywhere;
    return !t.text.empty();
  }
  if (w.place == "friend") {
    t.kind = Kind::friends;
    return true;
  }
  if (t.text.empty()) return false;
  if (const Place* p = row_of(kPlaces, w.place)) {
    t.fields = p->fields;
    return true;
  }
  if (w.place == "is") {
    const MarkWord* m = row_of(kMarks, w.text);
    t.kind = Kind::mark;
    if (m != nullptr) t.mark = m->mark;
    return m != nullptr;
  }
  const FigureWord* f = row_of(kFigures, w.place);
  const auto span = read_span(t.text);
  if (span) {
    t.low = span->low;
    t.high = span->high;
  }
  if (f != nullptr) {
    t.kind = Kind::figure;
    t.figure = f->figure;
    return span.has_value();
  }
  t.kind = Kind::setting;
  t.setting = bare(w.place);
  t.compares = span.has_value();
  return span.has_value() || !compares(t.text);
}

std::string_view field_text(const ServerCard& c, int f) {
  const size_t from = f == 0 ? 0 : c.ends[static_cast<size_t>(f) - 1];
  return std::string_view(c.text).substr(from, c.ends[static_cast<size_t>(f)] - 1 - from);
}

// The first player whose line passes; -1 none.
template <class Passes>
int player_line(const ServerCard& c, const Passes& passes) {
  std::string_view lines = field_text(c, kServerPlayers);
  for (const int player : c.players) {
    const size_t end = lines.find('\n');
    if (passes(lines.substr(0, end))) return player;
    lines.remove_prefix(end + 1);
  }
  return -1;
}

bool among(std::span<const std::string> names, std::string_view name) {
  return std::find(names.begin(), names.end(), name) != names.end();
}

void find_text(const ServerTerm& t, const ServerCard& c, ServerMatch& out) {
  for (size_t at = c.text.find(t.text), f = 0; at != std::string::npos;
       at = c.text.find(t.text, c.ends[f])) {
    while (c.ends[f] <= at) f++;
    if ((t.fields >> f & 1) == 0) continue;
    out.found = true;
    out.fields |= bit(static_cast<int>(f));
    if (f == kServerPlayers && out.player < 0)
      out.player = player_line(
          c, [&](std::string_view name) { return name.find(t.text) != std::string_view::npos; });
  }
}

bool figure_holds(const ServerTerm& t, const ServerCard& c) {
  int n = -1;  // not known
  switch (t.figure) {
    case Figure::ping:
      n = c.ping_ms;
      break;
    case Figure::people:
      n = c.people;
      break;
    case Figure::bots:
      n = c.bots;
      break;
    case Figure::free:
      n = c.slots > 0 ? std::max(0, c.slots - c.people) : -1;
      break;
    case Figure::watchers:
      n = c.watchers;
      break;
    case Figure::left:
      n = c.minutes_left;
      break;
  }
  return n >= 0 && n >= t.low && n <= t.high;
}

bool mark_holds(Mark m, const ServerCard& c, uint32_t marks) {
  switch (m) {
    case Mark::favourite:
      return (marks & kMarkFavourite) != 0;
    case Mark::recent:
      return (marks & kMarkRecent) != 0;
    case Mark::watchable:
      return (marks & kMarkWatchable) != 0;
    case Mark::downloads:
      return (marks & kMarkDownloads) != 0;
    case Mark::empty:
      return c.people == 0;
    case Mark::full:
      return c.slots > 0 && c.people >= c.slots;
    case Mark::locked:
      return c.locked;
    case Mark::warmup:
      return c.warmup;
    case Mark::playing:
      return c.playing;
    case Mark::bots:
      return c.bots > 0;
  }
  return false;
}

bool setting_holds(const ServerTerm& t, const ServerCard& c) {
  for (const auto& [key, value] : c.settings) {
    if (key != t.setting) continue;
    if (!t.compares) return value.find(t.text) != std::string::npos;
    const auto n = whole(std::string_view(value).substr(0, value.find('.')));
    return n ? *n >= t.low && *n <= t.high : value == t.text;
  }
  return false;
}

}  // namespace

ServerCard read_server_card(const net::ServerInfo& info, const net::Address& address, int ping_ms,
                            const ServerWords& how) {
  ServerCard c;
  const auto plain = [&](std::string_view s) {
    return how.plain ? plain_letters(how.plain(s)) : plain_letters(s);
  };
  size_t field = 0;
  const auto close = [&] {
    c.text += '\0';
    c.ends[field++] = static_cast<uint32_t>(c.text.size());
  };
  const auto put = [&](std::string_view text) {
    c.text += text;
    close();
  };
  put(plain(info.name));
  put(plain_letters(info.map));
  put(how.map_title ? plain(how.map_title(info.map)) : "");
  put(plain_letters(info.mode));
  c.text += plain_letters(info.game);
  for (const std::string& m : info.mods) c.text += '\n' + plain_letters(m);
  close();
  std::vector<std::string> teams;
  int bots = 0;
  for (size_t i = 0; i < info.roster.size(); i++) {
    const net::ServerPlayer& p = info.roster[i];
    c.text += plain(p.name) + '\n';
    c.players.push_back(static_cast<int>(i));
    if (p.bot && !p.spectator) bots++;
    std::string team = plain(p.team);
    if (!team.empty() && !p.spectator && !among(teams, team)) teams.push_back(std::move(team));
  }
  close();
  for (const net::StatusTeam& t : info.team_scores)
    if (std::string team = plain(t.name); !among(teams, team)) teams.push_back(std::move(team));
  for (const std::string& t : teams) c.text += t + '\n';
  close();
  put(net::to_string(address));
  put(plain_letters(info.country));
  for (const auto& [key, value] : info.keys)
    c.settings.emplace_back(bare(plain_letters(key)), plain_letters(value));
  c.ping_ms = ping_ms;
  c.bots = std::max(info.bots, bots);
  c.people = std::max(0, info.players - c.bots);
  c.slots = info.max_players;
  c.watchers = info.spectators;
  c.minutes_left = info.time_left_s < 0 ? -1 : (info.time_left_s + 59) / 60;
  c.locked = info.locked;
  const net::StatusPhase phase = net::phase_of(info.state);
  c.warmup = phase == net::StatusPhase::lobby || phase == net::StatusPhase::countdown;
  c.playing = phase == net::StatusPhase::playing && c.people > 0;
  return c;
}

ServerQuestion read_server_question(std::string_view typed) {
  ServerQuestion q;
  for (const core::SearchWord& w : core::read_search_words(typed)) {
    ServerTerm t;
    if (read_term(w, t)) q.terms.push_back(std::move(t));
  }
  return q;
}

int friend_on(const ServerCard& card, std::span<const std::string> friends) {
  if (friends.empty()) return -1;
  return player_line(card, [&](std::string_view name) { return among(friends, name); });
}

uint32_t marks_in(const ServerQuestion& asked) {
  uint32_t marks = 0;
  for (const ServerTerm& t : asked.terms) {
    if (t.kind != Kind::mark) continue;
    if (t.mark == Mark::favourite) marks |= kMarkFavourite;
    if (t.mark == Mark::recent) marks |= kMarkRecent;
    if (t.mark == Mark::watchable) marks |= kMarkWatchable;
    if (t.mark == Mark::downloads) marks |= kMarkDownloads;
  }
  return marks;
}

ServerMatch match_server(const ServerQuestion& asked, const ServerCard& card, uint32_t marks,
                         std::span<const std::string> friends) {
  ServerMatch all;
  all.found = true;
  for (const ServerTerm& t : asked.terms) {
    ServerMatch one;
    switch (t.kind) {
      case Kind::text:
        find_text(t, card, one);
        break;
      case Kind::figure:
        one.found = figure_holds(t, card);
        break;
      case Kind::mark:
        one.found = mark_holds(t.mark, card, marks);
        break;
      case Kind::setting:
        one.found = setting_holds(t, card);
        break;
      case Kind::friends:
        one.player = player_line(card, [&](std::string_view name) {
          return name.find(t.text) != std::string_view::npos && among(friends, name);
        });
        one.found = one.player >= 0;
        if (one.found) one.fields = bit(kServerPlayers);
        break;
    }
    if (one.found == t.leave_out) return {};
    if (t.leave_out) continue;
    if (t.kind == Kind::figure || t.kind == Kind::mark) one.fields = bit(kServerFigure);
    if (t.kind == Kind::setting) one.fields = bit(kServerSetting);
    all.fields |= one.fields;
    if (all.player < 0) all.player = one.player;
  }
  return all;
}

std::vector<std::string> unknown_settings(const ServerQuestion& asked,
                                          std::span<const ServerCard* const> cards) {
  std::vector<std::string> out;
  for (const ServerTerm& t : asked.terms) {
    if (t.kind != Kind::setting || among(out, t.setting)) continue;
    const bool sent = std::any_of(cards.begin(), cards.end(), [&](const ServerCard* c) {
      return std::any_of(c->settings.begin(), c->settings.end(),
                         [&](const auto& s) { return s.first == t.setting; });
    });
    if (!sent) out.push_back(t.setting);
  }
  return out;
}

}  // namespace ge::serverlist
