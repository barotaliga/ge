// Return to Castle Wolfenstein's labs' files (rtcw_lab_files.hpp).
//
// ge:summary Return to Castle Wolfenstein labs' files: the packs of one release mounted
// ge:keywords rtcw lab packs mount single-player multiplayer
// ge:skill labs shooter
#include "shooters_edge/rtcw/labs/rtcw_lab_files.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <vector>

#include "shooters_edge/classic/content/profile.hpp"

namespace shooters_edge::labs {

namespace content = ge::classic::content;

bool rtcw_lab_files(const std::string& root, bool multiplayer, content::SearchPath& out,
                    std::string& error) {
  namespace fs = std::filesystem;
  if (!multiplayer) {
    const content::Profile* row = content::find_profile("rtcw");
    if (row == nullptr) {
      error = "this build has no rtcw content row";
      return false;
    }
    return content::open_game_dir(root, "", out, error, *row);
  }
  const fs::path base =
      fs::exists(fs::path(root) / "main") ? fs::path(root) / "main" : fs::path(root);
  std::vector<fs::path> packs;
  std::error_code ec;
  for (const fs::directory_entry& e : fs::directory_iterator(base, ec)) {
    const std::string name = e.path().filename().string();
    if (name == "pak0.pk3" || (name.rfind("mp_pak", 0) == 0 && e.path().extension() == ".pk3"))
      packs.push_back(e.path());
  }
  if (packs.empty()) {
    error = "no pak0.pk3 or mp_pak*.pk3 in " + base.string();
    return false;
  }
  std::sort(packs.begin(), packs.end());
  for (const fs::path& pack : packs) {
    std::ifstream in(pack, std::ios::binary);
    std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), {});
    if (!content::add_archive(out, pack.filename().string(), std::move(bytes), error)) return false;
  }
  return true;
}

}  // namespace shooters_edge::labs
