// THE PICTURES A RECORDING CARRIES, ON THE HUB (replay/pictures.hpp): each demo's row says which it
// has; `/d/{abc}/{sha256}-{n}.jpg` serves one, cached a year as the demo itself; the demo's page
// and its match's page show them. A picture is decoded here and encoded anew before anybody gets
// it: a demo may come from a stranger, and what a browser reads is this program's own JPEG.
//
// The closing scores' picture tells the result, so it stays folded until asked for, as the scores
// on the Demos page do.
//
// ge:summary The pictures inside the hub's demos: listed in the row, served as JPEG, on the pages
// ge:keywords hub demo pictures thumbnail screenshot jpeg moments result re-encode archive
// ge:skill net
// ge:test tests/hub_demo_pictures_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "hub/archive.hpp"

namespace ge::hub {

// What the recording's final words carry, as the row lists it.
std::vector<DemoPicture> demo_pictures(std::span<const uint8_t> file);

// The path of the row's picture `n` (from 0).
std::string picture_path(const DemoRow& r, size_t n);

// The answer for `name` (`{sha256}-{n}`, checked here): false when no such demo or picture is kept,
// or the picture does not decode.
bool picture_answer(const Archive& a, std::string_view name, Answer& out);

// The row's pictures for a page: the moments with their times, the scores' one folded. "" none.
std::string pictures_html(const DemoRow& r);

}  // namespace ge::hub
