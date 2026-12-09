// The team's words (talk.hpp): a message written from its parts and read back into them.
//
// ge:summary Team messages written and read: the words, the status, the place, the timers
// ge:keywords say_text parse_say split_team_line normalise colour-codes status tokens
// ge:skill shooter bots
// ge:test tests/shooters_edge_talk_test.cpp
#include "shooters_edge/bots/talk.hpp"

#include <array>
#include <cctype>
#include <cstdlib>
#include <vector>

namespace shooters_edge::bots {

namespace {

constexpr std::array<std::string_view, 21> kItems = {
    "ra", "ya",  "ga",      "mh",    "quad",  "pent",   "ring", "rl",   "gl",   "lg",    "sng",
    "ng", "ssg", "rockets", "cells", "nails", "shells", "rox",  "suit", "pack", "health"};
constexpr std::array<std::string_view, 8> kWeapons = {"rl", "lg",  "gl", "sng",
                                                      "ng", "ssg", "sg", "axe"};

bool is_digits(std::string_view w) {
  if (w.empty()) return false;
  for (char c : w)
    if (!std::isdigit(static_cast<unsigned char>(c))) return false;
  return true;
}

int to_int(std::string_view w) { return std::atoi(std::string(w).c_str()); }

bool weapon_word(std::string_view w) {
  for (std::string_view k : kWeapons)
    if (w == k) return true;
  return false;
}

// The word as an item word ("mega" is "mh", "rockets" are "rox"), or "" when not one.
std::string_view as_item(std::string_view w) {
  if (w == "mega") return "mh";
  if (w == "rockets") return "rox";
  if (w == "quaded" || w == "quadded") return "";
  for (std::string_view k : kItems)
    if (w == k) return k;
  return "";
}

// The text with its colour codes and braces gone, its high-bit letters plain and lower case, the
// bracket macros as plain brackets.
std::string normalise(std::string_view in) {
  std::string out;
  for (size_t i = 0; i < in.size(); i++) {
    const auto c = static_cast<unsigned char>(in[i]);
    if (c == '&' && i + 1 < in.size() && (in[i + 1] == 'c' || in[i + 1] == 'C')) {
      i += 4;  // "&cRGB"
      continue;
    }
    if (c == '&' && i + 1 < in.size() && (in[i + 1] == 'r' || in[i + 1] == 'R')) {
      i++;
      continue;
    }
    if (c == '$' && i + 1 < in.size() && (in[i + 1] == '[' || in[i + 1] == ']')) continue;
    if (c == '{' || c == '}') continue;
    const auto plain = static_cast<unsigned char>(c & 0x7f);
    if (plain < 32) {
      out += ' ';
      continue;
    }
    out += static_cast<char>(std::tolower(plain));
  }
  return out;
}

// The long and loose spellings people type folded into the message's own words: "red armor" is
// "ra", "on my way" is "omw", "nmy" is "enemy", "quad-->ra" is "quad to ra" (going there), the
// speaker's own name before a colon dropped. Read off 37,284 team lines of recorded matches.
std::string fold_phrases(std::string t) {
  static const std::array<std::pair<std::string_view, std::string_view>, 29> kPhrases = {{
      {"-->", " to "},           {"->", " to "},          {"~", " "},
      {"red armor", "ra"},       {"red armour", "ra"},    {"yellow armor", "ya"},
      {"yellow armour", "ya"},   {"green armor", "ga"},   {"green armour", "ga"},
      {"rocket launcher", "rl"}, {"lightning gun", "lg"}, {"grenade launcher", "gl"},
      {"mega health", "mh"},     {"megahealth", "mh"},    {"quad damage", "quad"},
      {"pentagram", "pent"},     {"penta ", "pent "},     {"eyes", "ring"},
      {"on my way", "omw"},      {"i'm", "im"},           {"i am", "im"},
      {"nmy", "enemy"},          {"enmy", "enemy"},       {"affirmative", "ok"},
      {"understood", "ok"},      {"roger that", "ok"},    {"aye aye", "ok"},
      {"pak", "pack"},           {"hurt bad", "help"},
  }};
  for (const auto& [from, to] : kPhrases)
    for (size_t at = t.find(from); at != std::string::npos; at = t.find(from, at + to.size()))
      t.replace(at, from.size(), to);
  if (t.size() >= 5 && t.compare(t.size() - 5, 5, "penta") == 0) t.replace(t.size() - 5, 5, "pent");
  // A speaker's name or tag up front ("kan:  nmy quad", "x peki: get quad"): the words before a
  // colon among the first two, when the colon is not a status's ("ra:150").
  const size_t colon = t.find(':');
  if (colon != std::string::npos && colon + 1 < t.size() &&
      !std::isdigit(static_cast<unsigned char>(t[colon + 1]))) {
    size_t words = 0;
    bool in = false;
    for (size_t i = 0; i < colon; i++) {
      const bool letter = t[i] != ' ';
      if (letter && !in) words++;
      in = letter;
    }
    if (words >= 1 && words <= 2) t.erase(0, colon + 1);
  }
  return t;
}

std::vector<std::string_view> words_of(std::string_view s) {
  std::vector<std::string_view> w;
  size_t i = 0;
  while (i < s.size()) {
    while (i < s.size() && (s[i] == ' ' || s[i] == ',' || s[i] == '!' || s[i] == '.' ||
                            s[i] == '\t' || s[i] == '-' || s[i] == '"'))
      i++;
    const size_t from = i;
    while (i < s.size() && s[i] != ' ' && s[i] != ',' && s[i] != '!' && s[i] != '.' &&
           s[i] != '\t' && s[i] != '"')
      i++;
    std::string_view x = s.substr(from, i - from);
    // Decoration round a word (">help<", "(rl)", "ra!?", "*quad*") is not part of it.
    const auto deco = [](char c) {
      return c == '<' || c == '>' || c == '(' || c == ')' || c == '*' || c == '?' || c == '=' ||
             c == '+' || c == '#' || c == '|' || c == '\'' || c == ';' || c == '_';
    };
    while (!x.empty() && deco(x.front())) x.remove_prefix(1);
    while (!x.empty() && (deco(x.back()) || x.back() == ':' || x.back() == '-')) x.remove_suffix(1);
    if (!x.empty()) w.push_back(x);
  }
  return w;
}

// The armor kind a letter names ('r' red, 'y' yellow, 'g' green), "" for another.
std::string kind_letter(char c) { return c == 'r' ? "ra" : c == 'y' ? "ya" : c == 'g' ? "ga" : ""; }

// One part of a status word, between its slashes: a keyed number ("ra:150", "h:100", "rl:91", and
// glued to the number before it, "78rl:0"), or a bare number with an armor kind's letter before or
// after it ("150", "200r", "r111"). A bare number is the armor when it is the word's first, the
// health when its second. False when the part is none of these.
bool read_status_part(std::string_view p, int& bare, SayStatus& st) {
  const auto number = [&](std::string_view n, const std::string& kind) {
    if (bare == 0) {
      st.armor = to_int(n);
      if (!kind.empty()) st.armor_kind = kind;
    } else if (bare == 1) {
      st.health = to_int(n);
    }
    bare++;
  };
  const size_t colon = p.find(':');
  if (colon != std::string_view::npos) {
    const std::string_view value = p.substr(colon + 1);
    std::string_view key = p.substr(0, colon);
    if (!is_digits(value) || key.empty()) return false;
    size_t d = 0;  // a number glued before the key ("78rl:0")
    while (d < key.size() && std::isdigit(static_cast<unsigned char>(key[d])) != 0) d++;
    if (d > 0) number(key.substr(0, d), "");
    key = key.substr(d);
    const int v = to_int(value);
    if (key == "h") {
      st.health = v;
    } else if (weapon_word(key)) {
      st.weapon = std::string(key);
      st.ammo = v;
    } else if (key == "a" || key == "ra" || key == "ya" || key == "ga" || key == "r" ||
               key == "y" || key == "g") {
      st.armor = v;
      if (key != "a") st.armor_kind = kind_letter(key[0]);
    } else {
      return false;
    }
    return true;
  }
  std::string kind;
  if (p.size() > 1 && !kind_letter(p.front()).empty() && is_digits(p.substr(1))) {
    kind = kind_letter(p.front());
    p = p.substr(1);
  } else if (p.size() > 1 && !kind_letter(p.back()).empty() &&
             is_digits(p.substr(0, p.size() - 1))) {
    kind = kind_letter(p.back());
    p = p.substr(0, p.size() - 1);
  }
  if (!is_digits(p)) return false;
  number(p, kind);
  return true;
}

// A status word ("ra:150", "h:100", "150/100", "0/36/rl:91", "200r/142/rl:15", "r111/78rl:0",
// "rl:91", "quaded"); true when it was one. A lone bare number is none (it may be a time).
bool read_status(std::string_view w, SayStatus& st) {
  if (w == "quaded" || w == "quadded") {
    st.quad = true;
    return true;
  }
  std::vector<std::string_view> parts;
  for (size_t at = 0;;) {
    const size_t slash = w.find('/', at);
    parts.push_back(w.substr(at, slash == std::string_view::npos ? w.npos : slash - at));
    if (slash == std::string_view::npos) break;
    at = slash + 1;
  }
  if (parts.size() == 1 && w.find(':') == std::string_view::npos) return false;
  SayStatus read = st;
  int bare = 0;
  for (std::string_view p : parts)
    if (!read_status_part(p, bare, read)) return false;
  st = read;
  return true;
}

std::string status_text(const SayStatus& st) {
  std::string s = (st.armor_kind.empty() ? std::string("a") : st.armor_kind) + ":" +
                  std::to_string(st.armor < 0 ? 0 : st.armor) +
                  " h:" + std::to_string(st.health < 0 ? 0 : st.health);
  if (!st.weapon.empty()) s += " " + st.weapon;
  if (!st.weapon.empty() && st.ammo >= 0) s += ":" + std::to_string(st.ammo);
  if (st.quad) s += " quaded";
  return s;
}

}  // namespace

bool item_word(std::string_view w) { return !as_item(w).empty(); }

std::string say_text(const Said& s) {
  const std::string at = s.loc.empty() ? std::string() : " [" + s.loc + "]";
  switch (s.kind) {
    case SayKind::none:
      return std::string();
    case SayKind::report:
      return status_text(s.status) + at;
    case SayKind::took:
      return "took " + s.item + at;
    case SayKind::safe:
      return "safe" + at + " " + status_text(s.status);
    case SayKind::lost:
      return "lost" + at;
    case SayKind::help:
      return "help" + at + " " + status_text(s.status);
    case SayKind::coming:
      return "coming" + (s.item.empty() ? std::string() : " " + s.item) + at;
    case SayKind::point:
      return s.item + " at" + at;
    case SayKind::enemy:
      return "enemy at" + at;
    case SayKind::enemy_power:
      return "enemy " + s.item + at;
    case SayKind::have:
      return "have " + s.item + at;
    case SayKind::get:
      return "get " + s.item;
    case SayKind::over:
      return s.item + " over";
    case SayKind::attack:
      return "attack " + s.item + at;
    case SayKind::plan: {
      // As people type it, in one of a few wordings.
      const int v = s.variant % 3;
      if (s.plan == Plan::take)
        return v == 0   ? "lets take " + s.item
               : v == 1 ? "all " + s.item
                        : "rush " + s.item + " together";
      if (s.plan == Plan::camp) {
        const std::string two = s.item2.empty() ? s.item : s.item + " and " + s.item2;
        return v == 0 ? "camp " + two : v == 1 ? "lets hold " + two : "control " + two;
      }
      return v == 0 ? "free play" : v == 1 ? "go free" : "play free now";
    }
    case SayKind::pack:
      return (s.item.empty() ? std::string("pack") : s.item + " pack") + at;
    case SayKind::ack: {
      static const char* const kAcks[4] = {"ok", "k", "np", "ok!"};
      return kAcks[s.variant % 4];
    }
    case SayKind::trap:
      return "trap" + at;
    case SayKind::ask:
      return "status?" + (s.item.empty() ? std::string() : " check " + s.item);
    case SayKind::up:
      return s.item + " up" + at;
    case SayKind::timer:
      break;
  }
  return s.item + " in " + std::to_string(s.secs);
}

// Seconds written into a timing line: "10sec", "10s", "<-10sec", "10-20secs" (the first); -1 none.
int secs_word(std::string_view x) {
  while (!x.empty() && (x.front() == '-' || x.front() == '<')) x.remove_prefix(1);
  size_t d = 0;
  while (d < x.size() && std::isdigit(static_cast<unsigned char>(x[d])) != 0) d++;
  if (d == 0 || d > 3) return -1;
  std::string_view tail = x.substr(d);
  if (!tail.empty() && tail.front() == '-') {  // a range: "10-20secs"
    size_t e = 1;
    while (e < tail.size() && std::isdigit(static_cast<unsigned char>(tail[e])) != 0) e++;
    tail = tail.substr(e);
  }
  if (tail == "s" || tail == "sec" || tail == "secs" || tail == "seconds")
    return to_int(x.substr(0, d));
  return -1;
}

// A few words that may name a place: none shorter than three letters, none of the chatter.
bool place_like(const std::vector<std::string_view>& w) {
  static constexpr std::array<std::string_view, 16> kChatter = {
      "lol", "nice", "thx",   "thanks", "sorry", "wtf", "haha", "omg",
      "yes", "no",   "hello", "bye",    "lag",   "ggs", "noob", "wow"};
  for (std::string_view x : w) {
    if (x == "at" || x == "the" || x == "-" || x == "in" || x == "on") continue;
    if (x.size() < 3) return false;
    for (std::string_view c : kChatter)
      if (x == c) return false;
  }
  return true;
}

// THE LONG TAIL: a line none of the rules above read, given the meaning its words carry most
// often in recorded matches (37,284 team lines): a status with a place is a report, "died at X"
// lost there, "status?" and "check pent" an ask, "rl up" and "armour available" an item up,
// "incoming" an enemy, an item named alone a point at it, a few plain words a place.
void read_rest(const std::vector<std::string_view>& w, Said& out) {
  const auto has = [&](std::initializer_list<std::string_view> ks) {
    for (std::string_view x : w)
      for (std::string_view k : ks)
        if (x == k) return true;
    return false;
  };
  std::string others;  // the words that are not items, joined
  int n_items = 0, n_others = 0;
  for (std::string_view x : w) {
    if (item_word(x)) {
      if (out.item.empty()) out.item = std::string(as_item(x));
      n_items++;
    } else if (x != "at" && x != "the" && x != "-" && x != "a" && !is_digits(x)) {
      others += (others.empty() ? "" : " ") + std::string(x);
      n_others++;
    }
  }
  for (std::string_view x : w)
    if (const int v = secs_word(x); v >= 0 && !out.item.empty()) {
      out.kind = SayKind::timer;
      out.secs = v;
      return;
    }
  for (size_t i = 0; i + 1 < w.size(); i++)  // "pent in 1min"
    if (w[i] == "in" && w[i + 1].size() > 3 && w[i + 1].substr(w[i + 1].size() - 3) == "min" &&
        is_digits(w[i + 1].substr(0, w[i + 1].size() - 3)) && !out.item.empty()) {
      out.kind = SayKind::timer;
      out.secs = 60 * to_int(w[i + 1].substr(0, w[i + 1].size() - 3));
      return;
    }
  const bool status = out.status.health >= 0 || out.status.armor >= 0 || out.status.ammo >= 0;
  if (out.enemies >= 0) {  // "dm4 ra e:1": enemies counted at a place
    out.kind = SayKind::enemy;
    if (out.loc.empty()) out.loc = !out.item.empty() ? out.item : others;
    out.item.clear();
  } else if (has({"secure", "secured", "cleared", "clear", "ok", "fine", "locked"}) &&
             (n_items > 0 || !out.loc.empty() || (n_others >= 2 && n_others <= 4))) {
    out.kind = SayKind::safe;  // "ya secured", "ok [mega]", "ok tele": the speaker holds it safely
    if (out.loc.empty()) {
      std::string where;
      for (std::string_view x : w)
        if (x != "ok" && x != "secure" && x != "secured" && x != "cleared" && x != "clear" &&
            x != "fine" && x != "locked" && x != "i" && x != "just")
          where += (where.empty() ? "" : " ") + std::string(x);
      out.loc = where;
    }
  } else if (has({"waiting", "awaiting", "wait"}) && (n_items > 0 || !out.loc.empty())) {
    out.kind = SayKind::report;
    if (out.loc.empty()) out.loc = out.item;
    out.item.clear();
  } else if (has({"cancel", "cant", "unable", "nevermind", "nvm"})) {
    out.kind = SayKind::ack;  // a call taken back
  } else if (status) {
    out.kind = SayKind::report;
    if (out.loc.empty()) out.loc = others.empty() ? out.item : others;
    out.item.clear();
  } else if (has({"died", "dead", "killed", "rip"})) {
    out.kind = SayKind::lost;
    std::string where;  // the words after "at" ("died at window high - 2")
    bool at = false;
    for (std::string_view x : w) {
      if (x == "at") {
        at = true;
      } else if (at && !is_digits(x) && x != "-") {
        where += (where.empty() ? "" : " ") + std::string(as_item(x).empty() ? x : as_item(x));
      }
    }
    if (out.loc.empty()) out.loc = where;
    out.item.clear();
  } else if (has({"status", "check", "where", "who", "report", "anyone", "stat"})) {
    out.kind = SayKind::ask;
  } else if (has({"up", "available", "soon", "spawn", "spawned", "spawning", "respawn", "back"}) &&
             !out.item.empty()) {
    out.kind = SayKind::up;
  } else if (has({"incoming", "inc", "threat", "discharge", "nme", "e"})) {
    out.kind = SayKind::enemy;
    if (out.loc.empty()) out.loc = !out.item.empty() ? out.item : others;
    out.item.clear();
  } else if (has({"need", "needs", "hurt", "low", "weak"})) {
    out.kind = SayKind::help;
  } else if (n_items > 0 && n_others <= 1) {
    out.kind = SayKind::point;
  } else if (n_items == 0 && n_others >= 1 && n_others <= 3 && out.loc.empty() && place_like(w)) {
    out.kind = SayKind::report;
    out.loc = others;
  } else if (!out.loc.empty()) {
    out.kind = SayKind::report;
  }
}

namespace {

// A place read off a line, kept only where it is one: a score in brackets ("lost [0-1]") is no
// place; the words of the line's chatter ("you take", "enemy at/has:", "friendly:", "position
// secured!") are taken out of it; a speaker's short tag before his status ("spc 147/100/sg:25
// pent", "x 0/73 rl:43") is his name, not where he is. With nothing left, the item the line
// names is the place ("camping ya rl:80", "quad lost [0-1]"). A line that says where its speaker
// is with no place in brackets and no item has its bare words as the place (`bare_place`).
void keep_real_place(std::string_view text, Said& out) {
  const bool where = out.kind == SayKind::safe || out.kind == SayKind::lost ||
                     out.kind == SayKind::help || out.kind == SayKind::took;
  if (where && out.loc.empty() && out.item.empty()) {
    out.loc = bare_place(text);  // "water safe", "lost GAwater 1": the place without brackets
    return;
  }
  if (out.loc.empty()) return;
  const std::string t = fold_phrases(normalise(text));
  const std::vector<std::string_view> all = words_of(t);
  std::string_view tag;  // a short first word right before a status word
  if (all.size() >= 2 && all[0].size() <= 3 && !item_word(all[0]) && !weapon_word(all[0])) {
    SayStatus scratch;
    if (read_status(all[1], scratch)) tag = all[0];
  }
  const size_t dash = out.loc.find('-');
  if (dash != std::string::npos && dash > 0 && is_digits(out.loc.substr(0, dash)) &&
      is_digits(out.loc.substr(dash + 1)))
    out.loc.clear();
  static constexpr std::array<std::string_view, 18> kNotPlaces = {
      "you",     "take",     "get",       "has",    "heh",       "friendly",
      "team",    "position", "available", "threat", "discharge", "camping",
      "secured", "enemy",    "x",         "armour", "armor",     "now"};
  std::string kept;
  std::string_view rest = out.loc;
  while (!rest.empty()) {
    const size_t sp = rest.find(' ');
    std::string_view word = rest.substr(0, sp);
    rest = sp == std::string_view::npos ? std::string_view() : rest.substr(sp + 1);
    while (!word.empty() && (word.back() == ':' || word.back() == '!' || word.back() == '?' ||
                             word.back() == '.' || word.back() == ','))
      word.remove_suffix(1);
    if (word.empty() || word == tag) continue;
    bool chatter = false;
    for (std::string_view k : kNotPlaces) chatter = chatter || word == k;
    if (!chatter) kept += (kept.empty() ? "" : " ") + std::string(word);
  }
  if (kept.empty())
    for (std::string_view x : all)
      if (item_word(x)) {
        kept = std::string(as_item(x));
        break;
      }
  if (kept.empty() && where && out.item.empty()) kept = bare_place(text);
  out.loc = kept;
}

// The line read (`parse_say` less its place check).
Said parse_said(std::string_view text);

}  // namespace

Said parse_say(std::string_view text) {
  Said out = parse_said(text);
  keep_real_place(text, out);
  return out;
}

std::string bare_place(std::string_view text) {
  std::string t = fold_phrases(normalise(text));
  for (char& c : t)
    if (c == '<' || c == '>' || c == '[' || c == ']' || c == '(' || c == ')' || c == '+' ||
        c == '#' || c == '|')
      c = ' ';
  static constexpr std::array<std::string_view, 47> kNotPlace = {
      "safe", "lost",    "help",  "took",    "taken",   "take",  "got",      "get",
      "have", "has",     "need",  "needs",   "me",      "at",    "in",       "on",
      "is",   "im",      "i",     "the",     "a",       "my",    "team",     "killed",
      "kill", "powerup", "enemy", "enemies", "coming",  "going", "to",       "here",
      "now",  "secured", "clear", "free",    "hurt",    "weak",  "position", "x",
      "you",  "and",     "spc",   "waiting", "through", "dead",  "died"};
  std::string kept;
  for (std::string_view w : words_of(t)) {
    while (!w.empty() && (w.back() == ':' || w.back() == '?' || w.back() == '/'))
      w.remove_suffix(1);
    if (w.empty() || w.find(':') != std::string_view::npos || w.find('/') != std::string_view::npos)
      continue;  // a status: "rl:5", "50/100"
    bool letter = false;
    for (char c : w) letter = letter || std::isalpha(static_cast<unsigned char>(c)) != 0;
    if (!letter && !item_word(w)) continue;  // a number, a score, a mark
    bool stop = false;
    for (std::string_view k : kNotPlace) stop = stop || w == k;
    if (!stop) kept += (kept.empty() ? "" : " ") + std::string(w);
  }
  return kept;
}

namespace {

Said parse_said(std::string_view text) {
  Said out;
  std::string t = fold_phrases(normalise(text));
  // The place: the first bracketed run, taken out of the words.
  const size_t lb = t.find('[');
  if (lb != std::string::npos) {
    const size_t rb = t.find(']', lb);
    const size_t end = rb == std::string::npos ? t.size() : rb;
    std::string loc = t.substr(lb + 1, end - lb - 1);
    while (!loc.empty() && loc.front() == ' ') loc.erase(loc.begin());
    while (!loc.empty() && loc.back() == ' ') loc.pop_back();
    // A word written onto the bracket names the place with it ("rl[low]": the low launcher's
    // place); it stays in the words too, for the item it names.
    size_t wb = lb;
    while (wb > 0 && std::isalnum(static_cast<unsigned char>(t[wb - 1])) != 0) wb--;
    if (wb < lb && !loc.empty()) loc = t.substr(wb, lb - wb) + " " + loc;
    out.loc = loc;
    t.erase(lb, (rb == std::string::npos ? t.size() : rb + 1) - lb);
    if (wb < lb) t.insert(lb, " ");
  } else if (const size_t at = t.find('@'); at != std::string::npos) {
    // Or the word after an `@` ("rl pack @ ya", "coming @ga"), as some binds write a place.
    size_t b = at + 1;
    while (b < t.size() && t[b] == ' ') b++;
    size_t e = b;
    while (e < t.size() && t[e] != ' ') e++;
    out.loc = t.substr(b, e - b);
    while (!out.loc.empty() &&
           (out.loc.back() == '!' || out.loc.back() == '.' || out.loc.back() == '?'))
      out.loc.pop_back();
    t.erase(at, e - at);
  }
  // A slash joining words ("pent/eyes", "water/lg", "/mega") is a space; between numbers it
  // is a status's ("0/100/rl:5").
  for (size_t i = 0; i < t.size(); i++)
    if (t[i] == '/' && i + 1 < t.size() &&
        std::isalpha(static_cast<unsigned char>(t[i + 1])) != 0 &&
        (i == 0 || std::isdigit(static_cast<unsigned char>(t[i - 1])) == 0))
      t[i] = ' ';
  const std::vector<std::string_view> all = words_of(t);
  // The status words out, the rest kept in order.
  std::vector<std::string_view> w;
  for (std::string_view x : all)
    if (!read_status(x, out.status)) w.push_back(x);
  bool status_only = true;
  for (std::string_view x : w)
    if (weapon_word(x) && out.status.weapon.empty() && (out.status.health >= 0)) {
      out.status.weapon = std::string(x);
    } else {
      status_only = false;
    }
  const auto has = [&](std::initializer_list<std::string_view> ks) {
    for (std::string_view x : w)
      for (std::string_view k : ks)
        if (x == k) return true;
    return false;
  };
  const auto first_item = [&]() -> std::string {
    for (std::string_view x : w)
      if (item_word(x)) return std::string(as_item(x));
    return std::string();
  };
  // The word after `k` (or "" none).
  const auto after = [&](std::string_view k) -> std::string_view {
    for (size_t i = 0; i + 1 < w.size(); i++)
      if (w[i] == k) return w[i + 1];
    return {};
  };

  // A timer: an item and "in N" or "delayed N".
  for (size_t i = 0; i + 1 < w.size(); i++)
    if ((w[i] == "in" || w[i] == "delayed") && is_digits(w[i + 1]) && !first_item().empty()) {
      out.kind = SayKind::timer;
      out.item = first_item();
      out.secs = to_int(w[i + 1]);
      // "in 1 minute": minutes.
      if (i + 2 < w.size() && (w[i + 2] == "min" || w[i + 2] == "mins" || w[i + 2] == "minute" ||
                               w[i + 2] == "minutes"))
        out.secs *= 60;
      return out;
    }
  // "pent to 1 min": a minute to go.
  for (size_t i = 0; i + 2 < w.size(); i++)
    if (w[i] == "to" && is_digits(w[i + 1]) && (w[i + 2] == "min" || w[i + 2] == "mins") &&
        !first_item().empty()) {
      out.kind = SayKind::timer;
      out.item = first_item();
      out.secs = 60 * to_int(w[i + 1]);
      return out;
    }
  out.item = first_item();
  // the team's plan: a free-play word, or a plan word with the item(s) it is about.
  const bool free_words = has({"free"}) && (has({"play", "go", "now", "all"}) || w.size() == 1);
  const bool take_words = has({"take", "rush", "all", "everyone", "everybody"});
  const bool camp_words = has({"camp", "hold", "control", "stack"});
  if (free_words && out.item.empty()) {
    out.kind = SayKind::plan;
    out.plan = Plan::free;
    return out;
  }
  if ((take_words || camp_words) && !out.item.empty() && !has({"took", "got", "enemy", "en"})) {
    out.kind = SayKind::plan;
    out.plan = camp_words ? Plan::camp : Plan::take;
    for (std::string_view x : w)
      if (item_word(x) && as_item(x) != out.item) {
        out.item2 = std::string(as_item(x));
        break;
      }
    return out;
  }
  if (has({"pack", "bp", "backpack"}) && !has({"took", "got"})) {
    out.kind = SayKind::pack;
    out.item = has({"rl"}) ? "rl" : has({"lg"}) ? "lg" : "";
    return out;
  }
  if (w.size() <= 2 && has({"ok", "k", "np", "kk", "yes", "yep", "roger", "copy", "aye"}) &&
      out.item.empty()) {
    out.kind = SayKind::ack;
    return out;
  }
  if (has({"trap"})) {
    out.kind = SayKind::trap;
  } else if (has({"took", "got", "picked", "taken"})) {
    out.kind = SayKind::took;
  } else if (has({"safe"})) {
    out.kind = SayKind::safe;
  } else if (has({"attack", "push"})) {
    out.kind = SayKind::attack;
  } else if (has({"lost"})) {
    out.kind = SayKind::lost;
  } else if (has({"help"})) {
    out.kind = SayKind::help;
  } else if (has({"coming", "going", "omw", "replace"}) ||
             (w.size() >= 3 && !out.item.empty() && w[1] == "to" && item_word(w[0]))) {
    out.kind = SayKind::coming;
  } else if (has({"enemy", "enemies", "en"})) {
    const std::string_view next = after(has({"enemy"}) ? "enemy" : "en");
    const bool power_first = w.size() == 2 && (w[0] == "quad" || w[0] == "pent" || w[0] == "ring");
    if (next == "quad" || next == "pent" || next == "ring" || power_first) {
      out.kind = SayKind::enemy_power;
      out.item = std::string(power_first ? w[0] : next);
    } else {
      out.kind = SayKind::enemy;
      out.item.clear();
      if (out.loc.empty()) {
        const std::string_view where = after("at");
        if (!where.empty()) out.loc = std::string(as_item(where).empty() ? where : as_item(where));
      }
    }
  } else if (has({"need"}) && !out.item.empty()) {
    out.kind = SayKind::help;
  } else if (has({"have", "quaded"}) || out.status.quad ||
             (out.status.health < 0 && out.status.armor < 0 &&
              (has({"friendly", "team", "now", "our"}) || w.size() == 1) &&
              (out.item == "quad" || out.item == "pent" || out.item == "ring" ||
               (w.size() == 1 && weapon_word(w[0]))))) {
    out.kind = SayKind::have;
    if (out.item.empty()) out.item = "quad";
  } else if (has({"get"}) && !out.item.empty()) {
    out.kind = SayKind::get;
  } else if (has({"over", "dead", "done", "gone", "killed", "died", "down"}) && !out.item.empty()) {
    out.kind = SayKind::over;
  } else if (!w.empty() &&
             (w[0] == "im" || w[0] == "at" || w[0] == "in" || w[0] == "on" || w[0] == "waiting" ||
              w[0] == "wait" || (w[0] == "friendly" && w.size() > 1 && w[1] == "in"))) {
    // Where the speaker is: "im at ra", "at red armor", "in water".
    out.kind = SayKind::report;
    if (out.loc.empty()) {
      std::string where;
      for (size_t i = 1; i < w.size(); i++)
        if (w[i] != "at" && w[i] != "in" && w[i] != "the")
          where += (where.empty() ? "" : " ") + std::string(w[i]);
      out.loc = where;
    }
    out.item.clear();
  } else if (w.empty() && !out.loc.empty()) {
    out.kind = SayKind::report;  // "@ quad": a place alone
  } else if (has({"at"}) && !out.item.empty()) {
    out.kind = SayKind::point;
    if (out.loc.empty()) {
      const std::string_view where = after("at");
      if (!where.empty()) out.loc = std::string(as_item(where).empty() ? where : as_item(where));
    }
  } else if (status_only && (out.status.health >= 0 || out.status.armor >= 0)) {
    out.kind = SayKind::report;
  }
  for (std::string_view x : all)  // "e:1": one enemy there
    if (x.size() >= 3 && x[0] == 'e' && x[1] == ':' && is_digits(x.substr(2)))
      out.enemies = to_int(x.substr(2));
  if (out.kind == SayKind::none) read_rest(w, out);
  // A count of enemies at the end ("help ya 2", "died at tele - 1").
  if ((out.kind == SayKind::help || out.kind == SayKind::lost || out.kind == SayKind::enemy) &&
      !w.empty() && is_digits(w.back()) && w.back().size() == 1)
    out.enemies = to_int(w.back());

  return out;
}

}  // namespace

bool split_team_line(std::string_view line, std::string& name, std::string& text) {
  if (line.empty() || line[0] != '(') return false;
  const size_t close = line.find("): ");
  if (close == std::string_view::npos) return false;
  name = std::string(line.substr(1, close - 1));
  std::string_view rest = line.substr(close + 3);
  while (!rest.empty() && (rest.back() == '\n' || rest.back() == '\r')) rest.remove_suffix(1);
  text = std::string(rest);
  return true;
}

const ge::shooterbots::TeamWords& team_words() {
  static const ge::shooterbots::TeamWords kWords{say_text, parse_say};
  return kWords;
}

}  // namespace shooters_edge::bots
