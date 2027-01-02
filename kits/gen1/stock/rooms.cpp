// Lines set off, and what rooms do (rooms.hpp).
//
// ge:summary Runs the line and room kinds on the machine, with keys, lights, teleports and sounds
// ge:keywords line room sound key light teleport blink flicker glow door turned-by-hand
// ge:skill gen1
// ge:test tests/gen1_stock_rooms_test.cpp
#include "gen1/stock/rooms.hpp"

#include <algorithm>
#include <string>

#include "gen1/lines.hpp"
#include "gen1/teleport.hpp"
#include "sectors/neighbours.hpp"

namespace ge::gen1 {

namespace {

using sectors::AtEnd;
using sectors::Form;
using sectors::Light;
using sectors::LightRule;
using sectors::Mover;
using sectors::MoverEvent;
using sectors::Way;

Form& form_of(StockRooms& r) { return r.play->level.map.form; }
bool is_player(const Body& body) { return body.player != kNone; }

const LineRow& line_of(const StockRooms& r, int line) {
  const int kind = r.play->level.line(line).kind;
  for (const LineRow& row : r.more.lines)
    if (row.kind == kind) return row;
  return line_row(kind);
}

const OrderRow& order_of(const StockRooms& r, StockOrder order) {
  if (order < StockOrder::count) return order_row(order);
  return r.more.orders[size_t(order) - size_t(StockOrder::count)];
}

const RoomRow* room_of(const StockRooms& r, int kind) {
  for (const RoomRow& row : r.more.rooms)
    if (row.kind == kind) return &row;
  return room_row(kind);
}

// ---- sounds -----------------------------------------------------------------------------------

void sound(StockRooms& r, std::string_view name, const SoundPlace& from) {
  if (r.hooks.sound != nullptr) r.hooks.sound(r.hooks.game, name, from);
}

std::string_view door_sound(const OrderRow& row, Way way) {
  if (way == Way::up) return row.fast ? "DSBDOPN" : "DSDOROPN";
  return row.fast ? "DSBDCLS" : "DSDORCLS";
}

// The sound of what a mover just did, or none. Doors that turn up by themselves or are turned by
// a body make the slow sound, whatever they are; a fast one is heard again as it shuts.
std::string_view door_heard(const OrderRow& row, const Mover& m, MoverEvent event) {
  switch (event) {
    case MoverEvent::left:
      return m.way == Way::down ? door_sound(row, Way::down) : "DSDOROPN";
    case MoverEvent::turned:
      return "DSDOROPN";
    case MoverEvent::low:
      return row.fast ? "DSBDCLS" : "";
    default:
      return "";
  }
}

bool takes_picture(const OrderRow& row) {
  return row.move.family == int(Family::platform) && row.move.takes != Takes::nothing;
}

std::string_view heard(const OrderRow& row, const Mover& m, MoverEvent event, int clock) {
  const auto family = Family(row.move.family);
  if (family == Family::door) return door_heard(row, m, event);
  if (event == MoverEvent::stepped) {
    const bool grinds =
        family == Family::platform ? takes_picture(row) && m.way == Way::up : !row.silent;
    return grinds && (clock & 7) == 0 ? "DSSTNMOV" : "";
  }
  if (event == MoverEvent::left || event == MoverEvent::turned)
    return family == Family::platform ? "DSPSTART" : "";
  return family != Family::ceiling || row.silent ? "DSPSTOP" : "";
}

// A door that waited from the level's start is an ordinary one once it opens by itself.
void become_ordinary(Mover& m) {
  if (m.at_high != AtEnd::hold) return;
  m.at_high = AtEnd::wait;
  m.at_low = AtEnd::done;
}

void on_moved(void* game, Play& play, Mover& m, MoverEvent event) {
  StockRooms& r = *static_cast<StockRooms*>(game);
  const OrderRow& row = order_of(r, StockOrder(m.order));
  if (event == MoverEvent::left && row.move.family == int(Family::door)) become_ordinary(m);
  const std::string_view name = heard(row, m, event, play.clock);
  if (!name.empty()) sound(r, name, room_sound(play, m.room));
}

void on_clicked(void* game, Play&, const SoundPlace& from) {
  sound(*static_cast<StockRooms*>(game), "DSSWTCHN", from);
}

// The sound an order begins with. A tagged door that is open already opens without one.
void sound_start(StockRooms& r, const OrderRow& row, const Mover& m) {
  std::string_view name;
  if (row.move.family == int(Family::door)) {
    const Fixed ceiling = form_of(r).rooms[size_t(m.room)].ceiling.height;
    if (m.way == Way::down || m.high != ceiling) name = door_sound(row, m.way);
  } else if (row.move.family == int(Family::platform)) {
    name = takes_picture(row) ? "DSSTNMOV" : "DSPSTART";
  }
  if (!name.empty()) sound(r, name, room_sound(*r.play, m.room));
}

// ---- keys and doors by hand -------------------------------------------------------------------

std::string_view key_name(Key key) {
  return key == Key::blue ? "blue" : key == Key::yellow ? "yellow" : "red";
}

bool unlocks(StockRooms& r, Key key, const Body& by, std::string_view to_do_what) {
  if (key == Key::none) return true;
  if (!is_player(by)) return false;
  const RoomHooks& on = r.hooks;
  if (on.has_key != nullptr && on.has_key(on.game, by, key)) return true;
  if (on.message != nullptr) {
    on.message(on.game, by,
               "You need a " + std::string(key_name(key)) + " key to " + std::string(to_do_what));
  }
  sound(r, "DSOOF", {});
  return false;
}

// A door on its way down goes up again; in any other state a player sends it down. The original
// asks nothing of what moves there, and a platform or a ceiling is spoilt by it: the platform never
// ends its next wait, and the ceiling creeps the wrong way.
void turn_by_hand(Mover& m, bool player) {
  const auto flip = [&](int now) { return now == -1 ? 1 : -1; };
  switch (Family(m.family)) {
    case Family::door:
      if (m.way == Way::down && !m.resting) {
        m.way = Way::up;
      } else if (player) {
        m.resting = false;
        m.way = Way::down;
      }
      break;
    case Family::platform:
      if (player || m.wait_high == -1) m.wait_low = m.wait_high = flip(m.wait_high);
      break;
    case Family::ceiling:
      if (player || m.speed == Fixed{-1}) m.speed = Fixed{flip(m.speed.raw)};
      break;
    case Family::floor:
      break;
  }
}

void use_door(StockRooms& r, const LineRow& row, int line, const Body& by) {
  if (!unlocks(r, row.key, by, "open this door")) return;
  sectors::Line& l = form_of(r).lines[size_t(line)];
  if (l.back_room == kNone) return;
  Play& play = *r.play;
  const int moving = play.movers.of_room[size_t(l.back_room)];
  if (moving != kNone && row.again)
    return turn_by_hand(play.movers.movers[size_t(moving)], is_player(by));
  const OrderRow& order = order_of(r, row.order);
  sound(r, door_sound(order, Way::up), room_sound(play, l.back_room));
  if (!row.again) l.kind = 0;
  start_room(play, order.move, int(row.order), l.back_room, {line, l.tag});
}

// ---- lights -----------------------------------------------------------------------------------

constexpr int kBlinkBright = 5, kBlinkSlow = 35;

Light light_of(const Form& form, int room, LightRule rule) {
  Light l;
  l.rule = rule;
  l.room = room;
  l.bright = form.rooms[size_t(room)].light;
  l.dark = sectors::darkest_beside(form, room, l.bright);
  return l;
}

void start_blink(Play& play, int room, int dark_for, bool in_step) {
  Light l = light_of(play.level.map.form, room, LightRule::blink);
  if (l.dark == l.bright) l.dark = 0;
  l.bright_for = kBlinkBright;
  l.dark_for = dark_for;
  l.count = in_step ? 1 : (play.chance.play() & 7) + 1;
  start_light(play, l);
}

void start_flicker(Play& play, int room) {
  Light l = light_of(play.level.map.form, room, LightRule::flicker);
  l.bright_mask = 64;
  l.dark_mask = 7;
  l.count = (play.chance.play() & l.bright_mask) + 1;
  start_light(play, l);
}

void start_fire(Play& play, int room) {
  Light l = light_of(play.level.map.form, room, LightRule::fire);
  l.step = 16;
  l.dark += l.step;
  l.count = l.bright_for = 4;
  start_light(play, l);
}

void start_glow(Play& play, int room) {
  Light l = light_of(play.level.map.form, room, LightRule::glow);
  l.step = 8;
  start_light(play, l);
}

void change_lights(StockRooms& r, Does does, int tag) {
  Play& play = *r.play;
  Form& form = form_of(r);
  int brightest = 0;  // once found, it is every later room's too
  rooms_tagged(play, tag, [&](int room) {
    int light = does == Does::light_full ? 255 : 35;
    if (does == Does::light_darkest)
      light = sectors::darkest_beside(form, room, form.rooms[size_t(room)].light);
    if (does == Does::light_brightest) {
      if (brightest == 0) brightest = sectors::brightest_beside(form, room, 0);
      light = brightest;
    }
    sectors::set_light(form, play.level.changes, room, light);
  });
}

void blink_tagged(StockRooms& r, int tag) {
  rooms_tagged(*r.play, tag, [&](int room) {
    if (sectors::is_moving(r.play->movers, room)) return;
    start_blink(*r.play, room, kBlinkSlow, false);
    form_of(r).rooms[size_t(room)].kind = 0;
  });
}

// ---- teleports --------------------------------------------------------------------------------

bool make_way(void* game, Play&, Body& body, Body& other) {
  StockRooms& r = *static_cast<StockRooms*>(game);
  const RoomHooks& on = r.hooks;
  const bool kills =
      is_player(body) || (on.others_telefrag != nullptr && on.others_telefrag(on.game));
  if (kills && on.telefrag != nullptr) on.telefrag(on.game, body, other);
  return kills;
}

bool teleport(StockRooms& r, int tag, bool from_back, Body& body) {
  constexpr int kFogAhead = 20;
  if (body.is(kMissile) || from_back) return false;
  Play& play = *r.play;
  const int goal = teleport_goal(play, tag, r.teleport_mark);
  if (goal == kNone) return false;
  const Body& mark = play.level.bodies[size_t(goal)];
  const Fixed x = body.x, y = body.y, z = body.z;
  if (!put_down(play, body, mark.x, mark.y, make_way, &r)) return false;
  if (r.hooks.fog != nullptr) {
    r.hooks.fog(r.hooks.game, x, y, z);
    r.hooks.fog(r.hooks.game, mark.x + Fixed{cosine(mark.facing).raw * kFogAhead},
                mark.y + Fixed{sine(mark.facing).raw * kFogAhead}, body.z);
  }
  body.facing = mark.facing;
  body.vx = body.vy = body.vz = {};
  if (r.hooks.arrived != nullptr) r.hooks.arrived(r.hooks.game, body);
  return true;
}

// ---- what a line does -------------------------------------------------------------------------

// True when something started.
bool act(StockRooms& r, const LineRow& row, int line, bool from_back, Body& by) {
  Play& play = *r.play;
  const int tag = play.level.line(line).tag;
  if (!unlocks(r, row.key, by, "activate this object")) return false;
  switch (row.does) {
    case Does::move:
    case Does::stairs:
    case Does::ring:
      return start_order(r, row.order, {line, tag});
    case Does::teleport:
      return teleport(r, tag, from_back, by);
    case Does::exit:
    case Does::secret_exit:
      if (r.hooks.exit != nullptr) r.hooks.exit(r.hooks.game, row.does == Does::secret_exit);
      return true;
    case Does::light_blink:
      blink_tagged(r, tag);
      return true;
    case Does::light_brightest:
    case Does::light_darkest:
    case Does::light_full:
    case Does::light_dim:
      change_lights(r, row.does, tag);
      return true;
    case Does::stop_platforms:
      sectors::stop_movers(play.movers, int(Family::platform), tag);
      return true;
    case Does::stop_ceilings:
      sectors::stop_movers(play.movers, int(Family::ceiling), tag);
      return true;
    case Does::slide:
    case Does::nothing:
      break;
  }
  return false;
}

void show_switch(StockRooms& r, const LineRow& row, int line) {
  if (!row.again) form_of(r).lines[size_t(line)].kind = 0;
  press_switch(*r.play, line, row.again);
}

bool may_set_off(const LineRow& row, const Body& by) {
  return row.who == Who::anyone || (row.who == Who::player) == is_player(by);
}

}  // namespace

bool start_order(StockRooms& r, StockOrder order, const Given& by) {
  Play& play = *r.play;
  const OrderRow& row = order_of(r, order);
  const int number = int(order);
  if (row.rise != 0) return start_stairs(play, row.move, number, from_units(row.rise), by.tag);
  if (order == StockOrder::ring_rises) {
    return start_ring(play, row.move, order_row(StockOrder::middle_sinks).move, number, by.tag);
  }
  return start_tagged(play, row.move, number, by, [&](const Mover& m) { sound_start(r, row, m); });
}

void cross_line(StockRooms& r, int line, bool from_back, Body& by) {
  const LineRow& row = line_of(r, line);
  if (row.set_off != SetOff::crossed || !may_set_off(row, by)) return;
  if (!is_player(by) && r.hooks.passes_lines != nullptr && r.hooks.passes_lines(r.hooks.game, by))
    return;
  act(r, row, line, from_back, by);
  if (!row.again) form_of(r).lines[size_t(line)].kind = 0;
}

void shoot_line(StockRooms& r, int line, const Body& by) {
  const LineRow& row = line_of(r, line);
  if (row.set_off != SetOff::shot || !may_set_off(row, by)) return;
  start_order(r, row.order, {line, r.play->level.line(line).tag});
  show_switch(r, row, line);
}

void use(StockRooms& r, Body& player) {
  const Used used = use_ahead(r.play->level, player);
  if (used.what == Used::What::wall && r.hooks.grunt != nullptr)
    r.hooks.grunt(r.hooks.game, player, "DSNOWAY");
  if (used.what == Used::What::line) use_line(r, used.line, used.from_back, player);
}

bool use_line(StockRooms& r, int line, bool from_back, Body& by) {
  const sectors::Line& l = r.play->level.line(line);
  const LineRow& row = line_of(r, line);
  if (from_back) return false;
  if (!is_player(by)) {
    // Doors with a key count as used by a monster, which has none.
    const bool lets = row.set_off == SetOff::hand &&
                      (row.who == Who::anyone || (row.key != Key::none && !row.again));
    if (!lets || (l.flags & sectors::kSecretLine) != 0) return false;
  }
  if (row.set_off == SetOff::hand) {
    use_door(r, row, line, by);
    return true;
  }
  if (row.set_off != SetOff::used) return true;
  const bool exits = row.does == Does::exit || row.does == Does::secret_exit;
  const bool lights = row.does == Does::light_full || row.does == Does::light_dim;
  if (exits) {
    show_switch(r, row, line);
    act(r, row, line, from_back, by);
  } else if (act(r, row, line, from_back, by) || lights) {
    show_switch(r, row, line);
  }
  return true;
}

// ---- rooms from the start, and each tic -------------------------------------------------------

namespace {

Mover& waiting_door(StockRooms& r, int room, Way next, int count) {
  const MoveOrder& order = order_row(StockOrder::door_wait).move;
  Play& play = *r.play;
  const int place = start_room(play, order, int(StockOrder::door_wait), room, {});
  Mover& m = play.movers.movers[size_t(place)];
  m.way = next;
  m.resting = true;
  m.count = count;
  return m;
}

void start_door(StockRooms& r, int room, RoomRow::Door door) {
  constexpr int kCloses = 30 * 35, kOpens = 5 * 60 * 35;
  if (door == RoomRow::Door::closes_after_30_seconds) waiting_door(r, room, Way::down, kCloses);
  if (door != RoomRow::Door::opens_after_5_minutes) return;
  // Turned by hand before it opens, it goes to an end and stays, and the room stays taken.
  Mover& m = waiting_door(r, room, Way::up, kOpens);
  m.at_low = m.at_high = AtEnd::hold;
}

void start_room_kind(StockRooms& r, int room) {
  Play& play = *r.play;
  int& kind = form_of(r).rooms[size_t(room)].kind;
  const RoomRow* row = room_of(r, kind);
  if (row == nullptr) return;
  switch (row->light) {
    case RoomRow::Light::flicker:
      start_flicker(play, room);
      break;
    case RoomRow::Light::blink:
    case RoomRow::Light::blink_in_step:
      start_blink(play, room, row->dark_for, row->light == RoomRow::Light::blink_in_step);
      break;
    case RoomRow::Light::glow:
      start_glow(play, room);
      break;
    case RoomRow::Light::fire:
      start_fire(play, room);
      break;
    case RoomRow::Light::none:
      break;
  }
  start_door(r, room, row->door);
  if (row->secret) r.secrets++;
  if (row->harm == 0 && !row->secret && !row->ends_level) kind = 0;
}

}  // namespace

void start_rooms(StockRooms& r) {
  Play& play = *r.play;
  play.hooks.game = &r;
  play.hooks.moved = on_moved;
  play.hooks.clicked = on_clicked;
  const Form& form = form_of(r);
  for (size_t i = 0; i < form.rooms.size(); i++) start_room_kind(r, int(i));
  for (size_t i = 0; i < form.lines.size(); i++)
    if (form.lines[i].kind == kSlide) play.sliding.push_back(int(i));
}

void end_rooms_tic(StockRooms& r) {
  slide_walls(*r.play, kSlide);
  return_switches(*r.play);
}

void room_hurts(StockRooms& r, Body& player) {
  Play& play = *r.play;
  sectors::Room& room = form_of(r).rooms[size_t(player.room)];
  if (room.kind == 0 || player.z != room.floor.height) return;
  const RoomHooks& on = r.hooks;
  const RoomRow* row = room_of(r, room.kind);
  if (row == nullptr || (row->harm == 0 && !row->secret)) {
    r.error = "room " + std::to_string(player.room) + " has kind " + std::to_string(room.kind) +
              ", which this game has not. next: mend the room in the level, or play another";
    return;
  }
  if (row->secret) {
    room.kind = 0;
    if (on.secret != nullptr) on.secret(on.game, player);
  }
  if (row->ends_level && on.end_god_mode != nullptr) on.end_god_mode(on.game, player);
  const bool suit = row->suit_helps && on.has_suit != nullptr && on.has_suit(on.game, player);
  constexpr int kLeaks = 5;  // of 256, asked every tic
  const bool open = !suit || (row->suit_leaks && play.chance.play() < kLeaks);
  if (row->harm != 0 && open && (play.clock & 31) == 0 && on.hurt != nullptr)
    on.hurt(on.game, player, row->harm);
  constexpr int kLast = 10;
  if (row->ends_level && on.health != nullptr && on.health(on.game, player) <= kLast &&
      on.exit != nullptr)
    on.exit(on.game, false);
}

}  // namespace ge::gen1
