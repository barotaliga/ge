// A COURSE FOR THE ROOMS: a small map with a line of every kind and rooms for each to move, and
// a run of it that writes down everything that changes, tic by tic. The same map, as an added
// archive, runs in the original game, whose own changes are kept as a digest for each line kind
// (tests/golden/gen1_stock_rooms.txt).
//
// The places a player starts in make three courses of it: out of the way, under the ceiling that
// the orders move, and in a doorway.
//
// ge:summary A map with every line kind, and a run of it told change by change
// ge:keywords course line-kinds rooms trace changes digest original comparison
// ge:keywords rooms_course run_rooms_course course_line course_archive
// ge:skill gen1 labs
// ge:test tests/gen1_stock_rooms_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "gen1/map.hpp"

namespace ge::gen1 {

enum class CourseStart : uint8_t { aside, under_ceiling, in_doorway };
inline constexpr int kCourseStarts = 3;

Map rooms_course(CourseStart start);
// The course whose rooms have a kind each, from the level's start.
Map room_kinds_course();

// The line of a kind in the course.
int course_line(const Map& course, int kind);

// What is done to the line, and after how many tics.
struct CourseAct {
  int tic = 35;
  int line = 0;
};

// Plays it for `tics`, or to an exit, and returns a line for each change, sorted within a tic:
// "36 room 3 floor 2031616".
std::vector<std::string> run_rooms_course(const Map& course, const std::vector<CourseAct>& acts,
                                          int tics);

// What a run told, in short, as it is kept of the original's.
struct CourseDigest {
  int lines = 0;
  uint64_t digest = 0;  // 64 bit FNV-1a over the lines, each with its line end
  friend bool operator==(const CourseDigest&, const CourseDigest&) = default;
};
CourseDigest digest_of(const std::vector<std::string>& told);

// The course as an archive to add to the game, for the original to run.
std::vector<uint8_t> course_archive(const Map& course, const std::string& level);

}  // namespace ge::gen1
