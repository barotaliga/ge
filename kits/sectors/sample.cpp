// The loop builder and the made-up level (sample.hpp).
//
// ge:summary Builds a form from loops of corners; the made-up level's numbers
// ge:keywords sample loops builder join edge back-side
// ge:skill sectors testing
// ge:test tests/sectors_form_test.cpp
#include "sectors/sample.hpp"

namespace ge::sectors {

namespace {

Fixed units(int n) { return core::fixed_of(n, core::Over::wrap); }

int corner_at(Form& form, const std::array<int, 2>& at) {
  const Corner c{units(at[0]), units(at[1])};
  for (size_t i = 0; i < form.corners.size(); i++)
    if (form.corners[i].x == c.x && form.corners[i].y == c.y) return int(i);
  form.corners.push_back(c);
  return int(form.corners.size()) - 1;
}

Line* line_between(Form& form, int from, int to) {
  for (Line& l : form.lines)
    if (l.from == from && l.to == to && l.back == kNone) return &l;
  return nullptr;
}

Side steps(int room, const LoopPictures& p) {
  Side side;
  side.upper = p.over;
  side.lower = p.under;
  side.room = room;
  return side;
}

Room room(int floor, int ceiling, int floor_picture, int ceiling_picture, int light) {
  Room r;
  r.floor.height = units(floor);
  r.floor.picture = floor_picture;
  r.ceiling.height = units(ceiling);
  r.ceiling.picture = ceiling_picture;
  r.light = light;
  return r;
}

}  // namespace

void add_loop(Form* form, int room, std::span<const std::array<int, 2>> corners,
              const LoopPictures& pictures) {
  for (size_t i = 0; i < corners.size(); i++) {
    const int from = corner_at(*form, corners[i]);
    const int to = corner_at(*form, corners[(i + 1) % corners.size()]);
    const int side = int(form->sides.size());
    if (Line* other = line_between(*form, to, from)) {
      Side& front = form->sides[size_t(other->front)];
      front.middle = kNoPicture;
      other->back = side;
      other->flags = kTwoSided;
      other->upper = {Edge::back_ceiling, true};
      other->lower = {Edge::back_floor, false};
      other->middle = {Edge::lower_ceiling, false};
      form->sides.push_back(steps(room, pictures));
      continue;
    }
    Line line;
    line.from = from;
    line.to = to;
    line.flags = kBlocks;
    line.front = side;
    Side wall = steps(room, pictures);
    wall.middle = pictures.wall;
    form->sides.push_back(wall);
    form->lines.push_back(line);
  }
}

Form sample_form() {
  Form form;
  const int brick = picture_number(&form, "BRICK", PictureKind::wall);
  const int metal = picture_number(&form, "METAL", PictureKind::wall);
  const int stone = picture_number(&form, "STONE", PictureKind::floor);
  const int grass = picture_number(&form, "GRASS", PictureKind::floor);
  form.sky = picture_number(&form, "SKY", PictureKind::floor);
  form.rooms = {room(0, 192, stone, stone, 176), room(64, 192, stone, stone, 224),
                room(0, 0, stone, stone, 128), room(-24, 256, grass, form.sky, 255)};
  using At = std::array<int, 2>;
  const LoopPictures hall{brick, brick, brick}, steel{metal, metal, metal};
  add_loop(&form, kHall,
           std::array<At, 10>{{{0, 0},
                               {0, 384},
                               {320, 384},
                               {320, 256},
                               {448, 256},
                               {448, 384},
                               {512, 384},
                               {512, 256},
                               {512, 128},
                               {512, 0}}},
           hall);
  add_loop(&form, kHall, std::array<At, 4>{{{192, 128}, {256, 128}, {256, 192}, {192, 192}}},
           steel);
  add_loop(&form, kLift, std::array<At, 4>{{{320, 256}, {320, 384}, {448, 384}, {448, 256}}},
           steel);
  add_loop(&form, kDoor, std::array<At, 4>{{{512, 128}, {512, 256}, {544, 256}, {544, 128}}},
           steel);
  add_loop(&form, kYard,
           std::array<At, 6>{{{544, 0}, {544, 128}, {544, 256}, {544, 384}, {928, 384}, {928, 0}}},
           hall);
  finish_form(&form);
  return form;
}

}  // namespace ge::sectors
