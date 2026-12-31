// Return to Castle Wolfenstein's packs (rtcw_packs.hpp).
//
// ge:summary Return to Castle Wolfenstein's own packs by name, and a match's packs told
// ge:keywords rtcw packs stock-pack mp_bin read-counts told-packs
// ge:skill net gen3
// ge:test tests/rtcw_packs_test.cpp
#include "shooters_edge/games/rtcw/net/rtcw_packs.hpp"

#include <algorithm>
#include <cctype>
#include <iterator>

#include "vfs/search.hpp"

namespace shooters_edge::net {

namespace {

constexpr std::string_view kModules = "mp_bin";
constexpr char kLastDigit = '8';

std::string lowered(std::string_view name) {
  std::string low(name);
  std::ranges::transform(low, low.begin(), [](char c) { return char(std::tolower(uint8_t(c))); });
  return low;
}

}  // namespace

bool rtcw_stock_pack(std::string_view bare) {
  const std::string low = lowered(bare);
  std::string_view file = low;
  const std::string_view folder = ge::classic::kRtcwBaseFolder;
  if (!file.starts_with(folder)) return false;
  file.remove_prefix(folder.size());
  if (!file.starts_with('/')) return false;
  file.remove_prefix(1);
  if (file == kModules) return true;
  if (file.starts_with("mp_") || file.starts_with("sp_")) file.remove_prefix(3);
  return file.size() == 4 && file.starts_with("pak") && file[3] >= '0' && file[3] <= kLastDigit;
}

bool rtcw_pack_read_counts(std::string_view name) {
  constexpr std::string_view kOfEveryPack[] = {".menu",   ".arena", ".bot",   ".cfg",
                                               ".config", ".txt",   ".shader"};
  const std::string low = lowered(name);
  return low.find("levelshots") == std::string::npos &&
         std::ranges::none_of(kOfEveryPack,
                              [&low](std::string_view ending) { return low.ends_with(ending); });
}

bool rtcw_campaign_map(const ge::classic::content::SearchPath& files, std::string_view map) {
  constexpr std::string_view kShared = "pak0.pk3";
  const ge::vfs::FileRef* held = ge::vfs::find(files.vfs, "maps/" + std::string(map) + ".bsp");
  if (held == nullptr) return false;
  const std::string from = lowered(files.vfs.sources[held->source].path);
  return from.ends_with(kShared) &&
         (from.size() == kShared.size() || from[from.size() - kShared.size() - 1] == '/' ||
          from[from.size() - kShared.size() - 1] == '\\');
}

const ge::gen3::PackGame kRtcwPackGame{.server_program = "qagame_mp_x86.dll",
                                       .client_program = "cgame_mp_x86.dll",
                                       .menus_program = "ui_mp_x86.dll",
                                       .stock = &rtcw_stock_pack,
                                       .read_counts = &rtcw_pack_read_counts};

void rtcw_tell_packs(ToldPacks& told, const RtcwPacksNow& now,
                     const ge::classic::content::SearchPath& files, RtcwMpServerEnd& end,
                     std::vector<std::string>& said) {
  const std::string_view base = ge::classic::kRtcwBaseFolder;
  const std::vector<std::string> read{std::string(now.script)};
  gen3_tell_packs(
      told,
      {.game = kRtcwPackGame,
       .base = base,
       .folder = now.mod.empty() ? base : now.mod,
       .map = now.map,
       .read = read,
       .pure = now.pure,
       .sends = now.sends,
       .unchecked = "The game folder has no mp_bin.pk3 (the 1.41 update brings it), so "
                    "players' files are not checked. Set sv_pure 0 to say so yourself."},
      files, end.packs, said);
  end.pack_bytes = [&told, &files](std::string_view name) {
    return gen3_told_bytes(told, files, name);
  };
}

}  // namespace shooters_edge::net
