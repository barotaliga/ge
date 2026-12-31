// Tests: the listen server's HUD, powers, weapon in hand and sounds. The HUD reads the launcher and
// its rockets and counts the powers down; the quad's and the shield's glow, the shield taking a
// blast; the hand raises the launcher and sees one shot a rocket; a demo's and a Quake II
// recording's hand; r_viewmodellastfired; a mod's named effects (pointparticles, trailparticles);
// the window hears its own game and a campaign's looping sounds.
//
// ge:summary Tests: the listen server's HUD status, powers, held weapon, named effects and sounds
// ge:keywords test listen-server hud-status held-weapon step_held quad shield powers pointparticles
// ge:keywords trailparticles named-effect sounds
// ge:skill shooter quakec testing

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>
#include "audio/synth.hpp"
#include "audio/wav.hpp"
#include "bot/brain/party.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "golden.hpp"
#include "quakec/vm.hpp"
#include "save/file.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/held/held.hpp"
#include "shooters_edge/client/held/weapon_groups.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/listen/listen_record.hpp"
#include "shooters_edge/client/listen/listen_sound.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/remix/remix.hpp"
#include "shooters_edge/client/view/present.hpp"
#include "shooters_edge/client/view/view.hpp"
#include "shooters_edge/client/window/controls.hpp"
#include "shooters_edge/client/window/settings.hpp"
#include "shooters_edge/games/q1/net/qw_game.hpp"
#include "shooters_edge/games/q1/server/qvm_server.hpp"
#include "shooters_edge/games/q1/server/qvm_test_mod.hpp"
#include "shooters_edge/games/q2/client/q2_demo_mvd2.hpp"
#include "shooters_edge/games/q2/client/q2_held.hpp"
#include "shooters_edge/games/q2/client/q2_worn_bar.hpp"
#include "shooters_edge/games/q2/defs/q2_move.hpp"
#include "shooters_edge/games/q2/server/q2_items.hpp"
#include "shooters_edge/games/q2/server/q2_native.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "shooters_edge/view/weapons.hpp"
#include "shooters_edge_campaign_fixture.hpp"
#include "temp_dir.hpp"
#include "vfs/pak.hpp"

namespace {

namespace cl = shooters_edge::client;

namespace br = ge::bsp;

namespace sh = ge::shooter;

br::Entity entity(std::initializer_list<std::pair<std::string, std::string>> pairs) {
  br::Entity e;
  for (const auto& p : pairs) e.pairs.push_back(p);
  return e;
}

// The fixture halls with a deathmatch spot in the hall facing east, a rocket launcher under it.
std::vector<uint8_t> halls() {
  br::Fixture f = br::sample_fixture();
  f.entities.push_back(
      entity({{"classname", "info_player_deathmatch"}, {"origin", "128 192 40"}, {"angle", "0"}}));
  f.entities.push_back(entity({{"classname", "weapon_rocketlauncher"}, {"origin", "128 192 0"}}));
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(br::write_bsp(f, br::Family::v29, &bytes, &error), error);
  return bytes;
}

std::vector<uint8_t> pack(const std::vector<std::pair<std::string, std::vector<uint8_t>>>& files) {
  std::vector<uint8_t> out;
  std::string error;
  CHECK_MSG(ge::vfs::write_pak(files, &out, &error), error);
  return out;
}

const ge::quakec::Progs& baseline() {
  static const ge::quakec::Progs p = [] {
    ge::quakec::Progs out;
    std::string error;
    CHECK_MSG(cl::baseline_progs(out, error), error);
    return out;
  }();
  return p;
}

// The listen server on the halls, found in the second of two packs; `lines` run on its server.
bool start(cl::Listen& l, const std::vector<std::string>& lines = {},
           const std::vector<uint8_t>* module = nullptr, const std::string* library = nullptr,
           int port = 0, const std::string& masters = "") {
  cl::SearchPath files;
  std::string error;
  CHECK(cl::add_archive(files, "pak0.pak", pack({{"maps/halls.bsp", {1, 2, 3}}}), error));
  CHECK(cl::add_archive(files, "pak1.pak", pack({{"maps/halls.bsp", halls()}}), error));
  std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(files, "halls", error);
  CHECK_MSG(map != nullptr, error);
  if (!map) return false;
  cl::ListenOptions opt = shooters_edge::net::listen_options();
  opt.arsenal.insert(opt.arsenal.end(), lines.begin(), lines.end());
  opt.module = module;
  opt.native_library = library;
  opt.port = port;
  opt.masters = masters;
  const bool ok = cl::listen_start(l, baseline(), std::move(map), opt, error);
  CHECK_MSG(ok, error);
  return ok;
}

struct Rjump {
  std::vector<std::vector<uint64_t>> rows;  // every 10th frame: frame, x, y, z, vz, health
  float ground_z = 0;
  float jump_peak = 0;    // the plain jump's highest origin
  float rocket_peak = 0;  // the rocket jump's
  float health_before = 0, health_after = 0;
  float rockets_before = 0, rockets_after = 0;
  int weapon = 0;
  std::vector<std::string> sounds;  // what the server started for the player, by name, in order
};

uint64_t bits(float f) {
  uint32_t u = 0;
  std::memcpy(&u, &f, 4);
  return u;
}

Rjump rocket_jump() {
  Rjump r;
  cl::Listen l;
  if (!start(l)) return r;
  sh::MoveCmd idle;
  const auto run = [&](int frames, sh::MoveCmd cmd, float* peak) {
    for (int i = 0; i < frames; i++) {
      cl::listen_frame(l, cmd);
      cmd.impulse = 0;
      for (const cl::DemoSound& d : l.sounds)
        r.sounds.push_back(l.server->sounds[static_cast<size_t>(d.sound)]);
      l.sounds.clear();
      const sh::Edict& me = l.server->sv.edicts[1];
      if (peak) *peak = std::max(*peak, me.origin.z);
      if (l.frames % 10 == 0)
        r.rows.push_back({static_cast<uint64_t>(l.frames), bits(me.origin.x), bits(me.origin.y),
                          bits(me.origin.z), bits(me.velocity.z), bits(me.health)});
    }
  };
  run(80, idle, nullptr);  // the spawn, the fall onto the launcher, picked up
  l.impulse = 7;           // the rocket launcher in hand
  run(80, idle, nullptr);  // and ready to fire
  r.ground_z = l.server->sv.edicts[1].origin.z;
  r.weapon = static_cast<int>(cl::field_named(l, 1, "weapon"));
  sh::MoveCmd walk;
  walk.forward = 400;
  run(15, walk, nullptr);  // a few steps into the hall (the east doorway's low lintel is far)
  run(60, idle, nullptr);  // and stopped
  sh::MoveCmd jump;
  jump.buttons = sh::kButtonJump;
  r.jump_peak = r.ground_z;
  run(1, jump, &r.jump_peak);
  run(80, idle, &r.jump_peak);  // up and down again
  // The rocket jump: straight down, jump and fire together.
  r.health_before = l.server->sv.edicts[1].health;
  r.rockets_before = cl::field_named(l, 1, "ammo_rockets");
  l.view.x = 89;
  sh::MoveCmd both;
  both.buttons = sh::kButtonJump | sh::kButtonAttack;
  r.rocket_peak = r.ground_z;
  run(2, both, &r.rocket_peak);
  run(120, idle, &r.rocket_peak);
  r.health_after = l.server->sv.edicts[1].health;
  r.rockets_after = cl::field_named(l, 1, "ammo_rockets");
  return r;
}

const Rjump& the_jump() {
  static const Rjump r = rocket_jump();
  return r;
}

void set_field(cl::Listen& l, int entity, const char* name, float value) {
  const ge::quakec::Def* d = ge::quakec::find_field(*l.progs, name);
  CHECK_MSG(d != nullptr, std::string("the baseline mod has no field ") + name);
  if (d != nullptr) {
    *ge::quakec::entity_field(shooters_edge::server::qc_of(*l.rules)->q.vm, entity, d->offset) =
        std::bit_cast<uint32_t>(value);
  }
}

// A floored hall of brushes walled round with a start in the middle and a co-op start beside it.
std::vector<uint8_t> brush_hall() {
  br::BrushWorld world;
  world.models.resize(1);
  const auto box = [&](float x0, float y0, float z0, float x1, float y1, float z1) {
    const float lo[3] = {x0, y0, z0}, hi[3] = {x1, y1, z1};
    world.models[0].push_back(br::box_brush(lo, hi, sh::kSqSolid, "world/wall"));
  };
  box(-512, -512, -16, 512, 512, 0);
  box(-528, -512, -16, -512, 512, 256);
  box(512, -512, -16, 528, 512, 256);
  box(-528, 512, -16, 528, 528, 256);
  box(-528, -528, -16, 528, -512, 256);
  world.entities.push_back(
      entity({{"classname", "info_player_start"}, {"origin", "0 0 24"}, {"angle", "90"}}));
  world.entities.push_back(
      entity({{"classname", "info_player_coop"}, {"origin", "96 0 24"}, {"angle", "90"}}));
  std::vector<uint8_t> bsp;
  std::string error;
  CHECK_MSG(br::write_brush_world(world, &bsp, &error), error);
  return bsp;
}

}  // namespace

TEST(the_hud_reads_the_launcher_and_its_rockets) {
  cl::Listen l;
  if (!start(l)) return;
  for (int i = 0; i < 80; i++) cl::listen_frame(l, {});
  l.impulse = 7;
  for (int i = 0; i < 40; i++) cl::listen_frame(l, {});
  const shooters_edge::hud::Status s = cl::status_of(l, 1.0);
  CHECK(s.weapon == shooters_edge::hud::Weapon::rocket_launcher);
  CHECK(s.has(shooters_edge::hud::Weapon::rocket_launcher));
  CHECK(s.ammo[2] > 0);
  CHECK(s.health == 100);
  ge::camera::FirstPersonRow row;
  const ge::camera::Subject sub = cl::subject_of(l, row);
  CHECK(std::fabs(sub.pos.y) < 0.01);  // the feet on the floor at z 0
  CHECK(row.eye_stand_m > 1.0 && row.eye_stand_m < 1.3);
  CHECK(std::fabs(sub.look_yaw - 1.5707963) < 1e-3);  // facing east (+x) is heading pi/2
}

TEST(the_powers_glow_round_their_holder_the_shield_takes_the_blast_and_both_run_out) {
  cl::Listen l;
  if (!start(l)) return;
  for (int i = 0; i < 80; i++) cl::listen_frame(l, {});
  l.impulse = 7;
  for (int i = 0; i < 80; i++) cl::listen_frame(l, {});
  const float now = static_cast<float>(l.server->sv.time);
  set_field(l, 1, "super_damage_finished", now + 30);
  set_field(l, 1, "invincible_finished", now + 30);
  cl::listen_frame(l, {});
  // EF_DIMLIGHT | EF_BLUE | EF_RED: the quad's blue and the shield's red round him.
  CHECK(static_cast<int>(cl::field_named(l, 1, "effects")) == (8 | 64 | 128));
  // A rocket at his own feet takes nothing off him under the shield.
  const float health = l.server->sv.edicts[1].health;
  l.view.x = 89;
  sh::MoveCmd fire;
  fire.buttons = sh::kButtonAttack;
  for (int i = 0; i < 2; i++) cl::listen_frame(l, fire);
  for (int i = 0; i < 60; i++) cl::listen_frame(l, {});
  CHECK_MSG(l.server->sv.edicts[1].health == health,
            "the shield let the blast through: health " +
                std::to_string(l.server->sv.edicts[1].health) + " of " + std::to_string(health));
  // Both run out: the glow goes with them.
  const float later = static_cast<float>(l.server->sv.time);
  set_field(l, 1, "super_damage_finished", later + 0.05f);
  set_field(l, 1, "invincible_finished", later + 0.05f);
  for (int i = 0; i < 10; i++) cl::listen_frame(l, {});
  CHECK(static_cast<int>(cl::field_named(l, 1, "effects")) == 0);
}

TEST(the_hand_raises_the_launcher_and_sees_one_shot_a_rocket) {
  cl::Listen l;
  if (!start(l)) return;
  cl::ViewState shown;
  cl::HeldState held;
  const shooters_edge::view::ViewSettings settings;
  constexpr double kTic = 0.013;
  double t = 0;
  shooters_edge::view::HandFrame f;
  const auto run = [&](int frames, sh::MoveCmd cmd) {
    for (int i = 0; i < frames; i++) {
      cl::listen_frame(l, cmd);
      cmd.impulse = 0;
      t += kTic;
      cl::frame_view(l, shown, 1, t, kTic);
      f = cl::step_held(l, shown, held, settings, {}, t, kTic);
    }
  };
  run(80, {});
  CHECK(held.shots == 0);  // the spawn sets attack_finished to now: no shot
  l.impulse = 7;
  run(80, {});
  CHECK(f.weapon == shooters_edge::view::Weapon::rocket_launcher);
  CHECK(!f.switching);
  sh::MoveCmd fire;
  fire.buttons = sh::kButtonAttack;
  run(1, fire);
  run(40, {});
  CHECK(held.shots == 1);
}

// The baseline mod's body cycles (common/player.qc): the run cycle (6-11, a gun in hand) while he
// moves across the plan, a frame every 0.1 s; the stand cycle (12-16) once he is still. The rule
// reads the speed across the plan alone, so a swimmer runs as a walker does (lab se-swim).
TEST(the_player_s_body_runs_while_he_moves_and_stands_when_still) {
  cl::Listen l;
  if (!start(l)) return;
  const auto frame = [&] { return static_cast<int>(cl::field_named(l, 1, "frame")); };
  for (int i = 0; i < 80; i++) cl::listen_frame(l, {});
  CHECK(frame() >= 12 && frame() <= 16);
  sh::MoveCmd walk;
  walk.forward = 200;
  std::vector<int> seen;
  for (int i = 0; i < 60; i++) {  // 0.78 s: the cycle round once and on
    cl::listen_frame(l, walk);
    if (seen.empty() || seen.back() != frame()) seen.push_back(frame());
  }
  CHECK(seen.size() >= 7);
  for (size_t k = 1; k < seen.size(); k++) CHECK(seen[k] >= 6 && seen[k] <= 11);
  for (int i = 0; i < 80; i++) cl::listen_frame(l, {});
  CHECK(frame() >= 12 && frame() <= 16);
}

TEST(a_demo_s_hand_holds_the_recorder_s_weapon_none_without_a_view_model_and_sinks_dead) {
  cl::DemoState s;
  s.stats[cl::kStatHealth] = 100;
  s.stats[cl::kStatWeapon] = 5;         // a view model's index
  s.stats[cl::kStatActiveWeapon] = 32;  // the rocket launcher's item bit
  cl::HeldState held;
  const shooters_edge::view::ViewSettings settings;
  const ge::render::FrameView frame;
  const auto step = [&] { return cl::step_demo_held(s, held, settings, {}, frame, 0, 0.013); };
  const shooters_edge::view::HandFrame f = step();
  CHECK(f.drawn);
  CHECK(f.weapon == shooters_edge::view::Weapon::rocket_launcher);
  s.stats[cl::kStatWeapon] = 0;  // a spectator's recording
  CHECK(!step().drawn);
  s.stats[cl::kStatWeapon] = 5;
  for (int i = 0; i < 60; i++) step();  // up again
  s.stats[cl::kStatHealth] = 0;         // dead: the weapon sinks, then is gone
  s.stats[cl::kStatWeapon] = 0;         // the recording clears it at once
  CHECK(step().drawn);
  for (int i = 0; i < 60; i++) step();  // 0.78 s, past kDeathLowerS
  CHECK(!step().drawn);
  s.stats[cl::kStatHealth] = 100;
  s.stats[cl::kStatWeapon] = 5;
  s.intermission = true;
  CHECK(!step().drawn);
}

// A recording's or a server's weapon bobs and swings with the walk as on a map played here (its
// eyes' speed, footing and bob); without a walk it stands still.
TEST(a_watched_hand_bobs_with_the_walk_as_on_a_map_played_here) {
  cl::DemoState s;
  s.stats[cl::kStatHealth] = 100;
  s.stats[cl::kStatWeapon] = 5;
  s.stats[cl::kStatActiveWeapon] = 32;
  const shooters_edge::view::ViewSettings settings;
  const ge::render::FrameView frame;
  cl::DemoEyes walk;
  walk.velocity = {320, 0, 0};
  walk.was_grounded = true;
  walk.eyes.bob = 0.02;
  cl::HeldState still, walking;
  double moved = 0;
  for (int i = 0; i < 60; i++) {
    const auto a = cl::step_demo_held(s, still, settings, {}, frame, 0, 0.013);
    const auto b = cl::step_demo_held(s, walking, settings, {}, frame, 0, 0.013, &walk);
    for (int k = 0; k < 3; k++)
      moved = std::max(moved, std::abs(a.placement.shift_m[k] - b.placement.shift_m[k]));
  }
  CHECK(moved > 1e-4);
}

// A Quake II recording names the held weapon by its view model among the level's models; Quake's
// items bits it never sends, so the hand held the blaster through every recording.
TEST(a_quake_ii_recording_s_hand_holds_the_weapon_its_view_model_names) {
  cl::DemoState s;
  s.format = cl::DemoFormat::q2;
  s.module = cl::client_module("q2");  // as a Quake II recording begins (q2_stream_begin)
  s.models = {"",
              "maps/base1.bsp",
              "models/weapons/v_blast/tris.md2",
              "models/weapons/v_shotg/tris.md2",
              "models/weapons/v_boomer/tris.md2",
              "models/monsters/soldier/tris.md2",
              "models/weapons/v_beamer2/tris.md2"};
  const auto row = [](std::string_view model) {
    for (int k = 0; k < shooters_edge::server::kSqWeaponCount; k++)
      if (shooters_edge::server::kSqWeapons[static_cast<size_t>(k)].view_model == model) return k;
    return -1;
  };
  s.stats[cl::kStatWeapon] = 3;
  CHECK(cl::q2_demo_weapon(s) == row("models/weapons/v_shotg/tris.md2"));
  CHECK(cl::q2_demo_weapon(s) != 0);
  s.stats[cl::kStatWeapon] = 4;  // The Reckoning's ion ripper
  CHECK(cl::q2_demo_weapon(s) == row("models/weapons/v_boomer/tris.md2"));
  s.stats[cl::kStatWeapon] = 5;  // not a weapon's model: the blaster
  CHECK(cl::q2_demo_weapon(s) == 0);
  s.stats[cl::kStatWeapon] = 6;  // Ground Zero's beam while it burns: its lit model
  CHECK(cl::q2_demo_weapon(s) == row("models/weapons/v_beamer/tris.md2"));
  s.stats[cl::kStatWeapon] = 99;  // past the list
  CHECK(cl::q2_demo_weapon(s) == 0);
  s.stats[cl::kStatHealth] = 100;
  s.stats[cl::kStatWeapon] = 3;
  cl::HeldState held;
  const shooters_edge::view::ViewSettings settings;
  const ge::render::FrameView frame;
  const shooters_edge::view::HandFrame f =
      cl::step_demo_held(s, held, settings, {}, frame, 0, 0.013);
  CHECK(static_cast<int>(f.weapon) == row("models/weapons/v_shotg/tris.md2"));
}

// Quake's axe held under Quake II's rules is on the frame the rules send for its own model, and as
// high as Quake holds it over its status bar.
TEST(quake_s_weapon_under_quake_ii_s_rules_is_held_as_quake_holds_it) {
  cl::DemoState s;
  s.format = cl::DemoFormat::q2;
  s.module = cl::client_module("q2");
  s.models = {"", "maps/q2dm1.bsp", "progs/v_axe.mdl", "models/weapons/v_shotg/tris.md2"};
  s.serverinfo = {{"cr_enabled", "1"}, {"cr_items", "q1"}};
  const int axe = static_cast<int>(shooters_edge::server::SqWeapon::q1_axe);
  for (int frame = 0; frame < 9; ++frame) CHECK(s.module->demo_frame(s, axe, frame, 9) == frame);
  CHECK(s.module->demo_frame(s, axe, 40, 9) == 0);
  shooters_edge::view::ViewSettings settings;
  settings.classic = true;
  const ge::render::FrameView frame;
  const auto eye_up = [&](int model, double lift) {
    settings.classic_lift = lift;
    s.stats[cl::kStatHealth] = 100;
    s.stats[cl::kStatWeapon] = model;
    cl::HeldState held;
    held.hand.at_eye = true;
    const auto f = cl::step_demo_held(s, held, settings, {}, frame, 0, 0.013);
    return f.placement.shift_m[1];
  };
  CHECK(eye_up(2, 2) > eye_up(2, 0));
  CHECK(eye_up(3, 2) == eye_up(3, 0));
}

// Quake II's shots light the room in their own colours, whoever's rules the weapon is held under;
// another game's weapon has none of its own.
TEST(a_shot_lights_the_room_in_its_games_colour) {
  float rgb[3] = {1, 1, 1};
  CHECK(cl::shot_colour("models/weapons/v_shotg/tris.md2", rgb));
  CHECK(rgb[0] == 1 && rgb[1] == 1 && rgb[2] == 0);
  CHECK(cl::shot_colour("models/weapons/v_rail/tris.md2", rgb));
  CHECK(rgb[0] == 0.5f && rgb[1] == 0.5f && rgb[2] == 1);
  CHECK(!cl::shot_colour("progs/v_shot.mdl", rgb));
  CHECK(!cl::shot_colour("", rgb));
}

// Quake's rules holding Quake II's shotgun raise it as a level begins (its pump worked); it is
// drawn up already, and the next weapon taken up is raised.
TEST(a_level_begins_with_the_weapon_up_not_raised) {
  ge::viewmodel::HeldModel gun;
  gun.rest = 19;
  gun.frames.resize(40);
  gun.clips.push_back({.name = "fire", .first = 8, .count = 11});
  cl::StartHand start;
  for (int frame = 0; frame < 8; frame++) CHECK(cl::start_drawn(gun, start, 1, frame) == 19);
  CHECK(!start.up);
  CHECK(cl::start_drawn(gun, start, 1, 19) == 19 && start.up);
  for (int frame = 0; frame < 19; frame++) CHECK(cl::start_drawn(gun, start, 1, frame) == frame);
  // Another weapon taken up before the first was ready is raised, and so is the first after it.
  cl::StartHand swapped;
  CHECK(cl::start_drawn(gun, swapped, 1, 2) == 19);
  CHECK(cl::start_drawn(gun, swapped, 2, 0) == 0);
  CHECK(cl::start_drawn(gun, swapped, 1, 0) == 0);
  // A shot is never hidden, and a model with no raise of its own is drawn as sent.
  cl::StartHand shot;
  CHECK(cl::start_drawn(gun, shot, 1, 8) == 8 && shot.up);
  gun.rest = 0;
  cl::StartHand plain;
  CHECK(cl::start_drawn(gun, plain, 1, 3) == 3);
}

TEST(a_predicted_shot_or_the_server_s_shot_sound_fires_the_hand_once) {
  // net/remote_weapon.hpp counts each predicted shot in own_shots: the hand fires on each, once.
  cl::DemoState s;
  s.stats[cl::kStatHealth] = 100;
  s.stats[cl::kStatWeapon] = 5;
  s.stats[cl::kStatActiveWeapon] = 8;  // the super nailgun
  s.format = cl::DemoFormat::client;
  s.players.resize(32);
  cl::HeldState held;
  const shooters_edge::view::ViewSettings settings;
  const ge::render::FrameView frame;
  const auto step = [&] { return cl::step_demo_held(s, held, settings, {}, frame, 0, 0.013); };
  CHECK(!step().fired);
  s.own_shots = 1;
  CHECK(step().fired);
  CHECK(!step().fired);
  s.own_shots = 3;  // two in one window frame: one shot drawn
  CHECK(step().fired);
  // Unpredicted, under rules that never animate the weapon: the server's weapon sound on the
  // player fires the hand, once per frame read (a Quake join, a demo of our server).
  s.sounds = {"", "weapons/spike2.wav", "player/axhit2.wav"};
  cl::DemoSound snd;
  snd.entity = 1;
  snd.channel = 1;
  snd.sound = 2;  // not a shot
  s.started = {snd};
  s.frames = 10;
  CHECK(!step().fired);
  s.started[0].sound = 1;
  s.frames = 11;
  CHECK(step().fired);
  CHECK(!step().fired);  // the same frame read: not again
  // A server whose rules never send a weapon frame other than 0 leaves the frames to the hand.
  CHECK(!held.frames_live);
  s.players[0].weapon_frame = 2;
  step();
  CHECK(held.frames_live);
}

TEST(r_viewmodellastfired_keeps_a_recording_s_last_fired_weapon_while_another_is_looked_at) {
  cl::DemoState s;
  s.stats[cl::kStatHealth] = 100;
  s.stats[cl::kStatWeapon] = 5;
  s.stats[cl::kStatActiveWeapon] = 32;  // the rocket launcher
  s.format = cl::DemoFormat::single;
  cl::HeldState held;
  held.recording = true;
  shooters_edge::view::ViewSettings settings;
  settings.last_fired = true;
  const ge::render::FrameView frame;
  const auto step = [&] { return cl::step_demo_held(s, held, settings, {}, frame, 0, 0.013); };
  s.weapon_frame = 3;  // firing
  CHECK(step().weapon == shooters_edge::view::Weapon::rocket_launcher);
  s.weapon_frame = 0;
  s.stats[cl::kStatActiveWeapon] = 1;  // the shotgun looked at, not fired
  CHECK(held.last_fired == static_cast<int>(shooters_edge::view::Weapon::rocket_launcher));
  CHECK(step().weapon == shooters_edge::view::Weapon::rocket_launcher);
  s.weapon_frame = 1;  // the shotgun fires: it is shown from now on (switched to)
  for (int i = 0; i < 40; i++) step();
  CHECK(held.last_fired == static_cast<int>(shooters_edge::view::Weapon::shotgun));
  s.weapon_frame = 0;
  for (int i = 0; i < 40; i++) step();
  CHECK(step().weapon == shooters_edge::view::Weapon::shotgun);
  // Off, or a server joined: the weapon held.
  s.stats[cl::kStatActiveWeapon] = 32;
  held.recording = false;
  for (int i = 0; i < 40; i++) step();
  CHECK(step().weapon == shooters_edge::view::Weapon::rocket_launcher && held.last_fired == -1);
  // A stuffed text's item-taken lines.
  CHECK(cl::bonus_lines("bf\n") == 1 && cl::bonus_lines("bf\nbf\n") == 2);
  CHECK(cl::bonus_lines("bfx\n") == 0 && cl::bonus_lines("say bf\n") == 0);
}

// Our own rules name no item constants: the ring, the suit and the keys are read by the bits every
// Quake program shares, and the ring turns the weapon in hand to glass.
TEST(the_ring_the_suit_and_the_keys_are_seen_in_a_game_played_here) {
  namespace hud = shooters_edge::hud;
  cl::Listen l;
  if (!start(l)) return;
  for (int i = 0; i < 80; i++) cl::listen_frame(l, {});
  CHECK(!cl::status_of(l, 1.0).powered(hud::Power::cloak));
  const float now = static_cast<float>(l.server->sv.time);
  const float items = cl::field_named(l, 1, "items");
  set_field(l, 1, "items",
            items + 131072 + 524288 + 2097152);  // the silver key, the ring, the suit
  set_field(l, 1, "invisible_finished", now + 30);
  set_field(l, 1, "suit_finished", now + 20);
  cl::listen_frame(l, {});
  const hud::Status s = cl::status_of(l, 1.0);
  const auto left = [&](hud::Power p) { return s.power_s[static_cast<size_t>(p)]; };
  CHECK(s.key_silver && !s.key_gold);
  CHECK(left(hud::Power::cloak) > 29 && left(hud::Power::cloak) <= 30);
  CHECK(left(hud::Power::suit) > 19 && left(hud::Power::suit) <= 20);
  const shooters_edge::view::ViewSettings settings;
  cl::HeldState h;
  cl::ViewState v;
  shooters_edge::view::HandFrame f;
  for (int i = 0; i < 60; i++) {
    cl::listen_frame(l, {});
    cl::frame_view(l, v, 1, 1 + i / 60.0, 1 / 60.0);
    f = cl::step_held(l, v, h, settings, {}, 1 + i / 60.0, 1 / 60.0);
  }
  CHECK(f.cloak == 1);
}

TEST(the_hud_counts_down_the_quad_and_the_shield_and_drops_them_when_they_run_out) {
  cl::Listen l;
  if (!start(l)) return;
  for (int i = 0; i < 80; i++) cl::listen_frame(l, {});
  namespace hud = shooters_edge::hud;
  CHECK(!cl::status_of(l, 1.0).powered(hud::Power::damage));
  CHECK(!cl::status_of(l, 1.0).powered(hud::Power::shield));
  const float now = static_cast<float>(l.server->sv.time);
  const float items = cl::field_named(l, 1, "items");
  set_field(l, 1, "items", items + 1048576 + 4194304);  // IT_INVULNERABILITY + IT_QUAD
  set_field(l, 1, "super_damage_finished", now + 30);
  set_field(l, 1, "invincible_finished", now + 20);
  cl::listen_frame(l, {});
  const hud::Status s = cl::status_of(l, 1.0);
  CHECK(s.powered(hud::Power::damage) && s.powered(hud::Power::shield));
  const double quad = s.power_s[static_cast<size_t>(hud::Power::damage)];
  const double shield = s.power_s[static_cast<size_t>(hud::Power::shield)];
  CHECK_MSG(quad > 29 && quad <= 30, "the quad's seconds: " + std::to_string(quad));
  CHECK_MSG(shield > 19 && shield <= 20, "the shield's seconds: " + std::to_string(shield));
  // Both run out: the mod takes the bits off, and the HUD drops them.
  const float later = static_cast<float>(l.server->sv.time);
  set_field(l, 1, "super_damage_finished", later + 0.05f);
  set_field(l, 1, "invincible_finished", later + 0.05f);
  for (int i = 0; i < 10; i++) cl::listen_frame(l, {});
  const hud::Status gone = cl::status_of(l, 2.0);
  CHECK(!gone.powered(hud::Power::damage) && !gone.powered(hud::Power::shield));
}

TEST(a_mods_named_effects_reach_the_player_by_name_or_as_the_classic_effect) {
  cl::Listen l;
  if (!start(l)) return;
  for (int i = 0; i < 10; i++) cl::listen_frame(l, {});
  const size_t before = l.effects.size(), booms = l.explosions.size();
  const auto event = [](shooters_edge::server::EventKind k, const char* name) {
    shooters_edge::server::NetEvent ev;
    ev.kind = k;
    ev.to = 1;
    ev.origin = {64, 0, 40};
    ev.values[2] = 1;
    ev.values[3] = 3;
    ev.text = name;
    return ev;
  };
  namespace sv = shooters_edge::server;
  // Each as the server sends one: counted in the sink's total, which the window takes from.
  const auto push = [&l](sv::NetEvent ev) {
    l.server->out.events.push_back(std::move(ev));
    l.server->out.events_total++;
  };
  push(event(sv::EventKind::point_effect, "spark_fountain"));
  push(event(sv::EventKind::point_effect, "TE_GUNSHOT"));
  push(event(sv::EventKind::point_effect, "te_explosion"));
  push(event(sv::EventKind::trail_effect, "spark_trail"));
  sv::NetEvent other = event(sv::EventKind::point_effect, "for_someone_else");
  other.to = 2;
  push(other);
  cl::listen_frame(l, {});
  CHECK_MSG(l.effects.size() == before + 3, std::to_string(l.effects.size() - before));
  if (l.effects.size() != before + 3) return;
  const cl::Effect& named = l.effects[before];
  CHECK(named.kind == cl::EffectKind::named && named.name == "spark_fountain" && named.count == 3 &&
        named.way.z == 1.0f && named.at.x == 64.0f);
  CHECK(l.effects[before + 1].kind == cl::EffectKind::impact && l.effects[before + 1].count == 3);
  const cl::Effect& trail = l.effects[before + 2];
  CHECK(trail.kind == cl::EffectKind::named_trail && trail.name == "spark_trail" &&
        trail.end.y == 0.0f);
  CHECK(l.explosions.size() == booms + 1);
}

TEST(the_window_hears_its_own_game_the_launcher_picked_up_and_fired) {
  const Rjump& r = the_jump();
  const auto heard = [&r](std::string_view part) {
    return std::any_of(r.sounds.begin(), r.sounds.end(),
                       [part](const std::string& s) { return s.find(part) != std::string::npos; });
  };
  CHECK_MSG(!r.sounds.empty(), "the server started no sound for the player");
  CHECK_MSG(heard("weapons/"), "no weapon's sound among " + std::to_string(r.sounds.size()));
  // Played: every name on the sound list a short tone in the packs, the same game heard.
  cl::Listen l;
  if (!start(l)) return;
  std::vector<float> tone(2400);
  for (size_t i = 0; i < tone.size(); i++) tone[i] = (i / 24) % 2 == 0 ? 0.2f : -0.2f;
  std::vector<std::pair<std::string, std::vector<uint8_t>>> entries;
  for (size_t i = 1; i < l.server->sounds.size(); i++)
    entries.push_back({"sound/" + l.server->sounds[i], ge::audio::wav_bytes(tone, 1, 22050)});
  std::vector<uint8_t> pak;
  std::string error;
  CHECK_MSG(ge::vfs::write_pak(entries, &pak, &error), error);
  cl::SearchPath files;
  CHECK_MSG(cl::add_archive(files, "pak0.pak", std::move(pak), error), error);
  ge::audio::Synth synth;
  cl::ListenHearing hearing(synth);
  const auto run = [&](int frames, sh::MoveCmd cmd) {
    for (int i = 0; i < frames; i++) {
      cl::listen_frame(l, cmd);
      cmd.impulse = 0;
      hearing.frame(l, files, 1.0f / 77);
      CHECK(l.sounds.empty());  // played and emptied
    }
  };
  run(80, {});
  l.impulse = 7;
  run(80, {});
  sh::MoveCmd fire;
  fire.buttons = sh::kButtonAttack;
  run(2, fire);
  run(40, {});
  const cl::DemoSoundStats* st = hearing.stats();
  CHECK(st != nullptr);
  if (st == nullptr) return;
  CHECK_MSG(st->started > 0, "nothing played");
  CHECK_MSG(st->missing == 0, std::to_string(st->missing) + " recordings missing");
  CHECK(hearing.state().sounds == l.server->sounds);
  const sh::Edict& me = l.server->sv.edicts[1];
  CHECK(hearing.state().eye.z > me.origin.z);  // the listener at the eye, above the origin
  cl::listen_stop(l);
  hearing.frame(l, files, 0.01f);  // no game: everything stopped
  CHECK(hearing.stats() == nullptr);
}

// A game left and another begun between two frames heard: each game counts its maps from the
// start, and the new one's first map is not the old one's.
TEST(the_next_game_is_heard_in_its_own_map) {
  cl::Listen l;
  if (!start(l)) return;
  const cl::SearchPath files;
  ge::audio::Synth synth;
  cl::ListenHearing hearing(synth);
  hearing.frame(l, files, 0.01f);
  const std::weak_ptr<cl::LoadedMap> old = l.map;
  cl::listen_stop(l);
  CHECK(!old.expired());  // still heard in: not freed under the sounds
  if (!start(l)) return;
  hearing.frame(l, files, 0.01f);
  CHECK(old.expired());
}

TEST(the_campaign_s_looping_sounds_set_off_at_the_map_s_load_are_heard) {
  auto map = std::make_unique<cl::LoadedMap>();
  map->name = map->spec.name = "first";
  map->spec.models = shooters_edge::server::arena_models(true);
  map->spec.entities = R"({
"classname" "worldspawn"
}
{
"classname" "info_player_start"
"origin" "-416 0 24"
}
{
"classname" "ambient_drip"
"origin" "-300 0 64"
}
)";
  cl::Listen l;
  cl::ListenOptions opt = shooters_edge::net::listen_options();
  opt.console = {"deathmatch 0"};
  std::string error;
  CHECK_MSG(cl::listen_start(l, campfix::mod(), std::move(map), opt, error), error);
  if (l.server == nullptr) return;
  CHECK_MSG(l.static_sounds.size() == 1, std::to_string(l.static_sounds.size()) + " loops");
  if (l.static_sounds.size() != 1) return;
  const cl::DemoStaticSound& drip = l.static_sounds[0];
  CHECK(l.server->sounds[static_cast<size_t>(drip.sound)].find("drip") != std::string::npos);
  CHECK(drip.origin.x == -300.0f && drip.volume > 0 && drip.attenuation > 0);
}

// On Quake II's rules outside deathmatch (a single-player or coop game) a level change keeps the
// server, so the body the player leaves with is the one he enters the next level with; in
// deathmatch every map's rules are new and the body starts afresh.
// `changelevel` typed by whoever hosts a deathmatch reaches the server as it does in single player.
TEST(changelevel_in_a_hosted_deathmatch_changes_the_map) {
  std::string error;
  cl::SearchPath files;
  const std::vector<uint8_t> hall = brush_hall();
  CHECK(cl::add_archive(files, "pak0.pak", pack({{"maps/hall.bsp", hall}, {"maps/next.bsp", hall}}),
                        error));
  cl::ListenOptions opt = shooters_edge::net::listen_options();
  opt.console = {"deathmatch 1"};
  cl::Listen l;
  std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(files, "hall", error);
  CHECK_MSG(map != nullptr, error);
  if (!map) return;
  CHECK_MSG(cl::listen_start(l, baseline(), std::move(map), opt, error), error);
  if (l.rules == nullptr) return;
  for (int i = 0; i < 30; i++) cl::listen_frame(l, {});
  CHECK(l.campaign_host == nullptr);  // the deathmatch rules, no single-player program
  CHECK(cl::listen_campaign_word(l, "changelevel next"));
  for (int i = 0; i < 30 && l.pending_map.empty(); i++) cl::listen_frame(l, {});
  CHECK_MSG(l.pending_map == "next", l.pending_map);
  CHECK(!cl::listen_campaign_word(l, "god"));  // the cheats stay single player's
}
