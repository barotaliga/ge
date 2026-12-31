// QUAKE II'S CINEMATICS IN THE WINDOW: the movie a unit's end plays (`video/eou1_.cin`), the
// intro, and the picture the game ends on (`pics/victory.pcx`), shown full screen while the
// window's own game waits behind them.
//
// THE CHAIN comes from the rules (games/q2/server/q2_server.hpp's `cinematic`): one or more files
// joined by
// `+` ("eou1_.cin", "end.cin+victory.pcx"), shown in turn; the map the level change named loads
// once the last has played (the window holds it until then). A movie plays at 14 frames a second
// on the wall clock with its own sound, fitted to the screen with its shape kept on black; it
// waits while the menu or the console is up. Holding a button (fire, jump, use) more than a
// second after it started skips it. A movie the files lack is passed over at once, as is one
// that is damaged (the reason printed). A picture has no clock and no skip: the game is over, and
// it stays until the player picks something from the menu.
//
// QUAKE III ARENA'S FILMS (`video/idlogo.RoQ`, a `.roq` by its ending; gen3/roq.hpp)
// play through the same chain: at the film's own pictures a second, in full colour, with its
// sound, shown as the game shows them, stretched over a 4 by 3 screen whatever the film's own
// shape. The `cinematic <file>` command (client/content/game_folder.hpp) starts one by name.
//
// ge:summary The classic games' films in the window: Quake II's movies and last picture, .roq films
// ge:keywords cinematic cin movie video eou victory pcx skip unit-end end-of-game full-screen
// ge:keywords roq film idlogo intro tier q3
// ge:skill classic ui
// ge:test tests/shooters_edge_cinematic_test.cpp
#pragma once

#include <memory>
#include <string>
#include <vector>

#include "audio/pcm.hpp"
#include "audio/synth.hpp"
#include "console/console.hpp"
#include "gen3/roq.hpp"
#include "shooters_edge/classic/content/cin.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "ui/draw.hpp"

namespace shooters_edge::client {

inline constexpr double kCinematicSkipAfter = 1.0;  // seconds before a held button skips

struct Cinematic {
  std::string left;     // the chain's files still to show, `+` joined
  std::string showing;  // the file shown now ("" none)
  std::vector<uint8_t> store;
  std::span<const uint8_t> bytes;
  ge::classic::content::Cin cin;
  ge::classic::content::CinFrame frame;
  ge::gen3::Roq roq;  // a .roq film, when `film`
  ge::gen3::RoqFrame roq_frame;
  bool film = false;
  int fps = ge::classic::content::kCinFps;  // the pictures a second of what plays
  float shape = 0;  // the width over the height it is shown at (0: the picture's own)
  // A file's own word after its name in the chain ("intro.RoQ 1"): 1 holds its last picture until
  // a key skips it, 2 plays it round and round.
  std::string entry;  // the chain's words for what shows
  bool hold = false, loop = false;
  bool at_end = false;    // held on its last picture
  ge::ui::Image picture;  // what is on the screen
  bool still = false;     // a picture: no clock, stays
  double started = 0;     // the wall clock the movie's frame 0 was at (moved on while it waits)
  int64_t shown = -1;     // the movie's frame on the screen
  std::unique_ptr<ge::audio::Pcm> left_sound, right_sound;
  ge::audio::SampleId left_id, right_id;
  std::vector<std::unique_ptr<ge::audio::Pcm>> retired;  // until no voice reads them
  std::vector<std::string> said;                         // lines for the console
};

// Whether anything is on the screen or still to show; whether it holds the next map back (a
// movie does, the game's last picture never: the menu's new game replaces it).
inline bool cinematic_on(const Cinematic& c) { return !c.showing.empty() || !c.left.empty(); }
inline bool cinematic_holds(const Cinematic& c) { return cinematic_on(c) && !c.still; }

// The keys that skip a film where no game reads the buttons (the title): space, enter, escape or
// the first mouse button down now.
bool film_keys(const ge::console::Console& console);

// One window frame of the player: a film asked for in `ask` takes the place of whatever plays
// (and `ask` is emptied), then `cinematic_frame` below. What the window calls, with a game or on
// its title.
bool film_step(Cinematic& c, std::string& ask, const SearchPath& files, ge::audio::Synth& synth,
               bool held, bool paused, bool map_asked, double t);

// What is left of `c` once its game is let go of: nothing shown or waiting, its sounds kept for the
// next `cinematic_frame` to stop and then free (freed here, the audio thread would read them
// after).
Cinematic cinematic_put_away(Cinematic&& c);

// Start the chain `files` ("eou1_.cin", "end.cin+victory.pcx").
void cinematic_start(Cinematic& c, const std::string& files);

// One window frame at wall clock `t`: the next file opened, the movie moved on, a skip taken
// (`held`: a button is down), the sound started or stopped on `synth`; nothing moves while
// `paused`; a picture put away once `map_asked` (a new game). True while it shows something.
bool cinematic_frame(Cinematic& c, const SearchPath& files, ge::audio::Synth& synth, bool held,
                     bool paused, bool map_asked, double t);

// The picture over the whole screen: black, and the frame fitted with its shape kept.
bool draw_cinematic(ge::ui::DrawList& list, const Cinematic& c, int width, int height);

}  // namespace shooters_edge::client
