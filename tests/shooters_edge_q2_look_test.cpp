// Tests: Quake II's effect and render bits read into the picture's look
// (games/shooters_edge/q2/defs/q2_look.hpp, the missiles q2/client/q2_missile.hpp): the shells'
// colours in their order (quad blue, invulnerability red, both magenta, a power shield green, god
// mode white), the plain copy under a shell, see-through (translucent alone, a beam, the BFG), an
// item's spin and glow, the glow's pulse and its floor, the shots' trails by their bits, and a
// body's piece bleeding by its own. The shells and the pulse lifted to Quake (`power_look`): off by
// its switches, its quad and pentagram bits blue and red, its turning items pulsing; Quake II's own
// held to its switch.
//
// ge:summary Tests: Quake II's look bits: shells, see-through, spin, glow pulse, trails
// ge:keywords test q2 render-fx shell quad invulnerability glow pulse translucent trails
// ge:keywords power_look r_powershells r_itempulse q1-shells
// ge:skill render shooter testing
// ge:test tests/shooters_edge_q2_look_test.cpp
#include <cmath>

#include "check.hpp"
#include "shooters_edge/client/demo.hpp"
#include "shooters_edge/client/demo_fx.hpp"
#include "shooters_edge/q2/client/q2_missile.hpp"
#include "shooters_edge/q2/defs/q2_look.hpp"

namespace {

namespace cl = shooters_edge::client;

bool rgb_is(const ge::classic::Q2Look& l, float r, float g, float b) {
  return l.shell && std::abs(l.shell_rgb[0] - r) < 1e-6f && std::abs(l.shell_rgb[1] - g) < 1e-6f &&
         std::abs(l.shell_rgb[2] - b) < 1e-6f;
}

TEST(the_powers_wear_their_shells_in_their_order) {
  CHECK(rgb_is(ge::classic::q2_look(ge::classic::kSqQuad, 0), 0, 0, 1));
  CHECK(rgb_is(ge::classic::q2_look(ge::classic::kSqInvulnerable, 0), 1, 0, 0));
  CHECK(rgb_is(ge::classic::q2_look(ge::classic::kSqQuad | ge::classic::kSqInvulnerable, 0), 1, 0,
               1));
  // A power shield's hit: green, with the colour-shell effect bit the server sends with it.
  CHECK(rgb_is(ge::classic::q2_look(ge::classic::kSqColourShell, ge::classic::kRfShellGreen), 0, 1,
               0));
  // The bits mix: quad with a shield's hit is cyan.
  CHECK(rgb_is(ge::classic::q2_look(ge::classic::kSqQuad | ge::classic::kSqColourShell,
                                    ge::classic::kRfShellGreen),
               0, 1, 1));
  // God mode: all three, white.
  const uint32_t god =
      ge::classic::kRfShellRed | ge::classic::kRfShellGreen | ge::classic::kRfShellBlue;
  CHECK(rgb_is(ge::classic::q2_look(ge::classic::kSqColourShell, god), 1, 1, 1));
  CHECK(rgb_is(ge::classic::q2_look(ge::classic::kSqDoubleDamage, 0), 0.9f, 0.7f, 0));
  CHECK(rgb_is(ge::classic::q2_look(ge::classic::kSqDoubleDamage | ge::classic::kSqQuad, 0), 0.9f,
               0.7f, 1));
  CHECK(rgb_is(ge::classic::q2_look(ge::classic::kSqColourShell, ge::classic::kRfShellLiteGreen),
               0.56f, 0.93f, 0.56f));
  CHECK(rgb_is(ge::classic::q2_look(ge::classic::kSqHalfDamage, 0), 0.56f, 0.59f, 0.45f));
  // Shell bits without the colour-shell effect bit draw none.
  CHECK(!ge::classic::q2_look(0, ge::classic::kRfShellRed).shell);
}

TEST(the_copy_under_a_shell_is_plain) {
  const ge::classic::Q2Look l =
      ge::classic::q2_look(ge::classic::kSqColourShell | ge::classic::kSqRotate,
                           ge::classic::kRfShellGreen | ge::classic::kRfTranslucent);
  CHECK(l.shell);
  CHECK(l.alpha == 1);  // not see-through: its render bits are dropped
  CHECK(l.turns);       // an effect bit still turns it
}

TEST(see_through_by_its_bits) {
  CHECK(ge::classic::q2_look(0, ge::classic::kRfTranslucent).alpha == 0.7f);
  CHECK(ge::classic::q2_look(0, ge::classic::kRfBeam | ge::classic::kRfTranslucent).alpha == 0.3f);
  CHECK(ge::classic::q2_look(ge::classic::kSqBfg, 0).alpha == 0.3f);
  // Translucent with another bit and no beam: the client sets no alpha of its own; drawn solid.
  CHECK(ge::classic::q2_look(0, ge::classic::kRfTranslucent | ge::classic::kRfGlow).alpha == 1);
  CHECK(ge::classic::q2_look(0, 0).alpha == 1);
}

TEST(an_item_turns_and_its_light_pulses) {
  const ge::classic::Q2Look item =
      ge::classic::q2_look(ge::classic::kSqRotate, ge::classic::kRfGlow);
  CHECK(item.turns && item.pulse && !item.shell && item.alpha == 1);
  // The pulse adds 0.1 sin(7 t) a channel, never below 80 % of the light before it.
  float lit[3] = {0.5f, 0.5f, 0.5f};
  ge::classic::q2_pulse(lit, 3.14159265358979 / 14);  // sin = 1
  CHECK(std::abs(lit[0] - 0.6f) < 1e-5f);
  float dark[3] = {0.2f, 0.2f, 0.2f};
  ge::classic::q2_pulse(dark, 3 * 3.14159265358979 / 14);  // sin = -1: 0.1, held at 0.16
  CHECK(std::abs(dark[1] - 0.16f) < 1e-5f);
}

TEST(the_shots_trail_by_their_bits) {
  cl::Missile m;
  CHECK(cl::q2_missile(int(ge::classic::kSqRocket), m) && m.rocket && !m.grenade && !m.bolt);
  CHECK(cl::q2_missile(int(ge::classic::kSqGrenade), m) && m.rocket && m.grenade);
  CHECK(cl::q2_missile(int(ge::classic::kSqBlaster), m) && m.bolt && !m.rocket);
  CHECK(cl::q2_missile(int(ge::classic::kSqHyperblaster), m) && m.bolt);
  CHECK(cl::q2_missile(int(ge::classic::kSqBfg), m) && m.bfg && !m.bolt);
  CHECK(!cl::q2_missile(int(ge::classic::kSqGib), m));
  CHECK(!cl::q2_missile(int(ge::classic::kSqRotate), m));
  // A rocket's trail first when it carries more than one.
  CHECK(cl::q2_missile(int(ge::classic::kSqRocket | ge::classic::kSqBlaster), m) && m.rocket &&
        !m.bolt);
}

TEST(a_body_piece_bleeds_by_its_gib_bit) {
  CHECK(ge::classic::q2_look(ge::classic::kSqGib, 0).bleeds);
  CHECK(ge::classic::q2_look(ge::classic::kSqGib | ge::classic::kSqRotate, 0).bleeds);
  CHECK(!ge::classic::q2_look(ge::classic::kSqRotate, 0).bleeds);
  CHECK(!ge::classic::q2_look(ge::classic::kSqRocket, 0).bleeds);
}

TEST(the_first_game_takes_the_shells_and_the_pulse_only_when_asked) {
  ge::classic::PowerIn quad;
  quad.player = true;
  quad.effects = ge::classic::kFirstQuad;
  CHECK(!ge::classic::power_look(quad, false, false).shell);  // its classic default: the glow alone
  ge::classic::PowerLook l = ge::classic::power_look(quad, true, true);
  CHECK(l.shell && l.shell_rgb[0] == 0 && l.shell_rgb[2] == 1);
  quad.effects =
      ge::classic::kFirstQuad | ge::classic::kFirstPentagram;  // quad and the pentagram: magenta
  l = ge::classic::power_look(quad, true, true);
  CHECK(l.shell && l.shell_rgb[0] == 1 && l.shell_rgb[1] == 0 && l.shell_rgb[2] == 1);
  ge::classic::PowerIn
      pickup;  // the quad's pickup glows by the same bit: no shell, its pulse instead
  pickup.effects = ge::classic::kFirstQuad;
  pickup.model_flags = ge::classic::kFirstRotates;
  CHECK(!ge::classic::power_look(pickup, true, true).shell &&
        ge::classic::power_look(pickup, true, true).pulse);
  ge::classic::PowerIn item;
  item.model_flags = ge::classic::kFirstRotates;
  CHECK(ge::classic::power_look(item, true, true).pulse);
  CHECK(!ge::classic::power_look(item, true, false).pulse);
  item.model_flags = 0;  // a model that does not turn: no item
  CHECK(!ge::classic::power_look(item, true, true).pulse);
  // Quake II's own shell and glow, by its bits, held to the same switches.
  ge::classic::PowerIn sq;
  sq.q2 = sq.shell = true;
  sq.shell_rgb[2] = 1;
  CHECK(ge::classic::power_look(sq, true, true).shell);
  CHECK(!ge::classic::power_look(sq, false, true).shell);
  ge::classic::PowerIn glowing;
  glowing.q2 = glowing.pulse = true;
  CHECK(ge::classic::power_look(glowing, false, true).pulse);
  CHECK(!ge::classic::power_look(glowing, false, false).pulse);
}

TEST(flies_and_a_power_screens_plate_by_their_bits) {
  CHECK(ge::classic::q2_look(ge::classic::kSqFlies, 0).flies && !ge::classic::q2_look(0, 0).flies);
  const ge::classic::Q2Look screen = ge::classic::q2_look(ge::classic::kSqPowerScreen, 0);
  CHECK(screen.power_screen && !screen.shell);
  // A shield's hit: green; with quad's blue the two mix to cyan.
  const ge::classic::Q2Look shield =
      ge::classic::q2_look(ge::classic::kSqColourShell, ge::classic::kRfShellGreen);
  CHECK(shield.shell && shield.shell_rgb[0] == 0 && shield.shell_rgb[1] == 1);
  const ge::classic::Q2Look both = ge::classic::q2_look(
      ge::classic::kSqColourShell | ge::classic::kSqQuad, ge::classic::kRfShellGreen);
  CHECK(both.shell_rgb[1] == 1 && both.shell_rgb[2] == 1);
}

TEST(the_animation_bits_cycle_frames_on_the_shared_clock) {
  // ANIM01: frames 0 and 1 by the half second; ANIM23: 2 and 3; ANIM_ALL: one more each half
  // second; ANIM_ALLFAST: ten a second; none: the entity's own frame.
  CHECK(ge::classic::q2_texture_frame(0x400, 7, 0.0) == 0);
  CHECK(ge::classic::q2_texture_frame(0x400, 7, 0.5) == 1);
  CHECK(ge::classic::q2_texture_frame(0x400, 7, 1.0) == 0);
  CHECK(ge::classic::q2_texture_frame(0x800, 7, 0.25) == 2);
  CHECK(ge::classic::q2_texture_frame(0x800, 7, 0.75) == 3);
  CHECK(ge::classic::q2_texture_frame(0x1000, 7, 1.6) == 3);
  CHECK(ge::classic::q2_texture_frame(0x2000, 7, 1.25) == 12);
  CHECK(ge::classic::q2_texture_frame(0, 7, 1.25) == 7);
  // The first bit wins: ANIM01 over ANIM_ALLFAST.
  CHECK(ge::classic::q2_texture_frame(0x2400, 7, 1.25) == 0);
}

TEST(flags_tags_ion_and_plasma_bolts_carry_their_own_trail_and_light) {
  using M = ge::classic::Q2Look::Missile;
  CHECK(ge::classic::q2_look(ge::classic::kSqFlag1, 0).missile == M::flag1);
  CHECK(ge::classic::q2_look(ge::classic::kSqFlag2, 0).missile == M::flag2);
  CHECK(ge::classic::q2_look(ge::classic::kSqTagTrail, 0).missile == M::tag);
  CHECK(ge::classic::q2_look(ge::classic::kSqIonRipper, 0).missile == M::ion);
  CHECK(ge::classic::q2_look(ge::classic::kSqBlueHyperblaster, 0).missile == M::blue);
  CHECK(ge::classic::q2_look(ge::classic::kSqPlasma, 0).missile == M::plasma);
  // The branch order: a rocket's wins over a flag, a gib's over a flag (no trail of these).
  CHECK(ge::classic::q2_look(ge::classic::kSqRocket | ge::classic::kSqFlag1, 0).missile ==
        M::rocket);
  CHECK(ge::classic::q2_look(ge::classic::kSqGib | ge::classic::kSqFlag1, 0).missile == M::none);
  CHECK(ge::classic::q2_look(ge::classic::kSqGreenGib | ge::classic::kSqIonRipper, 0).missile ==
        M::none);
  // A green gib bleeds green unless an earlier branch takes it.
  CHECK(ge::classic::q2_look(ge::classic::kSqGreenGib, 0).green_blood &&
        ge::classic::q2_look(ge::classic::kSqGreenGib, 0).bleeds);
  CHECK(!ge::classic::q2_look(ge::classic::kSqGreenGib | ge::classic::kSqFlag2, 0).green_blood);
  // See-through: a plasma bolt at 0.6, a sphere at 0.3 (0.6 with the tracker's trail).
  CHECK(ge::classic::q2_look(ge::classic::kSqPlasma, 0).alpha == 0.6f);
  CHECK(ge::classic::q2_look(ge::classic::kSqSphereTrans, 0).alpha == 0.3f);
  CHECK(ge::classic::q2_look(ge::classic::kSqSphereTrans | ge::classic::kSqTrackerTrail, 0).alpha ==
        0.6f);
}

TEST(the_trap_and_the_trackers_marks_and_spinning_lights_by_their_bits) {
  using M = ge::classic::Q2Look::Missile;
  CHECK(ge::classic::q2_look(ge::classic::kSqTrap, 0).missile == M::trap);
  CHECK(ge::classic::q2_look(ge::classic::kSqTracker, 0).missile == M::tracker);
  CHECK(ge::classic::q2_look(ge::classic::kSqTrackerTrail, 0).missile == M::tracker_shell);
  CHECK(ge::classic::q2_look(ge::classic::kSqTrackerTrail | ge::classic::kSqTracker, 0).missile ==
        M::tracker_dark);
  CHECK(ge::classic::q2_look(ge::classic::kSqGib | ge::classic::kSqTrap, 0).missile ==
        M::none);  // the gib's branch
  CHECK(ge::classic::q2_look(ge::classic::kSqFlag1 | ge::classic::kSqTrap, 0).missile ==
        M::trap);  // the trap's first
  CHECK(ge::classic::q2_look(ge::classic::kSqTracker | ge::classic::kSqIonRipper, 0).missile ==
        M::tracker);
  // Spinning lights spin unless the rotate bit turns it its own way.
  CHECK(ge::classic::q2_look(ge::classic::kSqSpinningLights, 0).spinning);
  CHECK(!ge::classic::q2_look(ge::classic::kSqSpinningLights | ge::classic::kSqRotate, 0).spinning);
  cl::Missile m;
  CHECK(cl::q2_missile(int(ge::classic::kSqSpinningLights), m) && m.q2_spin && m.q2_mark == 0);
}

TEST(full_bright_min_light_and_bob_by_their_bits) {
  CHECK(ge::classic::q2_look(0, ge::classic::kRfFullBright).full_bright &&
        !ge::classic::q2_look(0, 0).full_bright);
  CHECK(ge::classic::q2_look(0, ge::classic::kRfMinLight).min_light);
  CHECK(ge::classic::q2_look(ge::classic::kSqBob, 0).bobs);
  CHECK(ge::classic::q2_bob_units(0) == 0 &&
        std::abs(ge::classic::q2_bob_units(0.4 * 3.14159265358979 / 2) - 5) < 1e-6);
}

// The mission pack's disguise: the render bit read, and a figure's look turned to its folder's
// disguise skin (male when the look names no folder).
TEST(the_disguise_wears_its_folders_disguise_skin) {
  CHECK(ge::classic::q2_look(0, ge::classic::kRfUseDisguise).disguise);
  CHECK(!ge::classic::q2_look(0, 0).disguise);
  CHECK(ge::classic::q2_disguised("female/athena") == "female/disguise");
  CHECK(ge::classic::q2_disguised("cyborg/oni911") == "cyborg/disguise");
  CHECK(ge::classic::q2_disguised("") == "male/disguise");
}

// The custom skin bit: the skin number names a picture of the server's list, worn in place of the
// model's own skin, read only from an extended server or recording.
TEST(a_custom_skin_wears_a_picture_of_the_servers_list) {
  CHECK(ge::classic::q2_picture_path("i_health") == "pics/i_health.pcx");
  CHECK(ge::classic::q2_picture_path("/models/x/skin.pcx") == "models/x/skin.pcx");
  CHECK(ge::classic::q2_picture_path("\\players/a.pcx") == "players/a.pcx");
  const std::vector<std::string> images = {"", "/models/x/skin.pcx", ""};
  CHECK(ge::classic::q2_custom_skin(ge::classic::kRfCustomSkin, 1, images) == "models/x/skin.pcx");
  CHECK(ge::classic::q2_custom_skin(0, 1, images).empty());  // the bit clear
  CHECK(
      ge::classic::q2_custom_skin(ge::classic::kRfCustomSkin, 2, images).empty());  // no name there
  CHECK(
      ge::classic::q2_custom_skin(ge::classic::kRfCustomSkin, 3, images).empty());  // past the list
  CHECK(ge::classic::q2_custom_skin(ge::classic::kRfCustomSkin, 0, images)
            .empty());  // the list's empty first
  CHECK(cl::q2_extended(3434) && cl::q2_extended(3436) && !cl::q2_extended(34));
}

}  // namespace

TEST(through_infra_red_goggles_a_marked_model_is_drawn_red_and_unlit) {
  const uint32_t warm = ge::classic::kRfIrVisible;
  CHECK(!ge::classic::q2_infra_red(0, warm, false, false));  // no goggles on
  CHECK(ge::classic::q2_infra_red(ge::classic::kQ2RdIrGoggles, warm, false, false));
  CHECK(!ge::classic::q2_infra_red(ge::classic::kQ2RdIrGoggles, 0, false, false));  // not marked
  CHECK(!ge::classic::q2_infra_red(ge::classic::kQ2RdIrGoggles, warm, true,
                                   false));  // a shell holds it
  CHECK(!ge::classic::q2_infra_red(ge::classic::kQ2RdIrGoggles, warm, false,
                                   true));  // full light holds it
}
