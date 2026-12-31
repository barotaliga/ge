// The language spoken, its tables and pages read (rtcw_language.hpp).
//
// ge:summary Return to Castle Wolfenstein's translation tables and pages read, and texts said
// ge:keywords rtcw language read_rtcw_translations read_rtcw_speech rtcw_page_path page-pairs
// ge:keywords rtcw_say_told blanks format-letters
// ge:skill ui classic
// ge:test tests/rtcw_language_test.cpp
#include "shooters_edge/games/rtcw/hud/rtcw_language.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <memory>
#include <mutex>
#include <utility>

#include "gen3/menu_file.hpp"
#include "gen3/text.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_anim_words.hpp"

namespace shooters_edge::hud {

namespace {

namespace gn = ge::gen3;

constexpr std::array<std::string_view, kRtcwLanguages> kNames = {"english", "french", "german",
                                                                 "italian", "spanish"};
constexpr std::array kTables = {"scripts/translation.cfg", "translations/translation-1_4.cfg"};
constexpr std::array kPageLists = {"ui_mp/menus.txt", "ui_mp/ingame.txt"};

// The letters of a text's blanks in order: "si" of "%s has %i".
std::string blanks_of(std::string_view text) {
  std::string out;
  while (true) {
    text.remove_prefix(std::min(text.find('%'), text.size()));
    if (text.size() < 2) return out;
    out += text[1];
    text.remove_prefix(2);
  }
}

int32_t language_named(std::string_view name) {
  for (size_t n = 0; n < kNames.size(); ++n)
    if (gn::same_text(kNames[n], name)) return int32_t(n);
  return -1;
}

// A label without what only sets it off from its value.
std::string_view bare(std::string_view label) {
  constexpr std::string_view kEnds = ": ";
  const size_t last = label.find_last_not_of(kEnds), first = label.find_first_not_of(' ');
  return last == label.npos ? std::string_view() : label.substr(first, last - first + 1);
}

void keep_pair(RtcwSpeech& s, std::string_view english, std::string_view said) {
  if (english.empty() || said.empty() || blanks_of(english) != blanks_of(said)) return;
  s.said.emplace(rtcw_text_key(english), said);  // the tables' word stands
}

// Whether two pages are one page in two languages.
bool same_items(const gn::Menu& a, const gn::Menu& b) {
  return std::ranges::equal(a.items, b.items, [](const gn::MenuItem& x, const gn::MenuItem& y) {
    return x.type == y.type && x.owner == y.owner && x.has_text == y.has_text &&
           gn::same_text(x.name, y.name) && gn::same_text(x.setting, y.setting) &&
           x.choices.size() == y.choices.size();
  });
}

void read_page_pairs(const gn::ScriptOpen& open, RtcwSpeech& into) {
  const gn::MenuWords words = gn::later_menu_words(open);
  std::vector<std::string> pages;
  for (const char* list : kPageLists) gn::menu_list(list, open, pages);
  std::ranges::sort(pages);
  const auto repeated = std::ranges::unique(pages);
  pages.erase(repeated.begin(), repeated.end());
  for (const std::string& page : pages) {
    gn::MenuSet english, theirs;
    if (!gn::read_menu(rtcw_page_path(page, into.language), open, words, theirs)) continue;
    if (!gn::read_menu(page, open, words, english)) continue;
    const size_t menus = std::min(english.menus.size(), theirs.menus.size());
    for (size_t m = 0; m < menus; ++m) {
      if (!same_items(english.menus[m], theirs.menus[m])) continue;
      for (size_t i = 0; i < english.menus[m].items.size(); ++i) {
        const gn::MenuItem &ours = english.menus[m].items[i], &said = theirs.menus[m].items[i];
        keep_pair(into, bare(ours.text), bare(said.text));
        for (size_t c = 0; c < ours.choices.size(); ++c)
          keep_pair(into, ours.choices[c].shown, said.choices[c].shown);
      }
    }
  }
}

// What is spoken now, for whoever says something: two recordings may be read at once.
struct Tongue {
  std::atomic<int32_t> wanted{kRtcwEnglish};
  std::mutex lock;
  std::function<gn::ScriptOpen()> mount;     // under the lock, as is what follows
  std::shared_ptr<const RtcwSpeech> spoken;  // null: the files are not read yet
};
Tongue& tongue() {
  static Tongue one;
  return one;
}

// The language's texts; null while it is English.
std::shared_ptr<const RtcwSpeech> spoken() {
  Tongue& t = tongue();
  const int32_t wanted = t.wanted;
  if (wanted == kRtcwEnglish) return nullptr;
  const std::lock_guard<std::mutex> hold(t.lock);
  if ((!t.spoken || t.spoken->language != wanted) && t.mount)
    t.spoken = std::make_shared<const RtcwSpeech>(read_rtcw_speech(t.mount(), wanted));
  return t.spoken && t.spoken->language == wanted ? t.spoken : nullptr;
}

}  // namespace

std::string rtcw_text_key(std::string_view english) {
  constexpr std::string_view kTheirs = "sucessfully", kOurs = "successfully";
  std::string key;
  for (const char c : english)
    if (c != '\n' && (c != ' ' || !key.empty())) key += char(gn::lower_letter(c));
  if (const size_t at = key.find(kTheirs); at != key.npos) key.replace(at, kTheirs.size(), kOurs);
  return key;
}

std::string RtcwSpeech::of(std::string_view english) const {
  const auto at = said.find(rtcw_text_key(english));
  if (at == said.end()) return std::string(english);
  return english.ends_with('\n') ? at->second + '\n' : at->second;
}

bool read_rtcw_translations(std::string_view path, std::string_view file, RtcwSpeech& into) {
  ge::classic::rtcw_anim::Words words(file);
  const auto fault = [&](std::string_view what, std::string_view about) {
    std::string line(path);
    line.append(":").append(std::to_string(words.line())).append(": ").append(what);
    into.faults.push_back(line.append(" '").append(about).append("'"));
    return false;
  };
  for (std::string_view word = words.word(); !word.empty(); word = words.word()) {
    if (word == "#version") {
      words.word();
      continue;
    }
    if (word != "{") return fault("a '{' was due, not", word);
    std::array<std::string_view, kRtcwLanguages> texts;
    for (word = words.word(); word != "}"; word = words.word()) {
      if (word.empty() && !words.quoted()) return fault("no '}' ends the entry of", texts[0]);
      if (word == "offset") {  // where the text may be moved to: read by nothing
        words.word();
        words.word();
        continue;
      }
      const int32_t language = language_named(word);
      if (language < 0) return fault("not a language:", word);
      texts[size_t(language)] = words.word();
    }
    const std::string_view said = texts[size_t(into.language)];
    if (texts[0].empty() || said.empty()) continue;
    if (blanks_of(said) != blanks_of(texts[0])) return fault("other blanks than", texts[0]);
    into.said.insert_or_assign(rtcw_text_key(texts[0]), said);
  }
  return true;
}

RtcwSpeech read_rtcw_speech(const gn::ScriptOpen& open, int32_t language) {
  RtcwSpeech speech;
  speech.language = std::clamp<int32_t>(language, kRtcwEnglish, kRtcwLanguages - 1);
  if (speech.language == kRtcwEnglish || !open) return speech;
  for (const char* table : kTables)
    if (std::string file; open(table, file)) read_rtcw_translations(table, file, speech);
  read_page_pairs(open, speech);
  return speech;
}

std::string rtcw_page_path(std::string_view path, int32_t language) {
  std::string out(path);
  const size_t file = path.rfind('/');
  if (language <= kRtcwEnglish || language >= kRtcwLanguages || file == path.npos) return out;
  return out.insert(file + 1, std::string(kNames[size_t(language)]).append("/"));
}

void rtcw_language_files(std::function<ge::gen3::ScriptOpen()> mount) {
  Tongue& t = tongue();
  const std::lock_guard<std::mutex> hold(t.lock);
  t.spoken = nullptr;
  t.mount = std::move(mount);
}

void rtcw_language_is(int32_t language) {
  tongue().wanted = std::clamp<int32_t>(language, kRtcwEnglish, kRtcwLanguages - 1);
}

ge::gen3::ScriptOpen rtcw_page_open(ge::gen3::ScriptOpen open) {
  const int32_t language = tongue().wanted;
  if (language == kRtcwEnglish) return open;
  return [open = std::move(open), language](const std::string& path, std::string& text) {
    return (path.ends_with(".menu") && open(rtcw_page_path(path, language), text)) ||
           open(path, text);
  };
}

int32_t rtcw_language() { return tongue().wanted; }

std::string rtcw_say(std::string_view english) {
  const std::shared_ptr<const RtcwSpeech> speech = spoken();
  return speech ? speech->of(english) : std::string(english);
}

std::string rtcw_say(std::string_view english, std::initializer_list<std::string_view> blanks) {
  std::string line = rtcw_say(english);
  size_t from = 0;
  for (const std::string_view blank : blanks) {
    const size_t at = line.find('%', from);
    if (at == std::string::npos) break;
    line.replace(at, 2, blank);
    from = at + blank.size();
  }
  return line;
}

std::string rtcw_say_told(std::string_view line) {
  constexpr std::string_view kOn = "[lon]", kOff = "[lof]";
  std::string out;
  bool ours = true;
  while (!line.empty()) {
    const size_t mark = std::min(line.find(kOn), line.find(kOff));
    const std::string_view part = line.substr(0, mark);
    out += ours ? rtcw_say(part) : std::string(part);
    if (mark == line.npos) break;
    ours = line.substr(mark).starts_with(kOn);
    line.remove_prefix(mark + kOn.size());
  }
  return out;
}

}  // namespace shooters_edge::hud
