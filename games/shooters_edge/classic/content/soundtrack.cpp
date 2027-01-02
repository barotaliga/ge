// The soundtrack store (soundtrack.hpp).
//
// ge:summary A game's soundtrack kept as music/trackNN with a manifest; disc tracks as FLAC
// ge:keywords soundtrack music track flac manifest ogg mp3 wav store_disc_track store_music_file
// ge:skill classic audio
// ge:test tests/classic_content_import_test.cpp
#include "shooters_edge/classic/content/soundtrack.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <memory>
#include <sstream>

#include "assets/sha256.hpp"
#include "audio/flac.hpp"
#include "audio/sound_file.hpp"
#include "shooters_edge/classic/content/put_file.hpp"

namespace ge::classic::content {

namespace fs = std::filesystem;

namespace {

// Quake's disc: ten music tracks, their lengths as the disc plays them.
constexpr uint16_t kQ1Seconds[] = {305, 143, 498, 362, 440, 515, 333, 386, 210, 313};

constexpr Soundtrack kSoundtracks[] = {
    {"q1", 2, 11, kQ1Seconds},
    {"q2", 2, 11, {}},
};

// Recorded from real discs as they are seen; none yet.
constexpr std::span<const KnownTrack> kKnown = {};

std::string lower(std::string_view s) {
  std::string o(s);
  for (char& c : o) c = char(std::tolower(static_cast<unsigned char>(c)));
  return o;
}

// A track's samples were not hashed: what an OGG or an MP3 decodes to is its decoder's.
constexpr std::string_view kNotHashed = "-";

int rank(std::string_view from) {
  if (from == "disc") return 0;
  if (from == "flac" || from == "wav") return 1;
  return 2;
}

std::vector<uint8_t> pcm_bytes(const Samples& s) {
  const int bytes = (s.bits + 7) / 8;
  std::vector<uint8_t> out;
  out.reserve(s.data.size() * size_t(bytes));
  for (int32_t v : s.data)
    for (int b = 0; b < bytes; b++) out.push_back(uint8_t(uint32_t(v) >> (8 * b)));
  return out;
}

bool write_manifest(const fs::path& dir, const std::vector<StoredTrack>& tracks) {
  std::string text =
      "# The soundtrack as this game keeps it: one line a track (see the classic content layer's\n"
      "# soundtrack store). pcm: SHA-256 of the samples as little-endian 16-bit.\n";
  for (const StoredTrack& t : tracks) {
    text += t.file + " frames=" + std::to_string(t.frames) + " rate=" + std::to_string(t.rate) +
            " channels=" + std::to_string(t.channels) + " bits=" + std::to_string(t.bits) +
            " pcm=" + t.pcm_sha256 + " from=" + t.from + " source=" + t.source_sha256 +
            " known=" + (t.known.empty() ? "-" : t.known) + "\n";
  }
  return !put_file(dir / "tracks.txt", text);
}

}  // namespace

const Soundtrack* soundtrack_of(std::string_view game) {
  for (const Soundtrack& s : kSoundtracks)
    if (s.game == game) return &s;
  return nullptr;
}

std::string track_file(int track, std::string_view ending) {
  char b[24];
  std::snprintf(b, sizeof b, "track%02d", track);
  return b + std::string(ending);
}

int track_of_file(std::string_view file) {
  const size_t dot = std::min(file.rfind('.'), file.size());
  if (std::ranges::find(kMusicEndings, file.substr(dot)) == kMusicEndings.end()) return 0;
  int n = 0;
  if (std::sscanf(std::string(file.substr(0, dot)).c_str(), "track%2d", &n) != 1 || n < 1) return 0;
  return file == track_file(n, file.substr(dot)) ? n : 0;
}

std::string track_path(const std::string& game_dir, int track) {
  if (track < 1 || track > 99 || game_dir.empty()) return {};
  const fs::path dir = fs::path(game_dir) / "music";
  std::error_code ec;
  for (const std::string_view ending : kMusicEndings)
    if (const fs::path p = dir / track_file(track, ending); fs::is_regular_file(p, ec))
      return p.string();
  // A rip's own letters: Track02.ogg.
  std::string best;
  size_t rank = kMusicEndings.size();
  for (auto it = fs::directory_iterator(dir, ec); !ec && it != fs::directory_iterator();
       it.increment(ec)) {
    const std::string name = lower(it->path().filename().string());
    for (size_t i = 0; i < rank; i++)
      if (name == track_file(track, kMusicEndings[i])) best = it->path().string(), rank = i;
  }
  return best;
}

std::string_view music_ending(std::span<const uint8_t> bytes) {
  using enum audio::SoundFormat;
  constexpr std::array kHeld = {flac, wav, ogg, mp3};  // kMusicEndings' order
  static_assert(kHeld.size() == kMusicEndings.size());
  const auto at = std::ranges::find(kHeld, audio::sound_format(bytes));
  return at == kHeld.end() ? "" : kMusicEndings[static_cast<size_t>(at - kHeld.begin())];
}

namespace {

// `name` as a key: `\` as `/`, no leading or doubled `/`, lower case, a music extension dropped.
std::string music_key(std::string_view name) {
  std::string k;
  for (const char c : name) {
    const char d = c == '\\' ? '/' : c;
    if (d == '/' && (k.empty() || k.back() == '/')) continue;
    k += d;
  }
  k = lower(k);
  for (const std::string_view ext : kMusicEndings)
    if (k.size() > ext.size() && k.ends_with(ext)) {
      k.resize(k.size() - ext.size());
      break;
    }
  return k;
}

}  // namespace

std::string music_file(const std::string& game_dir, std::string_view name) {
  const std::string key = music_key(name);
  if (game_dir.empty() || key.empty() || key.find("..") != std::string::npos) return {};
  const std::filesystem::path root = std::filesystem::path(game_dir) / "music";
  std::error_code ec;
  if (!std::filesystem::is_directory(root, ec)) return {};
  std::vector<std::pair<std::string, std::filesystem::path>> found;  // A to Z without case
  for (auto it = std::filesystem::recursive_directory_iterator(root, ec);
       !ec && it != std::filesystem::recursive_directory_iterator(); it.increment(ec)) {
    const std::filesystem::path& p = it->path();
    if (p.filename().string().starts_with('.')) {
      if (it->is_directory(ec)) it.disable_recursion_pending();
      continue;
    }
    const std::string ext = lower(p.extension().string());
    if (!it->is_regular_file(ec) || std::ranges::find(kMusicEndings, ext) == kMusicEndings.end())
      continue;
    std::string rel = p.lexically_relative(root).generic_string();
    rel.resize(rel.size() - ext.size());
    if (lower(rel) == key)
      found.emplace_back(lower(p.lexically_relative(root).generic_string()), p);
  }
  if (found.empty()) return {};
  std::sort(found.begin(), found.end());
  return found.front().second.string();
}

int q2_remap_track(std::string_view game_folder, int track) {
  // A mission pack's own numbers for the base game's ten tracks, 2 to 11.
  struct Pack {
    std::string_view folder;
    int tracks[10];
  };
  static constexpr Pack kPacks[] = {
      {"rogue", {12, 13, 14, 15, 16, 17, 18, 19, 20, 21}},
      {"xatrix", {9, 13, 14, 7, 16, 2, 15, 3, 4, 18}},
  };
  constexpr int kFirst = 2;
  if (track < kFirst || track >= kFirst + 10) return track;
  // The folder's last name in any case, as `-game` gives it ("XATRIX", "C:\Quake2\xatrix\").
  constexpr std::string_view kSlashes = "/\\";
  game_folder = game_folder.substr(0, game_folder.find_last_not_of(kSlashes) + 1);
  const std::string name = lower(game_folder.substr(game_folder.find_last_of(kSlashes) + 1));
  for (const Pack& pack : kPacks)
    if (name == pack.folder) return pack.tracks[track - kFirst];
  return track;
}

int level_track(std::string_view entities) {
  const size_t open = entities.find('{');
  if (open == std::string_view::npos) return 0;
  const size_t close = entities.find('}', open);
  std::string_view world =
      entities.substr(open, close == std::string_view::npos ? close : close - open);
  for (size_t at = world.find("\"sounds\""); at != std::string_view::npos;
       at = world.find("\"sounds\"", at + 1)) {
    size_t v = world.find('"', at + 8);
    if (v == std::string_view::npos) return 0;
    int n = 0;
    bool any = false;
    for (v++; v < world.size() && world[v] >= '0' && world[v] <= '9' && n < 1000; v++, any = true)
      n = n * 10 + (world[v] - '0');
    return any ? n : 0;
  }
  return 0;
}

const char* source_name(MusicSource s) {
  switch (s) {
    case MusicSource::disc:
      return "disc";
    case MusicSource::flac:
      return "flac";
    case MusicSource::wav:
      return "wav";
    case MusicSource::ogg:
      return "ogg";
    case MusicSource::mp3:
      return "mp3";
  }
  return "?";
}

bool music_source_of(std::string_view path, MusicSource* out) {
  const std::string ext = lower(fs::path(std::string(path)).extension().string());
  if (ext == ".flac")
    *out = MusicSource::flac;
  else if (ext == ".wav")
    *out = MusicSource::wav;
  else if (ext == ".ogg")
    *out = MusicSource::ogg;
  else if (ext == ".mp3")
    *out = MusicSource::mp3;
  else
    return false;
  return true;
}

std::vector<int> track_numbers(std::span<const std::string> paths) {
  std::vector<int> out(paths.size(), 0);
  std::vector<size_t> bare;
  int lowest_bare = 1000;
  for (size_t i = 0; i < paths.size(); i++) {
    const std::string stem = lower(fs::path(paths[i]).stem().string());
    const size_t t = stem.find("track");
    size_t at = t == std::string::npos ? 0 : t + 5;
    while (t != std::string::npos && at < stem.size() && !std::isdigit((unsigned char)stem[at]))
      at++;
    size_t end = at;
    while (end < stem.size() && end - at < 3 && std::isdigit((unsigned char)stem[end])) end++;
    if (end == at) continue;
    const int n = std::stoi(stem.substr(at, end - at));
    if (n < 1 || n > 99) continue;
    out[i] = n;
    if (t == std::string::npos) {
      bare.push_back(i);
      lowest_bare = std::min(lowest_bare, n);
    }
  }
  if (lowest_bare == 1)
    for (size_t i : bare) out[i]++;
  return out;
}

std::vector<StoredTrack> read_manifest(const std::string& game_dir) {
  std::vector<StoredTrack> out;
  std::ifstream in(fs::path(game_dir) / "music" / "tracks.txt");
  for (std::string line; std::getline(in, line);) {
    if (line.empty() || line[0] == '#') continue;
    std::istringstream ws(line);
    StoredTrack t;
    ws >> t.file;
    t.track = track_of_file(t.file);
    if (t.track == 0) continue;
    for (std::string kv; ws >> kv;) {
      const size_t eq = kv.find('=');
      if (eq == std::string::npos) continue;
      const std::string k = kv.substr(0, eq), v = kv.substr(eq + 1);
      if (k == "frames")
        t.frames = std::stoull(v);
      else if (k == "rate")
        t.rate = std::stoi(v);
      else if (k == "channels")
        t.channels = std::stoi(v);
      else if (k == "bits")
        t.bits = std::stoi(v);
      else if (k == "pcm")
        t.pcm_sha256 = v;
      else if (k == "from")
        t.from = v;
      else if (k == "source")
        t.source_sha256 = v;
      else if (k == "known")
        t.known = v == "-" ? "" : v;
    }
    out.push_back(t);
  }
  return out;
}

namespace {

// `t` (its samples, source and ending filled in) kept in `game_dir`'s music folder as `bytes`.
bool keep_track(const std::string& game_dir, std::string_view game, StoredTrack t,
                const std::function<std::vector<uint8_t>()>& bytes, StoredTrack* out,
                std::string* error) {
  for (const KnownTrack& k : kKnown)
    if (k.game == game && k.track == t.track && k.pcm_sha256 == t.pcm_sha256) t.known = k.what;
  if (const Soundtrack* s = soundtrack_of(game); s != nullptr && t.track >= s->first &&
                                                 size_t(t.track - s->first) < s->seconds.size() &&
                                                 t.rate > 0) {
    const double secs = double(t.frames) / t.rate, want = s->seconds[size_t(t.track - s->first)];
    t.length_check = secs > want - 2.5 && secs < want + 2.5 ? 1 : -1;
  }
  const fs::path dir = fs::path(game_dir) / "music";
  std::vector<StoredTrack> all = read_manifest(game_dir);
  auto have = std::find_if(all.begin(), all.end(),
                           [&](const StoredTrack& o) { return o.track == t.track; });
  std::error_code ec;
  const auto same = [&](const StoredTrack& o) {
    return o.source_sha256 == t.source_sha256 ||
           (o.pcm_sha256 == t.pcm_sha256 && t.pcm_sha256 != kNotHashed);
  };
  if (have != all.end() && fs::exists(dir / have->file, ec) &&
      (same(*have) || rank(have->from) < rank(t.from))) {
    *out = *have;
    out->kept = false;
    out->length_check = t.length_check;
    return true;
  }
  fs::create_directories(dir, ec);
  if (put_file(dir / t.file, bytes())) {
    *error = "could not write " + (dir / t.file).string() +
             "; check that the game's data folder can be written and the disk has room";
    return false;
  }
  t.kept = true;
  if (have != all.end()) {
    if (have->file != t.file) fs::remove(dir / have->file, ec);  // the lesser copy made before
    *have = t;
  } else {
    all.push_back(t);
  }
  std::sort(all.begin(), all.end(),
            [](const StoredTrack& a, const StoredTrack& b) { return a.track < b.track; });
  if (!write_manifest(dir, all)) {
    *error =
        "could not write " + (dir / "tracks.txt").string() + "; check the folder's permissions";
    return false;
  }
  *out = t;
  return true;
}

}  // namespace

bool store_disc_track(const std::string& game_dir, std::string_view game, int track,
                      const Samples& samples, StoredTrack* out, std::string* error) {
  StoredTrack t;
  t.track = track;
  t.file = track_file(track);
  t.channels = samples.channels;
  t.rate = samples.rate;
  t.bits = samples.bits;
  t.frames = samples.data.size() / size_t(std::max(1, samples.channels));
  t.pcm_sha256 = t.source_sha256 = assets::sha256_hex(pcm_bytes(samples));
  t.from = source_name(MusicSource::disc);
  return keep_track(
      game_dir, game, t,
      [&] {
        return audio::flac_encode(samples.data, samples.channels, samples.rate, samples.bits,
                                  {{"TRACKNUMBER", std::to_string(track)},
                                   {"GAME", std::string(game)},
                                   {"SOURCE", t.from},
                                   {"SOURCE_SHA256", t.source_sha256}});
      },
      out, error);
}

bool store_music_file(const std::string& game_dir, std::string_view game, int track,
                      std::span<const uint8_t> bytes, StoredTrack* out, std::string* error) {
  const std::unique_ptr<audio::SoundStream> sound = audio::open_sound(bytes, "the file", error);
  if (sound == nullptr) return false;
  const audio::SoundInfo& info = sound->info();
  StoredTrack t;
  t.track = track;
  t.channels = info.channels;
  t.rate = info.rate;
  t.frames = static_cast<uint64_t>(std::max<int64_t>(0, info.frames));
  t.from = std::string(music_ending(bytes)).substr(1);
  t.source_sha256 = assets::sha256_hex(bytes);
  t.pcm_sha256 = std::string(kNotHashed);
  // A WAV is kept as a FLAC of the same samples, half its size; the others as they are.
  std::vector<uint8_t> flac;
  if (info.format == audio::SoundFormat::wav) flac = audio::wav_as_flac(bytes);
  const std::span<const uint8_t> kept = flac.empty() ? bytes : std::span<const uint8_t>(flac);
  t.file = track_file(track, music_ending(kept));
  if (audio::sound_format(kept) == audio::SoundFormat::flac) {
    Samples s;
    audio::FlacInfo f;
    if (!audio::flac_decode(kept, &s.data, &f, error)) return false;
    s.bits = t.bits = f.bits;
    t.pcm_sha256 = assets::sha256_hex(pcm_bytes(s));
  }
  return keep_track(
      game_dir, game, t, [&] { return std::vector<uint8_t>(kept.begin(), kept.end()); }, out,
      error);
}

}  // namespace ge::classic::content
