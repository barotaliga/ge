// WHERE THE SERVER'S RECORDINGS GO AND HOW MUCH THEY TAKE (docs/servers.md § Every match kept):
// every recording the dedicated server makes (`sv_autorecord`'s matches, `serverrecord`) is written
// to `sv_demo_dir` in the game's folder ("demos"), named `sv_demo_prefix` + its own name +
// `sv_demo_suffix` before the extension. Before one starts, a folder over `sv_demo_maxdirsize`
// kilobytes loses up to `sv_demo_clearold` of its oldest recordings (`.ged` and `.geds`, by the
// time each was last written); one still over is refused with what to change. A recording that
// grows past `sv_demo_maxsize` kilobytes is ended there, the file kept.
//
//   const DemoFolder f = demo_folder(server.config);
//   path dir;  if (!demo_dir(kept_dir(c, base), f, dir, said)) refuse;   // a name with .. refused
//   if (!demo_room(dir, f, said)) refuse;  else write demo_name(f, "<map>-<date>-<time>")
//   each write: if (demo_full(f, bytes_so_far)) end the recording
//
// ge:summary Where the server's recordings go: the folder, the name's prefix and suffix, the caps
// ge:keywords demo-folder sv_demo_dir sv_demo_prefix sv_demo_suffix sv_demo_maxsize
// ge:keywords sv_demo_maxdirsize sv_demo_clearold recordings-folder demo-cap clear-old
// ge:skill replay net
// ge:test tests/server_demo_folder_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>

#include "server/server.hpp"

namespace ge::server {

struct DemoFolder {
  std::string dir = "demos";
  std::string prefix, suffix;
  int64_t max_bytes = 0;      // 0: no limit
  int64_t max_dir_bytes = 0;  // 0: no limit
  int clear_old = 0;
};

// The server's settings as one folder's rules.
DemoFolder demo_folder(const ServerConfig& c);

// `game_dir`/`f.dir` into `out`. False with what to change in `said` when the setting climbs out of
// the game's folder (a `..` part) or names a root or a drive.
bool demo_dir(const std::filesystem::path& game_dir, const DemoFolder& f,
              std::filesystem::path& out, std::string& said);

// `stem` with the folder's prefix and suffix round it (the extension is the caller's).
std::string demo_name(const DemoFolder& f, std::string_view stem);

// Before a recording starts in `dir`: true when the folder is under its cap, after removing up to
// `clear_old` of its oldest recordings when it was over (each one removed named in `said`). False
// with what to change in `said` when it stays over.
bool demo_room(const std::filesystem::path& dir, const DemoFolder& f, std::string& said);

// True when a recording of `bytes` has passed the size cap and ends.
inline bool demo_full(const DemoFolder& f, size_t bytes) {
  return f.max_bytes > 0 && static_cast<int64_t>(bytes) > f.max_bytes;
}

}  // namespace ge::server
