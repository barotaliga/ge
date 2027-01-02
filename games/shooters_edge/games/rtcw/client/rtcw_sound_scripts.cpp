// Return to Castle Wolfenstein's named sounds (rtcw_sound_scripts.hpp).
//
// ge:summary Reads Return to Castle Wolfenstein's .sounds files and picks a recording
// ge:keywords rtcw rtcw_sound_scripts sound-script sounds-file named-sound filelist
// ge:skill audio classic shooter
// ge:test tests/rtcw_sound_scripts_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_sound_scripts.hpp"

#include <algorithm>

#include "audio/sound_file.hpp"
#include "gen3/text.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_anim_words.hpp"

namespace shooters_edge::client {

namespace gen3 = ge::gen3;
using ge::classic::rtcw_anim::Words;

namespace {

constexpr std::string_view kFolder = "sound/scripts/";

std::string lower(std::string_view s) {
  std::string out(s);
  for (char& c : out) c = char(gen3::lower_letter(static_cast<unsigned char>(c)));
  return out;
}

struct ChannelWord {
  std::string_view word;
  RtcwChannel channel;
};
constexpr ChannelWord kChannels[] = {
    {"auto", RtcwChannel::kAuto},           {"local", RtcwChannel::kLocal},
    {"weapon", RtcwChannel::kWeapon},       {"voice", RtcwChannel::kVoice},
    {"item", RtcwChannel::kItem},           {"body", RtcwChannel::kBody},
    {"announcer", RtcwChannel::kAnnouncer},
};

struct Toggle {
  std::string_view word;
  bool RtcwSoundScript::*on;
};
constexpr Toggle kToggles[] = {
    {"global", &RtcwSoundScript::everywhere},
    {"streaming", &RtcwSoundScript::streamed},
    {"looping", &RtcwSoundScript::looped},
};

void read_shake(Words& words, RtcwSoundScript* s) {
  s->shake = gen3::read_float(words.word(true));
  s->shake_radius = gen3::read_float(words.word(true));
  const std::string_view time = words.word(true);
  // With no time given, a harder shake is a longer one.
  s->shake_ms =
      time.empty() ? int32_t(350.0f + 900.0f * s->shake * s->shake) : gen3::read_int(time);
}

// One word of a script's body. A word that means nothing here (`channel` itself is one) is passed.
void read_line(std::string_view word, Words& words, RtcwSoundScript* s) {
  for (const ChannelWord& c : kChannels)
    if (gen3::same_text(word, c.word)) s->channel = c.channel;
  for (const Toggle& t : kToggles)
    if (gen3::same_text(word, t.word)) s->*t.on = true;
  if (gen3::same_text(word, "shake")) read_shake(words, s);
  if (gen3::same_text(word, "sound")) s->recordings.push_back({std::string(words.word())});
}

bool wrong(std::string* why, std::string_view file, std::string_view name, std::string_view what) {
  why->assign(file);
  why->append(": sound script '").append(name).append("' ").append(what);
  return false;
}

}  // namespace

RtcwSoundScript* RtcwSoundBook::find(std::string_view name) {
  const auto place = places_.find(lower(name));
  return place == places_.end() ? nullptr : &scripts_[place->second];
}

void RtcwSoundBook::restart() {
  for (RtcwSoundScript& s : scripts_)
    for (RtcwRecording& r : s.recordings) r.played_ms = 0;
}

bool RtcwSoundBook::read(std::string_view file, std::string_view text, std::string* why) {
  Words words(text);
  for (std::string_view name = words.word(); !name.empty(); name = words.word()) {
    RtcwSoundScript script;
    script.name = std::string(name);
    if (name == "{" || name == "}") return wrong(why, file, name, "is no name: give one first");
    if (words.word() != "{") return wrong(why, file, script.name, "has no '{' after its name");
    std::string_view word = words.word();
    for (; word != "}"; word = words.word()) {
      if (word.empty() || word == "{") return wrong(why, file, script.name, "has no closing '}'");
      read_line(word, words, &script);
    }
    const auto [place, fresh] = places_.try_emplace(lower(script.name), scripts_.size());
    if (fresh)
      scripts_.push_back(std::move(script));
    else
      scripts_[place->second] = std::move(script);
  }
  return true;
}

bool read_rtcw_sound_book(const RtcwTextOpen& open, RtcwSoundBook* book, std::string* why) {
  const std::string list_path = std::string(kFolder) + "filelist.txt";
  std::string list;
  if (!open(list_path, list)) {
    *why = list_path + " is not in the packs: no named sound will be heard";
    return false;
  }
  bool good = true;
  Words names(list);
  for (std::string_view name = names.word(); !name.empty(); name = names.word()) {
    std::string path(kFolder);
    path.append(name);
    std::string text, fault;
    if (!open(path, text))
      fault = path + " is listed but not in the packs";
    else if (book->read(path, text, &fault))
      continue;
    if (good) *why = fault;
    good = false;
  }
  return good;
}

std::string_view rtcw_sound_pick(RtcwSoundScript& script, int32_t now_ms) {
  RtcwRecording* next = nullptr;
  for (RtcwRecording& r : script.recordings)
    if (next == nullptr || r.played_ms <= next->played_ms) next = &r;
  if (next == nullptr) return {};
  next->played_ms = now_ms;
  return next->file;
}

bool rtcw_sound_is_file(std::string_view name) {
  return name.find(".wav") != std::string_view::npos || ge::audio::is_sound_name(name);
}

}  // namespace shooters_edge::client
