// Quake III's music from its packs: an intro then a loop (q3_music.hpp).
//
// ge:summary Quake III's music: a pack's track, the music line, `music`
// ge:keywords q3 music music-line intro loop music_line
// ge:skill classic audio
// ge:test tests/shooters_edge_q3_music_test.cpp
#include "shooters_edge/games/q3/client/q3_music.hpp"

#include <utility>

#include "audio/sound_file.hpp"
#include "shooters_edge/classic/content/sound_files.hpp"

namespace shooters_edge::client {

namespace fs = std::filesystem;
namespace content = ge::classic::content;
namespace con = ge::console;

bool is_pack_music(std::string_view name) { return ge::audio::is_sound_name(name); }

void add_q3_music(con::Console& c, ge::audio::MusicConsole& m, const SearchPath* files,
                  const fs::path& cache) {
  if (!c.has_command("music_line")) {
    // Pack music names (a `.wav`, or another ending of a sound's) are kept and resolved here; the
    // line's two names resolve to the loop; any other name goes to the window's own kept tracks.
    m.file_of = [old = std::move(m.file_of), files, cache](const std::string& name) {
      if (files != nullptr && (is_pack_music(name) || name.find(' ') != std::string::npos)) {
        const MusicNames n = music_names(name);
        std::string why;
        return content::music_kept(*files, n.loop, cache, &why);
      }
      return old ? old(name) : std::string();
    };
    c.add_command(
        "music_line",
        "music_line <file> [loop file]: Plays a music file once, then the loop file "
        "(or the first file) round and round.",
        [&m, files, cache](con::Console& k, const con::Args& a) {
          if (a.size() < 2 || a.size() > 3) {
            k.print("music <musicfile> [loopfile]");
            return;
          }
          const std::string& intro = a[1];
          const std::string loop = a.size() == 3 ? a[2] : a[1];
          if (files != nullptr) {
            for (const std::string& name : {intro, loop}) {
              std::string why;
              if (is_pack_music(name) && content::music_kept(*files, name, cache, &why).empty())
                k.print("WARNING: " + why);
            }
          }
          if (!m.enabled) return;
          if (m.named.empty()) {  // no level's music: this line is the music
            play_music_line(m, intro + " " + loop);
            return;
          }
          // A level plays: the file once by hand, then the level's own music again.
          const std::string path = m.file_of ? m.file_of(intro) : std::string();
          if (path.empty()) return;
          m.manual = -1;
          m.manual_name = intro;
          m.player.play(path, false);
        });
    c.set_command_related("music_line", "music bgmvolume");
  }
  c.add_command_own("music", "music_line");
}

}  // namespace shooters_edge::client
