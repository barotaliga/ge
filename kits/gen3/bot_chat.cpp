// The bot library's bot chat (bot_chat.hpp): the chat files read into pieces, lines made from
// them for a bot to say, replies chosen by their keys, lines matched to templates, consoles kept.
//
// ge:summary The bot library's bot chat: the chat files read, lines made, replies chosen, matching
// ge:keywords bot-chat synonyms random-lines match-template reply-keys console-lines
// ge:skill gen3 bots
// ge:test tests/shooters_edge_q3_script_test.cpp
#include "gen3/bot_chat.hpp"

#include <algorithm>
#include <cctype>
#include <functional>
#include <utility>

namespace ge::gen3 {
namespace {

using Kind = ScriptKind;
using Token = ScriptToken;

constexpr size_t kMostKept = 64, kMostNesting = 32, kKindName = 31, kDeepest = 10;
constexpr int32_t kLastHandle = 8192;

char upper(char c) { return static_cast<char>(std::toupper(static_cast<unsigned char>(c))); }

bool same_letters(std::string_view a, std::string_view b) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); ++i)
    if (upper(a[i]) != upper(b[i])) return false;
  return true;
}

bool is_mark(const Token& t, std::string_view m) { return t.kind == Kind::mark && t.text == m; }

void cut(std::string& s) {
  if (s.size() >= kChatSize) s.resize(kChatSize - 1);
}

// ---- words in a line ----

// A word ends at one of these.
bool word_end(char c) { return c == ' ' || c == '.' || c == ',' || c == '!'; }

// Where `w` stands as a word in `s`: tried at the very start, then one past each word end found
// after the place last tried. -1 when it stands nowhere.
int32_t word_in(std::string_view s, std::string_view w) {
  size_t at = 0;
  for (;;) {
    const size_t end = at + w.size();
    if (end <= s.size() && same_letters(s.substr(at, w.size()), w) &&
        (end == s.size() || word_end(s[end])))
      return static_cast<int32_t>(at);
    size_t k = at + 1;
    while (k < s.size() && !word_end(s[k])) ++k;
    if (k >= s.size()) return -1;
    at = k + 1;
  }
}

// `word_in` from `from` on, as a place in all of `s`.
int32_t word_from(std::string_view s, size_t from, std::string_view w) {
  if (from > s.size()) return -1;
  const int32_t at = word_in(s.substr(from), w);
  return at < 0 ? -1 : static_cast<int32_t>(from) + at;
}

// Every `from` standing as a word swapped for `to`, unless it lies inside a `to` already there.
void swap_words(std::string& s, std::string_view from, std::string_view to) {
  int32_t at = word_in(s, from);
  while (at >= 0) {
    const auto here = static_cast<size_t>(at);
    bool inside = false;
    for (int32_t q = word_in(s, to); q >= 0; q = word_from(s, static_cast<size_t>(q) + 1, to))
      if (static_cast<size_t>(q) <= here && here < static_cast<size_t>(q) + to.size()) {
        inside = true;
        break;
      }
    if (!inside) s.replace(here, from.size(), to);
    at = word_from(s, here + to.size(), from);
  }
}

void stand_for(const BotChatBook& book, std::string& s, uint32_t context) {
  for (const ChatSynonyms& set : book.synonyms) {
    if ((set.context & context) == 0) continue;
    for (size_t i = 1; i < set.words.size(); ++i) swap_words(s, set.words[i], set.words[0]);
  }
}

// In an answer's variable, each word that is a synonym put back to the word it stands for.
void stand_for_words(const BotChatBook& book, std::string& s, uint32_t context) {
  size_t i = 0;
  for (;;) {
    while (i < s.size() && static_cast<unsigned char>(s[i]) <= ' ') ++i;
    if (i >= s.size()) return;
    bool swapped = false;
    for (const ChatSynonyms& set : book.synonyms) {
      if ((set.context & context) == 0) continue;
      for (size_t n = 1; n < set.words.size() && !swapped; ++n) {
        const std::string_view rest(std::string_view(s).substr(i));
        if (word_in(rest, set.words[n]) != 0 || word_in(rest, set.words[0]) == 0) continue;
        s.replace(i, set.words[n].size(), set.words[0]);
        swapped = true;
      }
      if (swapped) break;
    }
    while (i < s.size() && static_cast<unsigned char>(s[i]) > ' ') ++i;
  }
}

// Each list's words swapped for one of them drawn by weight.
void say_differently(const BotChatBook& book, std::string& s, uint32_t context,
                     ge::core::Rng& rng) {
  for (const ChatSynonyms& set : book.synonyms) {
    if ((set.context & context) == 0) continue;
    const auto roll = static_cast<float>(ge::core::next(rng)) * set.total;
    if (roll == 0) continue;
    float sum = 0;
    size_t pick = set.words.size();
    for (size_t i = 0; i < set.words.size(); ++i) {
      sum += set.weights[i];
      if (roll < sum) {
        pick = i;
        break;
      }
    }
    if (pick == set.words.size()) continue;
    for (size_t i = 0; i < set.words.size(); ++i)
      if (i != pick) swap_words(s, set.words[i], set.words[pick]);
  }
}

void drop_tildes(std::string& s) { std::erase(s, '~'); }

// ---- matching ----

bool fits(const std::vector<ChatPattern>& pieces, ChatMatch& m) {
  const std::string_view s = m.text;
  int32_t open = -1;
  size_t at = 0;
  for (const ChatPattern& p : pieces) {
    if (p.variable >= 0) {
      m.at[static_cast<size_t>(p.variable)] = static_cast<int32_t>(at);
      open = p.variable;
      continue;
    }
    bool took = false;
    for (const std::string& w : p.words) {
      if (w.empty()) {
        took = true;
        break;
      }
      const int32_t found = bot_text_contains(s.substr(at), w, false);
      if (found < 0) continue;
      if (open >= 0) {
        const auto v = static_cast<size_t>(open);
        m.length[v] = static_cast<int32_t>(at) + found - m.at[v];
        open = -1;
      } else if (found != 0) {
        continue;
      }
      at += static_cast<size_t>(found) + w.size();
      took = true;
      break;
    }
    if (!took) return false;
  }
  if (open >= 0) {
    const auto v = static_cast<size_t>(open);
    m.length[v] = static_cast<int32_t>(s.size()) - m.at[v];
    return true;
  }
  return at == s.size();
}

void add_variables(ChatMatch& m, std::span<const std::string_view> vars) {
  for (size_t i = 0; i < vars.size() && i < static_cast<size_t>(kChatVariables); ++i) {
    m.at[i] = static_cast<int32_t>(m.text.size());
    m.length[i] = static_cast<int32_t>(vars[i].size());
    m.text += vars[i];
  }
}

// ---- making a line ----

class LineMaker {
 public:
  LineMaker(const BotChatBook& book, const ChatMatch& m, uint32_t var_context, bool answer,
            ge::core::Rng& rng)
      : book_(book), m_(m), var_context_(var_context), answer_(answer), rng_(rng) {}

  std::string make(const ChatLine& line, uint32_t context) {
    std::string out;
    add(line, 0, out);
    cut(out);
    say_differently(book_, out, context, rng_);
    cut(out);
    return out;
  }

  std::vector<std::string> notes;

 private:
  void add(const ChatLine& line, size_t depth, std::string& out) {
    for (const ChatPiece& p : line) {
      if (p.kind == ChatPiece::words) {
        out += p.text;
      } else if (p.kind == ChatPiece::number) {
        add_variable(p.variable, out);
      } else if (depth + 1 >= kDeepest) {
        notes.push_back("random lines inside one another more than ten deep at " + p.text);
      } else {
        const ChatLine* pick = draw(p.text);
        if (pick != nullptr) add(*pick, depth + 1, out);
      }
    }
  }

  void add_variable(int32_t v, std::string& out) {
    if (v < 0 || v >= kChatVariables) {
      notes.push_back("a chat line uses variable " + std::to_string(v) + ", past the last");
      return;
    }
    const auto n = static_cast<size_t>(v);
    if (m_.at[n] < 0) return;
    const auto from = std::min(static_cast<size_t>(m_.at[n]), m_.text.size());
    std::string value = m_.text.substr(from, static_cast<size_t>(std::max(m_.length[n], 0)));
    if (answer_)
      stand_for_words(book_, value, var_context_);
    else
      stand_for(book_, value, var_context_);
    out += value;
  }

  const ChatLine* draw(const std::string& name) {
    for (const ChatRandom& list : book_.randoms)
      if (list.name == name && !list.lines.empty())
        return &list.lines[ge::core::pick_index(rng_, list.lines.size())];
    notes.push_back("no random lines are named " + name);
    return nullptr;
  }

  const BotChatBook& book_;
  const ChatMatch& m_;
  uint32_t var_context_;
  bool answer_;
  ge::core::Rng& rng_;
};

// ---- reading the files ----

bool read_line(ScriptReader& r, ChatLine& out) {
  out.clear();
  size_t size = 0;
  for (;;) {
    Token t;
    if (!r.next(t)) return r.fail("a chat line ends early");
    ChatPiece p;
    size_t takes = 0;
    if (t.kind == Kind::text) {
      p.text = t.text;
      takes = t.text.size();
    } else if (t.kind == Kind::number && !t.fraction) {
      p.kind = ChatPiece::number;
      p.variable = static_cast<int32_t>(t.whole);
      takes = 3 + t.text.size();
    } else if (t.kind == Kind::name) {
      p.kind = ChatPiece::drawn;
      p.text = t.text;
      takes = 3 + t.text.size();
    } else {
      return r.fail("a chat line is texts, variable numbers and random names, found " + t.text);
    }
    size += takes;
    if (size + 1 > kChatSize) return r.fail("a chat line is longer than 255 characters");
    out.push_back(std::move(p));
    if (r.take(";")) return true;
    if (!r.expect(",")) return false;
  }
}

bool read_pattern(ScriptReader& r, std::string_view end, std::vector<ChatPattern>& out) {
  bool after_variable = false;
  Token t;
  while (r.next(t)) {
    ChatPattern p;
    if (t.kind == Kind::number && !t.fraction) {
      if (t.whole < 0 || t.whole >= kChatVariables)
        return r.fail("match variables go from 0 to 7, found " + t.text);
      if (after_variable) return r.fail("two match variables can't follow one another");
      p.variable = static_cast<int32_t>(t.whole);
      after_variable = true;
    } else if (t.kind == Kind::text) {
      p.words.push_back(t.text);
      while (r.take("|")) {
        Token w;
        if (!r.next(w) || w.kind != Kind::text) return r.fail("expected a text after |");
        p.words.push_back(w.text);
      }
      if (std::none_of(p.words.begin(), p.words.end(),
                       [](const std::string& w) { return w.empty(); }))
        after_variable = false;
    } else {
      return r.fail("a match piece is a text or a variable number, found " + t.text);
    }
    out.push_back(std::move(p));
    if (r.take(end)) return true;
    if (!r.expect(",")) return false;
  }
  return r.fail("a match template ends early");
}

bool whole_number(ScriptReader& r, int32_t& out) {
  Token t;
  if (!r.next(t) || t.kind != Kind::number || t.fraction)
    return r.fail("expected a whole number, found " + t.text);
  out = static_cast<int32_t>(t.whole);
  return true;
}

bool read_synonyms(ScriptReader& r, std::vector<ChatSynonyms>& out) {
  std::vector<uint32_t> held;
  uint32_t context = 0;
  Token t;
  while (r.next(t)) {
    if (t.kind == Kind::number) {
      const auto c = static_cast<uint32_t>(t.whole);
      context |= c;
      held.push_back(c);
      if (held.size() >= kMostNesting) return r.fail("more than 31 contexts inside one another");
      if (!r.expect("{")) return false;
    } else if (is_mark(t, "}")) {
      if (held.empty()) return r.fail("a } that closes nothing");
      context &= ~held.back();
      held.pop_back();
    } else if (is_mark(t, "[")) {
      ChatSynonyms set;
      set.context = context;
      for (;;) {
        Token w, n;
        if (!r.expect("(")) return false;
        if (!r.next(w) || w.kind != Kind::text) return r.fail("expected a synonym in quotes");
        if (w.text.empty()) return r.fail("an empty synonym");
        if (!r.expect(",")) return false;
        if (!r.next(n) || n.kind != Kind::number) return r.fail("expected a synonym's weight");
        if (!r.expect(")")) return false;
        set.words.push_back(w.text);
        set.weights.push_back(static_cast<float>(n.value));
        set.total += set.weights.back();
        if (r.take("]")) break;
        if (!r.expect(",")) return false;
      }
      if (set.words.size() < 2) return r.fail("a synonym list needs two words at least");
      out.push_back(std::move(set));
    } else {
      return r.fail("a synonym file holds contexts and lists, found " + t.text);
    }
  }
  if (!r.fault().empty()) return false;
  return held.empty() || r.fail("a context's { is never closed");
}

bool read_randoms(ScriptReader& r, std::vector<ChatRandom>& out) {
  Token t;
  while (r.next(t)) {
    if (t.kind != Kind::name) return r.fail("a random list starts with its name, found " + t.text);
    if (!r.expect("=") || !r.expect("{")) return false;
    ChatRandom list;
    list.name = t.text;
    while (!r.take("}")) {
      ChatLine line;
      if (!read_line(r, line)) return false;
      list.lines.push_back(std::move(line));
    }
    out.push_back(std::move(list));
  }
  return r.fault().empty();
}

bool read_templates(ScriptReader& r, std::vector<ChatTemplate>& out) {
  Token t;
  while (r.next(t)) {
    if (t.kind != Kind::number || t.fraction)
      return r.fail("a match context is a whole number, found " + t.text);
    if (!r.expect("{")) return false;
    while (!r.take("}")) {
      ChatTemplate m;
      m.context = static_cast<uint32_t>(t.whole);
      if (!read_pattern(r, "=", m.pieces) || !r.expect("(") || !whole_number(r, m.type) ||
          !r.expect(",") || !whole_number(r, m.subtype) || !r.expect(")") || !r.expect(";"))
        return false;
      out.push_back(std::move(m));
    }
  }
  return r.fault().empty();
}

bool read_key(ScriptReader& r, ChatKey& k) {
  if (r.take("&"))
    k.need = ChatKey::present;
  else if (r.take("!"))
    k.need = ChatKey::absent;
  constexpr std::pair<std::string_view, ChatKey::Kind> kOwn[] = {{"name", ChatKey::own_name},
                                                                 {"female", ChatKey::female},
                                                                 {"male", ChatKey::male},
                                                                 {"it", ChatKey::genderless}};
  for (const auto& [word, kind] : kOwn)
    if (r.take(word)) {
      k.kind = kind;
      return true;
    }
  if (r.take("(")) {
    k.kind = ChatKey::pattern;
    return read_pattern(r, ")", k.pieces);
  }
  if (r.take("<")) {
    k.kind = ChatKey::names;
    do {
      Token n;
      if (!r.next(n) || n.kind != Kind::text) return r.fail("expected a bot's name in quotes");
      if (!k.text.empty()) k.text += '\\';
      k.text += n.text;
    } while (r.take(","));
    return r.expect(">");
  }
  Token w;
  if (!r.next(w) || w.kind != Kind::text) return r.fail("expected a reply's key, found " + w.text);
  k.text = w.text;
  return true;
}

bool read_replies(ScriptReader& r, std::vector<ChatReply>& out) {
  Token t;
  while (r.next(t)) {
    if (!is_mark(t, "[")) return r.fail("a reply starts with [, found " + t.text);
    ChatReply reply;
    do {
      ChatKey k;
      if (!read_key(r, k)) return false;
      reply.keys.push_back(std::move(k));
      r.take(",");
    } while (!r.take("]"));
    Token p;
    if (!r.expect("=")) return false;
    if (!r.next(p) || p.kind != Kind::number) return r.fail("expected a reply's priority");
    reply.priority = static_cast<float>(p.value);
    if (!r.expect("{")) return false;
    while (!r.take("}")) {
      ChatLine line;
      if (!read_line(r, line)) return false;
      reply.say.lines.push_back(std::move(line));
    }
    std::reverse(reply.keys.begin(), reply.keys.end());
    std::reverse(reply.say.lines.begin(), reply.say.lines.end());
    reply.say.rests_until.assign(reply.say.lines.size(), -2 * kChatRecent);
    out.push_back(std::move(reply));
  }
  if (!r.fault().empty()) return false;
  std::reverse(out.begin(), out.end());
  return true;
}

bool skip_block(ScriptReader& r) {
  for (int32_t depth = 1; depth > 0;) {
    Token t;
    if (!r.next(t)) return r.fail("a chat ends early");
    if (is_mark(t, "{")) ++depth;
    if (is_mark(t, "}")) --depth;
  }
  return true;
}

bool read_kinds(ScriptReader& r, BotChat& chat) {
  for (;;) {
    Token t, k;
    if (!r.next(t)) return r.fail("a chat ends early");
    if (is_mark(t, "}")) return true;
    if (t.kind != Kind::name || t.text != "type")
      return r.fail("a chat holds types of lines, found " + t.text);
    if (!r.next(k) || k.kind != Kind::text) return r.fail("expected a type's name in quotes");
    if (!r.expect("{")) return false;
    ChatLines lines;
    while (!r.take("}")) {
      ChatLine line;
      if (!read_line(r, line)) return false;
      lines.lines.push_back(std::move(line));
    }
    std::reverse(lines.lines.begin(), lines.lines.end());
    lines.rests_until.assign(lines.lines.size(), -2 * kChatRecent);
    chat.kinds.push_back(k.text.substr(0, kKindName));
    chat.lines.push_back(std::move(lines));
  }
}

bool read_bot_chat(ScriptReader& r, BotChat& chat) {
  bool found = false;
  Token t;
  while (r.next(t)) {
    if (t.kind != Kind::name || t.text != "chat")
      return r.fail("only chats belong in a chat file, found " + t.text);
    Token n;
    if (!r.next(n) || n.kind != Kind::text) return r.fail("expected a chat's name in quotes");
    if (!r.expect("{")) return false;
    const bool ours = same_letters(n.text, chat.name);
    found = found || ours;
    if (!(ours ? read_kinds(r, chat) : skip_block(r))) return false;
  }
  if (!r.fault().empty()) return false;
  if (!found) return r.fail("there is no chat named " + chat.name);
  std::reverse(chat.kinds.begin(), chat.kinds.end());
  std::reverse(chat.lines.begin(), chat.lines.end());
  return true;
}

bool read_file(BotChatBook& book, const std::string& file,
               const std::function<bool(ScriptReader&)>& reader) {
  ScriptReader r(book.open);
  if (!r.start(file)) {
    book.notes.push_back("can't open the chat file " + file);
    return false;
  }
  const bool read = reader(r);
  book.notes.insert(book.notes.end(), r.warnings().begin(), r.warnings().end());
  if (!read) book.notes.push_back(r.fault());
  return read;
}

// The lines of `kind`, null when the chat has none.
ChatLines* lines_of(const BotChatState& bot, std::string_view kind) {
  if (!bot.chat) return nullptr;
  for (size_t i = 0; i < bot.chat->kinds.size(); ++i)
    if (same_letters(bot.chat->kinds[i], kind)) return &bot.chat->lines[i];
  return nullptr;
}

// A line not said lately drawn, or the one that rests the shortest while when all were.
const ChatLine* choose_line(ChatLines& l, float now, ge::core::Rng& rng) {
  const auto free = static_cast<size_t>(
      std::count_if(l.rests_until.begin(), l.rests_until.end(), [&](float t) { return t <= now; }));
  if (free == 0) {
    const auto soonest = std::min_element(l.rests_until.begin(), l.rests_until.end());
    if (soonest == l.rests_until.end()) return nullptr;
    return &l.lines[static_cast<size_t>(soonest - l.rests_until.begin())];
  }
  size_t n = ge::core::pick_index(rng, free);
  for (size_t i = 0; i < l.lines.size(); ++i) {
    if (l.rests_until[i] > now) continue;
    if (n-- == 0) {
      l.rests_until[i] = now + kChatRecent;
      return &l.lines[i];
    }
  }
  return nullptr;
}

bool key_there(const ChatKey& k, const BotChatState& bot, std::string_view line, ChatMatch& m) {
  switch (k.kind) {
    case ChatKey::own_name:
      return bot_text_contains(line, bot.name, false) >= 0;
    case ChatKey::names:
      return bot_text_contains(k.text, bot.name, false) >= 0;
    case ChatKey::female:
      return bot.gender == kChatFemale;
    case ChatKey::male:
      return bot.gender == kChatMale;
    case ChatKey::genderless:
      return bot.gender == kChatIt;
    case ChatKey::pattern:
      return fits(k.pieces, m);
    case ChatKey::word:
      return word_in(line, k.text) >= 0;
  }
  return false;
}

// Whether a reply's keys hold for `line`.
bool keys_hold(const ChatReply& reply, const BotChatState& bot, std::string_view line,
               ChatMatch& m) {
  bool one = false;
  for (const ChatKey& k : reply.keys) {
    const bool there = key_there(k, bot, line, m);
    if (k.need == ChatKey::present && !there) return false;
    if (k.need == ChatKey::absent && there) return false;
    if (k.need == ChatKey::one_of && there) one = true;
  }
  return one;
}

}  // namespace

bool bot_setup_chat(BotChatBook& book, const ChatFiles& files) {
  book.synonyms.clear();
  book.randoms.clear();
  book.templates.clear();
  book.replies.clear();
  book.console_held = 0;
  bool all = true;
  const auto load = [&](const std::string& file, auto& list, auto reader) {
    if (read_file(book, file, [&](ScriptReader& r) { return reader(r, list); })) return;
    list.clear();
    all = false;
  };
  load(files.synonyms, book.synonyms, read_synonyms);
  load(files.randoms, book.randoms, read_randoms);
  load(files.matches, book.templates, read_templates);
  if (!files.no_replies) load(files.replies, book.replies, read_replies);
  return all;
}

bool bot_load_chat(BotChatBook& book, BotChatState& bot, const std::string& file,
                   const std::string& name) {
  bot.chat.reset();
  if (!book.read_again) {
    for (const std::shared_ptr<BotChat>& c : book.kept)
      if (c->file == file && c->name == name) {
        bot.chat = c;
        return true;
      }
    if (book.kept.size() >= kMostKept) {
      book.notes.push_back("too many chats kept to read " + name + " from " + file);
      return false;
    }
  }
  auto chat = std::make_shared<BotChat>();
  chat->file = file;
  chat->name = name;
  if (!read_file(book, file, [&](ScriptReader& r) { return read_bot_chat(r, *chat); })) {
    book.notes.push_back("can't load the chat " + name + " from " + file);
    return false;
  }
  if (!book.read_again) book.kept.push_back(chat);
  bot.chat = std::move(chat);
  return true;
}

std::vector<std::string> bot_missing_randoms(const BotChatBook& book, const BotChat* chat) {
  std::vector<std::string> missing;
  const auto look = [&](const std::vector<ChatLine>& lines) {
    for (const ChatLine& line : lines)
      for (const ChatPiece& p : line) {
        if (p.kind != ChatPiece::drawn) continue;
        const bool known = std::any_of(book.randoms.begin(), book.randoms.end(),
                                       [&](const ChatRandom& r) { return r.name == p.text; });
        if (!known && std::find(missing.begin(), missing.end(), p.text) == missing.end())
          missing.push_back(p.text);
      }
  };
  if (chat != nullptr)
    for (const ChatLines& l : chat->lines) look(l.lines);
  for (const ChatReply& reply : book.replies) look(reply.say.lines);
  return missing;
}

void bot_initial_chat(BotChatBook& book, BotChatState& bot, std::string_view kind, uint32_t context,
                      std::span<const std::string_view> vars, float now, ge::core::Rng& rng) {
  ChatLines* lines = lines_of(bot, kind);
  if (lines == nullptr) return;
  const ChatLine* line = choose_line(*lines, now, rng);
  if (line == nullptr) return;
  ChatMatch m;
  m.at.fill(-1);
  add_variables(m, vars);
  LineMaker maker(book, m, 0, false, rng);
  bot.said = maker.make(*line, context);
  book.notes.insert(book.notes.end(), maker.notes.begin(), maker.notes.end());
}

int32_t bot_initial_chat_count(const BotChatState& bot, std::string_view kind) {
  const ChatLines* lines = lines_of(bot, kind);
  return lines == nullptr ? 0 : static_cast<int32_t>(lines->lines.size());
}

bool bot_reply_chat(BotChatBook& book, BotChatState& bot, std::string_view line, uint32_t context,
                    uint32_t var_context, std::span<const std::string_view> vars, float now,
                    ge::core::Rng& rng) {
  // One match for every reply: what a template key set stays for the next one.
  ChatMatch m;
  m.text = std::string(line.substr(0, kChatSize - 1));
  ChatMatch chosen;
  ChatReply* best = nullptr;
  size_t best_line = 0;
  int32_t best_priority = -1;
  for (ChatReply& reply : book.replies) {
    if (!keys_hold(reply, bot, line, m) || !(reply.priority > static_cast<float>(best_priority)))
      continue;
    if (reply.say.lines.empty()) continue;
    const auto free = static_cast<size_t>(std::count_if(reply.say.rests_until.begin(),
                                                        reply.say.rests_until.end(),
                                                        [&](float t) { return t <= now; }));
    best_line = free == 0 ? 0 : ge::core::pick_index(rng, free);
    best = &reply;
    chosen = m;
    best_priority = static_cast<int32_t>(reply.priority);
  }
  if (best == nullptr) return false;
  add_variables(chosen, vars);
  best->say.rests_until[best_line] = now + kChatRecent;
  LineMaker maker(book, chosen, var_context, true, rng);
  bot.said = maker.make(best->say.lines[best_line], context);
  book.notes.insert(book.notes.end(), maker.notes.begin(), maker.notes.end());
  return true;
}

std::string bot_enter_chat(BotChatState& bot, int32_t to_client, int32_t say_to) {
  if (bot.said.empty()) return {};
  drop_tildes(bot.said);
  std::string command;
  if (say_to == kSayTeam)
    command = "say_team " + bot.said;
  else if (say_to == kSayTell)
    command = "tell " + std::to_string(to_client) + " " + bot.said;
  else
    command = "say " + bot.said;
  bot.said.clear();
  return command;
}

std::string bot_take_chat(BotChatState& bot) {
  drop_tildes(bot.said);
  return std::exchange(bot.said, {});
}

bool bot_find_match(const BotChatBook& book, std::string_view line, uint32_t context,
                    ChatMatch& out) {
  out.text = std::string(line.substr(0, kChatSize - 1));
  while (!out.text.empty() && out.text.back() == '\n') out.text.pop_back();
  for (const ChatTemplate& t : book.templates) {
    if ((t.context & context) == 0) continue;
    out.at.fill(-1);
    if (!fits(t.pieces, out)) continue;
    out.type = t.type;
    out.subtype = t.subtype;
    return true;
  }
  return false;
}

std::string bot_match_variable(const ChatMatch& m, int32_t n) {
  if (n < 0 || n >= kChatVariables) return {};
  const auto v = static_cast<size_t>(n);
  if (m.at[v] < 0 || static_cast<size_t>(m.at[v]) > m.text.size()) return {};
  return m.text.substr(static_cast<size_t>(m.at[v]), static_cast<size_t>(std::max(m.length[v], 0)));
}

void bot_replace_synonyms(const BotChatBook& book, std::string& text, uint32_t context) {
  stand_for(book, text, context);
}

void bot_unify_spaces(std::string& text) {
  constexpr std::string_view kWordMarks = "()?:'/,.[]-_+=";
  const auto space = [&](char c) {
    return std::isalnum(static_cast<unsigned char>(c)) == 0 &&
           kWordMarks.find(c) == std::string_view::npos;
  };
  std::string out;
  bool gap = false;
  for (const char c : text) {
    if (space(c)) {
      gap = true;
      continue;
    }
    if (gap && !out.empty()) out += ' ';
    gap = false;
    out += c;
  }
  text = std::move(out);
}

int32_t bot_text_contains(std::string_view text, std::string_view part, bool exact) {
  if (part.size() > text.size()) return -1;
  for (size_t i = 0; i + part.size() <= text.size(); ++i) {
    size_t j = 0;
    while (j < part.size() &&
           (exact ? text[i + j] == part[j] : upper(text[i + j]) == upper(part[j])))
      ++j;
    if (j == part.size()) return static_cast<int32_t>(i);
  }
  return -1;
}

void bot_queue_console(BotChatBook& book, BotChatState& bot, int32_t type, std::string_view text,
                       float now) {
  if (book.console_held >= book.most_console) {
    book.notes.push_back("every console line is held; a line for " + bot.name + " is dropped");
    return;
  }
  ++bot.last_handle;
  if (bot.last_handle <= 0 || bot.last_handle > kLastHandle) bot.last_handle = 1;
  bot.console.push_back({bot.last_handle, now, type, std::string(text.substr(0, kChatSize - 1))});
  ++book.console_held;
}

void bot_remove_console(BotChatBook& book, BotChatState& bot, int32_t handle) {
  const auto it = std::find_if(bot.console.begin(), bot.console.end(),
                               [&](const BotConsoleLine& l) { return l.handle == handle; });
  if (it == bot.console.end()) return;
  bot.console.erase(it);
  --book.console_held;
}

void bot_clear_console(BotChatBook& book, BotChatState& bot) {
  book.console_held -= static_cast<int32_t>(bot.console.size());
  bot.console.clear();
}

void bot_reset_chat(BotChatBook& book) {
  for (ChatReply& reply : book.replies)
    std::fill(reply.say.rests_until.begin(), reply.say.rests_until.end(), 0.0F);
}

}  // namespace ge::gen3
