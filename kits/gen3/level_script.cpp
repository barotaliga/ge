// A level's event scripts (level_script.hpp): the words, the block read, an event matched.
//
// ge:summary A level's event scripts: the words with their lines, the block read, the matching
// ge:keywords gen3 level-script script-block words line-faults pain-range
// ge:skill gen3
// ge:test tests/gen3_level_script_test.cpp
#include "gen3/level_script.hpp"

#include "gen3/text.hpp"

namespace ge::gen3 {

namespace {

// The words of a script with the line each is on.
struct Words {
  std::string_view text;
  size_t at = 0;
  int32_t line = 1;

  int peek(size_t k = 0) const {
    return at + k < text.size() ? static_cast<unsigned char>(text[at + k]) : 0;
  }
  // Skips white space and comments; with `same_line`, stops at a line's end (true there).
  bool skip(bool same_line) {
    for (;;) {
      const int c = peek();
      if (c == 0) return false;
      if (c == '\n') {
        if (same_line) return true;
        ++line;
        ++at;
      } else if (c <= ' ') {
        ++at;
      } else if (c == '/' && peek(1) == '/') {
        while (peek() && peek() != '\n') ++at;
      } else if (c == '/' && peek(1) == '*') {
        at += 2;
        while (peek() && !(peek() == '*' && peek(1) == '/')) {
          if (peek() == '\n') ++line;
          ++at;
        }
        if (peek()) at += 2;
      } else {
        return false;
      }
    }
  }
  // The next word on any line (`same_line`: on this one only): false at the end (or the line's).
  // `quoted` says it held quotes.
  bool next(std::string& w, bool same_line, bool* quoted = nullptr) {
    w.clear();
    if (quoted) *quoted = false;
    if (skip(same_line) || peek() == 0) return false;
    if (peek() == '"') {
      if (quoted) *quoted = true;
      ++at;
      while (peek() && peek() != '"') {
        if (peek() == '\n') ++line;
        w += static_cast<char>(peek());
        ++at;
      }
      if (peek()) ++at;
      return true;
    }
    while (peek() > ' ') {
      w += static_cast<char>(peek());
      ++at;
    }
    return true;
  }
};

std::string at_line(const std::string& what, int32_t line) {
  return what + " (line " + std::to_string(line) + ")";
}

// The rest of the line as an action's argument: words joined by single spaces, a word that held
// spaces quoted again.
std::string rest_of_line(Words& w) {
  std::string out, word;
  bool quoted = false;
  while (w.next(word, true, &quoted)) {
    if (!out.empty()) out += ' ';
    if (quoted && word.find(' ') != std::string::npos)
      out += '"' + word + '"';
    else
      out += word;
  }
  return out;
}

int32_t action_index(const ScriptWords& words, std::string_view name) {
  for (size_t i = 0; i < words.actions.size(); ++i)
    if (same_text(words.actions[i], name)) return static_cast<int32_t>(i);
  return -1;
}

void cut(std::string& s, size_t cap) {
  if (cap > 0 && s.size() > cap) s.resize(cap);
}

}  // namespace

int32_t script_event_index(const ScriptWords& words, std::string_view name) {
  for (size_t i = 0; i < words.events.size(); ++i)
    if (same_text(words.events[i].name, name)) return static_cast<int32_t>(i);
  return -1;
}

bool read_script_block(std::string_view text, std::string_view owner, const ScriptWords& words,
                       ScriptBlock& block, std::string& fault) {
  block.events.clear();
  Words w{text};
  std::string word;
  const auto fail = [&](const std::string& what) {
    fault = at_line(what, w.line);
    block.events.clear();
    return false;
  };
  while (w.next(word, false)) {
    if (word[0] == '{') return fail("'{' found, NAME expected");
    if (word[0] == '}') return fail("'}' found, but not expected");
    const bool ours = same_text(word, owner);
    if (!w.next(word, false)) return fail("'}' expected, end of script found");
    if (word[0] != '{') return fail("'{' expected, found " + word);
    for (;;) {  // the events
      if (!w.next(word, false)) return fail("'}' expected, end of script found");
      if (word[0] == '}') break;
      if (word[0] == '{') return fail("'{' found, NAME expected");
      ScriptEvent e;
      e.event = script_event_index(words, word);
      if (e.event < 0) return fail("unknown event: " + word);
      for (;;) {  // the argument, up to its brace
        if (!w.next(word, false)) return fail("'}' expected, end of script found");
        if (word[0] == '{') break;
        if (!e.argument.empty()) e.argument += ' ';
        e.argument += word;
      }
      cut(e.argument, words.max_argument);
      for (;;) {  // the actions
        if (!w.next(word, false)) return fail("'}' expected, end of script found");
        if (word[0] == '}') break;
        if (word[0] == '{') return fail("'{' found, NAME expected");
        ScriptAction a;
        a.line = w.line;
        a.action = action_index(words, word);
        if (a.action < 0) return fail("unknown action: " + word);
        a.argument = rest_of_line(w);
        cut(a.argument, words.max_argument);
        if (e.actions.size() == words.max_actions)
          return fail("too many actions in one event, more than " +
                      std::to_string(words.max_actions));
        e.actions.push_back(std::move(a));
      }
      if (!ours) continue;
      if (block.events.size() == words.max_events)
        return fail("too many events in one block, more than " + std::to_string(words.max_events));
      block.events.push_back(std::move(e));
    }
    if (ours) return true;  // the first block of this name only
  }
  return true;
}

int32_t script_find_event(const ScriptBlock& block, const ScriptWords& words, int32_t event,
                          std::string_view argument) {
  if (event < 0 || event >= static_cast<int32_t>(words.events.size())) return -1;
  const ScriptMatch rule = words.events[static_cast<size_t>(event)].match;
  for (size_t i = 0; i < block.events.size(); ++i) {
    const ScriptEvent& e = block.events[i];
    if (e.event != event) continue;
    bool fits = e.argument.empty() || rule == ScriptMatch::any;
    if (!fits && rule == ScriptMatch::text) fits = same_text(e.argument, argument);
    if (!fits && rule == ScriptMatch::range) {
      size_t pos = 0;
      const int32_t after = static_cast<int32_t>(scan_float(argument, pos));
      const int32_t before = static_cast<int32_t>(scan_float(argument, pos));
      const int32_t n = read_int(e.argument);
      fits = after < n && n <= before;
    }
    if (fits) return static_cast<int32_t>(i);
  }
  return -1;
}

std::string script_step_text(const ScriptWords& words, const ScriptStep& step) {
  std::string out;
  const auto word = [&](std::string_view w) {
    if (w.empty()) return;
    if (!out.empty() && out.back() != ' ') out += ' ';
    out += w;
  };
  if (!step.owner.empty()) out.append(step.owner).append(": ");
  word(words.events[static_cast<size_t>(step.event.event)].name);
  word(step.event.argument);
  out += ": ";
  word(words.actions[static_cast<size_t>(step.action.action)]);
  word(step.action.argument);
  return out + " (line " + std::to_string(step.action.line) + ")";
}

}  // namespace ge::gen3
