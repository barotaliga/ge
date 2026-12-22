// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later): the sizes of the mode numbers.
// THE VIDEO MODES BY NUMBER the games of the third engine generation share: the sizes their
// `r_mode` picks among, in their order (the classic layer's mode settings read them:
// classic/video_modes.hpp). Mode 3, 640 by 480, is the default; -1 is the custom size, 1600 by 1024
// by default.
//
// ge:summary The third generation's video mode table: r_mode's sizes by number
// ge:keywords gen3 q3 video-mode r_mode mode-table modelist gen3-video-modes
// ge:skill classic
// ge:test tests/classic_video_modes_test.cpp
#pragma once

#include <array>

#include "shooters_edge/classic/video_modes.hpp"

namespace ge::classic {

inline constexpr std::array<ClassicMode, 12> kGen3VideoModes = {{{320, 240, {}},
                                                                 {400, 300, {}},
                                                                 {512, 384, {}},
                                                                 {640, 480, {}},
                                                                 {800, 600, {}},
                                                                 {960, 720, {}},
                                                                 {1024, 768, {}},
                                                                 {1152, 864, {}},
                                                                 {1280, 1024, {}},
                                                                 {1600, 1200, {}},
                                                                 {2048, 1536, {}},
                                                                 {856, 480, "wide"}}};

}  // namespace ge::classic
