// A demo heard and read in the window (demo_heard.hpp).
//
// ge:summary DemoHearing's run: the sounds made per folder, the frame's sounds, voices and lines
// ge:keywords demo-heard print_lines playdemo sound voice print
// ge:skill shooter audio
// ge:test tests/shooters_edge_demo_test.cpp
#include "shooters_edge/client/demos/demo_heard.hpp"

#include <algorithm>
#include <cctype>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/client/module/client_module.hpp"

namespace shooters_edge::client {

namespace {

// The entity the listener's own sounds come from: the view entity, or the player the view rides.
int listener_of(const DemoState& s) {
  return s.format == DemoFormat::single ? s.view_entity : s.player + 1;
}

}  // namespace

namespace {

bool blank(const std::string& line) { return line.find_first_not_of(' ') == std::string::npos; }

// A byte of a print as the letter a console shows for it (the high, coloured half folded down;
// the font's brackets and its second set of digits as plain ones), or 0 for one that shows none.
char shown_letter(char raw) {
  const int code = static_cast<unsigned char>(raw) & 0x7f;
  constexpr int kOpen = 16, kClose = 17, kDigits = 18;
  if (code == kOpen) return '[';
  if (code == kClose) return ']';
  if (code >= kDigits && code < kDigits + 10) return static_cast<char>('0' + code - kDigits);
  return code >= ' ' && code < 127 ? static_cast<char>(code) : '\0';
}

// The length of the colour mark at `at` of `line`, 0 when there is none there: `&c` and three
// hex digits (a colour), `&r` (back to plain), or one brace (a word in the second colour).
size_t colour_mark(const std::string& line, size_t at) {
  const std::string_view rest = std::string_view(line).substr(at);
  if (rest[0] == '{' || rest[0] == '}') return 1;
  if (rest.starts_with("&r")) return 2;
  const bool colour = rest.size() > 4 && rest.starts_with("&c") &&
                      std::all_of(rest.begin() + 2, rest.begin() + 5,
                                  [](unsigned char c) { return std::isxdigit(c) != 0; });
  return colour ? 5 : 0;
}

// The marks players' own clients write into chat taken out: the plain words.
std::string without_marks(const std::string& line) {
  std::string plain;
  for (size_t at = 0; at < line.size();) {
    const size_t mark = colour_mark(line, at);
    if (mark == 0) plain += line[at];
    at += mark == 0 ? 1 : mark;
  }
  return plain;
}

}  // namespace

std::vector<std::string> print_lines(const std::string& text) {
  std::vector<std::string> lines(1);
  for (const char raw : text) {
    std::string& line = lines.back();
    const int code = static_cast<unsigned char>(raw) & 0x7f;
    if (code == '\n') {
      lines.emplace_back();
    } else if (code == '\r') {
      // A team message's own short name, drawn over the `(name): ` before it.
      if (!line.empty() && line[0] == '(') line.clear();
    } else if (const char letter = shown_letter(raw); letter != '\0') {
      line += letter;
    }
  }
  std::erase_if(lines, blank);
  for (std::string& line : lines) line = without_marks(line);
  std::erase_if(lines, blank);
  return lines;
}

DemoHearing::DemoHearing(ge::audio::Synth& synth, const bool* enhanced,
                         const ge::classic::Q2FxSwitches* q2)
    : synth_(synth), enhanced_(enhanced), q2_(q2) {}

void DemoHearing::level(const DemoState& s, const SearchPath& files, const ge::bsp::Map* map,
                        std::string_view heard, size_t theirs, size_t things) {
  // The recording's own game opens its sounds (a step by its figure's kind, a voice's stand-in).
  const GameAdapter& game =
      s.module != nullptr && s.module->adapter != nullptr ? s.module->adapter() : home_adapter();
  if (!sounds_ || files_ != &files || game_ != &game) {
    retired_.retire(std::move(sounds_));  // kept until its voices have faded
    sounds_ = std::make_unique<DemoSounds>(synth_, files, kDemoVolume, 0, game);
    game_ = &game;
    sounds_->enhance_from(enhanced_);
    sounds_->switches_from(q2_);
    sounds_->own_from(own_things_);
    sounds_->doppler_from(game.doppler, game.sound_speed);
    sounds_->drawn_from(game.drawn);
    files_ = &files;
  }
  if (!voices_) {
    voices_ = std::make_unique<DemoVoices>(synth_);
    voices_->hear_at(voice_volume_, voice_most_s_);
  }
  heard_ = heard;
  sounds_->hear_as(heard, theirs, things);
  sounds_->level(s, map);
}

bool DemoHearing::frame(const DemoState& s, DemoHeard& h, float dt, std::vector<std::string>& lines,
                        std::string& centre, std::vector<HeardLine>* kinds) {
  retired_.prune();
  if (sounds_) sounds_->frame(s, h.started, h.stopped, listener_of(s), dt);
  if (voices_)
    for (const DemoVoice& v : h.voice) voices_->play(v);
  // A line may come in several prints (a mod's death: the victim, the words, the killer, the
  // newline), so the text after the last newline waits for the rest of its line; a line is chat
  // when the print it began in was, and for the console alone the same way.
  for (const DemoPrint& p : h.prints) {
    const HeardLine kind = p.quiet        ? HeardLine::quiet
                           : p.level == 3 ? HeardLine::chat
                                          : HeardLine::news;
    if (partial_.empty()) partial_kind_ = kind;
    partial_ += p.text;
    const size_t end = partial_.rfind('\n');
    if (end == std::string::npos) continue;
    for (std::string& line : print_lines(partial_.substr(0, end + 1))) {
      lines.push_back(std::move(line));
      if (kinds != nullptr) kinds->push_back(kind == HeardLine::news ? partial_kind_ : kind);
    }
    partial_.erase(0, end + 1);
    if (!partial_.empty()) partial_kind_ = kind;
  }
  const bool centred = !h.centre.empty();
  if (centred) {  // the centre is one line: a message's lines side by side
    centre.clear();
    for (const std::string& line : print_lines(h.centre))
      centre += (centre.empty() ? "" : "  ") + line;
  }
  h.clear();
  return centred;
}

void DemoHearing::stop() {
  retired_.retire(std::move(sounds_));  // silenced, freed once its voices have faded
  voices_.reset();
  files_ = nullptr;
  partial_.clear();
}

}  // namespace shooters_edge::client
