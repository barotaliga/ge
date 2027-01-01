// A DEMO HEARD AND READ IN THE WINDOW (`playdemo`): what the demo frames read since the last draw
// carried (timedemo.hpp's `DemoHeard`) played and shown. Its sounds and the players' voices play
// on the window's synth through demo_sound.hpp and demo_voice.hpp, the same players `-demovideo`
// renders offline; its printed lines (the deaths, the players' chat and team chat, the pickups)
// become console and feed lines, and its centre message the HUD's centre.
//
// What the drawn effects sound themselves is heard too (drawn_sounds.hpp).
//
// THE FILES: the sounds are read through the search path the demo's level loaded from (the mod's
// own folder when the demo names one: timedemo.hpp's `demo_folder`), so a new folder makes the
// sounds again.
//
// A PRINTED LINE as the protocol sends it may hold several lines, a chat line's leading marker and
// the charset's coloured letters (the high bit set: a name or a word in the second colour).
// `print_lines` splits it into lines a font without those letters can show: the high bit dropped,
// the charset's bracket and digit glyphs (16..27) as their plain letters, other control codes and
// empty lines left out, and the colour marks players' clients write into chat (`&c` and three hex
// digits, `&r`, braces round a word) taken out, leaving the words. A team message's 0x0D starts
// its line again, so a canned message's short name stands where the `(name): ` was.
//
// ge:summary The window hears and reads a played demo: its sounds, voices, prints, centre message
// ge:keywords demo-heard demo playdemo sound voice print chat team-chat obituary death centerprint
// ge:keywords print_lines feed console demo-hearing
// ge:skill shooter audio
// ge:test tests/shooters_edge_demo_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "audio/synth.hpp"
#include "bsp/map.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/demo_sound.hpp"
#include "shooters_edge/client/demos/demo_voice.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"

namespace shooters_edge::client {

// What a line is to the window that shows it.
enum class HeardLine : uint8_t {
  news,   // told on the notify lines or the feed
  chat,   // a chat print's (print level 3)
  quiet,  // for the console alone (DemoPrint::quiet)
};

// The lines a printed text shows (see above).
std::vector<std::string> print_lines(const std::string& text);

class DemoHearing {
 public:
  // `enhanced` the switch that plays the enhanced cache's copy of a sound (s_upscale; DemoSounds's
  // enhance_from).
  // `q2`: Quake II's sound switches (DemoSounds::switches_from; null: all on).
  explicit DemoHearing(ge::audio::Synth& synth, const bool* enhanced = nullptr,
                       const ge::classic::Q2FxSwitches* q2 = nullptr);
  // Our own weapons' sounds while `*on` (DemoSounds::own_from).
  void own_from(const bool* on) { own_things_ = on; }

  // A level of the demo starts: its sounds read through `files` (made again when the folder
  // changed), the level's loops and the ambience over `map`; each heard as game `heard`'s with
  // `theirs` its own sources (classic remix's `cr_sounds` as the server tells it, DemoSounds::
  // hear_as; "" each as named).
  void level(const DemoState& s, const SearchPath& files, const ge::bsp::Map* map,
             std::string_view heard = {}, size_t theirs = 0, size_t things = 0);
  // The game the level is heard as (`level`'s), for a change of it during the level.
  const std::string& heard() const { return heard_; }
  // One drawn frame: what `h` gathered played, its ended lines appended to `lines` (a line's
  // start printed without its newline waits for the rest, from later prints) and its centre
  // message (if any, its lines on one line) in `centre`; `h` emptied. `dt` moves the ambience, s.
  // True when a centre message came (the caller shows it for a while). `kinds`, when given, gets
  // what each line is.
  bool frame(const DemoState& s, DemoHeard& h, float dt, std::vector<std::string>& lines,
             std::string& centre, std::vector<HeardLine>* kinds = nullptr);
  // The demo over: everything it plays stopped (its recordings freed once their fades end, at a
  // later `frame` or `stop`).
  void stop();
  // The sounds read (`soundlist`); null before the first.
  const DemoSounds* sounds() const { return sounds_.get(); }
  // The players' voices at `volume`, held back `most_s` at most (DemoVoices::hear_at).
  void voices_at(float volume, float most_s) {
    voice_volume_ = volume, voice_most_s_ = most_s;
    if (voices_) voices_->hear_at(volume, most_s);
  }
  // Sounds stopped whose voices are still fading, for a test.
  size_t retired() const { return retired_.kept(); }

 private:
  ge::audio::Synth& synth_;
  float voice_volume_ = 1, voice_most_s_ = 0;
  const bool* enhanced_ = nullptr;
  const ge::classic::Q2FxSwitches* q2_ = nullptr;
  const bool* own_things_ = nullptr;
  const SearchPath* files_ = nullptr;
  const GameAdapter* game_ = nullptr;  // whose opener the sounds were made with
  std::unique_ptr<DemoSounds> sounds_;
  std::string heard_;
  RetiredSounds retired_;  // the last folders' and demos' sounds, until their voices fade
  std::unique_ptr<DemoVoices> voices_;
  std::string partial_;                       // printed text not yet ended by a newline
  HeardLine partial_kind_ = HeardLine::news;  // what the print it began in was
};

}  // namespace shooters_edge::client
