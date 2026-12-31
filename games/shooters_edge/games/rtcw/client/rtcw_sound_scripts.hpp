// RETURN TO CASTLE WOLFENSTEIN'S NAMED SOUNDS: the packs' `sound/scripts/*.sounds`, where one name
// stands for a few recordings and the way they are played. The server, the maps' scripts and the
// characters' animations ask for a sound by such a name; a name that ends in `.wav` is a file.
//
//   RtcwSoundBook book;
//   std::string why;
//   read_rtcw_sound_book(open, &book, &why);           // the files `filelist.txt` lists
//   if (RtcwSoundScript* s = book.find("teslaZap"))
//     play(rtcw_sound_pick(*s, now_ms), s->channel, ...);
//
// A name's recordings take turns: the one that has been silent longest is next, and of those never
// heard the one listed LAST. A name defined twice is what the later file says.
//
// ge:summary Return to Castle Wolfenstein's named sounds read from the packs' .sounds files
// ge:keywords rtcw rtcw_sound_scripts sound-script sounds-file named-sound channel streaming
// ge:keywords looping-sound global-sound camera-shake read_rtcw_sound_book
// ge:skill audio classic shooter
// ge:test tests/rtcw_sound_scripts_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/defs/rtcw_built.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace shooters_edge::client {

// What a sound takes on whoever makes it: a new one ends the one before it, except on `kAuto`.
enum class RtcwChannel : uint8_t {
  kAuto,
  kLocal,
  kWeapon,
  kVoice,
  kItem,
  kBody,
  kMessage,  // a line of chat, a warning
  kAnnouncer,
};

struct RtcwRecording {
  std::string file;
  int32_t played_ms = 0;  // when last; 0: not yet
};

struct RtcwSoundScript {
  std::string name;
  std::vector<RtcwRecording> recordings;  // as listed
  RtcwChannel channel = RtcwChannel::kAuto;
  bool everywhere = false;  // as loud wherever the listener stands
  bool streamed = false;    // a long one, read as it plays
  bool looped = false;      // a streamed one, over again
  float shake = 0;          // of the view, for `shake_ms` within `shake_radius`; 0: none
  float shake_radius = 0;
  int32_t shake_ms = 0;
};

class RtcwSoundBook {
 public:
  // The script of `name`, any case; null: there is none.
  RtcwSoundScript* find(std::string_view name);
  // Reads one file's text: false, saying in `why` what is wrong with it, with the scripts before
  // the fault kept.
  bool read(std::string_view file, std::string_view text, std::string* why);
  const std::vector<RtcwSoundScript>& scripts() const { return scripts_; }
  // A level begins: nothing has been played.
  void restart();

 private:
  std::vector<RtcwSoundScript> scripts_;
  std::unordered_map<std::string, size_t> places_;  // by the name in lower case
};

// Opens a pack's file: true with its text.
using RtcwTextOpen = std::function<bool(const std::string& path, std::string& text)>;

// Every file the packs list. False when one is missing or wrong (the first fault is told); what
// could be read is kept.
bool read_rtcw_sound_book(const RtcwTextOpen& open, RtcwSoundBook* book, std::string* why);

// The recording to play now, marked as played; empty for a script with none.
std::string_view rtcw_sound_pick(RtcwSoundScript& script, int32_t now_ms);

// Whether `name` is a file, not a script.
bool rtcw_sound_is_file(std::string_view name);

}  // namespace shooters_edge::client
