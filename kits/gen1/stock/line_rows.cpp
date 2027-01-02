// The rows of line kinds, orders and room kinds (line_rows.hpp).
//
// ge:summary The rows of the line kinds, the orders' numbers, the room kinds and switch pictures
// ge:keywords line-kind table door lift crusher speed wait switch-picture sw1 sw2 room-kind harm
// ge:skill gen1
// ge:test tests/gen1_stock_rooms_test.cpp
#include "gen1/stock/line_rows.hpp"

#include <algorithm>

namespace ge::gen1 {

namespace {

using By = SetOff;
using Does = Does;
using Order = StockOrder;
using Key = Key;
using Who = Who;
using sectors::AtEnd;
using sectors::Plane;
using sectors::Way;
using sectors::WhenHeld;

constexpr LineRow kLines[] = {
    {.kind = 1,
     .set_off = By::hand,
     .again = true,
     .does = Does::move,
     .order = Order::door_wait,
     .who = Who::anyone},
    {.kind = 2, .set_off = By::crossed, .does = Does::move, .order = Order::door_open},
    {.kind = 3, .set_off = By::crossed, .does = Does::move, .order = Order::door_close},
    {.kind = 4,
     .set_off = By::crossed,
     .does = Does::move,
     .order = Order::door_wait,
     .who = Who::anyone},
    {.kind = 5, .set_off = By::crossed, .does = Does::move, .order = Order::floor_to_ceiling},
    {.kind = 6, .set_off = By::crossed, .does = Does::move, .order = Order::crusher_fast},
    {.kind = 7, .set_off = By::used, .does = Does::stairs, .order = Order::stairs_8},
    {.kind = 8, .set_off = By::crossed, .does = Does::stairs, .order = Order::stairs_8},
    {.kind = 9, .set_off = By::used, .does = Does::ring, .order = Order::ring_rises},
    {.kind = 10,
     .set_off = By::crossed,
     .does = Does::move,
     .order = Order::lift,
     .who = Who::anyone},
    {.kind = 11, .set_off = By::used, .does = Does::exit},
    {.kind = 12, .set_off = By::crossed, .does = Does::light_brightest},
    {.kind = 13, .set_off = By::crossed, .does = Does::light_full},
    {.kind = 14, .set_off = By::used, .does = Does::move, .order = Order::platform_32},
    {.kind = 15, .set_off = By::used, .does = Does::move, .order = Order::platform_24},
    {.kind = 16, .set_off = By::crossed, .does = Does::move, .order = Order::door_close_30},
    {.kind = 17, .set_off = By::crossed, .does = Does::light_blink},
    {.kind = 18, .set_off = By::used, .does = Does::move, .order = Order::floor_next},
    {.kind = 19, .set_off = By::crossed, .does = Does::move, .order = Order::floor_to_highest},
    {.kind = 20, .set_off = By::used, .does = Does::move, .order = Order::platform_next},
    {.kind = 21, .set_off = By::used, .does = Does::move, .order = Order::lift},
    {.kind = 22, .set_off = By::crossed, .does = Does::move, .order = Order::platform_next},
    {.kind = 23, .set_off = By::used, .does = Does::move, .order = Order::floor_to_lowest},
    {.kind = 24, .set_off = By::shot, .does = Does::move, .order = Order::floor_to_ceiling},
    {.kind = 25, .set_off = By::crossed, .does = Does::move, .order = Order::crusher},
    {.kind = 26,
     .set_off = By::hand,
     .again = true,
     .does = Does::move,
     .order = Order::door_wait,
     .key = Key::blue},
    {.kind = 27,
     .set_off = By::hand,
     .again = true,
     .does = Does::move,
     .order = Order::door_wait,
     .key = Key::yellow},
    {.kind = 28,
     .set_off = By::hand,
     .again = true,
     .does = Does::move,
     .order = Order::door_wait,
     .key = Key::red},
    {.kind = 29, .set_off = By::used, .does = Does::move, .order = Order::door_wait},
    {.kind = 30, .set_off = By::crossed, .does = Does::move, .order = Order::floor_by_picture},
    {.kind = 31, .set_off = By::hand, .does = Does::move, .order = Order::door_open},
    {.kind = 32,
     .set_off = By::hand,
     .does = Does::move,
     .order = Order::door_open,
     .key = Key::blue},
    {.kind = 33,
     .set_off = By::hand,
     .does = Does::move,
     .order = Order::door_open,
     .key = Key::red},
    {.kind = 34,
     .set_off = By::hand,
     .does = Does::move,
     .order = Order::door_open,
     .key = Key::yellow},
    {.kind = 35, .set_off = By::crossed, .does = Does::light_dim},
    {.kind = 36, .set_off = By::crossed, .does = Does::move, .order = Order::floor_near_highest},
    {.kind = 37, .set_off = By::crossed, .does = Does::move, .order = Order::floor_to_lowest_takes},
    {.kind = 38, .set_off = By::crossed, .does = Does::move, .order = Order::floor_to_lowest},
    {.kind = 39, .set_off = By::crossed, .does = Does::teleport, .who = Who::anyone},
    {.kind = 40, .set_off = By::crossed, .does = Does::move, .order = Order::ceiling_to_highest},
    {.kind = 41, .set_off = By::used, .does = Does::move, .order = Order::ceiling_to_floor},
    {.kind = 42,
     .set_off = By::used,
     .again = true,
     .does = Does::move,
     .order = Order::door_close},
    {.kind = 43,
     .set_off = By::used,
     .again = true,
     .does = Does::move,
     .order = Order::ceiling_to_floor},
    {.kind = 44, .set_off = By::crossed, .does = Does::move, .order = Order::ceiling_near_floor},
    {.kind = 45,
     .set_off = By::used,
     .again = true,
     .does = Does::move,
     .order = Order::floor_to_highest},
    {.kind = 46,
     .set_off = By::shot,
     .again = true,
     .does = Does::move,
     .order = Order::door_open,
     .who = Who::anyone},
    {.kind = 47, .set_off = By::shot, .does = Does::move, .order = Order::platform_next},
    {.kind = 48, .set_off = By::never, .does = Does::slide},
    {.kind = 49, .set_off = By::used, .does = Does::move, .order = Order::crusher},
    {.kind = 50, .set_off = By::used, .does = Does::move, .order = Order::door_close},
    {.kind = 51, .set_off = By::used, .does = Does::secret_exit},
    {.kind = 52, .set_off = By::crossed, .again = true, .does = Does::exit},
    {.kind = 53, .set_off = By::crossed, .does = Does::move, .order = Order::endless},
    {.kind = 54, .set_off = By::crossed, .does = Does::stop_platforms},
    {.kind = 55, .set_off = By::used, .does = Does::move, .order = Order::floor_crush},
    {.kind = 56, .set_off = By::crossed, .does = Does::move, .order = Order::floor_crush},
    {.kind = 57, .set_off = By::crossed, .does = Does::stop_ceilings},
    {.kind = 58, .set_off = By::crossed, .does = Does::move, .order = Order::floor_24},
    {.kind = 59, .set_off = By::crossed, .does = Does::move, .order = Order::floor_24_takes},
    {.kind = 60,
     .set_off = By::used,
     .again = true,
     .does = Does::move,
     .order = Order::floor_to_lowest},
    {.kind = 61, .set_off = By::used, .again = true, .does = Does::move, .order = Order::door_open},
    {.kind = 62, .set_off = By::used, .again = true, .does = Does::move, .order = Order::lift},
    {.kind = 63, .set_off = By::used, .again = true, .does = Does::move, .order = Order::door_wait},
    {.kind = 64,
     .set_off = By::used,
     .again = true,
     .does = Does::move,
     .order = Order::floor_to_ceiling},
    {.kind = 65,
     .set_off = By::used,
     .again = true,
     .does = Does::move,
     .order = Order::floor_crush},
    {.kind = 66,
     .set_off = By::used,
     .again = true,
     .does = Does::move,
     .order = Order::platform_24},
    {.kind = 67,
     .set_off = By::used,
     .again = true,
     .does = Does::move,
     .order = Order::platform_32},
    {.kind = 68,
     .set_off = By::used,
     .again = true,
     .does = Does::move,
     .order = Order::platform_next},
    {.kind = 69,
     .set_off = By::used,
     .again = true,
     .does = Does::move,
     .order = Order::floor_next},
    {.kind = 70,
     .set_off = By::used,
     .again = true,
     .does = Does::move,
     .order = Order::floor_near_highest},
    {.kind = 71, .set_off = By::used, .does = Does::move, .order = Order::floor_near_highest},
    {.kind = 72,
     .set_off = By::crossed,
     .again = true,
     .does = Does::move,
     .order = Order::ceiling_near_floor},
    {.kind = 73,
     .set_off = By::crossed,
     .again = true,
     .does = Does::move,
     .order = Order::crusher},
    {.kind = 74, .set_off = By::crossed, .again = true, .does = Does::stop_ceilings},
    {.kind = 75,
     .set_off = By::crossed,
     .again = true,
     .does = Does::move,
     .order = Order::door_close},
    {.kind = 76,
     .set_off = By::crossed,
     .again = true,
     .does = Does::move,
     .order = Order::door_close_30},
    {.kind = 77,
     .set_off = By::crossed,
     .again = true,
     .does = Does::move,
     .order = Order::crusher_fast},
    {.kind = 79, .set_off = By::crossed, .again = true, .does = Does::light_dim},
    {.kind = 80, .set_off = By::crossed, .again = true, .does = Does::light_brightest},
    {.kind = 81, .set_off = By::crossed, .again = true, .does = Does::light_full},
    {.kind = 82,
     .set_off = By::crossed,
     .again = true,
     .does = Does::move,
     .order = Order::floor_to_lowest},
    {.kind = 83,
     .set_off = By::crossed,
     .again = true,
     .does = Does::move,
     .order = Order::floor_to_highest},
    {.kind = 84,
     .set_off = By::crossed,
     .again = true,
     .does = Does::move,
     .order = Order::floor_to_lowest_takes},
    {.kind = 86,
     .set_off = By::crossed,
     .again = true,
     .does = Does::move,
     .order = Order::door_open},
    {.kind = 87,
     .set_off = By::crossed,
     .again = true,
     .does = Does::move,
     .order = Order::endless},
    {.kind = 88,
     .set_off = By::crossed,
     .again = true,
     .does = Does::move,
     .order = Order::lift,
     .who = Who::anyone},
    {.kind = 89, .set_off = By::crossed, .again = true, .does = Does::stop_platforms},
    {.kind = 90,
     .set_off = By::crossed,
     .again = true,
     .does = Does::move,
     .order = Order::door_wait},
    {.kind = 91,
     .set_off = By::crossed,
     .again = true,
     .does = Does::move,
     .order = Order::floor_to_ceiling},
    {.kind = 92,
     .set_off = By::crossed,
     .again = true,
     .does = Does::move,
     .order = Order::floor_24},
    {.kind = 93,
     .set_off = By::crossed,
     .again = true,
     .does = Does::move,
     .order = Order::floor_24_takes},
    {.kind = 94,
     .set_off = By::crossed,
     .again = true,
     .does = Does::move,
     .order = Order::floor_crush},
    {.kind = 95,
     .set_off = By::crossed,
     .again = true,
     .does = Does::move,
     .order = Order::platform_next},
    {.kind = 96,
     .set_off = By::crossed,
     .again = true,
     .does = Does::move,
     .order = Order::floor_by_picture},
    {.kind = 97, .set_off = By::crossed, .again = true, .does = Does::teleport, .who = Who::anyone},
    {.kind = 98,
     .set_off = By::crossed,
     .again = true,
     .does = Does::move,
     .order = Order::floor_near_highest},
    {.kind = 99,
     .set_off = By::used,
     .again = true,
     .does = Does::move,
     .order = Order::door_open_fast,
     .key = Key::blue},
    {.kind = 100, .set_off = By::crossed, .does = Does::stairs, .order = Order::stairs_16},
    {.kind = 101, .set_off = By::used, .does = Does::move, .order = Order::floor_to_ceiling},
    {.kind = 102, .set_off = By::used, .does = Does::move, .order = Order::floor_to_highest},
    {.kind = 103, .set_off = By::used, .does = Does::move, .order = Order::door_open},
    {.kind = 104, .set_off = By::crossed, .does = Does::light_darkest},
    {.kind = 105,
     .set_off = By::crossed,
     .again = true,
     .does = Does::move,
     .order = Order::door_wait_fast},
    {.kind = 106,
     .set_off = By::crossed,
     .again = true,
     .does = Does::move,
     .order = Order::door_open_fast},
    {.kind = 107,
     .set_off = By::crossed,
     .again = true,
     .does = Does::move,
     .order = Order::door_close_fast},
    {.kind = 108, .set_off = By::crossed, .does = Does::move, .order = Order::door_wait_fast},
    {.kind = 109, .set_off = By::crossed, .does = Does::move, .order = Order::door_open_fast},
    {.kind = 110, .set_off = By::crossed, .does = Does::move, .order = Order::door_close_fast},
    {.kind = 111, .set_off = By::used, .does = Does::move, .order = Order::door_wait_fast},
    {.kind = 112, .set_off = By::used, .does = Does::move, .order = Order::door_open_fast},
    {.kind = 113, .set_off = By::used, .does = Does::move, .order = Order::door_close_fast},
    {.kind = 114,
     .set_off = By::used,
     .again = true,
     .does = Does::move,
     .order = Order::door_wait_fast},
    {.kind = 115,
     .set_off = By::used,
     .again = true,
     .does = Does::move,
     .order = Order::door_open_fast},
    {.kind = 116,
     .set_off = By::used,
     .again = true,
     .does = Does::move,
     .order = Order::door_close_fast},
    {.kind = 117,
     .set_off = By::hand,
     .again = true,
     .does = Does::move,
     .order = Order::door_wait_fast},
    {.kind = 118, .set_off = By::hand, .does = Does::move, .order = Order::door_open_fast},
    {.kind = 119, .set_off = By::crossed, .does = Does::move, .order = Order::floor_next},
    {.kind = 120,
     .set_off = By::crossed,
     .again = true,
     .does = Does::move,
     .order = Order::lift_fast},
    {.kind = 121, .set_off = By::crossed, .does = Does::move, .order = Order::lift_fast},
    {.kind = 122, .set_off = By::used, .does = Does::move, .order = Order::lift_fast},
    {.kind = 123,
     .set_off = By::used,
     .again = true,
     .does = Does::move,
     .order = Order::lift_fast},
    {.kind = 124, .set_off = By::crossed, .again = true, .does = Does::secret_exit},
    {.kind = 125, .set_off = By::crossed, .does = Does::teleport, .who = Who::others},
    {.kind = 126,
     .set_off = By::crossed,
     .again = true,
     .does = Does::teleport,
     .who = Who::others},
    {.kind = 127, .set_off = By::used, .does = Does::stairs, .order = Order::stairs_16},
    {.kind = 128,
     .set_off = By::crossed,
     .again = true,
     .does = Does::move,
     .order = Order::floor_next},
    {.kind = 129,
     .set_off = By::crossed,
     .again = true,
     .does = Does::move,
     .order = Order::floor_next_fast},
    {.kind = 130, .set_off = By::crossed, .does = Does::move, .order = Order::floor_next_fast},
    {.kind = 131, .set_off = By::used, .does = Does::move, .order = Order::floor_next_fast},
    {.kind = 132,
     .set_off = By::used,
     .again = true,
     .does = Does::move,
     .order = Order::floor_next_fast},
    {.kind = 133,
     .set_off = By::used,
     .does = Does::move,
     .order = Order::door_open_fast,
     .key = Key::blue},
    {.kind = 134,
     .set_off = By::used,
     .again = true,
     .does = Does::move,
     .order = Order::door_open_fast,
     .key = Key::red},
    {.kind = 135,
     .set_off = By::used,
     .does = Does::move,
     .order = Order::door_open_fast,
     .key = Key::red},
    {.kind = 136,
     .set_off = By::used,
     .again = true,
     .does = Does::move,
     .order = Order::door_open_fast,
     .key = Key::yellow},
    {.kind = 137,
     .set_off = By::used,
     .does = Does::move,
     .order = Order::door_open_fast,
     .key = Key::yellow},
    {.kind = 138, .set_off = By::used, .again = true, .does = Does::light_full},
    {.kind = 139, .set_off = By::used, .again = true, .does = Does::light_dim},
    {.kind = 140, .set_off = By::used, .does = Does::move, .order = Order::floor_512},
    {.kind = 141, .set_off = By::crossed, .does = Does::move, .order = Order::crusher_silent},
};

constexpr Fixed kSlow = from_units(1), kFast = from_units(4);
constexpr Fixed kHalf{1 << 15}, kQuarter{1 << 14}, kEighth{1 << 13};
constexpr int kDoorWait = 150, kShutWait = 30 * 35, kLiftWait = 3 * 35;

constexpr MoveOrder door(AtEnd open, Way first, Fixed speed) {
  MoveOrder m;
  m.family = int(Family::door);
  m.plane = Plane::ceiling;
  m.way = first;
  m.speed = speed;
  m.low = {.from = From::own_floor};
  m.high = {.from = From::lowest_ceiling, .more = from_units(-4)};
  m.low_is_floor = true;
  m.at_high = open;
  m.wait = kDoorWait;
  m.when_held = WhenHeld::turn;
  return m;
}
constexpr MoveOrder closing_door(Fixed speed) {
  MoveOrder m = door(AtEnd::done, Way::down, speed);
  m.when_held = WhenHeld::press;
  return m;
}
constexpr MoveOrder door_shut_for_a_while() {
  MoveOrder m = door(AtEnd::done, Way::down, from_units(2));
  m.high = {.from = From::own_ceiling};
  m.at_low = AtEnd::wait;
  m.wait_low = kShutWait;
  return m;
}

constexpr MoveOrder platform(Way first, Fixed speed) {
  MoveOrder m;
  m.family = int(Family::platform);
  m.way = first;
  m.speed = speed;
  m.at_low = AtEnd::wait;
  m.when_held = WhenHeld::turn;
  m.picks_way = true;
  return m;
}
constexpr MoveOrder lift(Fixed speed) {
  MoveOrder m = platform(Way::down, speed);
  m.low = {.from = From::lowest_floor};
  m.high = {.from = From::own_floor};
  m.wait = kLiftWait;
  return m;
}
constexpr MoveOrder endless() {
  MoveOrder m = lift(kSlow);
  m.high = {.from = From::highest_floor, .cut = Cut::at_own_floor};
  m.at_high = AtEnd::wait;
  m.way_by_chance = true;
  m.wakes = true;
  return m;
}
// With no wait: one that a body sends back down stays there.
constexpr MoveOrder platform_up(From from, int more, Takes takes) {
  MoveOrder m = platform(Way::up, kHalf);
  m.low = {.from = From::own_floor};
  m.high = {.from = from, .more = from_units(more)};
  m.takes = takes;
  return m;
}

constexpr MoveOrder floor_down(From from, Fixed speed) {
  MoveOrder m;
  m.family = int(Family::floor);
  m.way = Way::down;
  m.speed = speed;
  m.low = {.from = from};
  return m;
}
constexpr MoveOrder floor_near_highest() {
  MoveOrder m = floor_down(From::highest_floor, kFast);
  m.low.more = from_units(8);
  m.low.keeps_level = true;
  return m;
}
constexpr MoveOrder floor_taking_the_lowest() {
  MoveOrder m = floor_down(From::lowest_floor, kSlow);
  m.takes = Takes::lowest_when_done;
  return m;
}
constexpr MoveOrder floor_up(From from, int more = 0, Fixed speed = kSlow) {
  MoveOrder m;
  m.family = int(Family::floor);
  m.speed = speed;
  m.high = {.from = from, .more = from_units(more)};
  return m;
}
constexpr MoveOrder floor_to_ceiling(int more, bool harms) {
  MoveOrder m = floor_up(From::lowest_ceiling, more);
  m.high.cut = Cut::at_own_ceiling;
  m.harms = harms;
  return m;
}
constexpr MoveOrder floor_taking_the_front() {
  MoveOrder m = floor_up(From::own_floor, 24);
  m.takes = Takes::front_picture_and_kind;
  return m;
}

constexpr MoveOrder ceiling_down(int over_floor, WhenHeld held) {
  MoveOrder m;
  m.family = int(Family::ceiling);
  m.plane = Plane::ceiling;
  m.way = Way::down;
  m.speed = kSlow;
  m.low = {.from = From::own_floor, .more = from_units(over_floor)};
  m.high = {.from = From::own_ceiling};
  m.when_held = held;
  m.slow = kEighth;
  m.most_listed = kMostCeilings;
  return m;
}
constexpr MoveOrder crusher(Fixed speed, WhenHeld held) {
  MoveOrder m = ceiling_down(8, held);
  m.speed = speed;
  m.harms = true;
  m.at_low = m.at_high = AtEnd::turn;
  m.wakes = true;
  return m;
}
constexpr MoveOrder ceiling_up() {
  MoveOrder m = ceiling_down(0, WhenHeld::press);
  m.way = Way::up;
  m.high = {.from = From::highest_ceiling};
  return m;
}

constexpr OrderRow kOrders[] = {
    {.order = Order::none},
    {.order = Order::door_wait, .move = door(AtEnd::wait, Way::up, from_units(2))},
    {.order = Order::door_wait_fast,
     .fast = true,
     .move = door(AtEnd::wait, Way::up, from_units(8))},
    {.order = Order::door_open, .move = door(AtEnd::done, Way::up, from_units(2))},
    {.order = Order::door_open_fast,
     .fast = true,
     .move = door(AtEnd::done, Way::up, from_units(8))},
    {.order = Order::door_close, .move = closing_door(from_units(2))},
    {.order = Order::door_close_fast, .fast = true, .move = closing_door(from_units(8))},
    {.order = Order::door_close_30, .move = door_shut_for_a_while()},
    {.order = Order::lift, .move = lift(from_units(4))},
    {.order = Order::lift_fast, .move = lift(from_units(8))},
    {.order = Order::endless, .move = endless()},
    {.order = Order::platform_next,
     .move = platform_up(From::next_floor, 0, Takes::front_picture_no_kind)},
    {.order = Order::platform_24, .move = platform_up(From::own_floor, 24, Takes::front_picture)},
    {.order = Order::platform_32, .move = platform_up(From::own_floor, 32, Takes::front_picture)},
    {.order = Order::floor_to_highest, .move = floor_down(From::highest_floor, kSlow)},
    {.order = Order::floor_to_lowest, .move = floor_down(From::lowest_floor, kSlow)},
    {.order = Order::floor_near_highest, .move = floor_near_highest()},
    {.order = Order::floor_to_ceiling, .move = floor_to_ceiling(0, false)},
    {.order = Order::floor_crush, .move = floor_to_ceiling(-8, true)},
    {.order = Order::floor_next, .move = floor_up(From::next_floor)},
    {.order = Order::floor_next_fast, .move = floor_up(From::next_floor, 0, kFast)},
    {.order = Order::floor_24, .move = floor_up(From::own_floor, 24)},
    {.order = Order::floor_512, .move = floor_up(From::own_floor, 512)},
    {.order = Order::floor_24_takes, .move = floor_taking_the_front()},
    {.order = Order::floor_by_picture, .move = floor_up(From::shortest_lower)},
    {.order = Order::floor_to_lowest_takes, .move = floor_taking_the_lowest()},
    {.order = Order::crusher, .move = crusher(kSlow, WhenHeld::slow)},
    {.order = Order::crusher_silent, .silent = true, .move = crusher(kSlow, WhenHeld::slow)},
    {.order = Order::crusher_fast, .move = crusher(from_units(2), WhenHeld::press)},
    {.order = Order::ceiling_near_floor, .move = ceiling_down(8, WhenHeld::slow)},
    {.order = Order::ceiling_to_floor, .move = ceiling_down(0, WhenHeld::press)},
    {.order = Order::ceiling_to_highest, .move = ceiling_up()},
    {.order = Order::stairs_8, .rise = 8, .move = floor_up(From::nowhere, 0, kQuarter)},
    {.order = Order::stairs_16, .rise = 16, .move = floor_up(From::nowhere, 0, kFast)},
    {.order = Order::ring_rises, .move = floor_up(From::nowhere, 0, kHalf)},
    {.order = Order::middle_sinks, .move = floor_down(From::nowhere, kHalf)},
};
static_assert(std::size(kOrders) == size_t(StockOrder::count));

constexpr std::string_view kSwitches[] = {
    "BRCOM", "BRN1",  "BRN2",  "BRNGN", "BROWN", "COMM",  "COMP",  "DIRT",  "EXIT",  "GRAY",
    "GRAY1", "METAL", "PIPE",  "SLAD",  "STARG", "STON1", "STON2", "STONE", "STRTN", "BLUE",
    "CMT",   "GARG",  "GSTON", "HOT",   "LION",  "SATYR", "SKIN",  "VINE",  "WOOD",
};

constexpr int kBlinkFast = 15, kBlinkSlow = 35;
using Lit = RoomRow::Light;
using Shut = RoomRow::Door;
constexpr RoomRow kRooms[] = {
    {.kind = 1, .light = Lit::flicker},
    {.kind = 2, .light = Lit::blink, .dark_for = kBlinkFast},
    {.kind = 3, .light = Lit::blink, .dark_for = kBlinkSlow},
    {.kind = 4, .light = Lit::blink, .dark_for = kBlinkFast, .harm = 20, .suit_leaks = true},
    {.kind = 5, .harm = 10},
    {.kind = 7, .harm = 5},
    {.kind = 8, .light = Lit::glow},
    {.kind = 9, .secret = true},
    {.kind = 10, .door = Shut::closes_after_30_seconds},
    {.kind = 11, .harm = 20, .suit_helps = false, .ends_level = true},
    {.kind = 12, .light = Lit::blink_in_step, .dark_for = kBlinkSlow},
    {.kind = 13, .light = Lit::blink_in_step, .dark_for = kBlinkFast},
    {.kind = 14, .door = Shut::opens_after_5_minutes},
    {.kind = 16, .harm = 20, .suit_leaks = true},
    {.kind = 17, .light = Lit::fire},
};

}  // namespace

const OrderRow& order_row(StockOrder order) { return kOrders[size_t(order)]; }

const LineRow& line_row(int kind) {
  static constexpr LineRow kNothing{};
  const auto* at =
      std::lower_bound(std::begin(kLines), std::end(kLines), kind,
                       [](const LineRow& row, int wanted) { return row.kind < wanted; });
  return at != std::end(kLines) && at->kind == kind ? *at : kNothing;
}

const RoomRow* room_row(int kind) {
  const auto* at = std::find_if(std::begin(kRooms), std::end(kRooms),
                                [&](const RoomRow& row) { return row.kind == kind; });
  return at != std::end(kRooms) ? at : nullptr;
}

std::span<const std::string_view> stock_switches() { return kSwitches; }

}  // namespace ge::gen1
