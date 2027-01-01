// The classic games' chat lines read for the ignore lists (chat_ignore.hpp).
//
// ge:summary The classic games' chat lines read for the engine's ignore lists on a server joined
// ge:keywords chat-ignore classic-chat drop_ignored chat_line_of roster_of
// ge:skill net shooter
// ge:test tests/shooters_edge_chat_ignore_test.cpp
#include "shooters_edge/client/chat/chat_ignore.hpp"

#include <algorithm>
#include <utility>

#include "console/cvar.hpp"
#include "shooters_edge/client/hud/signs.hpp"
#include "shooters_edge/client/window/cvar_layers.hpp"
#include "shooters_edge/net/chat_queries.hpp"

namespace shooters_edge::client {

namespace con = ge::console;

namespace {

constexpr int kChatLevel = 3, kHighLevel = 2;

std::string info(const DemoState& s, const char* key) {
  for (const auto& [k, v] : s.serverinfo)
    if (k == key) return v;
  return {};
}

bool lower_is(std::string a, const char* b) {
  for (char& c : a)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return a == b;
}

// `#<digits>:` at the start: a TV viewer's chat.
bool tv_line(const std::string& t) {
  if (t.size() < 3 || t[0] != '#') return false;
  size_t i = 1;
  while (i < t.size() && t[i] >= '0' && t[i] <= '9') ++i;
  return i > 1 && i < t.size() && t[i] == ':';
}

}  // namespace

void add_qw_ignore(con::Console& c, QwIgnore& g, const DemoState& s) {
  add_chat_extras(c, g.chat);
  {
    con::CvarLayer engine(c.cvars(), kLayerEngine);
    con::add_chat_ignore(c, g.lists);
  }
  con::CvarLayer shooter(c.cvars(), kLayerShooter);
  con::add_re_triggers(c, g.triggers);
  g.con = &c;
  g.chat.con = &c;
  g.levels = s.levels;
  const DemoState* st = &s;
  g.lists.roster = [st, &g] {
    con::ChatRoster r = g.here ? g.here() : con::ChatRoster{};
    return r.me >= 0 ? r : roster_of(*st);
  };
}

con::ChatRoster roster_of(const DemoState& s) {
  con::ChatRoster r;
  for (size_t k = 0; k < r.names.size(); ++k) {
    r.names[k] = s.names[k];
    r.teams[k] = s.teams[k];
    r.spectator[k] = s.spectator[k];
  }
  r.me = s.player;
  const std::string tp = info(s, "teamplay");
  r.teams_play = !tp.empty() && tp != "0";
  // A third-generation game says its teams by the players' sides alone.
  if (s.format == DemoFormat::q3 && r.me >= 0 && r.me < con::kChatPlaces)
    r.teams_play = !r.teams[static_cast<size_t>(r.me)].empty();
  r.match_running = !lower_is(info(s, "status"), "standby");
  return r;
}

namespace {

// A third-generation game's line or name without its colour marks (a caret and the character after
// it) and the mark that sets a speaker's name off.
std::string bare(std::string_view text) {
  std::string out;
  for (size_t i = 0; i < text.size(); ++i) {
    if (text[i] == '^' && i + 1 < text.size() && text[i + 1] != '^')
      ++i;
    else if (text[i] != '\x19')
      out += text[i];
  }
  return out;
}

// `line`'s speaker and kind among the players of `r`, their names and the line as written or
// (`marks_off`) without colour marks.
void find_speaker(const con::ChatRoster& r, con::ChatLine& line, bool marks_off) {
  const std::string text = marks_off ? bare(line.text) : line.text;
  const bool watching =
      r.me >= 0 && r.me < con::kChatPlaces && r.spectator[static_cast<size_t>(r.me)];
  size_t best = 0;
  for (int k = 0; k < con::kChatPlaces; ++k) {
    const std::string& written = r.names[static_cast<size_t>(k)];
    const std::string n = marks_off ? bare(written) : written;
    if (n.empty() || n.size() < best) continue;
    const bool spec = r.spectator[static_cast<size_t>(k)];
    con::ChatKind kind = con::ChatKind::none;
    if (text.starts_with(n + ": ")) {
      kind = spec ? con::ChatKind::spectator : con::ChatKind::everyone;
    } else if (text.starts_with("(" + n + "): ")) {
      const bool mine =
          r.me >= 0 && r.teams[static_cast<size_t>(k)] == r.teams[static_cast<size_t>(r.me)];
      if (k == r.me || (r.teams_play && mine)) kind = con::ChatKind::team;
    } else if (text.starts_with("[SPEC] " + n + ": ") && watching && spec) {
      kind = con::ChatKind::spectator_team;
    }
    if (kind == con::ChatKind::none) continue;
    line.kind = kind;
    line.place = k;
    best = n.size();
  }
}

con::ChatLine line_among(const con::ChatRoster& r, std::string_view text, int level) {
  con::ChatLine line;
  line.text = text;
  if (level != kChatLevel) return line;
  line.chat = true;
  if (tv_line(line.text)) {
    line.kind = con::ChatKind::tv;
    return line;
  }
  find_speaker(r, line, false);
  if (line.kind == con::ChatKind::none && text.find('^') != std::string_view::npos)
    find_speaker(r, line, true);
  return line;
}

// A new map: the players' flags and the flood's memory go.
void level_seen(QwIgnore& g, int levels) {
  if (g.levels == levels) return;
  g.levels = levels;
  con::chat_new_level(g.lists);
  if (g.con != nullptr) g.con->clear_trigger_match();  // $triggermatch is the map's
}

}  // namespace

con::ChatLine chat_line_of(const DemoState& s, const DemoPrint& p) {
  return line_among(roster_of(s), p.text, p.level);
}

void drop_ignored_chat(QwIgnore& g, DemoState& s) {
  level_seen(g, s.levels);
  if (s.prints.empty()) return;
  const con::ChatRoster r = roster_of(s);
  std::erase_if(s.prints, [&](const DemoPrint& p) {
    return p.level == kChatLevel && con::chat_ignored(g.lists, r, line_among(r, p.text, p.level));
  });
}

bool game_line(QwIgnore& g, std::string_view text, int level, double now_s) {
  if (g.con == nullptr) return true;
  const int at = level < 0 ? 0 : level > kChatLevel ? kChatLevel : level;
  const int kind = at == 0   ? con::kReLow
                   : at == 1 ? con::kReMedium
                   : at == 2 ? con::kReHigh
                             : con::kReChat;
  if (at == kChatLevel && g.here) {
    const con::ChatRoster r = g.here();
    if (con::chat_ignored(g.lists, r, line_among(r, text, at))) return false;
  }
  g.triggers.now = now_s;
  if (con::re_trigger_line(*g.con, g.triggers, text, kind, now_s).remove) return false;
  if (g.triggers.on) g.con->fire_triggers(text, at, false);
  if (at < kChatLevel) run_triggers(g.chat, text);
  return true;
}

size_t game_lines(QwIgnore& g, const std::vector<std::string>& lines,
                  const std::vector<int>& levels, size_t from, double now_s,
                  const std::function<void(const std::string&)>& show) {
  // A program prints a line in pieces (a name, then " entered the game\n"): the pieces of one
  // level are joined up to each line's end, and what is left at the end of the look is a line too.
  std::string joined;
  int level = kHighLevel;
  const auto done = [&] {
    if (!joined.empty() && game_line(g, joined, level, now_s)) show(joined);
    joined.clear();
  };
  for (size_t i = from; i < lines.size(); ++i) {
    const int at = i < levels.size() ? levels[i] : kHighLevel;
    if (!joined.empty() && at != level) done();
    level = at;
    for (const char c : lines[i]) {
      joined += c;
      if (c == '\n') done();
    }
  }
  done();
  return lines.size();
}

size_t game_lines_joined(QwIgnore& g, const std::vector<std::string>& lines,
                         const std::vector<int>& levels, size_t from, double now_s,
                         const std::function<void(const std::string&)>& show) {
  std::string part;
  const size_t next = game_lines(g, lines, levels, from, now_s, [&](const std::string& piece) {
    if (part.empty() && (piece.empty() || piece.back() == '\n')) {
      show(piece);  // a whole line (a banner's leading newline kept)
      return;
    }
    part += piece;
    if (const size_t end = part.rfind('\n'); end != std::string::npos) {
      show(part.substr(0, end + 1));
      part.erase(0, end + 1);
    }
  });
  if (!part.empty()) show(part);
  return next;
}

void drop_ignored(QwIgnore& g, DemoState& s, std::vector<DemoPrint>& prints, double now_s,
                  std::string* centre, const ChatClock& clock) {
  level_seen(g, s.levels);
  g.triggers.now = now_s;
  if (centre != nullptr && !centre->empty() && g.con != nullptr &&
      con::re_trigger_line(*g.con, g.triggers, *centre, con::kReCentre, now_s).remove)
    centre->clear();
  if (centre != nullptr && !centre->empty()) run_triggers(g.chat, *centre);  // Quake II's
  chat_reply_due(g.chat, now_s,
                 shooters_edge::net::kVersionLine);  // Quake II's version reply, when it is due
  if (prints.empty()) return;
  const con::ChatRoster r = roster_of(s);
  std::vector<bool> gone(prints.size(), false);
  for (size_t i = 0; i < prints.size(); ++i) {
    DemoPrint& p = prints[i];
    if (p.level == kHighLevel) continue;  // a server line: never a chat line
    const con::ChatLine line = chat_line_of(s, p);
    gone[i] = con::chat_ignored(g.lists, r, line) ||
              (line.kind == con::ChatKind::team && con::chat_tag_hidden(g.lists, p.text));
  }
  for (size_t i = 0; i < prints.size() && g.con != nullptr; ++i) {
    if (gone[i]) continue;
    const int kind = prints[i].level <= 0   ? con::kReLow
                     : prints[i].level == 1 ? con::kReMedium
                     : prints[i].level == 2 ? con::kReHigh
                                            : con::kReChat;
    gone[i] = con::re_trigger_line(*g.con, g.triggers, prints[i].text, kind, now_s).remove;
  }
  for (size_t i = 0; i < prints.size(); ++i) {
    if (gone[i]) continue;
    const con::ChatLine line = chat_line_of(s, prints[i]);
    gone[i] = !chat_line_extras(g.chat, s, line, prints[i], clock);
    if (!gone[i])  // fakes shown plain, the sound trigger, the queries, msg_trigger
      chat_line_teamplay(g.chat, s, line, prints[i], now_s, g.triggers.on,
                         shooters_edge::net::kVersionLine);
  }
  for (size_t i = 0; i < prints.size(); ++i)  // Quake II's message triggers: not on chat
    if (!gone[i] && prints[i].level < kChatLevel) run_triggers(g.chat, prints[i].text);
  size_t kept = 0;
  for (size_t i = 0; i < prints.size(); ++i)
    if (!gone[i]) {
      if (kept != i) prints[kept] = std::move(prints[i]);
      ++kept;
    }
  prints.resize(kept);
  note_calls(s, prints);  // each speaker left marked over his head (signs.hpp)
}

}  // namespace shooters_edge::client
