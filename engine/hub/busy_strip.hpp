// WHAT THE HUB IS BUSY WITH, on its pages: the jobs that run in the background (core/busy.hpp: a
// game's textures being made finer, demos being read), each a line of words with a bar, above
// every page's foot while one runs. A page with nothing running holds no trace of it.
//
//   GET /busy   the rows alone, as HTML (empty: nothing runs)
//
// The strip asks for that every few seconds while the page is in view and goes away with the last
// job. A page with the game on it (a Finer pictures button) watches from the start, since opening
// it is what sets the work off.
//
// ge:summary The strip on the hub's pages that says what it does in the background, with a bar
// ge:keywords hub busy strip background job progress upscaling bar pages busy_answer show_busy
// ge:skill net
// ge:test tests/hub_finer_test.cpp
#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "core/busy.hpp"
#include "hub/api.hpp"

namespace ge::hub {

// The rows as HTML; "" for none.
std::string busy_rows_html(const std::vector<core::BusyRow>& rows);
// A finished page given the strip above its foot, when there are rows or it holds the game.
void show_busy(Answer& page, const std::vector<core::BusyRow>& rows);
// `/busy` answered into `out`; false for any other path.
bool busy_answer(std::string_view path, const std::vector<core::BusyRow>& rows, Answer& out);
// The jobs a visitor is told of: those that have run for a second.
std::vector<core::BusyRow> shown_jobs();

}  // namespace ge::hub
