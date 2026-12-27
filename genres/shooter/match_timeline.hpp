// A MATCH'S TIMELINE: each side's score as a line from the start to the end, the powers held as
// bars under it in a row a side, the highlights as ticks along its foot, the picked one's a line
// through it all.
//
// ge:summary A recording's scores over time as a graph, with powers and highlights marked
// ge:keywords timeline score-graph score-over-time powerups quad bars ticks seek match-graph
// ge:skill shooter ui
// ge:test tests/shooter_match_story_test.cpp
#pragma once

#include <string>

#include "shooter/match_story.hpp"
#include "ui/draw.hpp"

namespace ge::shooter {

// A side's colour in the graph: a team named after a colour has it, else by its place.
ge::ui::Color side_color(const MatchStory& s, size_t side);

// Is there anything to draw: two readings of the score at the least.
bool has_timeline(const MatchStory& s);

// `lit_s`: the picked highlight; below 0 none. `unit`: a thin line's width, px.
void draw_timeline(ge::ui::DrawList& list, const ge::ui::Rect& box, const MatchStory& s,
                   double lit_s, float unit);

}  // namespace ge::shooter
