// Quake II's fight on our server: a shot is its muzzle flash; the rail through armour and its
// obituary; a rail meets the others where the shooter saw them; the aim help; rockets, their
// direct hits and their jump; bullets and weapon keys; a taken weapon raised; kill; quad and
// invulnerability; the power shield and power armour.
//
// ge:summary Tests: Quake II's fight: rail, rocket, rocket jump, bullets, changing, powers
// ge:keywords test q2 fight railgun rocket rocket-jump bullets muzzle-flash aim-help quad
// ge:keywords power-shield
// ge:skill shooter testing

#include <algorithm>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include "bsp/read.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "core/num.hpp"
#include "shooters_edge/games/q2/defs/q2_move.hpp"
#include "shooters_edge/games/q2/server/q2_fight.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"

namespace {

namespace br = ge::bsp;

namespace sh = ge::shooter;

namespace sv = shooters_edge::server;

br::Entity entity(std::vector<std::pair<std::string, std::string>> pairs) {
  br::Entity e;
  e.pairs = std::move(pairs);
  return e;
}

// A long floored hall, walled at its ends, a start at each end facing down it.
std::shared_ptr<const br::Map> hall() {
  br::BrushWorld w;
  w.models.resize(1);
  const float floor_lo[3] = {-1024, -256, -16}, floor_hi[3] = {1024, 256, 0};
  const float east_lo[3] = {1024, -256, 0}, east_hi[3] = {1040, 256, 256};
  const float west_lo[3] = {-1040, -256, 0}, west_hi[3] = {-1024, 256, 256};
  w.models[0].push_back(br::box_brush(floor_lo, floor_hi, sh::kSqSolid, "world/floor"));
  w.models[0].push_back(br::box_brush(east_lo, east_hi, sh::kSqSolid, "world/wall"));
  w.models[0].push_back(br::box_brush(west_lo, west_hi, sh::kSqSolid, "world/wall"));
  const float lava_lo[3] = {700, -256, 0}, lava_hi[3] = {1000, 256, 40};  // a pool over the floor
  w.models[0].push_back(br::box_brush(lava_lo, lava_hi, sh::kSqLava, "world/lava"));
  w.entities.push_back(
      entity({{"classname", "info_player_start"}, {"origin", "-300 0 24"}, {"angle", "0"}}));
  w.entities.push_back(entity({{"classname", "weapon_railgun"}, {"origin", "-260 0 24"}}));
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(br::write_brush_world(w, &bytes, &error), error);
  auto map = std::make_shared<br::Map>();
  CHECK_MSG(br::read_bsp(bytes, map.get(), &error), error);
  return map;
}

struct Arena {
  sv::RulesRunner r;
  uint32_t sequence = 0;
  sv::Q2Server& s() const { return *sv::q2_of(r); }
  sv::Q2Player& p(int i) const { return s().players[i]; }
};

std::unique_ptr<Arena> arena(const char* deathmatch = "1", const char* dmflags = "0",
                             int fps = 10) {
  auto a = std::make_unique<Arena>();
  a->r = sv::q2_runner(sv::make_q2_server({}));
  a->r.console(std::string("deathmatch ") + deathmatch);
  a->r.console(std::string("dmflags ") + dmflags);
  a->r.console("sv_fps " + std::to_string(fps));
  sv::MapSpec map;
  map.name = "hall";
  map.brushes = hall();
  std::string error;
  CHECK_MSG(a->r.start(map, error), error);
  a->r.connect(0, "Ana", false, false);
  a->p(0).move.origin[0] = static_cast<int16_t>(a->p(0).move.origin[0] - 64 * 8);  // off the start
  a->r.connect(1, "Ben", false, false);  // so Ben's arrival there does not telefrag her
  return a;
}

// Host ticks of 13 ms: Ana with `buttons` and `pitch` (degrees down), Ben standing still.
void run(Arena& a, int ticks, uint8_t buttons = 0, float pitch = 0, uint8_t impulse = 0) {
  for (int i = 0; i < ticks; i++) {
    sh::Packet packets[2];
    for (int c = 0; c < 2; c++) {
      packets[c].client = c;
      packets[c].sequence = ++a.sequence;
      sh::MoveCmd cmd;
      cmd.msec = 13;
      if (c == 0) {
        cmd.buttons = buttons;
        cmd.angles = {pitch, 0, 0};
        cmd.impulse = i == 0 ? impulse : 0;
      }
      packets[c].cmds[0] = packets[c].cmds[1] = packets[c].cmds[2] = cmd;
    }
    a.r.frame(packets, 2);
  }
}

void place(Arena& a, int i, float x) {
  int32_t* o = a.p(i).move.origin;
  o[0] = static_cast<int16_t>(x * 8);
  o[1] = 0;
  for (int32_t& v : a.p(i).move.velocity) v = 0;
}

// Both landed, Ana at x −300 looking down the hall at Ben at x `ben`.
std::unique_ptr<Arena> facing(float ben, const char* deathmatch = "1", int fps = 10) {
  auto a = arena(deathmatch, "0", fps);
  run(*a, 80);
  place(*a, 0, -300);
  place(*a, 1, ben);
  a->p(0).body = sv::sq_new_body();  // the railgun at her feet is the pickup test's
  run(*a, 20);
  return a;
}

void give(Arena& a, sv::SqWeapon w, int ammo) {
  const sv::SqWeaponRow& r = sv::kSqWeapons[int(w)];
  a.p(0).body.counts[sv::sq_item(r.item)] = 1;
  a.p(0).body.ammo[int(r.ammo)] = ammo;
  CHECK(a.r.client_command(0, std::string("use ") + r.name) == sv::CommandResult::mod);
  run(a, 100);  // the blaster dropped, the new one raised
  CHECK(a.p(0).hand.weapon == int(w) && a.p(0).hand.state == sv::SqHandState::ready);
}

// Lag compensation (the network server's `lag_place`): a player's rail meets the others where
// his screen showed them, in the box they had. Ben stands in Ana's line; shown 200 units aside,
// or crouched, the slug misses him.
bool shown_aside(void* ctx, int shooter, int target, sh::Vec3f& at, sh::Vec3f& mins,
                 sh::Vec3f& maxs) {
  const auto& s = *static_cast<const sv::Q2Server*>(ctx);
  if (shooter != 0 || target != 1) return false;
  const int32_t* o = s.players[1].move.origin;
  at = {float(o[0]) * 0.125f, float(o[1]) * 0.125f + 200, float(o[2]) * 0.125f};
  mins = s.players[1].mins;
  maxs = s.players[1].maxs;
  return true;
}

// Shown where he stands, but crouched (his box then 4 high): the slug at eye height passes over.
bool shown_crouched(void* ctx, int shooter, int target, sh::Vec3f& at, sh::Vec3f& mins,
                    sh::Vec3f& maxs) {
  const auto& s = *static_cast<const sv::Q2Server*>(ctx);
  if (shooter != 0 || target != 1) return false;
  const int32_t* o = s.players[1].move.origin;
  at = {float(o[0]) * 0.125f, float(o[1]) * 0.125f, float(o[2]) * 0.125f};
  mins = s.players[1].mins;
  maxs = s.players[1].maxs;
  maxs.z = 4;
  return true;
}

// Shown standing in Ana's line at x 300, wherever he is.
bool shown_ahead(void* ctx, int shooter, int target, sh::Vec3f& at, sh::Vec3f& mins,
                 sh::Vec3f& maxs) {
  const auto& s = *static_cast<const sv::Q2Server*>(ctx);
  if (shooter != 0 || target != 1) return false;
  at = {300, 0, float(s.players[0].move.origin[2]) * 0.125f};
  mins = s.players[1].mins;
  maxs = s.players[1].maxs;
  return true;
}

}  // namespace

// A gun's shot goes out as its muzzle flash (the value a client plays the sound and the tails
// by), never as a sound of its own besides; the silencer's shots carry the silenced bit.
TEST(a_shot_is_its_muzzle_flash_and_a_silenced_one_says_so) {
  auto a = facing(300);
  give(*a, sv::SqWeapon::shotgun, 10);
  const auto flashes = [&](int ticks, std::vector<int>& values) {
    for (int i = 0; i < ticks; i++) {
      const int64_t before = a->s().out.events_total;
      run(*a, 1, sh::kButtonAttack);
      const std::vector<sv::NetEvent>& ev = a->s().out.events;
      const int64_t first = a->s().out.events_total - static_cast<int64_t>(ev.size());
      for (size_t k = static_cast<size_t>(std::max<int64_t>(0, before - first)); k < ev.size();
           k++) {
        if (ev[k].text == "q2_flash") values.push_back(static_cast<int>(ev[k].values[0]));
        CHECK(ev[k].text != "weapons/shotgf1b.wav");
      }
    }
  };
  std::vector<int> values;
  flashes(8, values);
  CHECK(values.size() == 1 && values[0] == 2);
  a->p(0).silencer_shots = 30;
  values.clear();
  flashes(16 * 8, values);
  CHECK(!values.empty() && values[0] == (2 | 128));
}

// A pellet into a pool splashes where it goes in and leaves a trail of bubbles from its side to
// where it hits (a client's bubbles); a shot at dry floor does neither.
TEST(a_shot_into_the_pool_splashes_and_leaves_bubbles_down_to_its_hit) {
  auto a = facing(300);
  give(*a, sv::SqWeapon::shotgun, 10);
  const auto shot = [&](float pitch) {
    std::vector<std::string> names;
    std::vector<sv::NetEvent> trails;
    for (int i = 0; i < 8; i++) {
      const int64_t before = a->s().out.events_total;
      run(*a, 1, sh::kButtonAttack, pitch);
      const std::vector<sv::NetEvent>& ev = a->s().out.events;
      const int64_t first = a->s().out.events_total - static_cast<int64_t>(ev.size());
      for (size_t k = static_cast<size_t>(std::max<int64_t>(0, before - first)); k < ev.size();
           k++) {
        names.push_back(ev[k].text);
        if (ev[k].text == "te_bubbletrail") trails.push_back(ev[k]);
      }
    }
    run(*a, 120);  // the next shot ready
    return std::make_pair(names, trails);
  };
  const auto dry = shot(30);
  CHECK(std::find(dry.first.begin(), dry.first.end(), "te_bubbletrail") == dry.first.end());
  place(*a, 0, 650);  // on the floor before the pool, looking down into its side
  run(*a, 20);
  const auto [names, trails] = shot(20);
  CHECK(std::find(names.begin(), names.end(), "te_splash_lava") != names.end());
  CHECK(!trails.empty());
  for (const sv::NetEvent& t : trails) {
    CHECK_MSG(t.origin.x >= 699.5f && t.origin.x <= 700.5f, std::to_string(t.origin.x));
    CHECK(t.values[0] > 700 && t.values[2] < 40);  // on into the pool to its floor
  }
}

TEST(the_rail_kills_through_armour_and_the_obituary_scores) {
  auto a = facing(300);
  a->p(1).body.armour = sv::SqArmour::jacket;
  a->p(1).body.armour_count = 50;
  give(*a, sv::SqWeapon::railgun, 10);
  run(*a, 8, sh::kButtonAttack);  // one rules frame: one slug
  CHECK(a->p(0).body.ammo[int(sv::SqAmmo::slugs)] == 9);
  CHECK(a->p(1).alive);
  // The jacket's 0.3 × 100 is 30.000002 in floats, so it saves 31.
  CHECK_MSG(a->p(1).health == 100 - 69, std::to_string(a->p(1).health));
  CHECK(a->p(1).body.armour_count == 50 - 31);
  run(*a, 16 * 8, sh::kButtonAttack);  // the next slug, a period later
  CHECK(!a->p(1).alive && a->p(0).frags == 1);
  CHECK(!a->s().obituaries.empty() && a->s().obituaries.back() == "Ben was railed by Ana");
}

TEST(a_rail_meets_the_others_where_the_shooter_saw_them) {
  auto a = facing(300);
  a->s().lag_place = &shown_aside;
  a->s().lag_ctx = &a->s();
  give(*a, sv::SqWeapon::railgun, 10);
  run(*a, 8, sh::kButtonAttack);
  CHECK(a->p(0).body.ammo[int(sv::SqAmmo::slugs)] == 9);
  CHECK_MSG(a->p(1).health == 100, std::to_string(a->p(1).health));
  CHECK(a->s().lag_shooter == -1);  // the rewind ends with the shot
  // Shown where he stands (no rewind): hit.
  auto b = facing(300);
  give(*b, sv::SqWeapon::railgun, 10);
  run(*b, 8, sh::kButtonAttack);
  CHECK(b->p(1).health < 100);
  // Shown crouched where he stands: the rewound box is the one met, and the slug passes over.
  auto c = facing(300);
  c->s().lag_place = &shown_crouched;
  c->s().lag_ctx = &c->s();
  give(*c, sv::SqWeapon::railgun, 10);
  run(*c, 8, sh::kButtonAttack);
  CHECK_MSG(c->p(1).health == 100, std::to_string(c->p(1).health));
}

// sv_antilag_cover: Ben is shown in Ana's line and stands under the floor by now. Without it the
// slug hits him there; with it the floor between them saves him, and only then.
TEST(a_player_who_has_reached_cover_is_hit_only_without_the_cover_setting) {
  for (const bool cover : {false, true}) {
    auto a = facing(300);
    give(*a, sv::SqWeapon::railgun, 10);
    a->s().lag_place = &shown_ahead;
    a->s().lag_ctx = &a->s();
    a->s().lag_cover = cover;
    a->p(1).move.origin[2] = -400 * 8;
    run(*a, 8, sh::kButtonAttack);
    CHECK(a->p(0).body.ammo[int(sv::SqAmmo::slugs)] == 9);
    CHECK_MSG((a->p(1).health < 100) == !cover, std::to_string(a->p(1).health));
    CHECK(a->s().lag_shooter == -1);
  }
  // In plain sight 60 units aside by now: hit where he was seen, cover or not.
  auto b = facing(300);
  give(*b, sv::SqWeapon::railgun, 10);
  b->s().lag_place = &shown_ahead;
  b->s().lag_ctx = &b->s();
  b->s().lag_cover = true;
  b->p(1).move.origin[1] = 60 * 8;
  run(*b, 8, sh::kButtonAttack);
  CHECK(b->p(1).health < 100);
}

TEST(the_aim_help_bends_a_granted_players_rail_onto_a_head_it_passes_over) {
  // Ana's slug passes some 20 over Ben's head at his distance: a miss.
  auto a = facing(300);
  give(*a, sv::SqWeapon::railgun, 10);
  run(*a, 8, sh::kButtonAttack, -3.6f);
  CHECK(a->p(0).body.ammo[int(sv::SqAmmo::slugs)] == 9);
  CHECK(a->p(1).health == 100);
  // Granted the aim help: the same shot is bent onto him, and counted.
  auto b = facing(300);
  b->r.user_info(0, "*aimhelp", "1");
  CHECK(b->s().sv.clients[0].aimhelp);
  give(*b, sv::SqWeapon::railgun, 10);
  run(*b, 8, sh::kButtonAttack, -3.6f);
  CHECK_MSG(b->p(1).health < 100, std::to_string(b->p(1).health));
  CHECK(b->s().sv.clients[0].aim_helped == 1);
  // No vertical leeway: missed again.
  auto c = facing(300);
  c->r.user_info(0, "*aimhelp", "1");
  c->r.console("sv_aimhelp_y 0");
  give(*c, sv::SqWeapon::railgun, 10);
  run(*c, 8, sh::kButtonAttack, -3.6f);
  CHECK(c->p(1).health == 100);
}

TEST(the_aim_help_leads_a_rocket_unless_the_weapon_is_denied) {
  // Ana's rocket passes some 25 over Ben's head: it hits the far wall, and the blast is too far.
  auto a = facing(300);
  give(*a, sv::SqWeapon::rocket_launcher, 10);
  run(*a, 8, sh::kButtonAttack, -4.0f);
  run(*a, 120);
  CHECK(a->p(1).health == 100);
  auto b = facing(300);
  b->r.user_info(0, "*aimhelp", "1");
  give(*b, sv::SqWeapon::rocket_launcher, 10);
  run(*b, 8, sh::kButtonAttack, -4.0f);
  run(*b, 120);
  CHECK_MSG(b->p(1).health < 100, std::to_string(b->p(1).health));
  CHECK(b->s().sv.clients[0].aim_helped == 1);
  // The server denies the help to the rocket launcher: missed again.
  auto c = facing(300);
  c->r.user_info(0, "*aimhelp", "1");
  c->r.console("sv_aimhelp_deny \"rl lg\"");
  give(*c, sv::SqWeapon::rocket_launcher, 10);
  run(*c, 8, sh::kButtonAttack, -4.0f);
  run(*c, 120);
  CHECK(c->p(1).health == 100);
  CHECK(c->s().sv.clients[0].aim_helped == 0);
}

TEST(a_rocket_flies_and_hits_for_its_direct_damage) {
  auto a = facing(300);
  a->p(1).health = 500;  // to read the whole blow
  give(*a, sv::SqWeapon::rocket_launcher, 5);
  run(*a, 8, sh::kButtonAttack);
  int flying = 0;
  for (const sv::Q2Missile& m : a->s().missiles) flying += m.live ? 1 : 0;
  CHECK(flying == 1);
  // The world names it a rocket in its row, as every runner names its shots.
  int named = 0;
  for (const sv::WorldEntity& e : a->s().world.entities)
    named += !e.free && e.shot == sv::WorldShot::rocket ? 1 : 0;
  CHECK(named == 1);
  run(*a, 100);  // 600 units at 650 units/s
  for (const sv::Q2Missile& m : a->s().missiles) CHECK(!m.live);
  const float lost = 500 - a->p(1).health;
  CHECK_MSG(lost >= 100 && lost <= 120, std::to_string(lost));  // the blast leaves him out
}

// At `sv_fps` 40 a rocket flies in four steps a tenth: it is where the 10 Hz one is at each tenth,
// and in between it is seen part of the way; it hits as hard, and the dead respawn as before.
TEST(at_sv_fps_40_a_rocket_steps_four_times_a_tenth_and_hits_as_at_10) {
  auto slow = facing(300), fast = facing(300, "1", 40);
  CHECK(fast->s().fps == 40);
  for (Arena* a : {slow.get(), fast.get()}) {
    a->p(1).health = 500;
    give(*a, sv::SqWeapon::rocket_launcher, 5);
    run(*a, 8, sh::kButtonAttack);
  }
  const auto rocket_x = [](Arena& a) {
    for (const sv::Q2Missile& m : a.s().missiles)
      if (m.live) return m.origin.x;
    return -9999.0f;
  };
  CHECK(slow->s().frame_number == fast->s().frame_number);
  int moved_between = 0;
  for (int t = 0; t < 40; t++) {
    const float before = rocket_x(*fast);
    run(*slow, 1);
    run(*fast, 1);
    if (fast->s().sub != 0 && rocket_x(*fast) != before) moved_between++;
    if (slow->s().frame_number != fast->s().frame_number || fast->s().sub != 0) continue;
    const float d = rocket_x(*slow) - rocket_x(*fast);
    CHECK_MSG(d > -0.5f && d < 0.5f,
              std::to_string(rocket_x(*slow)) + " " + std::to_string(rocket_x(*fast)));
  }
  CHECK_MSG(moved_between > 0, "the rocket never moved between tenths");
  run(*slow, 100);
  run(*fast, 100);
  CHECK(slow->p(1).health == fast->p(1).health);
  run(*fast, 8 * 60);
  CHECK(fast->r.client_command(0, "kill") == sv::CommandResult::mod);
  run(*fast, 8 * 12);
  run(*fast, 8, sh::kButtonAttack);
  CHECK(fast->p(0).alive && fast->p(0).health == 100);
}

TEST(a_rocket_at_the_floor_lifts_its_shooter_and_hurts_him_by_half) {
  auto a = facing(-800);
  give(*a, sv::SqWeapon::rocket_launcher, 5);
  run(*a, 8, sh::kButtonAttack, 89);
  run(*a, 2);
  const float up = float(a->p(0).move.velocity[2]) / 8;
  CHECK_MSG(up > 200, std::to_string(up));
  CHECK(a->p(0).health < 100 && a->p(0).health > 100 - 60);
  CHECK(a->p(0).alive);
}

TEST(bullets_take_eight_each_and_a_number_key_changes_the_weapon) {
  auto a = facing(-100);
  const sv::SqWeaponRow& mg = sv::kSqWeapons[int(sv::SqWeapon::machinegun)];
  a->p(0).body.counts[sv::sq_item(mg.item)] = 1;
  a->p(0).body.ammo[int(sv::SqAmmo::bullets)] = 3;
  run(*a, 100, 0, 0, 4);  // impulse 4: the machinegun
  CHECK(a->p(0).hand.weapon == int(sv::SqWeapon::machinegun));
  a->p(1).health = 500;
  run(*a, 8 * 5, sh::kButtonAttack);
  CHECK(a->p(0).body.ammo[int(sv::SqAmmo::bullets)] == 0);
  const float lost = 500 - a->p(1).health;
  CHECK_MSG(lost >= 8 && int(lost) % 8 == 0, std::to_string(lost));  // most hit at 200 units
  // Out of bullets: a click, and the blaster again.
  run(*a, 100, sh::kButtonAttack);
  CHECK(a->p(0).hand.weapon == int(sv::SqWeapon::blaster));
}

TEST(a_taken_weapon_is_raised_over_the_blaster_and_the_hud_shows_it) {
  auto a = arena();
  run(*a, 80);
  place(*a, 0, -340);  // the railgun lies at −260
  run(*a, 120, 0, 0);
  sh::Packet p;
  for (int i = 0; i < 60; i++) {
    p.client = 0;
    p.sequence = ++a->sequence;
    sh::MoveCmd c;
    c.msec = 13;
    c.forward = 300;
    p.cmds[0] = p.cmds[1] = p.cmds[2] = c;
    a->r.frame(&p, 1);
  }
  CHECK(a->p(0).body.ammo[int(sv::SqAmmo::slugs)] == 10);
  run(*a, 100);
  CHECK(a->p(0).hand.weapon == int(sv::SqWeapon::railgun));
  const sv::PlayerNumbers& n = a->r->world.clients[0].numbers;
  CHECK(a->r->world.models[size_t(n.weapon_model)] == "models/weapons/v_rail/tris.md2");
  CHECK(n.current_ammo == 10);
  CHECK(a->r->world.models.back() == sv::kQ2PlayerModel);
}

TEST(kill_scores_minus_one_and_the_dead_respawn_by_attack) {
  auto a = facing(300);
  run(*a, 8 * 60);  // past the 5 s `kill` waits
  CHECK(a->r.client_command(0, "kill") == sv::CommandResult::mod);
  CHECK(!a->p(0).alive && a->p(0).frags == -1);
  CHECK(a->s().obituaries.back() == "Ana suicides.");
  run(*a, 8 * 12);
  run(*a, 8, sh::kButtonAttack);
  CHECK(a->p(0).alive && a->p(0).health == 100);
  CHECK(a->p(0).hand.weapon == int(sv::SqWeapon::blaster));
}

TEST(what_the_match_log_is_told_only_while_it_is_on) {
  auto a = facing(300);
  run(*a, 8 * 60);
  CHECK(a->r.client_command(0, "say quiet") == sv::CommandResult::mod);
  CHECK(a->s().match_log.text.empty());  // off as it starts
  a->s().match_log.on = true;
  CHECK(a->r.client_command(0, "say \"good game\"") == sv::CommandResult::mod);
  CHECK(a->r.client_command(0, "kill") == sv::CommandResult::mod);
  const std::string& log = a->s().match_log.text;
  CHECK_MSG(log.find("say: Ana: good game\n") != std::string::npos, log);
  CHECK_MSG(log.find("Kill: ") != std::string::npos && log.find("Ana by ") != std::string::npos,
            log);
  CHECK_MSG(log.find("quiet") == std::string::npos, log);
}

TEST(quad_damage_strikes_four_times_as_hard_and_invulnerability_takes_none) {
  auto a = facing(300);
  a->p(1).health = 1000;
  give(*a, sv::SqWeapon::railgun, 10);
  a->p(0).body.counts[sv::sq_item("item_quad")] = 1;
  CHECK(a->r.client_command(0, "use Quad Damage") == sv::CommandResult::mod);
  CHECK(a->p(0).body.counts[sv::sq_item("item_quad")] == 0);
  run(*a, 8, sh::kButtonAttack);
  CHECK_MSG(a->p(1).health == 1000 - 400, std::to_string(a->p(1).health));
  a->p(1).body.counts[sv::sq_item("item_invulnerability")] = 1;
  a->r.client_command(1, "use invulnerability");
  run(*a, 16 * 8, sh::kButtonAttack);
  CHECK(a->p(1).health == 600 && a->p(0).body.ammo[int(sv::SqAmmo::slugs)] == 8);
}

TEST(the_power_shield_takes_two_thirds_and_the_screen_only_guards_in_front) {
  auto a = facing(300);
  a->p(1).body.counts[sv::sq_item("item_power_shield")] = 1;
  a->p(1).body.ammo[int(sv::SqAmmo::cells)] = 100;
  a->r.client_command(1, "use Power Shield");
  CHECK(a->p(1).power_on);
  give(*a, sv::SqWeapon::railgun, 10);
  run(*a, 8, sh::kButtonAttack);
  CHECK_MSG(a->p(1).health == 100 - 34, std::to_string(a->p(1).health));  // 66 saved
  CHECK(a->p(1).body.ammo[int(sv::SqAmmo::cells)] == 100 - 33);
  // A screen, Ben facing away from the shot: it guards nothing.
  auto b = facing(300);
  b->p(1).body.counts[sv::sq_item("item_power_screen")] = 1;
  b->p(1).body.ammo[int(sv::SqAmmo::cells)] = 100;
  b->r.client_command(1, "use Power Screen");
  give(*b, sv::SqWeapon::railgun, 10);
  run(*b, 8, sh::kButtonAttack);
  CHECK(!b->p(1).alive);
  CHECK(b->p(1).body.ammo[int(sv::SqAmmo::cells)] == 100);
}

TEST(power_armour_that_takes_a_blow_shows_its_plate_or_shell_for_a_fifth_of_a_second) {
  // A shield's hit: a green shell (the colour shell, the green render bit), its pale blue specks
  // and the hit's sound, for 0.2 s.
  auto a = facing(300);
  a->p(1).body.counts[sv::sq_item("item_power_shield")] = 1;
  a->p(1).body.ammo[int(sv::SqAmmo::cells)] = 100;
  a->r.client_command(1, "use Power Shield");
  give(*a, sv::SqWeapon::railgun, 10);
  const auto ben = [&] { return a->s().world.entities[2]; };
  CHECK((ben().effects & 256) == 0);
  bool sparks = false, heard = false;
  for (int i = 0; i < 16 && a->p(1).health == 100; i++) {
    const int64_t before = a->s().out.events_total;
    run(*a, 1, sh::kButtonAttack);
    const std::vector<sv::NetEvent>& ev = a->s().out.events;
    const int64_t first = a->s().out.events_total - static_cast<int64_t>(ev.size());
    for (size_t k = static_cast<size_t>(std::max<int64_t>(0, before - first)); k < ev.size(); k++) {
      sparks = sparks || ev[k].text == "te_shield_sparks";
      heard = heard || ev[k].text == "weapons/lashit.wav";
    }
  }
  CHECK(a->p(1).health < 100 && sparks && heard);
  CHECK_MSG(a->p(1).power_flash > a->s().level_time, std::to_string(a->p(1).power_flash));
  run(*a, 1);
  CHECK((ben().effects & 256) != 0 && (ben().render_fx & 2048) != 0 && (ben().effects & 512) == 0);
  run(*a, 3 * 8);
  CHECK((ben().effects & 256) == 0 && ben().render_fx == 0);
  // A screen's hit from in front: its plate (the screen bit), green specks.
  auto b = facing(300);
  b->p(1).body.counts[sv::sq_item("item_power_screen")] = 1;
  b->p(1).body.ammo[int(sv::SqAmmo::cells)] = 100;
  b->r.client_command(1, "use Power Screen");
  b->p(1).view_angles.y = 180;  // facing the blow along +x
  CHECK(sv::fight_power_save(b->s(), 1, {1, 0, 0}, 30) == 10);
  CHECK(b->p(1).body.ammo[int(sv::SqAmmo::cells)] == 90);
  run(*b, 1);
  CHECK((b->s().world.entities[2].effects & 512) != 0);
  CHECK((b->s().world.entities[2].effects & 256) == 0);
  run(*b, 3 * 8);
  CHECK((b->s().world.entities[2].effects & 512) == 0);
}
