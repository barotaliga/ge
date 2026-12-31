// Quake II's fight rules: falls and lava hurt; the player's own sounds; steps and cries; the frag
// limit; the hand grenade; dropping the quad and the powerups; a death drops the weapon and gibs;
// drop; coop's kept items; telefrags; respawning; exits; weapon stay and infinite ammo; teammates
// and friendly fire.
//
// ge:summary Tests: Quake II's fight rules: falls, sounds, frag limit, drops, respawns, dmflags
// ge:keywords test q2 fight falling lava sounds fraglimit grenade drop dmflags telefrag respawn
// ge:keywords coop friendly-fire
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

// The hand grenade in flight, if any (`found` says).
const sv::Q2Missile* thrown(sv::Q2Server& s, bool& found) {
  found = false;
  for (const sv::Q2Missile& m : s.missiles)
    if (m.live && m.kind == sv::SqShot::hand_grenade) {
      found = true;
      return &m;
    }
  return nullptr;
}

// A sound a tick started: the entity, the channel, the name.
struct Heard {
  int ent = 0, channel = 0;
  std::string name;
};

// `ticks` host ticks as `run`, with the sounds they started.
std::vector<Heard> listen(Arena& a, int ticks, uint8_t buttons = 0, float pitch = 0) {
  std::vector<Heard> out;
  for (int i = 0; i < ticks; i++) {
    const int64_t before = a.s().out.events_total;
    run(a, 1, buttons, pitch);
    const std::vector<sv::NetEvent>& ev = a.s().out.events;
    const int64_t first = a.s().out.events_total - static_cast<int64_t>(ev.size());
    for (size_t k = static_cast<size_t>(std::max<int64_t>(0, before - first)); k < ev.size(); k++)
      if (ev[k].kind == sv::EventKind::sound) out.push_back({ev[k].ent, ev[k].level, ev[k].text});
  }
  return out;
}

int count(const std::vector<Heard>& h, int ent, const std::string& prefix) {
  int n = 0;
  for (const Heard& x : h)
    if (x.ent == ent && x.name.rfind(prefix, 0) == 0) n++;
  return n;
}

}  // namespace

TEST(a_long_fall_hurts_and_lava_burns_each_frame) {
  auto a = facing(300);
  a->p(0).move.origin[2] = static_cast<int16_t>((24 + 600) * 8);
  run(*a, 8 * 20);
  // Down 600 units: about 810 units/s at the last frame before the floor, (65 − 30) / 2 = 17.
  CHECK_MSG(a->p(0).health == 100 - 17, std::to_string(a->p(0).health));
  place(*a, 1, 850);  // into the lava pool
  run(*a, 8 * 3);
  CHECK(a->p(1).health < 100 && a->p(1).water_level > 0);
  run(*a, 8 * 40);
  CHECK(!a->p(1).alive);
  CHECK(!a->s().obituaries.empty() &&
        a->s().obituaries.back() == "Ben does a back flip into the lava.");
  CHECK(a->p(1).frags == -1);
}

TEST(the_players_own_sounds_are_listed_and_a_fall_and_a_jump_cry_out) {
  auto a = facing(300);
  for (const char* name : {"*pain25_1.wav", "*pain100_2.wav", "*death4.wav", "*fall1.wav",
                           "*jump1.wav", "*gurp2.wav", "player/watr_in.wav", "player/land1.wav"})
    CHECK_MSG(std::find(a->s().sounds.begin(), a->s().sounds.end(), name) != a->s().sounds.end(),
              name);
  // Down 600 units: a landing past 55, the far cry on the auto channel, and no pain cry over it.
  a->p(0).move.origin[2] = static_cast<int16_t>((24 + 600) * 8);
  std::vector<Heard> h = listen(*a, 8 * 20);
  CHECK(count(h, 1, "*fall1.wav") == 1 && count(h, 1, "*pain") == 0);
  for (const Heard& x : h)
    if (x.name == "*fall1.wav") CHECK(x.channel == 0);
  // A jump from the floor: the jump cry once, in the voice.
  h = listen(*a, 8 * 4, sh::kButtonJump);
  CHECK(count(h, 1, "*jump1.wav") == 1);
  for (const Heard& x : h)
    if (x.name == "*jump1.wav") CHECK(x.channel == 2);
}

TEST(running_steps_once_a_stride_and_walking_is_quiet) {
  // Ana runs down the hall: past 225 units/s on the floor a step each time the stride's clock comes
  // round (0.25 a 0.1 s frame: one each 0.4 s), on the body channel; walking slower, none.
  const auto stride = [](int16_t forward, const char* footsteps = "1") {
    auto a = facing(900);
    a->r.console(std::string("g_footsteps ") + footsteps);
    std::vector<Heard> h;
    for (int i = 0; i < 154; i++) {  // 2 s
      const int64_t before = a->s().out.events_total;
      sh::Packet p[2];
      for (int c = 0; c < 2; c++) {
        p[c].client = c;
        p[c].sequence = ++a->sequence;
        sh::MoveCmd cmd;
        cmd.msec = 13;
        if (c == 0) cmd.forward = forward;
        p[c].cmds[0] = p[c].cmds[1] = p[c].cmds[2] = cmd;
      }
      a->r.frame(p, 2);
      const std::vector<sv::NetEvent>& ev = a->s().out.events;
      const int64_t first = a->s().out.events_total - static_cast<int64_t>(ev.size());
      for (size_t k = static_cast<size_t>(std::max<int64_t>(0, before - first)); k < ev.size(); k++)
        if (ev[k].kind == sv::EventKind::sound) h.push_back({ev[k].ent, ev[k].level, ev[k].text});
    }
    for (const Heard& x : h)
      if (x.name.rfind("player/step", 0) == 0) CHECK(x.ent == 1 && x.channel == 4);
    return count(h, 1, "player/step");
  };
  const int run_steps = stride(400);
  CHECK_MSG(run_steps >= 3 && run_steps <= 6, std::to_string(run_steps));
  CHECK_MSG(stride(150) == 0, "walking");
  // g_footsteps: 0 none at all; 2 a step each stride at any pace on the ground.
  CHECK_MSG(stride(400, "0") == 0, "g_footsteps 0");
  const int walk_steps = stride(150, "2");
  CHECK_MSG(walk_steps >= 1, std::to_string(walk_steps));
}

TEST(lava_says_so_burns_aloud_and_its_death_cries) {
  auto a = facing(300);
  place(*a, 1, 850);  // into the lava pool
  std::vector<Heard> h = listen(*a, 8 * 3);
  CHECK(count(h, 2, "player/lava_in.wav") == 1);
  CHECK(count(h, 2, "player/burn") == 1);  // then not again for a second
  h = listen(*a, 8 * 40);
  CHECK(!a->p(1).alive);
  CHECK(count(h, 2, "player/burn") >= 1 && count(h, 2, "*death") == 1);  // a second later
}

TEST(a_blow_cries_out_once_by_the_health_left) {
  auto a = facing(-200);
  a->p(1).health = 60;
  std::vector<Heard> h = listen(*a, 8 * 10, sh::kButtonAttack);  // blaster bolts at Ben
  CHECK_MSG(a->p(1).health < 60, std::to_string(a->p(1).health));
  CHECK(count(h, 2, "*pain") >= 1 && count(h, 2, "*pain100") == 0);
  CHECK(count(h, 2, "*pain") <= 2);  // at most one cry each 0.75 s (the bolts come faster)
}

TEST(the_frag_limit_ends_the_level_after_the_intermission) {
  auto a = facing(300);
  a->r.console("fraglimit 1");
  give(*a, sv::SqWeapon::railgun, 10);
  a->p(1).health = 50;
  run(*a, 8, sh::kButtonAttack);
  CHECK(a->p(0).frags == 1);
  // The intermission: Ben stands up again, both frozen at the start with no weapon shown.
  CHECK(a->s().intermission_at > 0 && a->s().next_map == "hall");
  CHECK(a->p(1).alive && a->r->pending_map.empty());
  CHECK(a->r->world.clients[0].numbers.weapon_model == 0);
  CHECK(a->p(0).move.origin[0] == -300 * 8 && a->p(1).move.origin[0] == -300 * 8);
  a->r.user_info(1, "fov", "110");
  CHECK(a->r->world.clients[1].numbers.fov == 90);  // every view at 90 till it ends
  run(*a, 8 * 40);                                  // 4 s more, no button: nothing
  CHECK(a->r->pending_map.empty());
  // Ben stood up on the start Ana stood on, which kills her as any placing does.
  CHECK(a->s().obituaries.back() == "Ana tried to invade Ben's personal space");
  run(*a, 8 * 300);  // nor after 20 s more: it waits for a person's button
  CHECK(a->r->pending_map.empty());
  run(*a, 8 * 10, sh::kButtonAttack);  // past 5 s, a button leaves
  CHECK(a->r->pending_map == "hall");
}

TEST(a_hand_grenade_held_longer_flies_faster_and_held_to_the_end_explodes_in_the_hand) {
  auto a = facing(900);
  give(*a, sv::SqWeapon::hand_grenade, 5);
  bool found = false;
  run(*a, 8, sh::kButtonAttack);  // a tap: thrown when the fuse is lit, at the least speed
  run(*a, 8 * 11);
  const sv::Q2Missile* m = thrown(a->s(), found);
  CHECK(found && a->p(0).body.ammo[int(sv::SqAmmo::grenades)] == 4);
  const float slow = found ? m->velocity.x : 0;
  CHECK_MSG(slow > 395 && slow < 405, std::to_string(slow));
  run(*a, 8 * 40);  // its fuse ends, the hand is ready again
  CHECK(a->p(0).hand.state == sv::SqHandState::ready);
  run(*a, 8 * 11 + 8 * 20, sh::kButtonAttack);  // lit, then held 2 s more
  run(*a, 16);  // let go: the frame after the last one held throws it
  m = thrown(a->s(), found);
  const float fast = found ? m->velocity.x : 0;
  CHECK_MSG(fast > 640 && fast < 700, std::to_string(fast));
  run(*a, 8 * 40);
  // Held to the end of the fuse: it goes off in her hand, half its blow to her.
  a->p(0).health = 30;
  run(*a, 8 * 45, sh::kButtonAttack);  // 1.1 s to light it, 3.2 s to its end
  CHECK(!a->p(0).alive && a->p(0).frags == -1);
  CHECK(!a->s().obituaries.empty() &&
        a->s().obituaries.back() == "Ana tried to put the pin back in.");
}

// Quake's `sv_dropquad` drops the quad too, without the dmflags bit; neither: kept.
TEST(sv_dropquad_drops_the_quad_as_dmflags_16384_does) {
  for (const char* line : {"sv_dropquad 1", "sv_dropquad 0"}) {
    auto a = facing(300);
    a->r.console(line);
    give(*a, sv::SqWeapon::railgun, 10);
    sv::Q2Player& ben = a->p(1);
    run(*a, 100);
    ben.quad_until = a->s().level_time + 20;
    ben.health = 10;
    run(*a, 8, sh::kButtonAttack);
    CHECK(!ben.alive);
    bool quad = false;
    for (int k = 0; k < sv::kQ2Drops; k++)
      quad = quad || (a->s().drops[k].live && a->s().drops[k].item == sv::sq_item("item_quad"));
    CHECK_MSG(quad == (std::string(line) == "sv_dropquad 1"), line);
  }
}

// The other timed powerups' drop settings: each left with its time (the silencer its shots), and
// the one who takes it has that much at once; off, nothing is left.
TEST(the_powerup_drop_settings_leave_each_with_its_time) {
  for (const bool on : {true, false}) {
    auto a = facing(300);
    for (const char* name : {"sv_droppent", "sv_dropsuit", "sv_dropbreather", "sv_dropsilencer"})
      a->r.console(std::string(name) + (on ? " 1" : " 0"));
    give(*a, sv::SqWeapon::railgun, 10);
    sv::Q2Player& ben = a->p(1);
    run(*a, 100);
    const double now = a->s().level_time;
    ben.suit_until = now + 12;
    ben.breather_until = now + 8;
    ben.silencer_shots = 17;
    ben.health = 10;
    run(*a, 8, sh::kButtonAttack);
    CHECK(!ben.alive);
    int dropped = 0;
    for (int k = 0; k < sv::kQ2Drops; k++) {
      const sv::Q2Drop& d = a->s().drops[k];
      if (!d.live) continue;
      if (d.item == sv::sq_item("item_enviro")) dropped++, CHECK(d.power_left > 11);
      if (d.item == sv::sq_item("item_breather")) dropped++, CHECK(d.power_left > 7);
      if (d.item == sv::sq_item("item_silencer")) dropped++, CHECK(d.shots == 17);
    }
    CHECK_MSG(dropped == (on ? 3 : 0), std::to_string(dropped));
    if (!on) continue;
    run(*a, 8 * 20);  // they fall to rest
    sv::Q2Player& ana = a->p(0);
    for (int k = 0; k < sv::kQ2Drops; k++) {
      const sv::Q2Drop& d = a->s().drops[k];
      if (!d.live) continue;
      int32_t* o = ana.move.origin;
      o[0] = static_cast<int16_t>(d.origin.x * 8);
      o[1] = static_cast<int16_t>(d.origin.y * 8);
      run(*a, 2);
    }
    CHECK_MSG(ana.suit_until > a->s().level_time + 9, std::to_string(ana.suit_until));
    CHECK(ana.breather_until > a->s().level_time + 4);
    CHECK(ana.silencer_shots == 17);
  }
}

TEST(a_death_drops_the_weapon_and_the_quad_and_a_big_blow_gibs) {
  auto a = facing(300);
  a->r.console("dmflags 16384");  // the quad is dropped at death
  give(*a, sv::SqWeapon::railgun, 10);
  sv::Q2Player& ben = a->p(1);
  const int rl = sv::sq_item("weapon_rocketlauncher");
  ben.body.counts[rl] = 1;
  ben.body.ammo[int(sv::SqAmmo::rockets)] = 5;
  CHECK(a->r.client_command(1, "use Rocket Launcher") == sv::CommandResult::mod);
  run(*a, 100);
  ben.quad_until = a->s().level_time + 20;
  ben.health = 10;
  run(*a, 8, sh::kButtonAttack);  // the rail: 100 on 10 health leaves −90
  CHECK(!ben.alive && ben.gibbed);
  // His body is gone: his row shows his head (q2_gibs.hpp).
  CHECK(a->r->world.entities[2].modelindex == a->s().gib_models[ben.skull ? 6 : 5]);
  int weapon = -1, quad = -1;
  for (int k = 0; k < sv::kQ2Drops; k++) {
    const sv::Q2Drop& d = a->s().drops[k];
    if (d.live && d.item == rl) weapon = k;
    if (d.live && d.item == sv::sq_item("item_quad")) quad = k;
  }
  CHECK(weapon >= 0 && quad >= 0);
  if (weapon < 0 || quad < 0) return;
  CHECK(a->s().drops[quad].power_left > 19);
  run(*a, 8 * 20);  // they fall to rest on the floor, a dropped item's box ±16
  const sv::Q2Drop& d = a->s().drops[quad];
  CHECK_MSG(d.resting && d.origin.z > 15 && d.origin.z < 17, std::to_string(d.origin.z));
  // Thrown 45 degrees apart: the weapon to his right (yaw lowered), the quad to his left.
  const sv::Q2Drop& w = a->s().drops[weapon];
  CHECK(w.origin.y < d.origin.y);
  // Ana walks onto them: the quad is used at once with the time it had left.
  for (int k : {weapon, quad}) {
    int32_t* o = a->p(0).move.origin;
    o[0] = static_cast<int16_t>(a->s().drops[k].origin.x * 8);
    o[1] = static_cast<int16_t>(a->s().drops[k].origin.y * 8);
    run(*a, 2);
  }
  CHECK(!a->s().drops[weapon].live && !a->s().drops[quad].live);
  CHECK(a->p(0).body.counts[rl] == 1);
  const double left = a->p(0).quad_until - a->s().level_time;
  CHECK_MSG(left > 19 && left <= 20, std::to_string(left));
}

TEST(drop_throws_a_weapon_but_not_the_one_in_hand_nor_while_weapons_stay) {
  auto a = facing(300);
  give(*a, sv::SqWeapon::railgun, 10);
  const int sg = sv::sq_item("weapon_shotgun");
  a->p(0).body.counts[sg] = 1;
  a->r.client_command(0, "drop Railgun");
  CHECK(a->p(0).body.counts[sv::sq_item("weapon_railgun")] == 1);  // in hand: refused
  a->r.console("dmflags 4");
  a->r.client_command(0, "drop Shotgun");
  CHECK(a->p(0).body.counts[sg] == 1);  // weapons stay: refused
  a->r.console("dmflags 0");
  a->r.client_command(0, "drop Shotgun");
  CHECK(a->p(0).body.counts[sg] == 0);
  a->r.client_command(0, "drop Slugs");
  CHECK(a->p(0).body.ammo[int(sv::SqAmmo::slugs)] == 0);
  int live = 0;
  for (const sv::Q2Drop& d : a->s().drops) live += d.live ? 1 : 0;
  CHECK(live == 2);
  run(*a, 8 * 3);  // her own drop is not hers again within the second
  for (const sv::Q2Drop& d : a->s().drops) CHECK(!d.live || d.owner == 0);
}

TEST(a_weapon_thrown_by_drop_gives_no_ammo_and_keys_and_power_armour_drop_too) {
  auto a = facing(300);
  const int sg = sv::sq_item("weapon_shotgun");
  a->p(0).body.counts[sg] = 1;
  a->r.client_command(0, "drop Shotgun");
  run(*a, 8 * 20);  // it lands
  const int shells = a->p(1).body.ammo[int(sv::SqAmmo::shells)];
  for (const sv::Q2Drop& d : a->s().drops)
    if (d.live && d.item == sg) {
      CHECK(d.bare);
      a->p(1).move.origin[0] = static_cast<int16_t>(d.origin.x * 8);
      a->p(1).move.origin[1] = static_cast<int16_t>(d.origin.y * 8);
    }
  run(*a, 2);
  CHECK(a->p(1).body.counts[sg] == 1);  // the weapon alone
  CHECK(a->p(1).body.ammo[int(sv::SqAmmo::shells)] == shells);
  // A key and power armour may be thrown; the last shield switched on is switched off first.
  const int key = sv::sq_item("key_blue_key"), shield = sv::sq_item("item_power_shield");
  a->p(0).body.counts[key] = 1;
  a->p(0).body.counts[shield] = 1;
  a->p(0).power_on = true;
  a->r.client_command(0, "drop Blue Key");
  a->r.client_command(0, "drop Power Shield");
  CHECK(a->p(0).body.counts[key] == 0 && a->p(0).body.counts[shield] == 0);
  CHECK(!a->p(0).power_on);
  // Armour is never thrown.
  a->r.client_command(0, "drop Body Armor");
  bool told = false;
  for (const sv::NetEvent& e : a->s().out.events)
    told = told || (e.kind == sv::EventKind::print && e.text == "Item is not dropable.\n");
  CHECK(told);
}

TEST(in_coop_the_items_that_stay_cannot_be_dropped) {
  auto a = facing(300, "0");
  a->r.console("coop 1");
  const int sg = sv::sq_item("weapon_shotgun"), suit = sv::sq_item("item_enviro");
  a->p(0).body.counts[sg] = 1;
  a->p(0).body.counts[suit] = 1;
  CHECK(!sv::fight_droppable(a->s(), sg) && !sv::fight_droppable(a->s(), suit));
  CHECK(sv::fight_droppable(a->s(), sv::sq_item("item_quad")));
  a->r.client_command(0, "drop Shotgun");
  a->r.client_command(0, "drop Environment Suit");
  CHECK(a->p(0).body.counts[sg] == 1 && a->p(0).body.counts[suit] == 1);
}

TEST(a_spawn_telefrags_whoever_stands_where_he_appears) {
  auto a = facing(300);
  run(*a, 8 * 60);  // past the 5 s `kill` waits
  a->r.client_command(0, "kill");
  place(*a, 1, -300);  // Ben onto the start Ana comes back at
  run(*a, 8 * 12);
  run(*a, 8, sh::kButtonAttack);
  CHECK(a->p(0).alive && !a->p(1).alive);
  CHECK(a->s().obituaries.back() == "Ben tried to invade Ana's personal space");
  CHECK(a->p(0).frags == 0);  // −1 for the suicide, +1 for the telefrag
}

TEST(the_dead_respawn_only_on_a_fresh_press_of_attack_or_in_coop_of_any_button) {
  auto a = facing(300);
  run(*a, 8 * 60);
  run(*a, 2, sh::kButtonAttack);
  a->r.client_command(0, "kill");
  run(*a, 8 * 20, sh::kButtonAttack);  // held through the death: not a press
  CHECK(!a->p(0).alive);
  run(*a, 1);
  run(*a, 8, sh::kButtonAttack);
  CHECK(a->p(0).alive);
  // Co-op: any button, and he comes back held still with the teleport's burst.
  auto c = facing(300, "0");
  c->r.console("coop 1");
  run(*c, 8 * 60);
  c->r.client_command(0, "kill");
  run(*c, 8 * 12);
  CHECK(!c->p(0).alive);
  for (int i = 0; i < 8 && !c->p(0).alive; i++) run(*c, 1, sh::kButtonUse);
  CHECK(c->p(0).alive && (c->p(0).move.flags & ge::classic::kSqTimeTeleport) != 0);
}

TEST(a_deathmatch_exit_without_allow_exit_kills_and_kill_is_free_on_a_first_spawn) {
  auto a = facing(300);
  // `kill` counts its 5 s from the map's start for a player placed there first: one who joins a
  // match already 5 s old may use it at once.
  run(*a, 8 * 60);
  place(*a, 0, -100);  // off the start Cy arrives at
  a->r.connect(2, "Cy", false, false);
  a->r.client_command(2, "kill");
  CHECK(!a->p(2).alive);
  CHECK(sv::sq_obituary("Ben", "", false, sv::kSqByExit, 0, "") == "Ben found a way out.");
}

TEST(coop_reads_the_team_flags_and_scores_its_monster_kills) {
  auto a = facing(300, "0");
  a->r.console("coop 1");
  a->r.user_info(0, "skin", "red");  // no slash: the whole name is the team
  a->r.user_info(1, "skin", "red");
  a->r.console("dmflags 320");  // skin teams, no friendly fire: in co-op too
  CHECK(sv::fight_skin_mates(a->s(), 0, 1));
  give(*a, sv::SqWeapon::railgun, 10);
  run(*a, 8, sh::kButtonAttack);
  CHECK(a->p(1).alive && a->p(1).health == 100);
}

TEST(a_weapon_stays_when_taken_and_infinite_ammo_fills_the_stock) {
  auto a = arena("1", "8196");  // weapons stay (4) and infinite ammo (8192)
  run(*a, 80);
  place(*a, 0, -260);  // onto the railgun
  run(*a, 8);
  const int rail = sv::sq_item("weapon_railgun");
  CHECK(a->p(0).body.counts[rail] == 1);
  CHECK(a->p(0).body.ammo[int(sv::SqAmmo::slugs)] == 50);  // to the carry limit
  const sv::Q2Entity& e = a->s().entities[1];
  CHECK(e.item == rail && !e.hidden && !e.gone);  // it stays for the next player
  run(*a, 8 * 20, sh::kButtonAttack);             // and her shots take none
  CHECK(a->p(0).body.ammo[int(sv::SqAmmo::slugs)] == 50);
}

TEST(teammates_by_skin_take_no_damage_without_friendly_fire_and_a_team_kill_scores_minus_one) {
  auto a = facing(300);
  a->r.user_info(0, "skin", "male/red");
  a->r.user_info(1, "skin", "female/red");
  a->r.console("dmflags 320");  // skin teams, no friendly fire
  CHECK(sv::fight_teammates(a->s(), 0, 1));
  give(*a, sv::SqWeapon::railgun, 10);
  run(*a, 8, sh::kButtonAttack);
  CHECK(a->p(1).alive && a->p(1).health == 100);
  a->r.console("dmflags 128");  // model teams: male and female are not one team
  CHECK(!sv::fight_teammates(a->s(), 0, 1));
  a->r.console("dmflags 64");  // skin teams with friendly fire
  a->p(1).health = 10;
  run(*a, 16 * 8, sh::kButtonAttack);
  CHECK(!a->p(1).alive && a->p(0).frags == -1);
}
