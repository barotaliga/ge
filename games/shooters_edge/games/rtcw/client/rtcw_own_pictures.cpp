// Our own things in the place of the HUD's pictures (rtcw_own_pictures.hpp).
//
// ge:summary A HUD picture's file name to a thing of ours, drawn in the size of the packs' own
// ge:keywords rtcw rtcw_own_pictures own_icon weapon-wheel picture-size
// ge:skill classic ui
// ge:test tests/rtcw_own_things_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_own_pictures.hpp"

#include <algorithm>
#include <optional>
#include <string>
#include <utility>

#include "shooters_edge/classic/own_icons.hpp"

namespace shooters_edge::client {

std::string_view rtcw_own_pictured(std::string_view path) {
  std::string name(path.substr(0, path.rfind('.')));
  std::ranges::transform(name, name.begin(),
                         [](char c) { return c >= 'A' && c <= 'Z' ? char(c + 'a' - 'A') : c; });
  constexpr std::string_view kChosen = "_select";
  if (name.ends_with(kChosen)) name.resize(name.size() - kChosen.size());
  return ge::classic::own_icon_of("rtcw", name);
}

ge::gen3::OpenPicture rtcw_own_pictures(ge::gen3::OpenPicture own) {
  return [own = std::move(own)](const std::string& path) -> std::optional<ge::ui::Image> {
    std::optional<ge::ui::Image> theirs = own ? own(path) : std::nullopt;
    const std::string_view thing = rtcw_own_pictured(path);
    if (thing.empty()) return theirs;
    constexpr int kFine = 128;  // texels high: twice the packs' own
    const bool wide = theirs && theirs->width >= theirs->height * 2;
    ge::ui::Image ours = ge::classic::own_icon(thing, wide ? kFine * 2 : kFine, kFine);
    return ours.empty() ? theirs : std::optional(std::move(ours));
  };
}

}  // namespace shooters_edge::client
