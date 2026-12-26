// Quake II's fight as seen and said: the field of view; the body a respawn leaves; a Quake weapon's
// blast push; the scores; the machine gun's climb; aimfix; sv_maxvelocity; a strafing figure's
// lean; the screen's tints and damage flash; the messages and obituaries; dmflags 8 and 32.
//
// ge:summary Tests: Quake II's fight as seen and said: fov, bodies, tints, obituaries, messages
// ge:keywords test q2 fight fov body blast-push scores machinegun aimfix sv_rollangle tint obituary
// ge:skill shooter testing

#include <algorithm>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include "brush/read.hpp"
#include "brush/write.hpp"
#include "check.hpp"
#include "core/num.hpp"
#include "shooters_edge/q2/defs/q2_move.hpp"
#include "shooters_edge/q2/server/q2_fight.hpp"
#include "shooters_edge/q2/server/q2_server.hpp"

namespace {

namespace br = ge::brush;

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

// Whether a print of `text` to everyone at the high level is in the events not yet sent.
bool said_to_all(const sv::Q2Server& s, const std::string& text) {
  for (const sv::NetEvent& e : s.out.events)
    if (e.kind == sv::EventKind::print && e.text == text && e.level == 2 && e.to == 0xffffffffu)
      return true;
  return false;
}

}  // namespace

TEST(the_field_of_view_is_held_to_its_range_and_fixed_by_the_flag) {
  auto a = arena();
  run(*a, 8);
  CHECK(a->r->world.clients[0].numbers.fov == 90);
  a->r.user_info(0, "fov", "200");
  CHECK(a->r->world.clients[0].numbers.fov == 160);
  a->r.user_info(0, "fov", "110");
  CHECK(a->r->world.clients[0].numbers.fov == 110);
  a->r.console("dmflags 32768");
  run(*a, 8);
  CHECK(a->r->world.clients[0].numbers.fov == 90);
}

TEST(a_respawn_leaves_the_body_which_a_blast_throws_apart) {
  auto a = facing(300);
  a->r.console("dmflags 1024");  // the dead respawn at once
  give(*a, sv::SqWeapon::railgun, 10);
  a->p(1).health = 80;
  run(*a, 8, sh::kButtonAttack);  // 100 on 80: −20, a body knocked back, not a gib
  CHECK(!a->p(1).alive && !a->p(1).gibbed);
  run(*a, 8 * 12);  // a second on: he stands up elsewhere
  CHECK(a->p(1).alive);
  const sv::Q2Body& b = a->s().bodies[0];
  CHECK_MSG(b.live && b.origin.x > 300 && b.health == -20,
            std::to_string(b.origin.x) + " " + std::to_string(b.health));
  const size_t row = sv::fight_first_row(a->s()) + sv::kQ2Missiles + sv::kQ2Drops;
  CHECK(!a->r->world.entities[row].free && a->r->world.entities[row].modelindex > 0);
  sv::fight_blast(a->s(), b.origin, 0, 100, 120, int(sv::SqWeapon::rocket_launcher));
  CHECK(!b.live);
  run(*a, 1);
  CHECK(a->r->world.entities[row].free);
}

#if SE_BUILT_Q1  // Quake's weapons
TEST(a_quake_weapons_blast_pushes_as_quakes_does_and_the_games_own_as_its_own) {
  // The same blast of 100 a hundred units from Ben, by each game's rocket launcher: both take
  // half the distance to his middle off (49 points), then push by their own speed a point.
  const auto thrown = [](sv::SqWeapon by, int& lost) {
    auto a = facing(300);
    const sh::Vec3f ben{float(a->p(1).move.origin[0]) * 0.125f,
                        float(a->p(1).move.origin[1]) * 0.125f,
                        float(a->p(1).move.origin[2]) * 0.125f};
    const float before = a->p(1).health;
    sv::fight_blast(a->s(), ben - sh::Vec3f{100, 0, 0}, 0, 100, 140, int(by));
    lost = int(before - a->p(1).health);
    return float(a->p(1).move.velocity[0]) * 0.125f;
  };
  int own = 0, quakes = 0;
  const float by_own = thrown(sv::SqWeapon::rocket_launcher, own);
  const float by_quakes = thrown(sv::SqWeapon::q1_rocket_launcher, quakes);
  CHECK_MSG(own == 49 && quakes == 49, std::to_string(own) + " " + std::to_string(quakes));
  CHECK_MSG(by_own > 122 && by_own < 123, std::to_string(by_own));           // 2.5 a point
  CHECK_MSG(by_quakes > 391 && by_quakes < 393, std::to_string(by_quakes));  // 8 a point
}
#endif

TEST(the_scores_list_the_best_first) {
  auto a = arena();
  run(*a, 8);
  a->p(1).frags = 3;
  a->p(0).frags = -1;
  const std::vector<std::string> lines = sv::fight_scores(a->s());
  CHECK(lines.size() == 2 && lines[0] == "   3  Ben" && lines[1] == "  -1  Ana");
  CHECK(a->r.client_command(0, "score") == sv::CommandResult::mod);
}

// Outside deathmatch the machine gun's view climbs 1.5 degrees a bullet after the first, to 13.5,
// and its bullets climb with it; deathmatch and `g_machinegun_norecoil 1` keep it level.
TEST(the_machine_gun_climbs_outside_deathmatch_unless_g_machinegun_norecoil) {
  const auto climbed = [](const char* deathmatch, const char* norecoil) {
    auto a = facing(200, deathmatch);
    a->r.console(std::string("g_machinegun_norecoil ") + norecoil);
    const sv::SqWeaponRow& mg = sv::kSqWeapons[int(sv::SqWeapon::machinegun)];
    a->p(0).body.counts[sv::sq_item(mg.item)] = 1;
    a->p(0).body.ammo[int(sv::SqAmmo::bullets)] = 50;
    run(*a, 100, 0, 0, 4);  // impulse 4: the machinegun
    CHECK(a->p(0).hand.weapon == int(sv::SqWeapon::machinegun));
    float most = 0;
    for (int i = 0; i < 160; i++) {  // 2 s of fire
      run(*a, 1, sh::kButtonAttack);
      most = std::min(most, a->p(0).seen.kick.x);
    }
    return most;
  };
  const float single = climbed("0", "0");
  CHECK_MSG(single < -13.4f && single > -13.6f, std::to_string(single));
  CHECK_MSG(climbed("1", "0") == 0, "deathmatch: level");
  CHECK_MSG(climbed("0", "1") == 0, "g_machinegun_norecoil 1: level");
}

// `aimfix 1`: a rocket flies from the gun onto the point the eye looks at (Ben's body), not
// straight ahead from the gun, which sits 8 to the right and 8 below the eye.
TEST(aimfix_turns_a_shot_from_the_gun_onto_the_point_the_eye_looks_at) {
  const auto rocket = [](const char* fix) {
    auto a = facing(200);
    a->r.console(std::string("aimfix ") + fix);
    give(*a, sv::SqWeapon::rocket_launcher, 5);
    run(*a, 1, sh::kButtonAttack);
    for (const sv::Q2Missile& m : a->s().missiles)
      if (m.live) return m.velocity;
    CHECK_MSG(false, "no rocket in flight");
    return sh::Vec3f{};
  };
  const sh::Vec3f straight = rocket("0"), aimed = rocket("1");
  CHECK(straight.y == 0 && straight.z == 0 && straight.x > 0);
  // The gun is on the right (its y below the eye's), so the aim turns left (+y) and up a little.
  CHECK_MSG(aimed.x > 0 && aimed.y > 0 && aimed.z > 0,
            std::to_string(aimed.y) + " " + std::to_string(aimed.z));
}

// A launched grenade leaves along the aim cut to whole degrees: looking 2.6 up it flies as at 2,
// and with `aimfix 1` as at 2.6. Its scatter is 10 units a second at most.
TEST(a_grenade_leaves_along_a_whole_degree_unless_aimfix) {
  const auto rise = [](const char* fix) {
    auto a = facing(200);
    a->r.console(std::string("aimfix ") + fix);
    give(*a, sv::SqWeapon::grenade_launcher, 5);
    a->p(1).move.origin[1] = 200 * 8;  // nothing for aimfix to turn the shot onto but the far wall
    run(*a, 1, sh::kButtonAttack, -2.6f);
    for (const sv::Q2Missile& m : a->s().missiles)
      if (m.live) return m.velocity;
    CHECK_MSG(false, "no grenade in flight");
    return sh::Vec3f{};
  };
  // Both draw the same scatter, so what is between them is the cut and the turn onto the point.
  const sh::Vec3f cut = rise("0"), aimed = rise("1");
  const float degrees = (aimed.z - cut.z) / 600 * 57.2958f;
  CHECK_MSG(degrees > 0.6f && degrees < 1.1f, std::to_string(degrees));
}

// The gun is held on the side the player's `hand` says: 0 right of the eye, 1 left, 2 under it.
TEST(a_shot_leaves_the_gun_on_the_side_the_hand_setting_says) {
  const auto across = [](const char* hand) {
    auto a = facing(200);
    a->s().clients[0].userinfo = {{"hand", hand}};
    give(*a, sv::SqWeapon::rocket_launcher, 5);
    run(*a, 1, sh::kButtonAttack);
    const float eye = static_cast<float>(a->s().players[0].move.origin[1]) * 0.125f;
    for (const sv::Q2Missile& m : a->s().missiles)
      if (m.live) return m.origin.y - eye;
    CHECK_MSG(false, "no rocket in flight");
    return 0.0f;
  };
  CHECK(across("0") == -8);  // facing +x, right is -y
  CHECK(across("1") == 8);
  CHECK(across("2") == 0);
}

// `sv_maxvelocity` holds a thrown thing's speed along each axis.
TEST(sv_maxvelocity_holds_each_axis_of_a_thrown_things_speed) {
  auto a = arena();
  a->r.console("sv_maxvelocity 100");
  sh::Vec3f v{300, -300, 50};
  sv::q2_hold_speed(a->s(), v);
  CHECK(v.x == 100 && v.y == -100 && v.z == 50);
}

// Others see a strafing player's figure lean into the strafe: four times `sv_rollangle` at
// `sv_rollspeed` sideways; its pitch a third of the view's.
TEST(a_strafing_figure_leans_by_sv_rollangle_and_pitches_a_third_of_the_view) {
  const auto lean = [](const char* angle) {
    auto a = facing(900);
    a->r.console(std::string("sv_rollangle ") + angle);
    for (int i = 0; i < 40; i++) {
      sh::Packet p[2];
      for (int c = 0; c < 2; c++) {
        p[c].client = c;
        p[c].sequence = ++a->sequence;
        sh::MoveCmd cmd;
        cmd.msec = 13;
        if (c == 0) {
          cmd.side = 400;  // to the right
          cmd.angles = {30, 0, 0};
        }
        p[c].cmds[0] = p[c].cmds[1] = p[c].cmds[2] = cmd;
      }
      a->r.frame(p, 2);
    }
    const sh::WorldEntity& e = a->s().world.entities[1];
    CHECK_MSG(e.angles.x > 9.9f && e.angles.x < 10.1f, std::to_string(e.angles.x));
    return e.angles.z;
  };
  const float two = lean("2");
  CHECK_MSG(two > 7.9f && two < 8.1f, std::to_string(two));  // past 200 sideways: the full 8
  CHECK(lean("0") == 0);
}

TEST(the_screen_takes_the_quad_tint_and_a_blow_flashes_red_then_fades) {
  auto a = arena();
  run(*a, 10);
  sv::Q2Player& ana = a->p(0);
  CHECK(ana.blend[3] == 0);
  ana.quad_until = a->s().level_time + 20;
  run(*a, 8);
  CHECK(ana.blend[2] == 1 && ana.blend[3] > 0.079f && ana.blend[3] < 0.081f);
  ana.quad_until = 0;
  sv::fight_hurt(a->s(), 0, 1, {1, 0, 0}, 30, 0, 0);  // all of it to his health: red
  run(*a, 8);
  CHECK_MSG(ana.blend[0] > 0.99f && ana.blend[1] < 0.01f && ana.blend[3] > 0.29f,
            std::to_string(ana.blend[3]));
  const float first = ana.blend[3];
  run(*a, 8 * 3);
  CHECK(ana.blend[3] < first);
  run(*a, 8 * 20);
  CHECK(ana.blend[3] == 0);  // faded out
  const auto& n = a->s().world.clients[0].numbers;
  CHECK(n.blend[3] == 0);
}

TEST(the_damage_flash_comes_apart_from_the_rest_of_the_tint) {
  auto a = arena();
  run(*a, 10);
  sv::Q2Player& ana = a->p(0);
  ana.quad_until = a->s().level_time + 20;
  sv::fight_hurt(a->s(), 0, 1, {1, 0, 0}, 30, 0, 0);
  run(*a, 8);
  // The whole tint holds the quad's blue under the red flash; the rest is the quad's alone, the
  // flash red at its own share, the whole the rest with the flash laid over it.
  CHECK(ana.blend_apart[2] == 1 && ana.blend_apart[3] > 0.079f && ana.blend_apart[3] < 0.081f);
  CHECK(ana.damage_blend[0] == 1 && ana.damage_blend[2] == 0 && ana.damage_blend[3] >= 0.2f);
  const float whole = ana.blend_apart[3] + (1 - ana.blend_apart[3]) * ana.damage_blend[3];
  CHECK_MSG(std::fabs(ana.blend[3] - whole) < 1e-6f, std::to_string(ana.blend[3]));
  const auto& n = a->s().world.clients[0].numbers;
  CHECK(n.damage_blend[3] == ana.damage_blend[3] && n.blend_apart[3] == ana.blend_apart[3]);
  run(*a, 8 * 20);
  CHECK(ana.damage_blend[3] == 0);
}

TEST(using_quad_says_so_and_power_armour_with_no_cells_says_why) {
  auto a = arena("0");
  run(*a, 10);
  const auto heard = [&](const char* sample, int64_t from) {
    const auto& ev = a->s().out.events;
    for (size_t k = 0; k < ev.size(); k++)
      if (a->s().out.events_total - int64_t(ev.size() - k) >= from && ev[k].text == sample)
        return true;
    return false;
  };
  int64_t from = a->s().out.events_total;
  a->p(0).body.counts[sv::sq_item("item_quad")] = 1;
  CHECK(sv::fight_use(a->s(), 0, sv::sq_item("item_quad")));
  CHECK(heard("items/damage.wav", from));
  from = a->s().out.events_total;
  const int screen = sv::sq_item("item_power_screen");
  a->p(0).body.counts[screen] = 1;
  a->p(0).body.ammo[static_cast<int>(sv::SqAmmo::cells)] = 0;
  CHECK(sv::fight_use(a->s(), 0, screen) && !a->p(0).power_on);
  CHECK(heard("No cells for power armor.\n", from));
  a->p(0).body.ammo[static_cast<int>(sv::SqAmmo::cells)] = 50;
  from = a->s().out.events_total;
  CHECK(sv::fight_use(a->s(), 0, screen) && a->p(0).power_on);
  CHECK(heard("misc/power1.wav", from));
  // Run dry, it switches itself off with its sound, and stays off when cells come back.
  from = a->s().out.events_total;
  a->p(0).body.ammo[static_cast<int>(sv::SqAmmo::cells)] = 0;
  run(*a, 8);
  CHECK(!a->p(0).power_on);
  CHECK(heard("misc/power2.wav", from));
  a->p(0).body.ammo[static_cast<int>(sv::SqAmmo::cells)] = 50;
  run(*a, 8);
  CHECK(!a->p(0).power_on);
}

// The obituaries' words: a direct hit and a blast apart, the BFG's three, the victim's gender in
// his own deaths, the world's causes whoever struck, and a killer's line with no full stop.
TEST(the_obituaries_word_each_way_to_die) {
  const int rl = int(sv::SqWeapon::rocket_launcher), bfg = int(sv::SqWeapon::bfg);
  bool by = false;
  CHECK(sv::sq_obituary("Ben", "Ana", false, rl, sv::kSqHowDirect, "", &by) ==
            "Ben ate Ana's rocket" &&
        by);
  CHECK(sv::sq_obituary("Ben", "Ana", false, rl, sv::kSqHowBlast, "") ==
        "Ben almost dodged Ana's rocket");
  CHECK(sv::sq_obituary("Ben", "Ana", false, bfg, sv::kSqHowLaser, "") ==
        "Ben saw the pretty lights from Ana's BFG");
  CHECK(sv::sq_obituary("Ben", "Ana", false, bfg, sv::kSqHowBurst, "") ==
        "Ben couldn't hide from Ana's BFG");
  CHECK(sv::sq_obituary("Ben", "Ana", false, sv::kSqByTelefrag, 0, "") ==
        "Ben tried to invade Ana's personal space");
  CHECK(sv::sq_obituary("Ana", "", true, rl, sv::kSqHowBlast, "female") == "Ana blew herself up.");
  CHECK(sv::sq_obituary("Ana", "", true, int(sv::SqWeapon::grenade_launcher), sv::kSqHowBlast,
                        "male") == "Ana tripped on his own grenade.");
  CHECK(sv::sq_obituary("Ana", "", true, int(sv::SqWeapon::railgun), 0, "cyborg") ==
        "Ana killed itself.");
  CHECK(sv::sq_obituary("Ben", "Ana", false, sv::kSqByFall, 0, "", &by) == "Ben cratered." && !by);
  CHECK(sv::sq_obituary("Ben", "", false, sv::kSqByMonster + 3, 0, "") == "Ben died.");
}

// Single player says only that he died.
TEST(in_single_player_a_death_says_only_died) {
  auto a = facing(300, "0");
  run(*a, 8 * 60);  // past the 5 s `kill` waits
  a->r.client_command(0, "kill");
  CHECK(!a->p(0).alive);
  CHECK_MSG(a->s().obituaries.back() == "Ana died.", a->s().obituaries.back());
}

// In deathmatch each player placed (on joining and on every new map) is said to everyone, and so is
// one leaving; in co-op only a server with room for more than one says it, in single player none.
TEST(entering_and_leaving_are_said_to_everyone) {
  auto a = arena("1");
  CHECK(said_to_all(a->s(), "Ana entered the game\n"));
  CHECK(said_to_all(a->s(), "Ben entered the game\n"));
  a->r.drop(1);
  CHECK(said_to_all(a->s(), "Ben disconnected\n"));
  // Co-op with room for one or four; single player on a server with room for 32 (the window's).
  for (const auto& [most, co] : {std::pair{1, true}, {4, true}, {32, false}}) {
    auto g = std::make_unique<Arena>();
    g->r = sv::q2_runner(sv::make_q2_server({}));
    g->r.console("deathmatch 0");
    g->r.console(co ? "coop 1" : "coop 0");
    g->s().sv.set.maxclients = most;
    sv::MapSpec map;
    map.name = "hall";
    map.brushes = hall();
    std::string error;
    CHECK_MSG(g->r.start(map, error), error);
    g->r.connect(0, "Ana", false, false);
    CHECK(said_to_all(g->s(), "Ana entered the game\n") == (co && most > 1));
  }
}

// A new map says each player entered once: at its load, not again when his client begins on it.
TEST(a_new_map_says_each_player_entered_once) {
  auto a = arena("1");
  sv::MapSpec map;
  map.name = "hall";
  map.brushes = hall();
  std::string error;
  a->s().out.events.clear();
  CHECK_MSG(a->r.start(map, error), error);
  a->r.connect(0, "Ana", false, false);  // his client's `begin` on the new map
  int told = 0;
  for (const sv::NetEvent& e : a->s().out.events)
    told += e.kind == sv::EventKind::print && e.text == "Ana entered the game\n";
  CHECK_MSG(told == 1, "said " + std::to_string(told) + " times");
}

TEST(a_blow_reports_its_points_to_the_attacker_once_a_frame_and_not_his_own) {
  auto a = arena();
  run(*a, 10);
  const size_t from = a->s().out.events.size();
  sv::fight_hurt(a->s(), 1, 0, {1, 0, 0}, 10, 0, 0);
  sv::fight_hurt(a->s(), 1, 0, {1, 0, 0}, 15, 0, 0);
  sv::fight_hurt(a->s(), 0, 0, {1, 0, 0}, 5, 0, 0);  // his own: nothing
  int reports = 0;
  for (size_t i = from; i < a->s().out.events.size(); i++) {
    const auto& e = a->s().out.events[i];
    if (e.text != "te_damage_dealt") continue;
    reports++;
    CHECK(e.to == 1u && e.ent == 1);
    CHECK_MSG(e.values[0] == 25, std::to_string(e.values[0]));
  }
  CHECK(reports == 1);
}

TEST(dmflags_8_takes_the_harm_out_of_a_long_fall) {
  auto a = facing(300);
  a->r.console("dmflags 8");
  a->p(0).move.origin[2] = static_cast<int16_t>((24 + 600) * 8);
  run(*a, 8 * 20);
  CHECK_MSG(a->p(0).health == 100, std::to_string(a->p(0).health));  // 83 without it
}

TEST(dmflags_32_plays_the_same_level_again_whatever_comes_next) {
  for (const char* flags : {"0", "32"}) {
    auto a = facing(300);
    a->r.console(std::string("dmflags ") + flags);
    a->r.console("sv_maplist \"hall base1\"");
    a->r.console("fraglimit 1");
    give(*a, sv::SqWeapon::railgun, 10);
    a->p(1).health = 50;
    run(*a, 8, sh::kButtonAttack);
    CHECK(a->s().intermission_at > 0);
    CHECK_MSG(a->s().next_map == (flags[0] == '3' ? "hall" : "base1"), a->s().next_map);
  }
}
