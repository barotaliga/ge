// A setting's words (words.hpp states the grammar).
//
// ge:summary The values grammar parsed, a value matched against it, the words checked
// ge:keywords parse_values pattern_fits value_fits words_fault cvar_answer command_answer
// ge:skill console
// ge:test tests/console_words_test.cpp
#include "console/words.hpp"

#include <algorithm>
#include <cctype>
#include <limits>

namespace ge::console {

namespace {

std::string_view trim(std::string_view s) {
  while (!s.empty() && s.front() == ' ') s.remove_prefix(1);
  while (!s.empty() && s.back() == ' ') s.remove_suffix(1);
  return s;
}

std::vector<std::string_view> words_of(std::string_view s) {
  std::vector<std::string_view> out;
  size_t at = 0;
  while (at < s.size()) {
    while (at < s.size() && s[at] == ' ') at++;
    const size_t end = std::min(s.find(' ', at), s.size());
    if (end > at) out.push_back(s.substr(at, end - at));
    at = end;
  }
  return out;
}

// A range word `a..b`, either end `N` for no bound that way ("1..N": one and up); false when the
// word is no range.
bool range_of(std::string_view word, double& lo, double& hi) {
  const size_t dots = word.find("..");
  if (dots == std::string_view::npos) return false;
  const std::string_view a = word.substr(0, dots), b = word.substr(dots + 2);
  lo = -std::numeric_limits<double>::infinity();
  hi = std::numeric_limits<double>::infinity();
  return (a == "N" || parse_number(a, lo)) && (b == "N" || parse_number(b, hi)) && lo <= hi;
}

// A stand-in for any text: a word in capitals that says what the text is (TEXT, NAME, FILE). A
// value of a setting's own is never written so.
bool any_text(std::string_view pattern) {
  return pattern.size() > 1 &&
         std::all_of(pattern.begin(), pattern.end(), [](char c) { return c >= 'A' && c <= 'Z'; });
}

// One pattern word against one value word.
bool word_fits(std::string_view pattern, std::string_view value) {
  if (any_text(pattern)) return true;
  double v = 0;
  if (pattern == "N") return parse_number(value, v);
  if (double lo = 0, hi = 0; range_of(pattern, lo, hi))
    return parse_number(value, v) && v >= lo && v <= hi;
  return pattern == value;
}

}  // namespace

bool parse_values(std::string_view values, std::vector<ValueEntry>& out) {
  out.clear();
  size_t at = 0;
  while (at < values.size()) {
    size_t end = values.find("; ", at);
    if (end == std::string_view::npos) end = values.size();
    const std::string_view entry = values.substr(at, end - at);
    const size_t colon = entry.find(": ");
    if (colon == std::string_view::npos) return false;
    const std::string_view pattern = trim(entry.substr(0, colon));
    const std::string_view meaning = trim(entry.substr(colon + 2));
    if (pattern.empty() || meaning.empty()) return false;
    out.push_back({std::string(pattern), std::string(meaning)});
    at = end + 2;
  }
  return !out.empty();
}

bool pattern_fits(std::string_view pattern, std::string_view value) {
  if (pattern == "\"\"") return trim(value).empty();
  if (any_text(pattern)) return true;  // spaces and all
  if (const size_t comma = pattern.find(", "); comma != std::string_view::npos)
    return pattern_fits(trim(pattern.substr(0, comma)), value) ||
           pattern_fits(trim(pattern.substr(comma + 2)), value);
  const std::vector<std::string_view> p = words_of(pattern), v = words_of(value);
  if (p.size() != v.size()) return false;
  for (size_t i = 0; i < p.size(); i++)
    if (!word_fits(p[i], v[i])) return false;
  return true;
}

bool value_fits(const Cvar& cvar, std::string_view value) {
  if (value.empty() && cvar.fallback.empty()) return true;  // unset: the owner's own default
  if (cvar.kind != CvarKind::text) {
    double v = 0;
    if (cvar.kind == CvarKind::boolean) {
      if (value != "0" && value != "1") return false;
    } else if (!parse_number(value, v) || v < cvar.min || v > cvar.max) {
      return false;
    }
  }
  std::vector<ValueEntry> entries;
  if (!parse_values(cvar.values, entries)) return true;
  for (const ValueEntry& e : entries)
    if (pattern_fits(e.pattern, value)) return true;
  return false;
}

std::vector<std::string> closed_list(const Cvar& cvar) {
  if (cvar.kind != CvarKind::text) return {};
  std::vector<ValueEntry> entries;
  if (!parse_values(cvar.values, entries)) return {};
  std::vector<std::string> out;
  bool any_word = false;
  for (const ValueEntry& e : entries) {
    std::string_view rest = e.pattern;
    while (!rest.empty()) {  // "mono, square": each a value
      const size_t comma = std::min(rest.find(", "), rest.size());
      const std::string_view p = trim(rest.substr(0, comma));
      rest.remove_prefix(std::min(comma + 2, rest.size()));
      if (p == "\"\"" || p == "empty") {  // both say the empty value, no word of their own
        out.emplace_back();
        continue;
      }
      double number = 0;
      if (parse_number(p, number)) return {};
      bool letter = false;
      for (const char c : p) {
        const bool lower_case = c >= 'a' && c <= 'z';
        letter = letter || lower_case;
        if (!lower_case && !(c >= '0' && c <= '9') && c != '_' && c != '-') return {};
      }
      if (!letter) return {};
      any_word = true;
      out.emplace_back(p);
    }
  }
  if (!any_word) return {};
  return out;
}

bool takes_word(const Cvar& cvar, std::string_view value, std::string& out) {
  out = std::string(value);
  if (cvar.kind != CvarKind::text || value == cvar.fallback) return true;
  const std::vector<std::string> words = closed_list(cvar);
  if (words.empty()) return true;
  const std::string want = lower(trim(value));
  for (const std::string& w : words)
    if (w == want) {
      out = w;
      return true;
    }
  return false;
}

std::string unlisted_text(const Cvar& cvar) {
  const std::vector<std::string> words = closed_list(cvar);
  std::string out = cvar.name + " has no \"" + cvar.unlisted + "\". It takes ";
  for (size_t i = 0; i < words.size(); ++i)
    out.append(i == 0                  ? ""
               : i + 1 == words.size() ? " or "
                                       : ", ")
        .append(words[i].empty() ? "\"\"" : words[i]);
  return out + ".";
}

std::string value_meaning(const Cvar& cvar, std::string_view value) {
  std::vector<ValueEntry> entries;
  if (!parse_values(cvar.values, entries)) return "";
  for (const ValueEntry& e : entries)
    if (pattern_fits(e.pattern, value)) return e.meaning;
  return "";
}

int sentence_count(std::string_view help) {
  if (help.empty()) return 0;
  int n = 1;
  for (size_t i = 0; i + 2 < help.size(); i++)
    if ((help[i] == '.' || help[i] == '?' || help[i] == '!') && help[i + 1] == ' ' &&
        std::isupper(static_cast<unsigned char>(help[i + 2])))
      n++;
  return n;
}

namespace {

// "Related: a, b and c", or "" when `related` names none.
std::string related_line(std::string_view related) {
  const std::vector<std::string_view> names = words_of(related);
  if (names.empty()) return "";
  std::string out = "Related: ";
  for (size_t i = 0; i < names.size(); ++i)
    out.append(i == 0 ? "" : i + 1 == names.size() ? " and " : ", ").append(names[i]);
  return out;
}

// Whether a pattern is one value written out, not a range, a list or a stand-in.
bool literal(std::string_view pattern) {
  return pattern != "N" && !any_text(pattern) && pattern.find("..") == std::string_view::npos &&
         pattern.find(' ') == std::string_view::npos;
}

// The answer's words on the default: `default` alone when the value is it, else the default's
// value; a pack's beside the setting's own, the one that stands first.
std::string default_state(const Cvar& cvar) {
  if (cvar.shipped_by.empty()) return cvar.is_default() ? "default" : default_text(cvar);
  const std::string theirs = cvar.shipped_by + " default";
  if (cvar.is_default()) return theirs + ", default \"" + cvar.own_default() + "\"";
  if (cvar.value == cvar.own_default())
    return "default, " + theirs + " \"" + cvar.game_default() + "\"";
  return default_text(cvar);
}

// The answer's body after its first line: a blank line, the help, a blank line, the values (the
// entry `current` fits first marked, when `mark`), and the related names after a blank line.
void answer_body(std::vector<std::string>& out, std::string_view help, std::string_view values,
                 std::string_view related, std::string_view current, bool mark, int detail,
                 const Cvar* cvar = nullptr) {
  if (detail <= 0) return;
  if (!help.empty()) {
    out.emplace_back();
    out.emplace_back(help);
  }
  if (detail == 1) return;
  std::vector<ValueEntry> entries;
  if (parse_values(values, entries) && !entries.empty()) {
    out.emplace_back();
    bool marked = false;  // only the first entry that fits is the value's meaning
    for (const ValueEntry& e : entries) {
      const bool now = mark && !marked && pattern_fits(e.pattern, current);
      marked = marked || now;
      out.push_back(std::string(now ? "> " : "  ") + e.pattern + ": " + e.meaning +
                    (cvar != nullptr ? default_mark(*cvar, e) : std::string()));
    }
  }
  if (const std::string line = related_line(related); !line.empty()) {
    out.emplace_back();
    out.push_back(line);
  }
}

}  // namespace

std::string default_text(const Cvar& cvar) {
  return "default \"" + cvar.own_default() + "\"" +
         (cvar.shipped_by.empty()
              ? std::string()
              : ", " + cvar.shipped_by + " default \"" + cvar.game_default() + "\"");
}

std::string default_mark(const Cvar& cvar, const ValueEntry& entry) {
  if (cvar.shipped_by.empty() || !literal(entry.pattern)) return "";
  if (pattern_fits(entry.pattern, cvar.game_default())) return " (" + cvar.shipped_by + " default)";
  const bool said = entry.meaning.find("the default)") != std::string::npos;
  return !said && pattern_fits(entry.pattern, cvar.own_default()) ? " (default)" : "";
}

std::vector<std::string> cvar_answer(const Cvar& cvar, std::string_view shown_name, int detail) {
  const std::string name = shown_name.empty() ? cvar.name : std::string(shown_name);
  std::vector<std::string> out;
  out.push_back("\"" + name + "\" is \"" + cvar.value + "\"" + " (" + default_state(cvar) + ")" +
                (cvar.has_latched ? " (latched \"" + cvar.latched + "\")" : std::string()));
  answer_body(out, cvar.help, cvar.values, cvar.related, cvar.value, true, detail, &cvar);
  return out;
}

std::vector<std::string> command_answer(std::string_view name, std::string_view help,
                                        std::string_view values, std::string_view current,
                                        std::string_view related) {
  std::vector<std::string> out;
  std::string_view usage, text = help;
  // "bind <key> [command]: Ties a key ..." : the usage before the first ": " when it starts with
  // the command's own name (a released button's "-x" shares its "+x"'s help).
  const auto starts_with_name = [&] {
    if (help.size() < name.size() || name.empty()) return false;
    if (help.substr(1, name.size() - 1) != name.substr(1)) return false;
    if (help[0] != name[0] && !(name[0] == '-' && help[0] == '+')) return false;
    return help.size() == name.size() || help[name.size()] == ' ' || help[name.size()] == ':';
  };
  if (const size_t colon = help.find(": "); colon != std::string_view::npos && starts_with_name()) {
    usage = help.substr(0, colon);
    text = help.substr(colon + 2);
  }
  out.push_back(usage.empty() ? std::string(name) : std::string(usage));
  answer_body(out, text, values, related, current, !current.empty(), kAnswerFull);
  return out;
}

std::string related_text(std::string_view related) { return related_line(related); }

std::string command_fault(std::string_view name, std::string_view help) {
  if (help.empty()) return "no help: write \"<name> <arguments>: What it does.\"";
  std::string pressed(name);
  if (!pressed.empty() && pressed[0] == '-') pressed[0] = '+';
  const auto typed_as = [&](std::string_view n) {
    return help.size() > n.size() && help.substr(0, n.size()) == n &&
           (help[n.size()] == ' ' || help[n.size()] == ':');
  };
  if (!typed_as(name) && !typed_as(pressed))
    return "the help does not start with how to type it: write \"" + std::string(name) +
           " <arguments>: What it does.\"";
  const size_t colon = help.find(": ");
  if (colon == std::string_view::npos || colon + 2 >= help.size())
    return "no \": \" after how to type it: write \"" + std::string(name) +
           " <arguments>: What it does.\"";
  const std::string_view said = help.substr(colon + 2);
  const auto first = static_cast<unsigned char>(said.front());
  if (!std::isupper(first) && !std::isdigit(first) && first != '"')
    return "what it does starts with \"" + std::string(1, said.front()) +
           "\": start it with a capital";
  if (said.back() != '.') return "what it does has no full stop: end its last sentence";
  if (sentence_count(said) > kMostSentences)
    return "what it does has more than three sentences: say it in one, three at most";
  return "";
}

std::string words_fault(const Cvar& cvar) {
  const std::string_view h = cvar.help;
  if (h.empty()) return "no help: say what it does in one sentence";
  const auto first = static_cast<unsigned char>(h.front());
  if (!std::isupper(first) && !std::isdigit(first) && first != '"')
    return "the help starts with \"" + std::string(1, h.front()) + "\": start it with a capital";
  if (h.back() != '.') return "the help does not end with a full stop: end its last sentence";
  if (sentence_count(h) > kMostSentences)
    return "the help has more than three sentences: say it in one, three at most, and let the "
           "values say the rest";
  if (cvar.values.empty()) return "no values: say what each value does (\"0: off; 1: on\")";
  std::vector<ValueEntry> entries;
  if (!parse_values(cvar.values, entries))
    return "the values do not parse: write \"<value>: <what it does>\" entries with \"; \" "
           "between";
  for (const ValueEntry& e : entries) {
    for (const std::string_view w : words_of(e.pattern)) {
      double lo = 0, hi = 0;
      if (w.find("..") != std::string_view::npos && !range_of(w, lo, hi))
        return "the pattern \"" + std::string(w) +
               "\" is no range: write \"<low>..<high>\", N for no bound";
    }
  }
  if (!cvar.fallback.empty() && !value_fits(cvar, cvar.fallback))
    return "the default \"" + cvar.fallback + "\" is not one of its values";
  return "";
}

std::string stated_default(std::string_view values) {
  std::vector<ValueEntry> entries;
  if (!parse_values(values, entries)) return "";
  constexpr std::string_view kMark = "the default)";
  for (const ValueEntry& e : entries) {
    const size_t at = e.meaning.find(kMark);
    if (at == std::string::npos) continue;
    const size_t open = e.meaning.rfind('(', at);
    if (open == std::string::npos) continue;
    std::string inside = e.meaning.substr(open + 1, at - open - 1);
    while (!inside.empty() && inside.back() == ' ') inside.pop_back();
    if (!inside.empty()) return inside;  // "(10 the default)"
    if (!literal(e.pattern)) return "";
    return e.pattern == "\"\"" ? "" : e.pattern;  // "1: normal (the default)"
  }
  return "";
}

std::string values_for_default(std::string_view values, std::string_view fallback) {
  std::string out(values);
  if (stated_default(values) == fallback) return out;
  // A mark stays when its entry, up to it, names `fallback` as a word ("1 solid (the default)",
  // "(base, the default)", "(8.3 the default, ...)"); one that names another value goes.
  const auto names_fallback = [&](size_t from, size_t to) {
    size_t i = from;
    while (i < to) {
      while (i < to && std::string_view(" ,:;()\"").find(out[i]) != std::string_view::npos) ++i;
      size_t end = i;
      while (end < to && std::string_view(" ,:;()\"").find(out[end]) == std::string_view::npos)
        ++end;
      if (end > i && std::string_view(out).substr(i, end - i) == fallback) return true;
      i = end;
    }
    return false;
  };
  size_t at = out.find("the default");
  while (at != std::string::npos) {
    const size_t open = out.rfind('(', at), close = out.find(')', at);
    if (open == std::string::npos || close == std::string::npos) break;
    const size_t entry = out.rfind(';', at);
    if (!fallback.empty() && names_fallback(entry == std::string::npos ? 0 : entry + 1, at)) {
      at = out.find("the default", close);
      continue;
    }
    const size_t from = open > 0 && out[open - 1] == ' ' ? open - 1 : open;
    out.erase(from, close + 1 - from);
    at = out.find("the default", from);
  }
  return out;
}

std::vector<std::string> value_choices(const Cvar& c, size_t most) {
  std::vector<std::string> out;
  const bool whole = c.kind == CvarKind::integer || c.kind == CvarKind::boolean;
  const auto spell = [&](double lo, double hi) {
    constexpr double kInf = std::numeric_limits<double>::infinity();
    if (!whole || lo == -kInf || hi == kInf || hi - lo + 1 > static_cast<double>(most))
      return false;
    auto v = static_cast<long long>(lo);
    if (static_cast<double>(v) < lo) ++v;  // up to the first whole number in the range
    for (; static_cast<double>(v) <= hi; ++v) out.push_back(std::to_string(v));
    return true;
  };
  if (!c.values.empty()) {
    std::vector<ValueEntry> entries;
    if (!parse_values(c.values, entries)) return {};
    for (const ValueEntry& e : entries) {
      const std::string& p = e.pattern;
      if (any_text(p) || p == "N" || p.find(' ') != std::string::npos) return {};
      if (double lo = 0, hi = 0; range_of(p, lo, hi)) {
        if (!spell(lo, hi)) return {};
        continue;
      }
      out.push_back(p);
    }
  } else if (c.kind == CvarKind::boolean) {
    out = {"0", "1"};
  } else if (c.kind != CvarKind::integer || !(c.max > c.min) || !spell(c.min, c.max)) {
    return {};
  }
  std::vector<std::string> kept;
  for (std::string& v : out)
    if (std::find(kept.begin(), kept.end(), v) == kept.end()) kept.push_back(std::move(v));
  if (kept.size() < 2 || kept.size() > most) return {};
  return kept;
}

}  // namespace ge::console
