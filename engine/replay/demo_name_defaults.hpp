// The default templates of a demo's name (demo_name.hpp), alone: what a settings struct needs
// without the file system's headers.
//
// ge:summary The default demo name templates, demo_name_pov and demo_name_multiview, alone
// ge:keywords demo-name demo-name-defaults demo_name_pov demo_name_multiview
// ge:skill replay
// ge:test tests/replay_demo_name_test.cpp
#pragma once

#include <string_view>

namespace ge::replay {

inline constexpr std::string_view kDemoNamePov = "{date}_{versus}_{map}_{mode}_pov-{player}";
inline constexpr std::string_view kDemoNameMultiview = "{date}_{versus}_{map}_{mode}_multiview";

}  // namespace ge::replay
