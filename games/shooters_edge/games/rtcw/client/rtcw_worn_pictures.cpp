// A worn weapon on the status bar (rtcw_worn_pictures.hpp).
//
// ge:summary Worn icons opened as files or wad lumps, and the count a worn weapon shows
// ge:keywords rtcw classic-remix worn-icon wad-picture palette
// ge:skill ui classic
// ge:test tests/rtcw_worn_things_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_worn_pictures.hpp"

#include <algorithm>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_worn_looks.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_player_entity.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_hands.hpp"
#include "vfs/wad.hpp"

namespace shooters_edge::client {

namespace {

namespace cc = ge::classic::content;
namespace gc = ge::classic;
constexpr std::string_view kWorn = "worn:";

std::optional<ge::ui::Image> lump_picture(const cc::SearchPath& files, std::string_view wad_name,
                                          std::string_view lump) {
  constexpr size_t kPalette = 768;
  constexpr uint8_t kClear = 255;
  std::vector<uint8_t> bytes_store, palette_store;
  const std::span<const uint8_t> bytes = cc::find_file(files, std::string(wad_name), bytes_store);
  const std::span<const uint8_t> palette = cc::game_palette(files, palette_store, cc::q1_profile());
  ge::vfs::Wad wad;
  std::string why;
  if (palette.size() < kPalette || bytes.empty() || !ge::vfs::read_wad(bytes, &wad, &why))
    return {};
  const ge::vfs::WadEntry* entry = ge::vfs::wad_find(wad, lump);
  ge::vfs::IndexedPicture picture;
  if (entry == nullptr || !ge::vfs::read_picture(ge::vfs::wad_lump(bytes, *entry), &picture, &why))
    return {};
  ge::ui::Image out;
  out.width = picture.width, out.height = picture.height;
  out.rgba.resize(picture.indices.size() * 4);
  for (size_t i = 0; i < picture.indices.size(); ++i) {
    std::copy_n(&palette[size_t{picture.indices[i]} * 3], 3, &out.rgba[i * 4]);
    out.rgba[i * 4 + 3] = picture.indices[i] == kClear ? 0 : 255;
  }
  return out;
}

}  // namespace

ge::gen3::OpenPicture rtcw_worn_pictures(std::shared_ptr<const cc::SearchPath> files,
                                         ge::gen3::OpenPicture own) {
  return [files = std::move(files),
          own = std::move(own)](const std::string& path) -> std::optional<ge::ui::Image> {
    std::string_view name = path;
    if (!name.starts_with(kWorn)) return own ? own(path) : std::nullopt;
    name.remove_prefix(kWorn.size());
    if (const size_t at = name.find(':'); at != std::string_view::npos)
      return lump_picture(*files, name.substr(0, at), name.substr(at + 1));
    std::optional<ge::assets::Image> read = cc::open_picture(*files, name);
    if (!read) return std::nullopt;
    ge::ui::Image out;
    out.width = read->width, out.height = read->height;
    out.rgba = std::move(read->rgba);
    return out;
  };
}

bool rtcw_worn_told(const RtcwDemoView& view, bool pictured, hud::RtcwHudWorn* out) {
  const gc::RtcwPlayerState& ps = view.player;
  const RtcwWornLook* look = rtcw_worn_look(view.worn, ps.weapon);
  if (look == nullptr || (ps.entity_flags & gc::kRtcwFlagMountedGun) != 0) return false;
  const gc::RtcwWornArm& arm = *gc::rtcw_worn_arm(view.worn, ps.weapon);
  out->rounds = arm.cost > 0 ? gc::rtcw_worn_rounds(ps, ps.weapon, view.release) : -1;
  out->icon = pictured && !look->icon.empty() ? std::string(kWorn) + look->icon : std::string();
  return true;
}

}  // namespace shooters_edge::client
