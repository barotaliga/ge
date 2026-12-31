// Quake III's music from its packs: kept once as FLAC, an intro then a loop (q3_music.hpp).
//
// ge:summary Quake III's music: a pack's WAV kept as FLAC once, the music line, `music`
// ge:keywords q3 music music-line intro loop wav flac kept cache music_line
// ge:skill classic audio
// ge:test tests/shooters_edge_q3_music_test.cpp
#include "shooters_edge/games/q3/client/q3_music.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <fstream>
#include <utility>

#include "audio/flac.hpp"
#include "save/xxh64.hpp"
#include "shooters_edge/classic/content/soundtrack.hpp"
#include "shooters_edge/classic/enhance/cache.hpp"

namespace shooters_edge::client {

namespace fs = std::filesystem;
namespace content = ge::classic::content;
namespace con = ge::console;

namespace {

std::string lower(std::string_view s) {
  std::string out(s);
  for (char& ch : out) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
  return out;
}

// The kept file's name: the bytes' hash, so a file changed in a pack is kept again.
std::string kept_name(std::span<const uint8_t> bytes) {
  char hex[17];
  std::snprintf(hex, sizeof hex, "%016llx",
                static_cast<unsigned long long>(ge::save::xxh64(bytes.data(), bytes.size())));
  return std::string(hex) + ".flac";
}

}  // namespace

bool is_pack_music(std::string_view name) {
  return name.size() > 4 && lower(name.substr(name.size() - 4)) == ".wav";
}

std::string q3_music_kept(const SearchPath& files, std::string_view name, const fs::path& cache,
                          std::string* why) {
  std::vector<uint8_t> store;
  const std::span<const uint8_t> bytes = find_file(files, name, store);
  if (bytes.empty()) {
    *why = "The music file " + std::string(name) + " is not in the game's files.";
    return {};
  }
  const fs::path root = (cache.empty() ? ge::classic::default_cache_root() : cache) / "music";
  const fs::path kept = root / kept_name(bytes);
  std::error_code ec;
  if (fs::is_regular_file(kept, ec)) return kept.string();
  content::Samples samples;
  std::string error;
  if (!content::decode_music(bytes, content::MusicSource::wav, &samples, &error)) {
    *why = "The music file " + std::string(name) + " cannot be played: " + error + ".";
    return {};
  }
  fs::create_directories(root, ec);
  const std::vector<uint8_t> flac =
      ge::audio::flac_encode(samples.data, samples.channels, samples.rate, samples.bits,
                             {{"GAME", "quake3"}, {"SOURCE", std::string(name)}});
  const fs::path part = kept.string() + ".part";
  {
    std::ofstream out(part, std::ios::binary);
    out.write(reinterpret_cast<const char*>(flac.data()),
              static_cast<std::streamsize>(flac.size()));
    if (!out) {
      *why = "The music file " + std::string(name) + " could not be kept in " + root.string() + ".";
      return {};
    }
  }
  fs::rename(part, kept, ec);
  if (ec) {
    *why = "The music file " + std::string(name) + " could not be kept in " + root.string() + ".";
    return {};
  }
  return kept.string();
}

void add_q3_music(con::Console& c, ge::audio::MusicConsole& m, const SearchPath* files,
                  const fs::path& cache) {
  if (!c.has_command("music_line")) {
    // Pack music names (a `.wav`) are kept and resolved here; the line's two names resolve to
    // the loop; any other name goes to the window's own kept tracks.
    m.file_of = [old = std::move(m.file_of), files, cache](const std::string& name) {
      if (files != nullptr && (is_pack_music(name) || name.find(' ') != std::string::npos)) {
        const MusicNames n = music_names(name);
        std::string why;
        return q3_music_kept(*files, n.loop, cache, &why);
      }
      return old ? old(name) : std::string();
    };
    c.add_command("music_line",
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
                        if (is_pack_music(name) && q3_music_kept(*files, name, cache, &why).empty())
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
