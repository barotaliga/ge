// A game's sound files under any of their endings (sound_files.hpp).
//
// ge:summary Finds a sound or a track under any ending, serves a WAV made from it, keeps a track
// ge:keywords find_sound served_file music_kept cue loop wav flac ogg mp3
// ge:skill classic audio vfs
// ge:test tests/classic_content_sound_files_test.cpp
#include "shooters_edge/classic/content/sound_files.hpp"

#include <cstdio>
#include <system_error>

#include "audio/sound_file.hpp"
#include "audio/wav.hpp"
#include "save/xxh64.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/classic/content/put_file.hpp"
#include "shooters_edge/classic/content/soundtrack.hpp"
#include "shooters_edge/classic/enhance/cache.hpp"

namespace ge::classic::content {

namespace fs = std::filesystem;

namespace {

constexpr double kMostServedSeconds = 120;  // of a sound made into a WAV for a client

bool links(const SearchPath& path) {
  return path.links && !(path.links->hard.empty() && path.links->soft.empty());
}

// `pcm` as a 16-bit WAV, its loop marked as the classic games mark one: a `cue ` chunk.
std::vector<uint8_t> as_wav(const audio::Pcm& pcm) {
  std::vector<uint8_t> out = audio::wav_bytes(pcm.samples, 1, pcm.rate);
  const auto le32 = [&out](uint32_t v) {
    for (int b = 0; b < 4; b++) out.push_back(static_cast<uint8_t>(v >> (8 * b)));
  };
  const auto word = [&out](std::string_view four) {
    out.insert(out.end(), four.begin(), four.end());
  };
  if (pcm.loops()) {
    const auto at = static_cast<uint32_t>(pcm.loop_start);
    if (out.size() % 2 != 0) out.push_back(0);
    word("cue ");
    le32(4 + 24);
    le32(1);   // one mark
    le32(1);   // its number
    le32(at);  // its place in the order of play
    word("data");
    le32(0);
    le32(0);
    le32(at);
  }
  const auto size = static_cast<uint32_t>(out.size() - 8);
  for (size_t b = 0; b < 4; b++) out[4 + b] = static_cast<uint8_t>(size >> (8 * b));
  return out;
}

}  // namespace

std::span<const uint8_t> find_sound(const SearchPath& path, std::string_view name,
                                    std::vector<uint8_t>& store, std::string* found) {
  const std::vector<std::string> names = audio::sound_names(name);
  const auto take = [&](const std::string& n) {
    const std::span<const uint8_t> b = find_file(path, n, store);
    if (!b.empty() && found != nullptr) *found = n;
    return b;
  };
  // A mod that points one name at another means that name.
  const int best = names.size() > 1 && !links(path) ? vfs::find_any(path.vfs, names, nullptr) : -1;
  if (best > 0)
    if (const std::span<const uint8_t> b = take(names[static_cast<size_t>(best)]); !b.empty())
      return b;
  // Each in turn: one written since the folders were read, or out of the map's own pack.
  for (const std::string& n : names)
    if (const std::span<const uint8_t> b = take(n); !b.empty()) return b;
  return {};
}

std::span<const uint8_t> served_file(const SearchPath& path, std::string_view name,
                                     std::vector<uint8_t>& store) {
  if (const std::span<const uint8_t> b = find_file(path, name, store); !b.empty()) return b;
  if (name.size() < 5 || folded(name.substr(name.size() - 4)) != ".wav") return {};
  std::vector<uint8_t> packed;
  const std::span<const uint8_t> b = find_sound(path, name, packed);
  audio::Pcm pcm;
  std::string why;
  if (b.empty() || !audio::read_sound_mono(b, name, &pcm, &why, kMostServedSeconds)) return {};
  store = as_wav(pcm);
  return store;
}

std::string music_kept(const SearchPath& path, std::string_view name, const fs::path& cache,
                       std::string* why, std::string_view archives_of) {
  std::vector<uint8_t> store;
  std::string found;
  const std::span<const uint8_t> bytes = find_sound(path, name, store, &found);
  const vfs::FileRef* ref = bytes.empty() ? nullptr : vfs::find(path.vfs, found);
  const vfs::Source* from = ref != nullptr ? &path.vfs.sources[ref->source] : nullptr;
  const bool loose = from != nullptr && from->kind == vfs::SourceKind::directory;
  if (!archives_of.empty() &&
      (from == nullptr || loose ||
       folded(fs::path(from->game).filename().string()) != folded(std::string(archives_of))))
    return {};
  const std::string said = "The music file " + std::string(name);
  if (bytes.empty()) {
    *why = said + " is not in the game's files.";
    return {};
  }
  std::string error;
  if (audio::open_sound(bytes, found, &error) == nullptr) {
    *why = said + " cannot be played: " + error + ".";
    return {};
  }
  std::error_code ec;
  if (loose && !path.pure)
    if (const fs::path at = fs::path(from->path) / std::string(vfs::stored_name(path.vfs, *ref));
        fs::is_regular_file(at, ec))
      return at.string();
  char hex[17];
  std::snprintf(hex, sizeof hex, "%016llx",
                static_cast<unsigned long long>(save::xxh64(bytes.data(), bytes.size())));
  const fs::path root = (cache.empty() ? default_cache_root() : cache) / "music";
  const bool wav = audio::sound_format(bytes) == audio::SoundFormat::wav;
  for (const std::string_view ending : kMusicEndings)
    if (const fs::path at = root / (hex + std::string(ending)); fs::is_regular_file(at, ec))
      return at.string();
  const std::vector<uint8_t> flac = wav ? audio::wav_as_flac(bytes) : std::vector<uint8_t>{};
  const fs::path to =
      root / (std::string(hex) + std::string(flac.empty() ? music_ending(bytes) : ".flac"));
  if (put_file(to, flac.empty() ? bytes : std::span<const uint8_t>(flac))) {
    *why = said + " could not be kept in " + root.string() + ".";
    return {};
  }
  return to.string();
}

}  // namespace ge::classic::content
