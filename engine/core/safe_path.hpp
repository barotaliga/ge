// A FILE NAME THAT STAYS INSIDE ITS FOLDER. Any name a config, a server or a download hands the
// engine to read or write under a folder (`exec` and `cfg_save` from a cfg or a server's line, a
// recording's folder, a file a server offers) passes `stays_inside` first; the operator's own
// typed lines and command line may name any file (console.hpp's `operators_words`): no root
// (`/etc`, `\\host`), no drive (`C:`), no `..` part, with `/` and `\` both read as separators on
// every platform, so a name written for one system cannot climb out on another. An empty name and
// `.` parts are harmless and pass.
//
//   if (!core::stays_inside(name)) refuse: "name a file inside the game's folder";
//
// ge:summary A file name that cannot leave its folder: no root, no drive, no `..` part
// ge:keywords safe-path stays_inside path-traversal dot-dot climb absolute-path drive-letter
// ge:keywords relative-path file-name-check security
// ge:skill write-code
// ge:test tests/core_safe_path_test.cpp
#pragma once

#include <string_view>

namespace ge::core {

inline bool stays_inside(std::string_view name) {
  if (name.empty()) return true;
  if (name.front() == '/' || name.front() == '\\') return false;  // a root, or a share
  if (name.size() >= 2 && name[1] == ':') return false;           // a drive: C:, C:\x, C:x
  size_t from = 0;
  while (from <= name.size()) {
    size_t end = name.find_first_of("/\\", from);
    if (end == std::string_view::npos) end = name.size();
    if (name.substr(from, end - from) == "..") return false;
    from = end + 1;
  }
  return true;
}

}  // namespace ge::core
