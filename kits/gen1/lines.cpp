// The search for a line to use, and what changes on walls (lines.hpp).
//
// ge:summary Walks the use path, changes and returns switch pictures, slides walls
// ge:keywords use path switch picture upper middle lower return sound slide
// ge:skill gen1
// ge:test tests/gen1_lines_test.cpp
#include "gen1/lines.hpp"

#include <array>

#include "gen1/path.hpp"
#include "gen1/sides.hpp"

namespace ge::gen1 {

namespace {

using sectors::Part;
using sectors::Side;

int picture_at(const Side& side, Part part) {
  if (part == Part::upper) return side.upper;
  return part == Part::lower ? side.lower : side.middle;
}

void show(Play& play, int line, Part part, int picture) {
  sectors::Form& form = play.level.map.form;
  sectors::set_side_picture(form, play.level.changes, form.lines[size_t(line)].front, part,
                            picture);
}

void click(Play& play, const SoundPlace& from) {
  if (play.hooks.clicked != nullptr) play.hooks.clicked(play.hooks.game, play, from);
}

SoundPlace press_sound(const Play& play) {
  if (play.pressed.empty() || play.pressed[0].count == 0) return {};
  return room_sound(play, play.level.line(play.pressed[0].line).front_room);
}

void keep_return(Play& play, const Pressed& pressed) {
  play.pressed.resize(size_t(kMostPressed));
  Pressed* free = nullptr;
  for (Pressed& p : play.pressed) {
    if (p.count != 0 && p.line == pressed.line) return;
    if (p.count == 0 && free == nullptr) free = &p;
  }
  if (free != nullptr) *free = pressed;
}

}  // namespace

Used use_ahead(Level& level, const Body& body) {
  const Corner from{body.x, body.y};
  const Corner to{body.x + Fixed{cosine(body.facing).raw * kUseRange},
                  body.y + Fixed{sine(body.facing).raw * kUseRange}};
  Used used;
  along_path(level, from, to, kPathLines, [&](const Ray&, const Crossing& c) {
    const Line& line = level.line(c.line);
    if (line.kind == 0) {
      if (opening_of(level, line).size() > Fixed{}) return true;
      used.what = Used::What::wall;
      return false;
    }
    used = {Used::What::line, c.line, left_of(ray_of(level.map.form, line), body.x, body.y)};
    return false;
  });
  return used;
}

bool press_switch(Play& play, int line, bool returns) {
  const Side& side = play.level.map.form.sides[size_t(play.level.line(line).front)];
  constexpr std::array kParts = {Part::upper, Part::middle, Part::lower};
  for (const SwitchPictures& pair : play.switches) {
    for (const auto& [shown, next] : {pair, SwitchPictures{pair.second, pair.first}}) {
      for (const Part part : kParts) {
        if (picture_at(side, part) != shown) continue;
        click(play, press_sound(play));
        show(play, line, part, next);
        if (returns) keep_return(play, {line, part, shown, kPressedTics});
        return true;
      }
    }
  }
  return false;
}

void return_switches(Play& play) {
  for (Pressed& p : play.pressed) {
    if (p.count == 0) continue;
    p.count--;
    if (p.count != 0) continue;
    show(play, p.line, p.part, p.picture);
    click(play, {true, {}});
  }
}

void slide_walls(Play& play, int kind) {
  sectors::Form& form = play.level.map.form;
  for (const int i : play.sliding) {
    const Line& line = form.lines[size_t(i)];
    if (line.kind != kind) continue;
    const Side& side = form.sides[size_t(line.front)];
    sectors::set_side_shift(form, play.level.changes, line.front, side.shift_x + from_units(1),
                            side.shift_y);
  }
}

}  // namespace ge::gen1
