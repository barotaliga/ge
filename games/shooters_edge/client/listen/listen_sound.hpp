// THE WINDOW'S OWN GAME HEARD: the sounds the listen server (listen.hpp) starts for the player, a
// match's or a campaign's (a shot, a door grinding open, a lift, a pickup, a death), and the
// map's looping sounds, played through the same players a demo's go through (demo_sound.hpp:
// the pack's recordings, the channels, the fall with distance, the pan, the map's ambience by
// leaf), for a listener at the player's eye. The listen keeps what the server sent the player
// (`Listen::sounds`, `static_sounds`) and each `frame` plays and empties it; a sound on an entity
// follows the entity where the server has it now; the player's own sounds are centred. A
// match's voices (`Listen::voices`, what the server relayed to him) play as a demo's do
// (demo_voice.hpp).
//
// A NEW MAP (a map change, the campaign's next level, a new game): the sound list read again
// and the old map's loops stopped, found by the map the listen plays.
//
// ge:summary The window's own game heard: the listen server's sounds and loops on the synth
// ge:keywords listen-sound listen-hearing sound sounds door lift shot ambience listener
// ge:keywords listen_sound static-sound ambientsound channels voice listen-voice cr_announcer
// ge:skill audio shooter
// ge:test tests/shooters_edge_listen_test.cpp
#pragma once

#include <memory>
#include <string>
#include <string_view>

#include "audio/synth.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/demo_sound.hpp"
#include "shooters_edge/client/demos/demo_voice.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/remix/remix.hpp"
#include "shooters_edge/client/remix/remix_voice.hpp"

namespace shooters_edge::client {

class ListenHearing {
 public:
  explicit ListenHearing(ge::audio::Synth& synth, float volume = kDemoVolume,
                         const bool* enhanced = nullptr);
  // `enhanced` the switch that plays the enhanced cache's copy of a sound (s_upscale; DemoSounds's
  // enhance_from), read as each sound is first needed.
  // `q2`: Quake II's sound switches (DemoSounds::switches_from; null: all on).
  ListenHearing(ge::audio::Synth& synth, const bool* enhanced,
                const ge::classic::Q2FxSwitches* q2 = nullptr)
      : ListenHearing(synth, kDemoVolume, enhanced) {
    q2_ = q2;
  }
  // Our own weapons' sounds while `*on` (DemoSounds::own_from).
  void own_from(const bool* on) { own_things_ = on; }

  // One drawn frame: what the server started for the player since the last played (and emptied
  // from `l`), the loops, the listener at his eye; `files` where the recordings are read; `dt`
  // moves the ambience, s. Nothing plays when no game runs. `heard`: the game every sound is heard
  // as (classic remix's `cr_sounds`, remix.hpp's `heard_game`; "" each as the server names it), and
  // `theirs` the sources of `files` that game owns (DemoSounds::hear_as).
  void frame(Listen& l, const SearchPath& files, float dt, std::string_view heard = {},
             size_t theirs = 0, size_t things = 0);
  // The same under classic remix `r` (the game heard and where, the played game's `own` files
  // while it is off), and its announcer (`cr_announcer`) on `voice` from the match's standing.
  void frame(Listen& l, const RemixFiles& r, const SearchPath& own, float dt, VoiceSpeaker& voice) {
    frame(l, r.heard_from(own), dt, r.heard, r.heard_theirs(), r.heard_things());
    voice.frame(r, listen_voice_standing(l));
  }
  // Every sound stopped (the game ended, or another took the window).
  void stop();
  // The sounds read (`soundlist`); null before the first.
  const DemoSounds* sounds() const { return sounds_.get(); }
  // The players' voices at `volume`, held back `most_s` at most (DemoVoices::hear_at).
  void voices_at(float volume, float most_s) {
    voice_volume_ = volume, voice_most_s_ = most_s;
    if (voices_) voices_->hear_at(volume, most_s);
  }

  // The players' counts (null before Quake).
  const DemoSoundStats* stats() const { return sounds_ ? &sounds_->stats() : nullptr; }
  const DemoVoiceStats* voice_stats() const { return voices_ ? &voices_->stats() : nullptr; }
  // The state the players read, for a test: the sound list, the loops, the entities, the eye.
  const DemoState& state() const { return state_; }

 private:
  ge::audio::Synth& synth_;
  float voice_volume_ = 1, voice_most_s_ = 0;
  float volume_;
  const bool* enhanced_ = nullptr;
  const ge::classic::Q2FxSwitches* q2_ = nullptr;
  const bool* own_things_ = nullptr;
  std::unique_ptr<DemoSounds> sounds_;
  RetiredSounds retired_;               // the last folders' sounds, until their voices fade
  std::unique_ptr<DemoVoices> voices_;  // a match's players' voices (`Listen::voices`)
  const SearchPath* files_ = nullptr;
  // The map the sounds are heard in, held so that a game left never frees it under them.
  std::shared_ptr<LoadedMap> map_;
  int entries_ = -1;  // the listen's map entry the loops are of
  size_t names_ = 0;  // the sound list's length when last read
  DemoState state_;
};

}  // namespace shooters_edge::client
