// A MAP'S CHART: the way through a campaign map written down, as a player who has learned it knows
// it: its buttons, keys and triggers in the order they are needed, the places to pass between them,
// and the way out. A text file a map (`bot/q1/ways/<map>.way`), one stop a line, the point in the
// map's own units, `#` to the line's end a remark:
//
//   button 744 168 -208     # the floor button behind the two doors
//   key -992 -2016 -64      # silver
//   trigger -672 192 536    # raises the stair
//   go 608 -2136 -296       # the ledge over the shaft
//   exit 1456 312 345
//
// The plan (way_through.hpp) takes the first stop not yet done as soon as a route leads to it,
// before anything else; the rest of the map (monsters, secrets) comes once the chart is walked, and
// the exit last. A map he comes through more than once names an exit for each visit, in order (the
// same one twice when he leaves by it twice), and the stops of each before it. A stop with no route
// yet is no stop at all: he plans as he would without a chart, and the log says which stop he is
// held up at.
//
// ge:summary A campaign map's chart: its buttons, keys, triggers, places and exit in order, as text
// ge:keywords way_chart chart waypoints waypoint-file campaign route buttons exit way-file
// ge:skill shooterbots bots
// ge:test tests/bot_way_chart_test.cpp
#pragma once

#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "bot/brain/way_through.hpp"

namespace ge::shooterbots {

// One line of a chart.
struct ChartStop {
  WayKind kind = WayKind::trigger;
  bool place = false;  // `go`: a point to pass, no thing of the map's
  sh::Vec3f at{};
  int line = 0;
};

// Reads a chart; a line it cannot read is left out and told in `faults` (its number, what is wrong
// and what a line looks like).
std::vector<ChartStop> way_chart_read(std::string_view text, std::vector<std::string>& faults);

// The chart's stops as steps of the plan (`WayThrough::chart`): each the step of its kind nearest
// its point, or a new one at the point itself (`go`, or a thing the plan holds no step for). After
// `way_init`.
void way_chart_apply(WayThrough& w, const Fighter& f, const MapNav& nav,
                     const std::vector<ChartStop>& stops);

// The chart of `map` in `game` ("q1", "q2") applied: the one compiled in (way_book.hpp), or with
// `from` a folder's `<map>.way` instead ("off": none). What is wrong with it goes to `w.log`.
void way_chart_load(WayThrough& w, const Fighter& f, const MapNav& nav, const std::string& game,
                    const std::string& map, const std::string& from);

// Whether every stop before this visit's way out is done, and the chart names that way out.
bool way_chart_over(const WayThrough& w);

// Whether the chart's way out, shut, is still waited for at `t` before the way back to a map he has
// played: its stops done and it not open yet (a door gone twenty seconds after the bombs, a tunnel
// the pumps drain, one the pilot found shut a moment ago; the Outlands and Waste 2 sent him back
// with the way on about to open), or a stop of it he can't get to for a moment (hangar2's button
// for the lift, lost to him in the middle of a drop: he was back at hangar1 at 208 s). Counted from
// the last thing he was busy with here. Called once a plan, `w.kind` the last one's.
bool way_out_waited(WayThrough& w, double t);

// The chart's stop to take now: the first not done, when a route leads there; -1 none.
// With no route there, the button of a door before it that shut again since, when `leads(step,
// node)` says that button's doors open lead to the stop (not given: they do).
// A button pressed before is passed over once a route leads to the stop past it, when `on(step,
// node)` says that route goes through none of the button's doors (not given: it does not).
int way_chart_step(WayThrough& w, const Fighter& f, double t,
                   const std::function<bool(int, int32_t)>& leads = nullptr,
                   const std::function<bool(int, int32_t)>& on = nullptr);

// Whether he is after the chart's next stop and the one past it is a thing to shoot (`shot`, by
// step) not done yet: a shot is needed there, so ammunition is fetched before this one.
bool way_chart_shoots_next(const WayThrough& w, const std::function<bool(int)>& shot);
// Whether any step of the way, on the chart or off it, is a thing to shoot (`shot`) not done yet:
// one that fires something, not a secret wall that is shot open itself (e4m8's, shells kept for it
// to the end of the map).
// One of two that fire the same name is done with the other (e4m8's pit has one on each side).
bool way_shoots_ahead(const WayThrough& w, const std::function<bool(int)>& shot);

// The chart's next stop has had no route for ten seconds that any door could open, and slime to the
// ankles lies in his reach that he has not waded yet (nav_breakout.hpp `nav_wade`): the way is
// through it, and it is waded now (`WayThrough::boxed`), not once the whole map is walked.
bool way_chart_wades(WayThrough& w, const Fighter& f, const MapNav& nav, int32_t from, double t);

// `st` as a chart's line, for the log of a run that found the way (its ways are written from it).
std::string way_chart_line(const Fighter& f, const WayStep& st);

}  // namespace ge::shooterbots
