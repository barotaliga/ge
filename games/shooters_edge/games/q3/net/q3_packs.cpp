// Quake III Arena's part of the packs (q3_packs.hpp).
//
// ge:summary Quake III Arena's own packs and the reads that make a pack needed
// ge:keywords q3 packs stock pak0 missionpack levelshots read-counts
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_packs_test.cpp
#include "shooters_edge/games/q3/net/q3_packs.hpp"

#include <cctype>
#include <filesystem>
#include <string>

#include "shooters_edge/classic/content/profile.hpp"

namespace shooters_edge::net {

bool q3_stock_pack(std::string_view name) {
  const size_t slash = name.find('/');
  if (slash == name.npos) return false;
  std::string folder(name.substr(0, slash)), file(name.substr(slash + 1));
  for (char& c : folder) c = char(std::tolower(uint8_t(c)));
  for (char& c : file) c = char(std::tolower(uint8_t(c)));
  const bool base = folder == "baseq3", pack = folder == "missionpack";
  if (!base && !pack) return false;
  if (file.size() != 4 || file.compare(0, 3, "pak") != 0) return false;
  return file[3] >= '0' && file[3] <= (base ? '8' : '3');
}

bool q3_pack_read_counts(std::string_view name) {
  std::string low(name);
  for (char& c : low) c = char(std::tolower(uint8_t(c)));
  // Read out of every pack by every server and client alike, so no pack is needed for them.
  for (const std::string_view end :
       {".shader", ".txt", ".cfg", ".config", ".bot", ".arena", ".menu"})
    if (low.ends_with(end)) return false;
  return low.find("levelshots") == std::string::npos;
}

bool q3_team_arena_folder(std::string_view folder) {
  std::string path(folder);
  while (!path.empty() && (path.back() == '/' || path.back() == '\\')) path.pop_back();
  if (path.empty()) return false;
  const std::string leaf = std::filesystem::path(path).filename().string();
  const ge::classic::content::Profile* q3 = ge::classic::content::find_profile("q3");
  return q3 != nullptr && ge::classic::content::find_pack(*q3, leaf) != nullptr;
}

}  // namespace shooters_edge::net
