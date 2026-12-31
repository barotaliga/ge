// QUAKE III ARENA'S MUSIC, played from its packs. The game's music is a WAV file in its packs
// (`music/sonic1.wav`), named by a level's music line as an intro and a loop (`"music/fla22k_02.wav
// music/fla22k_02_loop.wav"`, the loop optional: the intro loops when there is none) and by the
// console's `music <intro> [loop]`, which the single-player screens use for their win and loss
// tunes.
//
// - **Kept once.** The music player (audio/music.hpp) plays a kept FLAC file, so a pack's WAV is
//   decoded once and kept as FLAC in the classic cache's `music/` folder under its bytes' hash
//   (`q3_music_kept`): the same file in another pack is kept once, a changed file again. A WAV that
//   is not 16 or 24-bit integer samples is refused with the reason, as the game refuses one.
// - **The line's names** (`music_names`, `play_music_line` in client/content/take_in.hpp): an intro
// once,
//   then the loop; a line of two names resolves here to its loop's kept file.
// - **`music <intro> [loop]`** (`add_q3_music`): the game's own meaning of `music` while it is
//   loaded (ours, `music info|play|...`, set aside), over our `music_line`. While a level plays,
//   the file plays once and then the level's music again; with no level its loop plays on.
//
// ge:summary Quake III's music: a pack's WAV kept once as FLAC, an intro then a loop, `music`
// ge:keywords q3 music music-line intro loop wav flac kept cache cs-music background-track
// ge:keywords music_line q3_music_kept is_pack_music s_musicvolume win-tune
// ge:skill classic audio
// ge:test tests/shooters_edge_q3_music_test.cpp
#pragma once

#include <filesystem>
#include <string>
#include <string_view>

#include "audio/music_console.hpp"
#include "console/console.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/content/take_in.hpp"

namespace shooters_edge::client {

// Whether `name` names a pack's music file (a `.wav`, any case) rather than a kept track.
bool is_pack_music(std::string_view name);

// The kept FLAC of the pack's music file `name` ("music/sonic1.wav"), written under `cache` the
// first time; "" with the reason in `*why` when the packs lack it or it does not decode.
std::string q3_music_kept(const SearchPath& files, std::string_view name,
                          const std::filesystem::path& cache, std::string* why);

// `music_line <intro> [loop]`, and the game's `music` as its own spelling of it, in the cvars'
// current layer. Pack names resolve through `*files` into `cache` (empty: the classic cache);
// other names through the window's own `file_of`, which this wraps once.
void add_q3_music(ge::console::Console& c, ge::audio::MusicConsole& m, const SearchPath* files,
                  const std::filesystem::path& cache = {});

}  // namespace shooters_edge::client
