// VIDEO.CFG IN THIS GAME: the engine's (`capture/video_cfg.hpp`: the demovideo_ cvars, the
// defaults and the order video.cfg is read in) with this game's look as the defaults put it back:
// `vid_classic 0`, the look's other `r_` cvars and every classic-enhance switch and its levels, the
// newer look whatever config.cfg chose for play. video.cfg is looked for in the game folder
// (the install's `-game` folder), then the current folder; `-demovideo` (demo_video.hpp) applies
// it, and its flags (`--resolution`, `--fps`, `--codec`) win over the cvars.
//
// ge:summary video.cfg in this game: the engine's video settings with the newer look as defaults
// ge:keywords video-cfg video_cfg demovideo newer-look modern enhance-defaults video-look
// ge:skill shooter replay console
// ge:test tests/shooters_edge_demo_caption_test.cpp
#pragma once

#include <filesystem>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

#include "capture/video_cfg.hpp"
#include "console/console.hpp"
#include "shooters_edge/classic/enhance_switches.hpp"

namespace shooters_edge::client {

using ge::capture::add_video_cvars;
using ge::capture::kVideoCfgFile;
using ge::capture::VideoSettings;

// The look's cvars besides the classic-enhance switches that video.cfg's defaults put back
// (app/look.hpp): the switches' levels and amounts among them.
inline constexpr std::string_view kVideoLookCvars[] = {"vid_classic",
                                                       "r_fx_lights",
                                                       "r_fx_lights_bold",
                                                       "r_fx_glow",
                                                       "r_bloom_strength",
                                                       "r_glow_strength",
                                                       "r_lava_glow",
                                                       "r_slime_glow",
                                                       "r_lava_bright",
                                                       "r_slime_fumes",
                                                       "r_fog_density",
                                                       "r_enhance",
                                                       "r_ao_radius",
                                                       "r_ao_strength",
                                                       "r_blood_amount",
                                                       "r_blood_gibs",
                                                       "r_blood_reflect",
                                                       "r_blood_time",
                                                       "r_bubbles_share",
                                                       "r_living",
                                                       "r_living_mood",
                                                       "r_living_bright",
                                                       "r_living_dark",
                                                       "r_living_shadows",
                                                       "r_raytrace",
                                                       "r_raytrace_half",
                                                       "r_raytrace_rays",
                                                       "r_reflections_strength",
                                                       "r_shadows_lights",
                                                       "r_shadows_live_quality",
                                                       "r_shadows_moving",
                                                       "r_skies_quality",
                                                       "r_water_quality",
                                                       "r_water_specks"};

// Those and every switch, in that order.
inline const ge::capture::VideoLook& video_look() {
  static const std::vector<std::string_view> names = [] {
    std::vector<std::string_view> n(std::begin(kVideoLookCvars), std::end(kVideoLookCvars));
    for (const ge::classic::SwitchSpec& s : ge::classic::switches()) n.push_back(s.id);
    return n;
  }();
  static const ge::capture::VideoLook look{names};
  return look;
}

// The built-in defaults as cfg text for this game's look.
inline std::string video_defaults(const ge::console::Cvars& cvars) {
  return ge::capture::video_defaults(cvars, video_look());
}

// The engine's order on `con` with this game's look; the path read, or "" when none.
inline std::filesystem::path apply_video_cfg(ge::console::Console& con,
                                             const std::vector<std::filesystem::path>& dirs,
                                             const std::vector<std::string>& plus) {
  return ge::capture::apply_video_cfg(con, video_look(), dirs, plus);
}

}  // namespace shooters_edge::client
