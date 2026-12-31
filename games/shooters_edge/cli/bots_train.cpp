// secli bots train (bots_train.hpp).
//
// ge:summary The bots train command: recordings hashed and read into the store's rows, the old
// ge:summary share drawn, the trainer run, the store's lines and the answer
// ge:keywords secli bots-train store trained-tsv nets-tsv rows-cache old-share trainer python
// ge:skill agent-interface shooterbots bots
// ge:test tests/shooters_edge_cli_bots_train_test.cpp
#include "shooters_edge/cli/bots_train.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <utility>

#include "bsp/map.hpp"
#include "bsp/read.hpp"
#include "core/json_write.hpp"
#include "core/num_text.hpp"
#include "replay/commands.hpp"
#include "replay/stream.hpp"
#include "shooter/bsp_world.hpp"
#include "shooterbots/nav.hpp"
#include "shooterbots/net.hpp"
#include "shooterbots/net_view.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/classic/locs.hpp"
#include "shooters_edge/cli/archive_source.hpp"
#include "shooters_edge/cli/bots_keys.hpp"
#include "shooters_edge/cli/bots_refine.hpp"
#include "shooters_edge/cli/spec.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/demo_rows.hpp"
#include "shooters_edge/client/demos/ged_rows.hpp"
#include "shooters_edge/client/demos/mvd_keys.hpp"
#include "shooters_edge/games/q1/net/qw_game.hpp"
#include "shooters_edge/games/q1/net/qw_game_tv.hpp"
#include "vfs/map_pack.hpp"
#include "vfs/search.hpp"
#include "vfs/unpack.hpp"

namespace shooters_edge::cli {

namespace {

namespace fs = std::filesystem;
namespace gc = ge::gamecli;
namespace cl = shooters_edge::client;
namespace sb = ge::shooterbots;
namespace sh = ge::shooter;
using ge::core::json_arr;
using ge::core::json_num;
using ge::core::json_obj;
using ge::core::json_str;
using ge::core::num::to_fixed;

constexpr const char* kTrainer = "kits/shooterbots/train/botml_train.py";
constexpr double kModeProbeS = 60;  // the players are counted over the recording's first minute

bool read_bytes(const fs::path& f, std::vector<uint8_t>& out) {
  std::ifstream in(f, std::ios::binary | std::ios::ate);
  if (!in) return false;
  out.resize(static_cast<size_t>(in.tellg()));
  in.seekg(0);
  return static_cast<bool>(
      in.read(reinterpret_cast<char*>(out.data()), static_cast<std::streamsize>(out.size())));
}

std::string lower(std::string s) {
  for (char& c : s)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return s;
}

std::set<std::string> list_flag(const gc::Ctx& ctx, std::string_view name) {
  std::set<std::string> out;
  std::stringstream in(lower(ctx.flag(name)));
  std::string w;
  while (std::getline(in, w, ','))
    if (!w.empty()) out.insert(w);
  return out;
}

// The recording's key: FNV-1a 64 over its bytes eight at a time (the tail a byte at a time), 16
// hex digits; the length is folded in first.
std::string key_of(const std::vector<uint8_t>& bytes) {
  uint64_t h = (14695981039346656037ull ^ bytes.size()) * 1099511628211ull;
  size_t i = 0;
  for (; i + 8 <= bytes.size(); i += 8) {
    uint64_t w = 0;
    std::memcpy(&w, bytes.data() + i, 8);
    h = (h ^ w) * 1099511628211ull;
  }
  for (; i < bytes.size(); ++i) h = (h ^ bytes[i]) * 1099511628211ull;
  char text[17];
  std::snprintf(text, sizeof text, "%016llx", static_cast<unsigned long long>(h));
  return text;
}

// Whether a line of the store, drawn with `seed`, is in the old share `share` (the same line,
// seed and share always answer alike).
bool drawn(const std::string& key, const std::string& map, uint64_t seed, double share) {
  if (share >= 1) return true;
  if (share <= 0) return false;
  uint64_t h = 1469598103934665603ull ^ seed;
  std::string line = key;
  line += '/';
  line += map;
  for (char c : line) h = (h ^ static_cast<uint8_t>(c)) * 1099511628211ull;
  h ^= h >> 29;
  return static_cast<double>(h % 1000000) < share * 1000000;
}

std::vector<fs::path> gather(const std::vector<std::string>& words, std::string& missing) {
  std::vector<fs::path> out;
  for (const std::string& w : words) {
    std::error_code ec;
    if (fs::is_directory(w, ec)) {
      std::vector<fs::path> found;
      for (auto it = fs::recursive_directory_iterator(w, ec);
           !ec && it != fs::recursive_directory_iterator(); it.increment(ec))
        if (it->is_regular_file(ec)) found.push_back(it->path());
      std::sort(found.begin(), found.end());
      out.insert(out.end(), found.begin(), found.end());
    } else if (fs::is_regular_file(w, ec)) {
      out.emplace_back(w);
    } else if (missing.empty()) {
      missing = w;
    }
  }
  return out;
}

// The recording's mode: `<n>on<n>` when the server plays teams (n the most players one team had
// over the recording's first minute), else `solo` when one player was in the game (a trick or a run
// alone), `1on1` when two, else `ffa`. A player is a named slot that is not a spectator: every
// slot's userinfo reaches every client, so the players out of sight are counted too.
std::string mode_of(const cl::Demo& opened, std::string& game) {
  cl::Demo d = opened;
  std::string error;
  size_t most = 0, team_most = 0;
  double first = -1;  // the recording's clock is the server's: the minute counts from its start
  while (cl::next_frame(d, error) == cl::DemoRead::frame) {
    if (first < 0) first = d.state.time;
    if (d.state.time - first >= kModeProbeS) break;
    std::map<std::string, size_t> per_team;
    size_t n = 0;
    for (size_t k = 0; k < d.state.names.size(); k++) {
      if (d.state.names[k].empty() || d.state.spectator[k]) continue;
      n++;
      team_most = std::max(team_most, ++per_team[lower(d.state.teams[k])]);
    }
    most = std::max(most, n);
  }
  game = lower(d.state.game);  // the server data's, read with the first frame
  for (const auto& [k, v] : d.state.serverinfo)
    if (lower(k) == "teamplay" && std::atoi(v.c_str()) != 0 && team_most > 0)
      return std::to_string(team_most) + "on" + std::to_string(team_most);
  return most <= 1 ? "solo" : most == 2 ? "1on1" : "ffa";
}

// Whether a recording of `mode` is one `--modes` asks for: its own word, `duel` for `1on1`, `team`
// for any team size (and a store's lines written before the sizes: `duel`, `team`).
bool mode_wanted(const std::set<std::string>& wanted, const std::string& mode) {
  if (wanted.empty() || wanted.count(mode) != 0) return true;
  const bool duel = mode == "1on1" || mode == "duel";
  const bool team = mode == "team" || mode.find("on") != std::string::npos;
  return (duel && (wanted.count("duel") != 0 || wanted.count("1on1") != 0)) ||
         (team && !duel && wanted.count("team") != 0);
}

// Whether a recording of the game folder `game` is one `--games` and `--skip-games` let in: in
// `--games` when it is given, and not in `--skip-games`. A recording that does not say its folder
// ("") passes `--skip-games` alone.
bool game_wanted(const std::set<std::string>& only, const std::set<std::string>& skip,
                 const std::string& game) {
  if (!only.empty() && only.count(game) == 0) return false;
  return skip.count(game) == 0;
}

// A `--modes` word: `1on1`, `<n>on<n>`, `ffa`, or `duel` and `team`.
bool mode_word(const std::string& m) {
  if (m == "duel" || m == "team" || m == "ffa" || m == "solo") return true;
  const size_t on = m.find("on");
  return on != std::string::npos && on > 0 && m.substr(0, on) == m.substr(on + 2) &&
         m.find_first_not_of("0123456789", 0) == on && std::atoi(m.c_str()) > 0;
}

// One recording's samples: a client recording's player, or every player of a QuakeWorld server's
// own recording (a .ged with its commands track, client/demos/ged_rows.hpp). `mode` as `mode_of`
// says; `game` the game folder the server ran (`fortress`, `ctf`, `arena`; `qw` for deathmatch on
// most servers), lower case, "" when the recording does not say. A multiview recording's players go
// to `multiview` (their keys guessed later, by the keys model: `guess_tracks`); with no `multiview`
// it is refused. `locs` gives a map's place names (`Maps::locs`) to find the places mates name.
bool tracks_of(std::vector<uint8_t> bytes, std::vector<cl::RowTrack>& tracks, std::string& mode,
               std::string& game, std::string& error, std::vector<cl::MvTrack>* multiview = nullptr,
               const cl::RowLocs& locs = {}) {
  game.clear();
  ge::replay::StreamReader r;
  ge::replay::CommandLayout layout;
  std::string ignored;
  if (ge::replay::read_stream_header(bytes, r, ignored) &&
      ge::replay::commands_layout(r.header.meta, layout) && layout.by == "server") {
    cl::GedRowRead read;
    const cl::GedRowGame g{&shooters_edge::net::qw_game(), shooters_edge::net::qw_watch_place(),
                           32};
    if (!cl::ged_row_tracks(bytes, g, read, error)) {
      error = "a server's recording that does not read as QuakeWorld's: " + error;
      return false;
    }
    for (cl::GedPlayerTrack& p : read.players) tracks.push_back(std::move(p.track));
    mode = read.players.size() <= 2 ? "1on1" : "ffa";
    return true;
  }
  cl::Demo demo;
  if (!cl::open_demo(std::move(bytes), demo, error)) {
    error = "not a recording: " + error;
    return false;
  }
  if (demo.state.format == cl::DemoFormat::multiview) {
    if (multiview == nullptr) {
      error =
          "a multiview recording holds no commands: its players' keys are guessed by a keys "
          "model (pass --keys=<model>, secli bots keys trains one)";
      return false;
    }
    mode = mode_of(demo, game);
    return cl::mvd_tracks(demo, *multiview, error);
  }
  if (demo.state.format != cl::DemoFormat::client) {
    error =
        "neither a client recording, a server's own recording with its commands track nor a "
        "multiview recording (only those give players' keys)";
    return false;
  }
  mode = mode_of(demo, game);
  cl::RowRead read;
  if (!cl::demo_row_tracks(demo, read, error, locs)) return false;
  tracks = std::move(read.tracks);
  return true;
}

// A map's world, kept for every track of it.
struct LoadedMap {
  ge::bsp::Map map;
  sh::BspWorld bsp;
  sh::MoveWorld world;
};

struct Maps {
  const gc::Ctx& ctx;
  cl::SearchPath files;
  bool opened = false;
  std::string open_error;
  std::map<std::string, std::unique_ptr<LoadedMap>> loaded;
  std::map<std::string, std::string> failed;
  // `--map-dirs`: folders searched, with their subfolders, for a map the install lacks: its
  // `.bsp`, or an archive or packing of any kind the engine reads named for it (`<name>.pak`,
  // `.pk3`, `.zip`, `.7z`, `.rar`, `.lzh`, `.tar.gz`, `.bsp.gz` ...: vfs/map_pack.hpp's endings),
  // indexed by the files' names alone, once, on the first map missing. A name found twice: the
  // first in path order, a loose .bsp before an archive.
  bool indexed = false;
  std::map<std::string, fs::path> elsewhere;

  void index_dirs() {
    indexed = true;
    std::vector<fs::path> found;
    std::stringstream list(ctx.flag("map-dirs"));
    for (std::string dir; std::getline(list, dir, ',');) {
      if (dir.empty()) continue;
      std::error_code ec;
      for (auto it = fs::recursive_directory_iterator(
               dir, fs::directory_options::follow_directory_symlink, ec);
           !ec && it != fs::recursive_directory_iterator(); it.increment(ec))
        if (it->is_regular_file(ec)) found.push_back(it->path());
    }
    std::sort(found.begin(), found.end());
    for (const fs::path& f : found) {
      const std::string file = f.filename().string();
      const bool bsp = lower(f.extension().string()) == ".bsp";
      std::string stem = bsp ? f.stem().string() : std::string(ge::vfs::map_pack_stem(file));
      if (stem.empty()) continue;
      if (lower(fs::path(stem).extension().string()) == ".bsp")  // `<name>.bsp.gz`
        stem = fs::path(stem).stem().string();
      const auto [it, added] = elsewhere.emplace(lower(stem), f);
      if (!added && bsp && lower(it->second.extension().string()) != ".bsp") it->second = f;
    }
  }

  // The map `name` out of `--map-dirs` (empty: not there).
  std::vector<uint8_t> from_dirs(const std::string& name) {
    if (!ctx.has("map-dirs")) return {};
    if (!indexed) index_dirs();
    const auto it = elsewhere.find(name);
    std::vector<uint8_t> bytes;
    if (it == elsewhere.end() || !read_bytes(it->second, bytes)) return {};
    if (lower(it->second.extension().string()) == ".bsp") return bytes;
    // A map pack (the map pathed from the game folder) mounted the way the game mounts one ...
    const std::string map_file = "maps/" + name + ".bsp";
    ge::vfs::SearchPath pack;
    std::string error;
    std::vector<uint8_t> out;
    if (ge::vfs::open_map_pack(it->second.string(), bytes, map_file, &pack, &error)) {
      const ge::vfs::FileRef* f = ge::vfs::find(pack, map_file);
      if (f != nullptr && ge::vfs::read(pack, *f, &out, &error)) return out;
    }
    // ... else the one `<name>.bsp` anywhere in it, through every layer the engine peels.
    const std::string want = name + ".bsp";
    ge::vfs::Unpacked one;
    const auto pick = [&](std::string_view entry) {
      const std::string e = lower(std::string(entry));
      return e == want || (e.size() > want.size() && e.ends_with("/" + want));
    };
    if (ge::vfs::unpack_one(std::move(bytes), one, error, pick)) return std::move(one.bytes);
    return {};
  }

  // A map's place names, for the places mates name: `<dir>/<name>.loc` in every `--locs` folder
  // holding one, together (a known file and one built of recordings' team lines fill each other's
  // gaps), else the install's own `locs/<name>.loc`. None: `out` stays empty.
  void locs(const std::string& name, sh::Locs& out) {
    std::stringstream dirs(ctx.flag("locs"));
    int points = 0;
    for (std::string dir; std::getline(dirs, dir, ',');) {
      std::vector<uint8_t> text;
      if (dir.empty() || !read_bytes(fs::path(dir) / (name + ".loc"), text)) continue;
      points += ge::classic::parse_locs(
          std::string_view(reinterpret_cast<const char*>(text.data()), text.size()), out);
    }
    if (points > 0) return;
    if (!opened) {
      opened = true;
      game_files(ctx, "q1", files, open_error);
    }
    if (open_error.empty()) ge::classic::content::open_locations(files, name, out);
  }
  cl::RowLocs row_locs() {
    return [this](const std::string& name, sh::Locs& out) { locs(name, out); };
  }

  const sh::MoveWorld* get(const std::string& name, std::string& error) {
    if (auto it = loaded.find(name); it != loaded.end()) return &it->second->world;
    if (auto it = failed.find(name); it != failed.end()) {
      error = it->second;
      return nullptr;
    }
    if (!opened) {
      opened = true;
      game_files(ctx, "q1", files, open_error);
    }
    std::vector<uint8_t> store;
    std::span<const uint8_t> bsp = open_error.empty()
                                       ? cl::find_file(files, "maps/" + name + ".bsp", store)
                                       : std::span<const uint8_t>();
    if (bsp.empty()) {
      store = from_dirs(name);
      bsp = store;
    }
    auto m = std::make_unique<LoadedMap>();
    if (bsp.empty() && !open_error.empty() && !ctx.has("map-dirs"))
      error = open_error;
    else if (bsp.empty())
      error = "the game's install holds no maps/" + name + ".bsp" +
              (ctx.has("map-dirs") ? std::string(", nor does --map-dirs")
                                   : std::string("; pass --map-dirs=<folder> holding it"));
    else if (ge::bsp::read_bsp(std::vector<uint8_t>(bsp.begin(), bsp.end()), &m->map, &error) &&
             sh::bsp_world(m->map, &m->bsp, &error)) {
      sb::map_world(m->bsp.models[0], m->world);
      return &loaded.emplace(name, std::move(m)).first->second->world;
    }
    failed[name] = error;
    return nullptr;
  }
};

// The keys model (`--keys`) and how sure a guess must be to make a row (`--keys-least`).
struct KeysGuess {
  sb::Net net;
  float least = 0.5f;
  sh::MoveSettings settings;
};

// A multiview recording's players' tracks, their keys guessed by the model, as row tracks; a track
// whose map is missing is left out with its reason in `error` (the rest still guessed).
void guess_tracks(Maps& maps, const KeysGuess& keys, const std::vector<cl::MvTrack>& multiview,
                  std::vector<cl::RowTrack>& tracks, std::string& error) {
  for (const cl::MvTrack& t : multiview) {
    std::string why;
    const sh::MoveWorld* world = maps.get(t.map, why);
    if (world == nullptr) {
      error = "its map " + t.map + ": " + why;
      continue;
    }
    cl::RowTrack row;
    if (cl::guess_track(*world, keys.settings, keys.net, t, row, why))
      tracks.push_back(std::move(row));
    else
      error = why;
  }
}

// A line of trained.tsv.
struct Entry {
  std::string key, map, mode, added, file;
  int64_t rows = 0;
  std::string game;  // the server's game folder ("": not said, or a line from before it was kept)
};

std::vector<Entry> read_trained(const fs::path& file) {
  std::vector<Entry> out;
  std::ifstream in(file);
  std::string line;
  while (std::getline(in, line)) {
    if (line.empty() || line[0] == '#') continue;
    std::stringstream s(line);
    Entry e;
    std::string rows;
    if (std::getline(s, e.key, '\t') && std::getline(s, e.map, '\t') &&
        std::getline(s, e.mode, '\t') && std::getline(s, rows, '\t') &&
        std::getline(s, e.added, '\t') && std::getline(s, e.file, '\t')) {
      std::getline(s, e.game);  // the last column, absent from older stores' lines
      e.rows = std::atoll(rows.c_str());
      out.push_back(std::move(e));
    }
  }
  return out;
}

bool append_lines(const fs::path& file, const std::string& head, const std::string& lines) {
  const bool fresh = !fs::exists(file);
  std::ofstream o(file, std::ios::app | std::ios::binary);
  if (fresh) o << head;
  o << lines;
  return static_cast<bool>(o);
}

// The store's last net (nets.tsv's last line) when it is still there and of this view: the net a
// run goes on from. "" when there is none.
std::string last_net(const fs::path& store) {
  std::ifstream in(store / "nets.tsv");
  std::string line, last;
  while (std::getline(in, line))
    if (!line.empty() && line[0] != '#') last = line;
  const size_t a = last.find('\t'), b = a == std::string::npos ? a : last.find('\t', a + 1);
  if (b == std::string::npos) return {};
  std::string file = last.substr(a + 1, b - a - 1);
  std::vector<uint8_t> bytes;
  sb::Net net;
  std::string error;
  if (!read_bytes(file, bytes) || !sb::read_net(bytes, net, error) ||
      net.view_version != sb::kNetViewVersion)
    return {};
  return file;
}

std::string utc(const char* format) {
  const std::time_t now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
  std::tm tm{};
#ifdef _WIN32
  gmtime_s(&tm, &now);
#else
  gmtime_r(&now, &tm);
#endif
  char text[32];
  std::strftime(text, sizeof text, format, &tm);
  return text;
}

// The trainer: `--trainer`, else the source tree's, looked for from the CLI's folder and the
// working folder upward.
fs::path find_trainer(const gc::Ctx& ctx) {
  if (ctx.has("trainer")) return ctx.flag("trainer");
  for (const fs::path& start : {fs::path(ctx.self_dir), fs::current_path()}) {
    std::error_code ec;
    for (fs::path p = fs::absolute(start, ec); !p.empty(); p = p.parent_path()) {
      if (fs::is_regular_file(p / kTrainer, ec)) return p / kTrainer;
      if (p == p.parent_path()) break;
    }
  }
  return {};
}

std::string quoted(const std::string& s) {
  std::string out = "\"";
  for (char c : s) {
    if (c == '"' || c == '\\' || c == '$' || c == '`') out += '\\';
    out += c;
  }
  return out + "\"";
}

constexpr const char* kArchivePrefix = "archive:";
constexpr const char* kStoreHead =
    "# the bots' training store (secli bots train): key\tmap\tmode\trows\tadded\tfile\tgame\n";

std::string line_of(const Entry& e) {
  return e.key + "\t" + e.map + "\t" + e.mode + "\t" + std::to_string(e.rows) + "\t" + e.added +
         "\t" + e.file + "\t" + e.game + "\n";
}

// A recording's line in the store: an archive file as `archive:<item>/<file>`, a member of an
// archive in the item as `<archive>!<member>`, a recording inside a fetched zip `<zip>#<entry>`
// after it; a web address as it is (`<url>#<entry>` for a zip's entry); a local one by its absolute
// path.
std::string label_of(const fs::path& f) {
  std::string s = f.generic_string();
  if (s.rfind(kArchivePrefix, 0) == 0 || url_source(s)) return s;
  std::error_code ec;
  return fs::absolute(f, ec).string();
}

// The recording a store line names out of fetched bytes (a zip's entry, or the bytes themselves).
bool recording_named(const std::string& file, const std::string& entry, std::vector<uint8_t> bytes,
                     std::vector<uint8_t>& out) {
  std::string error;
  std::vector<ArchiveRecording> inside;
  if (!recordings_in(file.substr(0, file.size() - (entry.empty() ? 0 : entry.size() + 1)),
                     std::move(bytes), inside, error))
    return false;
  for (ArchiveRecording& r : inside)
    if (r.name == file || (entry.empty() && inside.size() == 1)) {
      out = std::move(r.bytes);
      return true;
    }
  return false;
}

constexpr size_t kUrlMost = size_t{1} << 30;  // a web address's file, fetched whole into memory

// A store line's recording read again: from the archive or the web address it came from.
bool read_recording(const std::string& file, const ArchiveNet& net, std::vector<uint8_t>& out) {
  if (url_source(file)) {
    const size_t hash = file.rfind('#');
    const std::string url = hash == std::string::npos ? file : file.substr(0, hash);
    std::string error;
    std::vector<uint8_t> bytes;
    return archive_fetch(url, net, kUrlMost, bytes, error) &&
           recording_named(file, hash == std::string::npos ? "" : file.substr(hash + 1),
                           std::move(bytes), out);
  }
  if (file.rfind(kArchivePrefix, 0) != 0) return read_bytes(file, out);
  const std::string rest = file.substr(std::strlen(kArchivePrefix));
  const size_t slash = rest.find('/');
  if (slash == std::string::npos) return false;
  std::string path = rest.substr(slash + 1), entry;
  if (const size_t hash = path.rfind('#'); hash != std::string::npos) {
    entry = path.substr(hash + 1);
    path.resize(hash);
  }
  ArchiveFile a;
  a.name = path;
  if (const size_t bang = path.find('!'); bang != std::string::npos) {
    a.container = path.substr(0, bang);
    a.name = path.substr(bang + 1);
  }
  std::string error;
  std::vector<uint8_t> bytes;
  return archive_file(rest.substr(0, slash), a, net, bytes, error) &&
         recording_named(file, entry, std::move(bytes), out);
}

// An archive file's name in archive.tsv and the store's lines (after `archive:`).
std::string fetched_name(const std::string& item, const ArchiveFile& a) {
  return item + "/" + (a.container.empty() ? a.name : a.container + "!" + a.name);
}

struct MapCount {
  int recordings_new = 0, recordings_old = 0, drawn_old = 0;
  int64_t rows_new = 0, rows_old = 0;
};

int cmd_keys(gc::Ctx& ctx) {
  Maps maps{ctx, {}, false, {}, {}, {}, false, {}};
  const fs::path botml = find_trainer(ctx);
  const std::string trainer = ctx.has("trainer") ? ctx.flag("trainer")
                              : botml.empty()    ? std::string()
                                                 : (botml.parent_path() / "keys_train.py").string();
  return run_bots_keys(
      ctx, [&](const std::string& name, std::string& error) { return maps.get(name, error); },
      trainer);
}

int cmd_train(gc::Ctx& ctx) {
  if (ctx.words.empty())
    return gc::refuse(ctx, 2, "bots train takes recordings or folders of them",
                      "secli bots train demos/new --store=bottrain");
  std::string missing;
  std::vector<std::string> local_words, items, urls;
  for (const std::string& w : ctx.words)
    if (w.rfind(kArchivePrefix, 0) == 0)
      items.push_back(w.substr(std::strlen(kArchivePrefix)));
    else if (url_source(w))
      urls.push_back(w);
    else
      local_words.push_back(w);
  const std::vector<fs::path> files = gather(local_words, missing);
  if (!missing.empty())
    return gc::refuse(ctx, 1, "there is no file or folder " + missing,
                      "secli demos (lists the game folder's recordings)");
  const std::set<std::string> maps_only = list_flag(ctx, "maps"),
                              modes_only = list_flag(ctx, "modes"),
                              games_only = list_flag(ctx, "games"),
                              games_skip = list_flag(ctx, "skip-games");
  for (const std::string& m : modes_only)
    if (!mode_word(m))
      return gc::refuse(
          ctx, 2, "there is no mode " + m,
          "pass --modes=1on1,2on2,4on4,ffa (any of them; duel, team and solo as well)");
  const double share = std::clamp(std::atof(ctx.flag("old", "0.2").c_str()), 0.0, 1.0);
  const fs::path store = ctx.flag("store", "bottrain");
  const std::string version = "v" + std::to_string(sb::kNetViewVersion);
  const fs::path rows_root = store / "rows" / version;
  std::error_code ec;
  fs::create_directories(rows_root, ec);
  if (ec)
    return gc::refuse(ctx, 1, "the store " + store.string() + " cannot be made: " + ec.message(),
                      "pass --store=<a folder you may write>");

  const std::vector<Entry> trained = read_trained(store / "trained.tsv");
  std::set<std::string> known;
  for (const Entry& e : trained) known.insert(e.key);
  // Recordings read into rows by a run whose training did not finish: new to this run, not read
  // again (pending.tsv, the same lines as trained.tsv).
  const std::vector<Entry> pending = read_trained(store / "pending.tsv");
  // The archive's files already fetched, by "<item>/<name>" (a web address's by itself), so none is
  // fetched twice.
  std::set<std::string> fetched;
  {
    std::ifstream in(store / "archive.tsv");
    std::string line;
    while (std::getline(in, line))
      if (!line.empty() && line[0] != '#') fetched.insert(line.substr(0, line.find('\t')));
  }
  const ArchiveNet net = archive_net(ctx.flag("proxy"));
  struct Source {
    fs::path local;
    std::string item;
    ArchiveFile file;
    std::string url;             // a web address's file
    std::vector<uint8_t> bytes;  // already fetched (the address given was the file itself)
  };
  std::vector<Source> sources;
  sources.reserve(files.size());
  for (const fs::path& f : files) sources.push_back({f, {}, {}, {}, {}});
  for (const std::string& word : items) {  // <item> or <item>/<folder>
    const std::string item = word.substr(0, word.find('/'));
    const std::string folder = word.size() > item.size() ? word.substr(item.size() + 1) : "";
    std::vector<ArchiveFile> index;
    std::string error;
    if (!archive_index(item, net, index, error))
      return gc::refuse(
          ctx, 1,
          std::string("the archive item ").append(item).append(" cannot be read: ").append(error),
          "check the item's name on archive.org, or pass --proxy=<host:port>");
    size_t in_folder = 0;
    for (ArchiveFile& a : index) {
      if (!archive_in_folder(a, folder)) continue;
      in_folder++;
      if (fetched.count(fetched_name(item, a)) == 0)
        sources.push_back({{}, item, std::move(a), {}, {}});
    }
    if (in_folder == 0 && !folder.empty())
      return gc::refuse(ctx, 1,
                        std::string("the archive item ")
                            .append(item)
                            .append(" has no recordings under ")
                            .append(folder),
                        "check the folder's path on the item's archive.org page (case counts)");
  }
  for (const std::string& url : urls) {  // a recording, a zip of them, or a page of links
    if (fetched.count(url) != 0) continue;
    std::vector<uint8_t> body;
    std::string error;
    if (!archive_fetch(url, net, kUrlMost, body, error))
      return gc::refuse(
          ctx, 1,
          std::string("the address ").append(url).append(" cannot be fetched: ").append(error),
          "check the address in a browser, or pass --proxy=<host:port>");
    if (!looks_like_page(body)) {
      sources.push_back({{}, {}, {}, url, std::move(body)});
      continue;
    }
    const std::vector<std::string> links = page_links_of(
        std::string_view(reinterpret_cast<const char*>(body.data()), body.size()), url);
    if (links.empty())
      return gc::refuse(ctx, 1,
                        "the page " + url + " links to no recording (.qwd, .ged) or zip of them",
                        "give the address of a page that lists the files, or of a file itself");
    for (const std::string& link : links)
      if (fetched.count(link) == 0) sources.push_back({{}, {}, {}, link, {}});
  }
  const long long most = ctx.has("most") ? std::atoll(ctx.flag("most").c_str()) : -1;
  std::unique_ptr<KeysGuess> guess;
  if (ctx.has("keys")) {
    guess = std::make_unique<KeysGuess>();
    std::vector<uint8_t> bytes;
    std::string error;
    if (!read_bytes(ctx.flag("keys"), bytes) || !sb::read_net(bytes, guess->net, error) ||
        guess->net.view_version != cl::kKeysViewVersion)
      return gc::refuse(ctx, 1,
                        "--keys=" + ctx.flag("keys") + " is not a keys model of this build" +
                            (error.empty() ? std::string() : ": " + error),
                        "train one with secli bots keys <folder of games recorded both ways>");
    guess->least = static_cast<float>(std::atof(ctx.flag("keys-least", "0.5").c_str()));
  }
  const float least = guess ? guess->least : 0.0f;
  const cl::RowKnock knock{
      static_cast<float>(std::clamp(std::atof(ctx.flag("knock", "1").c_str()), 0.0, 1.0))};

  Maps maps{ctx, {}, false, {}, {}, {}, false, {}};
  std::map<std::string, MapCount> counts;
  std::vector<std::string> rows_files, skipped;
  std::vector<Entry> added;
  std::string skipped_text;
  size_t reached = 0;
  // Each recording's line as it is read, on stderr (the answer, and `--json`'s, stay on stdout), so
  // a run over hundreds of recordings shows where it is.
  const auto progress = [&](const fs::path& f, const std::string& what) {
    std::fprintf(stderr, "  [%zu/%zu] %s: %s\n", reached, sources.size(),
                 f.filename().string().c_str(), what.c_str());
    std::fflush(stderr);
  };
  const auto skip = [&](const fs::path& f, const std::string& why) {
    skipped.push_back(json_obj({{"file", json_str(f.string())}, {"why", json_str(why)}}));
    if (skipped.size() <= 20) skipped_text += "  skipped " + f.string() + ": " + why + "\n";
    progress(f, "skipped, " + why);
  };
  int already = 0, filtered = 0, fetched_now = 0, read_new = 0;
  std::set<std::string> seen;
  for (const Entry& e : pending) {
    known.insert(e.key);
    added.push_back(e);
    if (e.rows == 0) continue;
    rows_files.push_back((rows_root / e.map / (e.key + ".gerows")).string());
    counts[e.map].recordings_new++;
    counts[e.map].rows_new += e.rows;
  }
  for (Source& src : sources) {
    if (most >= 0 && read_new >= most) break;
    reached++;
    const bool web = !src.url.empty();
    const bool remote = !src.item.empty() || web;
    const std::string fetched_as = web      ? src.url
                                   : remote ? fetched_name(src.item, src.file)
                                            : std::string();
    const fs::path where = web      ? fs::path(src.url)
                           : remote ? fs::path(kArchivePrefix + fetched_as)
                                    : src.local;
    std::vector<uint8_t> fetched_bytes = std::move(src.bytes);
    std::string fetch_error;
    const bool got = !fetched_bytes.empty() ? true
                     : web    ? archive_fetch(src.url, net, kUrlMost, fetched_bytes, fetch_error)
                     : remote ? archive_file(src.item, src.file, net, fetched_bytes, fetch_error)
                              : read_bytes(where, fetched_bytes);
    if (!got) {
      skip(where, remote ? fetch_error : "cannot be read");
      continue;
    }
    std::vector<ArchiveRecording> inside;
    if (remote) {
      fetched_now++;
      if (!recordings_in(where.string(), std::move(fetched_bytes), inside, fetch_error)) {
        skip(where, fetch_error);
        continue;
      }
      std::string keys;
      for (const ArchiveRecording& r : inside) {
        if (!keys.empty()) keys += ',';
        keys += key_of(r.bytes);
      }
      append_lines(store / "archive.tsv", "# the archive's files fetched: item/name\tkeys\n",
                   std::string(fetched_as).append("\t").append(keys).append("\n"));
      if (inside.empty())
        skip(where, "holds no client recording (.qwd) or server recording (.ged)");
    } else {
      inside.push_back({where.string(), std::move(fetched_bytes)});
    }
    for (ArchiveRecording& rec : inside) {
      const fs::path f = rec.name;
      std::vector<uint8_t> bytes = std::move(rec.bytes);
      const std::string key = key_of(bytes);
      if (known.count(key) != 0 || !seen.insert(key).second) {
        already++;
        progress(f, "already in the store");
        continue;
      }
      read_new++;
      const auto began = std::chrono::steady_clock::now();
      std::string error, mode, game;
      std::vector<cl::RowTrack> tracks;
      std::vector<cl::MvTrack> multiview;
      if (!tracks_of(std::move(bytes), tracks, mode, game, error, guess ? &multiview : nullptr,
                     maps.row_locs())) {
        skip(f, error);
        continue;
      }
      if (!multiview.empty()) {
        guess_tracks(maps, *guess, multiview, tracks, error);
        if (tracks.empty()) {
          skip(f, error);
          continue;
        }
      }
      if (!mode_wanted(modes_only, mode)) {
        filtered++;
        progress(f, "left out, its mode is " + mode);
        continue;
      }
      if (!game_wanted(games_only, games_skip, game)) {
        filtered++;
        progress(f, "left out, its game folder is " + (game.empty() ? "unknown" : game));
        continue;
      }
      std::map<std::string, cl::RowSet> per_map;
      size_t first_new = added.size();
      bool kept = false;
      for (const cl::RowTrack& track : tracks) {
        const std::string map = lower(track.map);
        if (track.samples.empty() || (!maps_only.empty() && maps_only.count(map) == 0)) continue;
        kept = true;
        const sh::MoveWorld* world = maps.get(map, error);
        if (world == nullptr) {
          skip(f, std::string("its map ").append(map).append(": ").append(error));
          continue;
        }
        cl::rows_of_track(*world, track, per_map[map], least, knock);
      }
      if (!kept) {
        filtered++;
        progress(f, "left out, none of its maps is asked for");
      }
      for (const auto& [map, set] : per_map) {
        if (set.rows() == 0) {  // marked read, so it is not read again tomorrow
          added.push_back({key, map, mode, utc("%Y-%m-%d"), label_of(f), 0, game});
          continue;
        }
        const fs::path dir = rows_root / map, file = dir / (key + ".gerows");
        fs::create_directories(dir, ec);
        std::vector<uint8_t> out = cl::rows_header();
        cl::append_rows(set, out);
        std::ofstream o(file, std::ios::binary | std::ios::trunc);
        o.write(reinterpret_cast<const char*>(out.data()),
                static_cast<std::streamsize>(out.size()));
        if (!o)
          return gc::refuse(ctx, 1, "cannot write " + file.string(),
                            "free disk space in the store");
        rows_files.push_back(file.string());
        added.push_back({key, map, mode, utc("%Y-%m-%d"), label_of(f), set.rows(), game});
        counts[map].recordings_new++;
        counts[map].rows_new += set.rows();
      }
      for (const auto& [map, set] : per_map)
        progress(
            f,
            std::string(map)
                .append(" ")
                .append(mode)
                .append(", ")
                .append(std::to_string(set.rows()))
                .append(" rows (")
                .append(to_fixed(
                    std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count(),
                    1))
                .append(" s)"));
      // Kept as pending at once, so a run cut short (or a training that fails) reads it no more.
      std::string lines;
      for (size_t i = first_new; i < added.size(); ++i) lines += line_of(added[i]);
      if (!lines.empty() && !append_lines(store / "pending.tsv", kStoreHead, lines))
        return gc::refuse(ctx, 1, "cannot write " + (store / "pending.tsv").string(),
                          "pass --store=<a folder you may write>");
    }
  }

  // The old share: the store's lines drawn by the day (or `--seed`), each one's rows read again
  // from its recording when this view has none of it yet.
  const uint64_t seed =
      ctx.has("seed")
          ? std::strtoull(ctx.flag("seed").c_str(), nullptr, 10)
          : static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::hours>(
                                      std::chrono::system_clock::now().time_since_epoch())
                                      .count() /
                                  24);
  int lost = 0;
  for (const Entry& e : trained) {
    if (!maps_only.empty() && maps_only.count(e.map) == 0) continue;
    if (!mode_wanted(modes_only, e.mode)) continue;
    if (!game_wanted(games_only, games_skip, e.game)) continue;
    MapCount& c = counts[e.map];
    c.recordings_old++;
    if (e.rows == 0 || !drawn(e.key, e.map, seed, share)) continue;
    const fs::path file = rows_root / e.map / (e.key + ".gerows");
    if (!fs::is_regular_file(file, ec)) {
      std::vector<uint8_t> bytes;
      std::string error, mode, game;
      std::vector<cl::RowTrack> tracks;
      std::vector<cl::MvTrack> multiview;
      const bool opened = read_recording(e.file, net, bytes) &&
                          tracks_of(std::move(bytes), tracks, mode, game, error,
                                    guess ? &multiview : nullptr, maps.row_locs());
      if (opened && !multiview.empty()) guess_tracks(maps, *guess, multiview, tracks, error);
      const sh::MoveWorld* world = opened ? maps.get(e.map, error) : nullptr;
      if (world == nullptr) {
        lost++;
        continue;
      }
      cl::RowSet set;
      for (const cl::RowTrack& track : tracks)
        if (lower(track.map) == e.map) cl::rows_of_track(*world, track, set, least, knock);
      fs::create_directories(file.parent_path(), ec);
      std::vector<uint8_t> out = cl::rows_header();
      cl::append_rows(set, out);
      std::ofstream(file, std::ios::binary | std::ios::trunc)
          .write(reinterpret_cast<const char*>(out.data()),
                 static_cast<std::streamsize>(out.size()));
    }
    rows_files.push_back(file.string());
    c.drawn_old++;
    c.rows_old += e.rows;
  }

  // The trainer, over a list of the rows files.
  const bool train = !ctx.has("no-train") && !added.empty();
  const std::string stamp = utc("%Y%m%d-%H%M%S");
  const fs::path net_file = store / "nets" / (stamp + ".genet");
  const fs::path out = ctx.flag("out", (store / "bot.genet").string());
  int64_t rows_total = 0;
  for (const auto& [m, c] : counts) rows_total += c.rows_new + c.rows_old;
  if (train) {
    const fs::path trainer = find_trainer(ctx);
    if (trainer.empty())
      return gc::refuse(ctx, 1,
                        "the trainer (" + std::string(kTrainer) +
                            ") is not found beside this program or the working folder; the "
                            "rows are kept in the store",
                        "pass --trainer=<its path>, or run from the source tree");
    fs::create_directories(store / "nets", ec);
    const fs::path list = store / "nets" / (stamp + ".rows.txt");
    {
      std::ofstream l(list);
      for (const std::string& r : rows_files) l << fs::absolute(r, ec).string() << "\n";
    }
    std::string command = quoted(ctx.flag("python", "python3")) + " " + quoted(trainer.string()) +
                          " " + quoted("@" + list.string()) + " --out " + quoted(net_file.string());
    std::string from = ctx.has("fresh") ? std::string() : last_net(store);
    // A net goes on only at its own size: `--width` or `--depth` other than the last net's starts
    // a net of that size from nothing (the trainer would keep the last net's size and drop them).
    std::string resized;
    if (!from.empty()) {
      std::vector<uint8_t> bytes;
      sb::Net last;
      std::string error;
      if (read_bytes(from, bytes) && sb::read_net(bytes, last, error) && !last.layers.empty()) {
        const long long width = last.layers.front().outputs;
        const long long depth = static_cast<long long>(last.layers.size()) - 1;
        const long long want_width =
            ctx.has("width") ? std::atoll(ctx.flag("width").c_str()) : width;
        const long long want_depth =
            ctx.has("depth") ? std::atoll(ctx.flag("depth").c_str()) : depth;
        if (want_width != width || want_depth != depth) {
          resized = ", from nothing: the store's last net is " + std::to_string(width) +
                    " wide and " + std::to_string(depth) + " deep, this one " +
                    std::to_string(want_width) + " and " + std::to_string(want_depth);
          from.clear();
        }
      }
    }
    if (!from.empty()) command += " --init " + quoted(std::as_const(from));
    for (const char* f : {"epochs", "width", "depth", "device", "batch", "lr"})
      if (ctx.has(f)) command += std::string(" --") + f + " " + quoted(ctx.flag(f));
    std::fprintf(stderr, "training on %zu rows files (%lld rows)%s\n", rows_files.size(),
                 static_cast<long long>(rows_total),
                 !resized.empty() ? resized.c_str()
                 : from.empty()   ? ", from nothing"
                                  : (", going on from " + from).c_str());
    std::fflush(stdout);
    std::fflush(stderr);
    if (std::system(command.c_str()) != 0 || !fs::is_regular_file(net_file, ec))
      return gc::refuse(ctx, 1,
                        "the trainer failed (" + command +
                            "); the new recordings are not marked trained and their rows are kept",
                        "read the trainer's lines above, fix it and run the same command again");
    fs::copy_file(net_file, out, fs::copy_options::overwrite_existing, ec);
    if (ec)
      return gc::refuse(
          ctx, 1, "cannot write " + out.string() + ": " + ec.message(),
          "pass --out=<a path you may write>; the net is kept at " + net_file.string());
  }

  // The store's lines: the new recordings marked trained (only when the net was written, or with
  // --no-train), and the net's line.
  if (train || ctx.has("no-train")) {
    std::string lines;
    for (const Entry& e : added) lines += line_of(e);
    if (!append_lines(store / "trained.tsv", kStoreHead, lines))
      return gc::refuse(ctx, 1, "cannot write " + (store / "trained.tsv").string(),
                        "pass --store=<a folder you may write>");
    fs::remove(store / "pending.tsv", ec);
  }
  if (train) {
    int old_drawn = 0;
    for (const auto& [m, c] : counts) old_drawn += c.drawn_old;
    append_lines(store / "nets.tsv", "# when\tnet\tview\trows\tnew\told\n",
                 stamp + "\t" + net_file.string() + "\t" + version + "\t" +
                     std::to_string(rows_total) + "\t" + std::to_string(added.size()) + "\t" +
                     std::to_string(old_drawn) + "\n");
  }

  std::vector<std::string> map_rows;
  std::string text = "map\tnew\trows\tin store\tdrawn\trows\n";
  for (const auto& [m, c] : counts) {
    map_rows.push_back(json_obj({{"map", json_str(m)},
                                 {"new", json_num(c.recordings_new)},
                                 {"new_rows", json_num(c.rows_new)},
                                 {"stored", json_num(c.recordings_old)},
                                 {"drawn", json_num(c.drawn_old)},
                                 {"drawn_rows", json_num(c.rows_old)}}));
    text += m + "\t" + std::to_string(c.recordings_new) + "\t" + std::to_string(c.rows_new) + "\t" +
            std::to_string(c.recordings_old) + "\t" + std::to_string(c.drawn_old) + "\t" +
            std::to_string(c.rows_old) + "\n";
  }
  if (fetched_now > 0 || reached < sources.size())
    text += "  " + std::to_string(fetched_now) + " fetched from the web, " +
            std::to_string(sources.size() - reached) + " recordings wait for the next run\n";
  text += skipped_text;
  if (skipped.size() > 20) text += "  (" + std::to_string(skipped.size() - 20) + " more skipped)\n";
  if (lost > 0)
    text += "  " + std::to_string(lost) +
            " drawn recordings are gone from their folder and have no rows for this view\n";
  const std::string summary =
      added.empty()
          ? "nothing new to train on (" + std::to_string(already) + " already in the store, " +
                std::to_string(filtered) + " left out by --maps or --modes)"
          : std::to_string(added.size()) + " new recordings' maps, " + std::to_string(rows_total) +
                " rows with " + to_fixed(share * 100, 0) + "% of the old" +
                (train ? "; the net is " + out.string() : "; not trained (--no-train)");
  return gc::answer(
      ctx,
      json_obj({{"maps", json_arr(map_rows)},
                {"new", json_num(static_cast<long long>(added.size()))},
                {"already_trained", json_num(already)},
                {"left_out", json_num(filtered)},
                {"fetched", json_num(fetched_now)},
                {"waiting", json_num(static_cast<long long>(sources.size() - reached))},
                {"lost", json_num(lost)},
                {"rows", json_num(rows_total)},
                {"old_share", to_fixed(share, 2)},
                {"trained", ge::core::json_bool(train)},
                {"net", json_str(train ? out.string() : std::string())},
                {"kept_as", json_str(train ? net_file.string() : std::string())},
                {"skipped", json_arr(skipped)}}),
      text, summary,
      train ? "run sebot --net=" + out.string() + " (the bots move with it)"
            : "secli bots train <folder> --store=" + store.string());
}

}  // namespace

std::vector<gc::Command> bots_train_commands() {
  std::vector<gc::Command> out = {
      {"bots train", "<recording|folder|archive:item|url>...",
       "new recordings read into the bots' training store and the net trained again on them and "
       "a share of the older ones",
       "bots train demos/new --store=bottrain --old=0.2", "shooters_edge", cmd_train},
      {"bots keys", "<folder>...",
       "the keys model trained on games recorded both as a multiview and by their players, so "
       "bots train --keys reads every player of a multiview recording",
       "bots keys demos/paired --out=keys.genet", "shooters_edge", cmd_keys},
  };
  for (const gc::Command& c : bots_refine_commands()) out.push_back(c);
  return out;
}

std::vector<gc::CommandFlags> bots_train_flags() {
  std::vector<gc::CommandFlags> out = {
      {"bots train",
       {{"store", "<dir>", "the training store (default: bottrain)"},
        {"out", "<file.genet>", "where the net goes (default: <store>/bot.genet)"},
        {"old", "<share>", "the share of the store's older recordings trained again (default 0.2)"},
        {"maps", "<a,b>", "only these maps"},
        {"map-dirs", "<dir,dir>",
         "folders (and their subfolders) searched for a map the install lacks: <name>.bsp, or "
         "an archive named for it (.pak, .pk3, .zip, .7z, .rar, .lzh, .tar.gz, ...)"},
        {"locs", "<dir,dir>",
         "folders of <map>.loc place-name files, every one's file of a map read together, to "
         "find the places mates name in team lines (else the install's locs/)"},
        {"modes", "<1on1,2on2,4on4,ffa>", "only these modes (duel: 1on1, team: any team size)"},
        {"games", "<a,b>",
         "only recordings whose server ran one of these game folders (qw, team, kteams: "
         "deathmatch)"},
        {"skip-games", "<a,b>",
         "leave out recordings of these game folders (ctf, fortress, arena, frogbots ...)"},
        {"knock", "<share>",
         "the share of the rows that give one more, the player knocked off his way with the way "
         "back as the answer (default 1; 0: none)"},
        {"seed", "<n>", "draws the old share (default: the day's number)"},
        {"no-train", "", "the rows and the store's lines alone"},
        {"most", "<n>", "read at most this many new recordings this run (the rest wait)"},
        {"proxy", "<host:port>",
         "the web proxy for archive: items and web addresses (default: https_proxy)"},
        {"fresh", "", "train from nothing, not on from the store's last net"},
        {"trainer", "<file.py>", "the trainer (default: the source tree's)"},
        {"python", "<exe>", "the interpreter that runs it (default: python3)"},
        {"epochs", "<n>", "passed to the trainer"},
        {"width", "<n>", "passed to the trainer"},
        {"depth", "<n>", "passed to the trainer"},
        {"batch", "<n>", "passed to the trainer"},
        {"lr", "<rate>", "passed to the trainer"},
        {"device", "<auto|cpu|mps|cuda>", "passed to the trainer"},
        {"keys", "<model.genet>",
         "a keys model (bots keys): multiview recordings (.mvd) are read too, every player's "
         "keys guessed"},
        {"keys-least", "<odds>",
         "a guessed command makes a row only when the model is this sure (default 0.5)"}}},
      {"bots keys",
       {{"out", "<file.genet>", "where the keys model goes (default: keys.genet)"},
        {"rows", "<dir>", "the keys rows, a file a game (default: keys-rows)"},
        {"fresh", "", "read every game again, its rows file there or not"},
        {"every", "<n>", "keep every n-th stretch (default 2)"},
        {"most", "<n>", "read at most this many games"},
        {"held", "<share>", "the share of games held out and scored (default 0.2)"},
        {"all", "", "once scored, train the model on every game"},
        {"no-train", "", "the rows alone"},
        {"map-dirs", "<dir,dir>", "folders searched for a map the install lacks"},
        {"trainer", "<file.py>", "the keys trainer (default: the source tree's)"},
        {"python", "<exe>", "the interpreter that runs it (default: python3)"},
        {"epochs", "<n>", "passed to the trainer"},
        {"width", "<n>", "passed to the trainer"},
        {"depth", "<n>", "passed to the trainer"},
        {"batch", "<n>", "passed to the trainer"},
        {"lr", "<rate>", "passed to the trainer"},
        {"device", "<auto|cpu|mps|cuda>", "passed to the trainer"}}},
  };
  for (gc::CommandFlags& f : bots_refine_flags()) out.push_back(std::move(f));
  return out;
}

}  // namespace shooters_edge::cli
