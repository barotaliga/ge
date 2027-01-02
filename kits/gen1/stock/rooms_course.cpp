// The course's rooms and its run (rooms_course.hpp).
//
// ge:summary The numbers of the rooms course, its run and its archive
// ge:keywords course rooms run trace changes archive pwad
// ge:skill gen1 labs
// ge:test tests/gen1_stock_rooms_test.cpp
#include "gen1/stock/rooms_course.hpp"

#include <algorithm>
#include <array>
#include <string_view>
#include <utility>

#include "gen1/fit.hpp"
#include "gen1/read_map.hpp"
#include "gen1/row_map.hpp"
#include "gen1/stock/rooms.hpp"
#include "gen1/write.hpp"

namespace ge::gen1 {

namespace {

constexpr int kPlayer = 1, kMark = 14;
constexpr uint32_t kAlways = kEasy | kMedium | kHard;

Thing thing(int x, int y, int degrees, int type) {
  return {from_units(x), from_units(y), degrees, type, kAlways};
}

Row empty_row() {
  Row row;
  row.wall = "STARTAN3";
  row.switch_wall = "SW1BRN1";
  row.floor_picture = "FLOOR4_8";
  row.ceiling_picture = "CEIL3_5";
  row.sky = "F_SKY1";
  return row;
}

int tag_for(Does does) { return does == Does::stairs ? 5 : does == Does::ring ? 4 : 1; }

// Kept as the original holds them: pictures in the course's archive by name and height.
int height_of(std::string_view picture) {
  constexpr std::array<std::pair<std::string_view, int>, 4> kHeights = {
      {{"", 72}, {"STEP1", 8}, {"STEP4", 16}, {"NUKE24", 24}}};
  for (const auto& [name, height] : kHeights)
    if (name == picture) return height;
  return 128;
}

struct Run {
  Play play;
  StockRooms rooms;
  sectors::Form seen;  // as it was told last
  std::vector<std::string> told;
  bool over = false;  // an exit ends the level, and the telling with it

  void tell(const std::string& what) {
    told.push_back(std::to_string(play.clock + 1) + " " + what);
  }
  const std::string& picture(int number) const {
    static const std::string kNone = "-";
    return number == sectors::kNoPicture ? kNone
                                         : play.level.map.form.pictures[size_t(number)].name;
  }
  template <class T, class Word>
  void compare(T& was, const T& now, const char* of, size_t index, const char* what, Word&& word) {
    if (was == now) return;
    was = now;
    tell(std::string(of) + " " + std::to_string(index) + " " + what + " " + word(now));
  }
  void tell_changes() {
    const sectors::Form& now = play.level.map.form;
    const auto raw = [](core::Fixed f) { return std::to_string(f.raw); };
    const auto number = [](int n) { return std::to_string(n); };
    const auto name = [&](int n) { return picture(n); };
    for (size_t i = 0; i < now.rooms.size(); i++) {
      sectors::Room& was = seen.rooms[i];
      const sectors::Room& is = now.rooms[i];
      compare(was.floor.height, is.floor.height, "room", i, "floor", raw);
      compare(was.ceiling.height, is.ceiling.height, "room", i, "ceiling", raw);
      compare(was.light, is.light, "room", i, "light", number);
      compare(was.kind, is.kind, "room", i, "kind", number);
      compare(was.floor.picture, is.floor.picture, "room", i, "floorpicture", name);
    }
    for (size_t i = 0; i < now.sides.size(); i++) {
      sectors::Side& was = seen.sides[i];
      const sectors::Side& is = now.sides[i];
      compare(was.upper, is.upper, "side", i, "top", name);
      compare(was.lower, is.lower, "side", i, "bottom", name);
      compare(was.middle, is.middle, "side", i, "middle", name);
      compare(was.shift_x, is.shift_x, "side", i, "xshift", raw);
    }
    for (size_t i = 0; i < now.lines.size(); i++)
      compare(seen.lines[i].kind, now.lines[i].kind, "line", i, "kind", number);
  }
};

Run& run_of(void* game) { return *static_cast<Run*>(game); }

// The player can not be harmed here; the blood is drawn for all the same.
bool squeezed(void*, Play& play, Body& body, bool harms) {
  if (!body.is(kShootable)) return true;
  constexpr int kBloodChances = 5;
  if (harms && (play.clock & 3) == 0)
    for (int i = 0; i < kBloodChances; i++) play.chance.play();
  return false;
}

void hear(void* game, std::string_view name, const SoundPlace& from) {
  Run& run = run_of(game);
  std::string word(name.substr(2));
  for (char& c : word) c = char(c >= 'A' && c <= 'Z' ? c + 32 : c);
  word = "sound " + word;
  const bool nowhere = from.at.x.raw == 0 && from.at.y.raw == 0;  // a switch on its way back
  if (from.placed && !nowhere)
    word += " " + std::to_string(from.at.x.raw) + " " + std::to_string(from.at.y.raw);
  run.tell(word);
}

void set_hooks(Run& run) {
  RoomHooks& on = run.rooms.hooks;
  on.game = &run;
  on.sound = hear;
  on.has_key = [](void*, const Body&, Key) { return true; };
  on.exit = [](void* game, bool secret) {
    run_of(game).over = true;
    run_of(game).tell(secret ? "exit secret" : "exit normal");
  };
  on.fog = [](void* game, Fixed x, Fixed y, Fixed) {
    run_of(game).play.chance.play();
    hear(game, "DSTELEPT", {true, {x, y}});
  };
  run.play.hooks.squeezed = squeezed;
}

void place_things(Run& run) {
  for (const Thing& t : run.play.level.map.things) {
    Body body;
    body.x = t.x;
    body.y = t.y;
    body.kind = t.type;
    body.facing = thing_turn(t);
    body.radius = from_units(t.type == kPlayer ? 16 : 20);
    body.height = from_units(t.type == kPlayer ? 56 : 16);
    body.flags = t.type == kPlayer ? kSolid | kShootable | kTakes | kFallsOff : kOffGrid;
    if (t.type == kPlayer) body.player = 0;
    Body& added = add_body(run.play.level, body);
    added.z = added.floor;
    run.play.turns.push_back({kBodyTurn, added.self});
    run.play.chance.play();
  }
}

Body& player_of(Run& run) {
  for (Body& body : run.play.level.bodies)
    if (body.player == 0) return body;
  return run.play.level.bodies.front();
}

void act_on(Run& run, int line) {
  const int kind = run.play.level.line(line).kind;
  const SetOff how = line_row(kind).set_off;
  Body& player = player_of(run);
  if (how == SetOff::crossed) cross_line(run.rooms, line, false, player);
  if (how == SetOff::shot) shoot_line(run.rooms, line, player);
  if (how == SetOff::used || how == SetOff::hand) use_line(run.rooms, line, false, player);
}

}  // namespace

Map rooms_course(CourseStart start) {
  Row row = empty_row();
  const bool open = start == CourseStart::in_doorway;
  row.rooms = {
      {.width = 1216, .ceiling = 192},
      {.width = 64, .ceiling = open ? 120 : 0, .light = 144, .tag = 3},
      {.width = 64, .floor = 16, .ceiling = 136, .light = 96, .floor_picture = "FLOOR5_1"},
      {.floor = 32, .ceiling = 128, .light = 128, .tag = 1, .step = "STEP1"},
      {.floor = 72, .ceiling = 160, .light = 208, .floor_picture = "FLOOR5_2", .step = "STEP4"},
      {.floor = -24, .ceiling = 96, .light = 64, .kind = 7, .floor_picture = "FLOOR5_3"},
      {.floor = 40, .ceiling = open ? 120 : 40, .light = 176, .tag = 1, .step = "NUKE24"},
      {.floor = 56, .ceiling = 200, .light = 255, .floor_picture = "FLOOR5_2"},
      {.width = 64, .ceiling = 200, .tag = 5, .floor_picture = "FLAT1"},
      {.width = 64, .ceiling = 200, .floor_picture = "FLAT1"},
      {.width = 64, .ceiling = 200, .floor_picture = "FLAT1"},
      {.width = 64, .floor = 4, .ceiling = 200, .floor_picture = "FLAT1"},
      {.ceiling = 200, .floor_picture = "FLOOR5_1"},
      {.floor = 8, .ceiling = 120, .light = 32, .kind = 9, .tag = 1},
      {.floor = 48, .ceiling = 200, .kind = 5, .floor_picture = "FLOOR5_4"},
      {.floor = -16,
       .ceiling = 200,
       .kind = 7,
       .floor_picture = "FLOOR6_1",
       .front_is_before = false},
      {.floor = 40, .ceiling = 200, .tag = 4, .floor_picture = "FLOOR6_2"},
      {.floor = 24, .ceiling = 220},
  };
  std::vector<LineKind>& doors = row.rooms[1].joint;
  for (int kind = 1; kind <= 141; kind++) {
    const LineRow& line = line_row(kind);
    if (line.does == Does::nothing) continue;
    (line.set_off == SetOff::hand ? doors : row.south).push_back({kind, tag_for(line.does)});
  }
  while (doors.size() < 16) doors.push_back({});
  const int x = start == CourseStart::aside ? 600 : start == CourseStart::in_doorway ? 1248 : 1408;
  row.things = {thing(x, 128, 90, kPlayer), thing(2432, 128, 180, kMark)};
  return row_map(row);
}

Map room_kinds_course() {
  Row row = empty_row();
  row.rooms.push_back({.width = 256, .ceiling = 192, .light = 200});
  for (const int kind : {1, 2, 3, 4, 8, 10, 12, 13, 14, 17}) {
    const int light = 255 - 11 * kind;
    row.rooms.push_back({.ceiling = kind == 14 ? 0 : 128, .light = light, .kind = kind});
    row.rooms.push_back({.width = 64, .ceiling = 160, .light = 90 + 8 * kind});
  }
  // One with no darker room beside it blinks down to 0.
  row.rooms.push_back({.light = 32, .kind = 2});
  row.south = {{48, 0}};
  row.things = {thing(128, 128, 90, kPlayer)};
  return row_map(row);
}

int course_line(const Map& course, int kind) {
  const auto& lines = course.form.lines;
  for (size_t i = 0; i < lines.size(); i++)
    if (lines[i].kind == kind) return int(i);
  return kNone;
}

std::vector<std::string> run_rooms_course(const Map& course, const std::vector<CourseAct>& acts,
                                          int tics) {
  Run run;
  run.play = make_play(make_level(course));
  Play& play = run.play;
  sectors::Form& form = play.level.map.form;
  for (const sectors::PictureName& p : form.pictures)
    play.picture_heights.push_back(from_units(height_of(p.name)));
  for (const std::string_view ending : stock_switches()) {
    const auto number = [&](const char* begins) {
      return sectors::picture_number(&form, std::string(begins) + std::string(ending),
                                     sectors::PictureKind::wall);
    };
    const int out = number("SW1");
    play.switches.push_back({out, number("SW2")});
  }
  run.rooms.play = &play;
  set_hooks(run);
  place_things(run);
  start_rooms(run.rooms);
  run.seen = form;  // the level's own start is no change
  int chances = -1;
  for (; play.clock < tics && !run.over; play.clock++) {
    const size_t before = run.told.size();
    for (const CourseAct& act : acts)
      if (act.tic == play.clock) act_on(run, act.line);
    room_hurts(run.rooms, player_of(run));
    take_turns(play.turns, [&](const Actor& actor) {
      return actor.kind == kBodyTurn || act_room(play, actor);
    });
    end_rooms_tic(run.rooms);
    if (!run.over) {
      run.tell_changes();
      if (play.chance.play_place() != chances) {
        chances = play.chance.play_place();
        run.tell("chance " + std::to_string(chances));
      }
    }
    std::sort(run.told.begin() + int64_t(before), run.told.end());
  }
  return run.told;
}

CourseDigest digest_of(const std::vector<std::string>& told) {
  CourseDigest d{int(told.size()), 14695981039346656037ull};
  const auto add = [&](char c) { d.digest = (d.digest ^ uint8_t(c)) * 1099511628211ull; };
  for (const std::string& line : told) {
    for (const char c : line) add(c);
    add('\n');
  }
  return d;
}

std::vector<uint8_t> course_archive(const Map& course, const std::string& level) {
  const MapFixture lumps = write_map(course);
  std::vector<uint8_t> bytes, names;
  const auto word = [](std::vector<uint8_t>& to, size_t v) {
    for (int i = 0; i < 4; i++) to.push_back(uint8_t(v >> (8 * i)));
  };
  const auto entry = [&](std::string_view name, size_t at, size_t size) {
    word(names, at);
    word(names, size);
    for (size_t i = 0; i < 8; i++) names.push_back(i < name.size() ? uint8_t(name[i]) : 0);
  };
  constexpr size_t kHead = 12;
  entry(level, kHead, 0);
  for (size_t i = 0; i < lumps.size(); i++) {
    entry(kMapLumpNames[i], kHead + bytes.size(), lumps[i].size());
    bytes.insert(bytes.end(), lumps[i].begin(), lumps[i].end());
  }
  std::vector<uint8_t> archive = {'P', 'W', 'A', 'D'};
  word(archive, lumps.size() + 1);
  word(archive, kHead + bytes.size());
  archive.insert(archive.end(), bytes.begin(), bytes.end());
  archive.insert(archive.end(), names.begin(), names.end());
  return archive;
}

}  // namespace ge::gen1
