// THE MAIN MENU HEARD: the click each frame's presses make (menu/game_menu.hpp's `take_cue`,
// ui/menu.hpp's `MenuCue`), played centred on the synth from the loaded game's own recordings:
//
// | cue    | when                                              | recording          |
// | ------ | ------------------------------------------------- | ------------------ |
// | move   | the cursor moved to another row, a page flipped   | `misc/menu1.wav`   |
// | enter  | the menu opened, a page or an item entered        | `misc/menu2.wav`   |
// | change | a setting changed, a key bound                    | `misc/menu3.wav`   |
// | back   | out of a page to the one under it, the menu closed | `misc/menu3.wav`   |
//
// These are the shell's own names (`content/classic.assetmap` mounts `ui/move`, `ui/select` and
// `ui/back` under them, own_sounds.hpp); a game names its own in its table (`MenuTable::sounds`). A
// recording is read through the game's adapter the first time its cue plays and kept until the
// folder changes (`forget`); a name the packs lack is silent and counted. A click cuts the one
// before it, as a held arrow's repeats do. Recordings let go are kept until the synth no longer
// reads them (a click fading out reads its recording in place).
//
// ge:summary The main menu's clicks: move, enter, change and back from the game's recordings
// ge:keywords menu-sound menu-cue menu1 menu2 menu3 click navigate enter back close main-menu
// ge:keywords menu-sounds local-sound centred play playvol stopsound play_menu_frame hosted-sounds
// ge:skill audio ui shooter
// ge:test tests/shooters_edge_menu_sound_test.cpp
#pragma once

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "audio/pcm.hpp"
#include "audio/synth.hpp"
#include "console/console.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/menu/game_menu.hpp"
#include "ui/menu.hpp"

namespace shooters_edge::client {

// The recording a cue plays, as the game names it (the table above); "" for none.
std::string_view menu_sound_name(ge::ui::MenuCue cue);
// The recording a cue plays in a game with its own menu sounds (main_menu.hpp's
// `MenuTable::sounds`); null: the shell's above.
std::string_view menu_sound_name(ge::ui::MenuCue cue, const menu::MenuSoundNames* own);

struct MenuSoundStats {
  int played = 0;   // clicks started
  int missing = 0;  // recordings the packs lack (counted once each)
};

class MenuSounds;

// A frame of the menu heard: its click (`take_cue`), then each sound a mod's own menus started
// (`take_hosted_sounds`), at `volume`.
void play_menu_frame(MenuSounds& sounds, menu::GameMenu& game_menu, const GameAdapter& game,
                     const SearchPath& files, float volume);

class MenuSounds {
 public:
  explicit MenuSounds(ge::audio::Synth& synth, int bus = 0);
  MenuSounds(const MenuSounds&) = delete;
  MenuSounds& operator=(const MenuSounds&) = delete;

  // `cue`'s recording played at `volume` (none: nothing), read from `files` by `game` the first
  // time. False when it did not play (none, or the packs lack it).
  bool play(ge::ui::MenuCue cue, const GameAdapter& game, const SearchPath& files,
            float volume = 1);
  // A recording by its name in the game's sound folder (`misc/menu1.wav`), read once and kept;
  // `cut` stops the last one this cut, as a click does. False when the packs lack it.
  bool play_named(std::string_view name, const GameAdapter& game, const SearchPath& files,
                  float volume = 1, bool cut = false);
  // Another game folder opened: the recordings read again on the next click.
  void forget();
  // Whether the synth still reads one of its recordings.
  bool sounding() const;

  const MenuSoundStats& stats() const { return stats_; }

 private:
  void prune();

  ge::audio::Synth& synth_;
  int bus_;
  ge::audio::SampleId last_;
  std::map<std::string, std::unique_ptr<ge::audio::Pcm>, std::less<>> loaded_;  // null: missing
  std::vector<std::unique_ptr<ge::audio::Pcm>> retired_;  // let go, maybe still sounding
  MenuSoundStats stats_;
};

// A sound's name as a player types it: `.wav` added when it has no extension, and the folder every
// sound is in left out when it was typed too (`sound/items/quaddamage.wav`, as Quake III's players
// name one).
std::string typed_sound_name(std::string name);

// The console's local sounds: `play <sound> [...]` and `playvol <sound> <volume> [...]` (named by
// `typed_sound_name`; "Couldn't load sound/<name>"
// for one the packs lack) heard through `sounds`, and `stopsound`, every sampled sound on `synth`
// stopped but the music's bus.
void add_local_sound_commands(ge::console::Console& con, MenuSounds& sounds,
                              const GameAdapter& game, const SearchPath& files,
                              ge::audio::Synth& synth, int music_bus);

// The sound device said at start (its driver, or none), and the sound system's own words:
// `soundinfo` (the device's driver, the rate and the sounds playing on `synth`, or "Sound system
// not started." with no device: `driver` null) and `snd_restart` (typed, it says why no restart is
// needed: sound settings apply as they change).
void add_sound_status_commands(ge::console::Console& con, const char* driver,
                               const ge::audio::Synth& synth);

// `soundlist`: each sound read by the hearing `sounds` names now (null: none loaded), its length
// and rate.
class DemoSounds;
void add_sound_list_command(ge::console::Console& con, std::function<const DemoSounds*()> sounds);

}  // namespace shooters_edge::client
