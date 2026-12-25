// A FIGHTER'S KEYS AND BUTTONS (bot/brain/footwork.hpp `fighter_keys`,
// buttons.hpp `button_fires`): a side key turned round passes through 1 to 3 commands with no side
// key unless the change is a clean one, never on a proven jump; and a button's doors are found
// through the relays it fires (e1m2's plate: a delayed trigger_once opens the teleporters' doors);
// and a pilot's curve on the ground held on its keys, W and the side key (`curvekeys`); a key
// whose step ends over lava never pressed (`brinkkeys`).
//
// ge:summary Tests: the side key's change held off as a hand's is; a button's doors through relays
// ge:keywords test fighter_keys key-change socd perfect-strafe button_fires trigger_relay
// ge:keywords fighter_keyboard key-set feathering weapon-key press_keys curvekeys brinkkeys
// ge:skill bots testing
#include <memory>
#include <string>
#include <vector>

#include "bot/brain/buttons.hpp"
#include "bot/brain/entities.hpp"
#include "bot/brain/footwork.hpp"
#include "bot/brain/keyboard.hpp"
#include "check.hpp"
#include "shooter/brush_hull.hpp"
#include "shooterbots/nav.hpp"
#include "shooters_edge/bots/bot_table.hpp"

namespace sh = ge::shooter;

namespace sb = ge::shooterbots;
namespace fb = shooters_edge::bots;

namespace {

// The side keys sent for `wanted`, one command each.
std::vector<int16_t> sent(fb::Fighter& f, const std::vector<int16_t>& wanted) {
  std::vector<int16_t> out;
  for (const int16_t w : wanted) {
    sh::MoveCmd c;
    c.side = w;
    fb::fighter_keys(f, c);
    out.push_back(c.side);
  }
  return out;
}

bool has(const std::vector<std::string>& v, const char* s) {
  for (const std::string& x : v)
    if (x == s) return true;
  return false;
}

}  // namespace

TEST(a_side_key_turned_round_passes_through_no_side_key_unless_clean) {
  const std::vector<int16_t> turn = {320,  320,  320, -320, -320, -320,
                                     -320, -320, 320, 320,  320,  320};
  auto f = std::make_unique<fb::Fighter>();
  f->clean_keys = 0;  // no change clean
  const std::vector<int16_t> got = sent(*f, turn);
  // Each turn round: 1 to 3 commands of nothing, then the new key; the rest as wanted.
  for (const size_t at : {size_t{3}, size_t{8}}) {
    CHECK(got[at] == 0);
    size_t gap = 0;
    while (at + gap < got.size() && got[at + gap] == 0) gap++;
    CHECK(gap >= 1 && gap <= 3);
    CHECK(got[at + gap] == turn[at + gap]);
  }
  CHECK(got[0] == 320 && got[2] == 320);

  f = std::make_unique<fb::Fighter>();
  f->clean_keys = 1;  // every change clean: what was wanted
  CHECK(sent(*f, turn) == turn);

  // A key let go first is no turn: nothing held off.
  f = std::make_unique<fb::Fighter>();
  f->clean_keys = 0;
  const std::vector<int16_t> let_go = {320, 0, -320, -320};
  CHECK(sent(*f, let_go) == let_go);

  // On a proven jump the keys are the proof's.
  f = std::make_unique<fb::Fighter>();
  f->clean_keys = 0;
  f->bot.pilot.pilot.mode = sb::PilotMode::air;
  CHECK(sent(*f, turn) == turn);
}

TEST(the_keyboard_presses_a_key_set_late_feathers_and_taps_weapons) {
  for (const uint8_t moves : {uint8_t{20}, uint8_t{90}}) {
    auto f = std::make_unique<fb::Fighter>();
    f->features.set(sb::Feature::keysteer, false);  // the nearest key set (keysteer: below)
    fb::fighter_keyboard_init(*f, moves, 3);
    // A wish ahead and a little right: W alone, 400, never on the first command.
    int first = -1;
    for (int n = 0; n < 20; n++) {
      sh::MoveCmd c;
      c.msec = 13;
      c.forward = 320;
      c.side = 60;
      fb::fighter_keyboard(*f, c, {}, true);
      CHECK(c.side == 0);
      if (c.forward == 400 && first < 0) first = n;
    }
    CHECK(first >= 1 && first <= 6);
    // A slow wish on the ground: on under its speed, off over it.
    sh::MoveCmd c;
    for (int n = 0; n < 20; n++) {
      c = {};
      c.msec = 13;
      c.forward = 96;  // 0.3 of a run: 96 units/s wished, running at 300
      fb::fighter_keyboard(*f, c, {300, 0, 0}, true);
    }
    CHECK(c.forward == 0);
    // Weapon 7: no impulse on the command it was asked for; it goes on a later one, once.
    sh::MoveCmd w;
    w.msec = 13;
    w.impulse = 7;
    fb::fighter_keyboard(*f, w, {}, true);
    CHECK(w.impulse == 0);
    int sent = 0;
    for (int n = 0; n < 60; n++) {
      sh::MoveCmd x;
      x.msec = 13;
      fb::fighter_keyboard(*f, x, {}, true);
      sent += x.impulse == 7;
    }
    CHECK(sent == 1);
  }
}

// mine4: the finger that braked him at the shaft's edge went to the launcher's key instead.
TEST(a_campaigns_weapon_key_waits_while_he_moves_by_a_pits_edge) {
  const auto tapped = [](float speed, float lip, int by_edge) {
    auto f = std::make_unique<fb::Fighter>();
    fb::fighter_keyboard_init(*f, 90, 3);
    sb::NavGraph g;
    f->bot.pilot.pilot.g = &g;
    f->bot.pilot.pilot.set.lip_walk = lip;
    for (int n = 0; n < 200; n++) {
      sh::MoveCmd c;
      c.msec = 10;
      if (n == 0) c.impulse = 7;
      fb::fighter_keyboard(*f, c, {speed, 0, 0}, true, n < by_edge);
      if (c.impulse == 7) return n;
    }
    return -1;
  };
  const int free = tapped(300, 1, 0);
  CHECK(free >= 0 && free < 30);
  CHECK(tapped(300, 1, 50) >= 50);                                  // gone by, then the key
  CHECK(tapped(300, 1, 200) >= 79 && tapped(300, 1, 200) > 0);      // never for good
  CHECK(tapped(0, 1, 200) == free && tapped(300, 0, 200) == free);  // he stands; a match's
}

// mine4: 45 degrees off the way out of the drill's course, he missed the exit by a wall's width.
TEST(a_walks_mashed_keys_are_not_laid_over_a_step_out_of_a_movers_way) {
  for (const bool clear : {false, true}) {
    auto f = std::make_unique<fb::Fighter>();
    fb::fighter_keyboard_init(*f, 90, 3);
    sb::Pilot& p = f->bot.pilot.pilot;
    p.mode = sb::PilotMode::walk;
    p.set.walk_mash = true;
    p.curve_keys = 1;
    f->stepped_clear = clear;
    int side = 0;
    for (int n = 0; n < 60; n++) {
      sh::MoveCmd c;
      c.msec = 13;
      c.forward = 400;
      fb::fighter_keyboard(*f, c, {300, 0, 0}, true);
      side += c.side != 0;
    }
    CHECK((side > 0) == !clear);
  }
}

TEST(the_keyboard_steers_between_two_sets_by_tapping_the_further_in) {
  // `keysteer`: a wish 15 degrees right of the view (a third of the way from W to W+D) is W held
  // with D tapped in about a third of the time, in short taps; without it, W alone.
  for (const bool steer : {false, true}) {
    auto f = std::make_unique<fb::Fighter>();
    f->features.set(sb::Feature::keysteer, steer);
    fb::fighter_keyboard_init(*f, 90, 3);
    int side = 0, taps = 0, n = 0;
    bool was = false;
    for (; n < 400; n++) {
      sh::MoveCmd c;
      c.msec = 13;
      c.forward = 309;  // 320 at 15 degrees right of the view: cos and sin
      c.side = 83;
      fb::fighter_keyboard(*f, c, {}, true);
      CHECK(c.side >= 0 && (c.forward == 400 || n < 10));
      side += c.side > 0;
      taps += c.side > 0 && !was;
      was = c.side > 0;
    }
    const double share = static_cast<double>(side) / n;
    if (!steer) {
      CHECK_MSG(side == 0, "without keysteer the right key was pressed " + std::to_string(side) +
                               " commands of " + std::to_string(n));
    } else {
      CHECK_MSG(share > 0.2 && share < 0.45,
                "the right key held " + std::to_string(share) + " of the time, not about a third");
      CHECK_MSG(taps >= 8, "the right key went down only " + std::to_string(taps) + " times");
    }
  }
}

TEST(a_pilots_curve_is_held_on_its_keys_not_tapped) {
  // `curvekeys`: a curve on the ground the pilot means as W and D (`Pilot::curve_keys` 1), its
  // side axis still slewing up (a third of the way) and the view a few degrees behind, is W and D
  // held from the first press; without it the keys are read off the axes and D is tapped.
  for (const bool hold : {false, true}) {
    fb::KeyHand k;
    fb::key_hand_init(k, 90, 3);
    sb::Features features = sb::features_all();
    features.set(sb::Feature::curvekeys, hold);
    int both = 0, n = 0;
    for (; n < 60; n++) {
      sh::MoveCmd c;
      c.msec = 13;
      c.forward = 309;
      c.side = 83;
      fb::press_keys(k, features, c, {300, 0, 0}, true, 1);
      if (n >= 3) both += c.forward == 400 && c.side == 400;
    }
    if (hold)
      CHECK_MSG(both == n - 3, "W and D held " + std::to_string(both) + " commands of " +
                                   std::to_string(n - 3) + " once down");
    else
      CHECK_MSG(both < (n - 3) / 2, "without curvekeys W and D were held " + std::to_string(both) +
                                        " commands: the axes not read");
  }
}

TEST(a_mashed_run_seen_from_the_side_keeps_to_its_way) {
  // The view held 90 degrees left of the run (he looks through a doorway as he passes): the mash
  // is the two key sets either side of D, never W, which would run him where he looks.
  for (const int8_t side : {int8_t{-1}, int8_t{1}}) {
    fb::KeyHand k;
    fb::key_hand_init(k, 90, 3);
    const sb::Features features = sb::features_all();
    sh::MoveCmd c;
    for (int n = 0; n < 60; n++) {
      c = {};
      c.msec = 13;
      c.angles.y = 90;
      c.side = 320;
      fb::press_keys(k, features, c, {300, 0, 0}, true, side, nullptr, 2);
    }
    CHECK_MSG(c.side == 400 && c.forward == (side < 0 ? 400 : -400),
              "forward " + std::to_string(c.forward) + " side " + std::to_string(c.side));
  }
}

TEST(a_buttons_doors_are_found_through_the_relays_it_fires) {
  const char* text =
      "{ \"classname\" \"func_button\" \"target\" \"t65\" \"model\" \"*16\" }\n"
      "{ \"classname\" \"trigger_once\" \"targetname\" \"t65\" \"target\" \"t73\" \"delay\" "
      "\"4.7\" }\n"
      "{ \"classname\" \"trigger_relay\" \"targetname\" \"t73\" \"target\" \"t80\" }\n"
      "{ \"classname\" \"trigger_counter\" \"targetname\" \"t80\" \"target\" \"t90\" }\n"
      "{ \"classname\" \"func_door\" \"targetname\" \"t73\" \"model\" \"*13\" }\n";
  std::vector<sb::EntityBlock> blocks;
  std::string error;
  CHECK(sb::parse_entity_text(text, blocks, error));
  const std::vector<std::string> fired = fb::button_fires(blocks, "t65");
  CHECK(has(fired, "t65") && has(fired, "t73") && has(fired, "t80"));
  CHECK(!has(fired, "t90"));  // a counter needs more than one press: not followed
  CHECK(fb::button_fires(blocks, "").empty());
}

TEST(a_key_into_lava_is_not_pressed_with_brinkkeys_but_one_out_of_it_is) {
  // A ledge (y 0 up, its top at z 0) over a pit of lava (y under 0): standing 30 from the edge
  // facing it, the wish forward. With `brinkkeys` W is never pressed (its step ends over the
  // lava); without it W goes down.
  const auto brush = [](int contents, sh::Vec3f lo, sh::Vec3f hi) {
    sh::Brush b;
    b.contents = contents;
    b.planes = {{{1, 0, 0}, hi.x},   {{-1, 0, 0}, -lo.x}, {{0, 1, 0}, hi.y},
                {{0, -1, 0}, -lo.y}, {{0, 0, 1}, hi.z},   {{0, 0, -1}, -lo.z}};
    return b;
  };
  const std::vector<sh::Brush> brushes = {
      brush(sh::kContentsSolid, {-512, 0, -256}, {512, 512, 0}),
      brush(sh::kContentsSolid, {-512, -512, -256}, {512, 0, -200}),
      brush(sh::kContentsLava, {-512, -512, -200}, {512, 0, -150}),
      brush(sh::kContentsSolid, {-544, -544, -256}, {-512, 544, 256}),
      brush(sh::kContentsSolid, {512, -544, -256}, {544, 544, 256}),
      brush(sh::kContentsSolid, {-544, -544, -256}, {544, -512, 256}),
      brush(sh::kContentsSolid, {-544, 512, -256}, {544, 544, 256})};
  const sh::HullData point = sh::build_point_hull(brushes);
  const sh::HullData clip = sh::build_box_hull(brushes, sh::kPlayerMins, sh::kPlayerMaxs);
  sh::MoveWorld world;
  world.solids[0].point_hull = point.hull();
  world.solids[0].clip_hull = clip.hull();
  world.solids[0].mins = {-544, -544, -256};
  world.solids[0].maxs = {544, 544, 256};
  world.count = 1;
  sb::NavGraph g;
  sb::build_nav(world, {}, sh::MoveSettings{}, sb::NavSettings{}, g);
  std::vector<uint8_t> harm(g.nodes.size(), 0);
  for (size_t n = 0; n < g.nodes.size(); n++)
    harm[n] = sh::water_contents(world, {g.nodes[n].origin.x, g.nodes[n].origin.y,
                                         g.nodes[n].origin.z - 22}) == sh::kContentsLava;
  sb::nav_mark_harm(g, harm);
  CHECK_MSG(sb::nav_harm_near(g, {0, 30, 24}, 192), "the pit's floor has no harm node near");
  for (const bool guard : {false, true}) {
    fb::KeyHand k;
    fb::key_hand_init(k, 90, 3);
    sb::Features features = sb::features_all();
    features.set(sb::Feature::brinkkeys, guard);
    const fb::KeysNear near{&world, &g, {0, 30, 24}, {}};
    int pressed = 0;
    for (int n = 0; n < 40; n++) {
      sh::MoveCmd c;
      c.msec = 13;
      c.angles = {0, -90, 0};
      c.forward = 320;
      fb::press_keys(k, features, c, {}, true, sb::kNoCurveKeys, &near);
      pressed += c.forward > 0;
    }
    if (guard)
      CHECK_MSG(pressed == 0, "W pressed toward the lava " + std::to_string(pressed) + " commands");
    else
      CHECK_MSG(pressed > 20, "without brinkkeys W was pressed only " + std::to_string(pressed));
  }
  // A step off the edge from 40 back, he stands a second, then goes on in short steps; at the
  // edge a short one ends over the lava too, and he stays.
  for (const float back : {40.f, 10.f}) {
    fb::KeyHand k;
    fb::key_hand_init(k, 90, 3);
    const sb::Features features = sb::features_all();
    const fb::KeysNear near{&world, &g, {0, back, 24}, {}};
    int soon = 0, later = 0;
    for (int n = 0; n < 160; n++) {
      sh::MoveCmd c;
      c.msec = 13;
      c.angles = {0, -90, 0};
      c.forward = 320;
      fb::press_keys(k, features, c, {}, true, sb::kNoCurveKeys, &near);
      (n < 70 ? soon : later) += c.forward > 0;
    }
    CHECK(soon == 0);
    CHECK(back > 20 ? later > 20 : later == 0);
  }
  // Already in the lava, facing the ledge: no brink left to keep off, W pressed out (held off the
  // brink there, a bot in e1m4's slime pit pressed nothing for ten minutes).
  {
    fb::KeyHand k;
    fb::key_hand_init(k, 90, 3);
    const sb::Features features = sb::features_all();
    const fb::KeysNear in{&world, &g, {0, -300, -155}, {}};  // afloat, the floor under it
    CHECK_MSG(sb::nav_harm_near(g, in.origin, 192), "no harm near in the lava");
    CHECK_MSG(sb::nav_falls_in_harm(world, in.origin, {0, -236, -155}), "no fall in harm ahead");
    int pressed = 0;
    for (int n = 0; n < 40; n++) {
      sh::MoveCmd c;
      c.msec = 13;
      c.angles = {0, 90, 0};
      c.forward = 320;
      fb::press_keys(k, features, c, {}, false, sb::kNoCurveKeys, &in);
      pressed += c.forward > 0;
    }
    CHECK_MSG(pressed > 20, "in the lava W was pressed only " + std::to_string(pressed));
  }
}
