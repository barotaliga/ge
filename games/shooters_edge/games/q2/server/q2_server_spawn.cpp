// Quake II's runner, its settings and its players' spawn (q2_server.hpp states the rules):
// the console's settings registered, spawn points, a player spawned, the items a match leaves
// out, dropped and shown again, and the items a player touches.
//
// ge:summary Quake II's runner: settings registered, spawn points, players spawned, items taken
// ge:keywords q2 q2-runner register-cvars spawn-point respawn warmup-kit dmflags removed-weapons
// ge:keywords item-touch
// ge:skill shooter
// ge:test tests/shooters_edge_q2_server_test.cpp
#include "shooters_edge/games/q2/server/q2_fight_kit.hpp"
#include "shooters_edge/games/q2/server/q2_lent_arms.hpp"
#include "shooters_edge/games/q2/server/q2_own_arms.hpp"
#include "shooters_edge/games/q2/server/q2_server_internal.hpp"

namespace shooters_edge::server {

using namespace detail::q2_server;

namespace detail::q2_server {

void register_cvars(Q2Server& s) {
  s.cvars.add({.name = "deathmatch",
               .fallback = "1",
               .flags = con::kServer,
               .help = "The deathmatch rules, with spawn points and respawns by attack.",
               .values = "0: the single-player or coop game; 1: deathmatch (the default)",
               .related = "coop teamplay fraglimit timelimit"});
  s.cvars.add({.name = "coop",
               .fallback = "0",
               .flags = con::kServer,
               .help = "Whether everyone plays on one team, cooperatively.",
               .values = "0: not coop (the default); 1: coop",
               .related = "deathmatch skill"});
  // A dead player's running powerups left for others, off by default: Quake's quad drop by
  // the same name (`dmflags` 16384 drops it too), and one for each of Quake II's other timed
  // ones.
  for (const auto& [name, what] : {std::pair{"sv_dropquad", "the Quad Damage"},
                                   std::pair{"sv_droppent", "the Invulnerability"},
                                   std::pair{"sv_dropsuit", "the Environment Suit"},
                                   std::pair{"sv_dropbreather", "the Rebreather"},
                                   std::pair{"sv_dropsilencer", "the Silencer"}}) {
    const bool quad = std::string_view(name) == "sv_dropquad";
    s.cvars.add({.name = name,
                 .fallback = "0",
                 .flags = con::kServer,
                 .help = std::string("Whether a dead player leaves ") + what + " they held, with " +
                         (std::string_view(name) == "sv_dropsilencer" ? "the shots" : "the time") +
                         " it had left.",
                 .values = quad ? "0: it is lost unless dmflags has 16384 (the default); 1: left "
                                  "for whoever takes it first"
                                : "0: it is lost (the default); 1: left for whoever takes it "
                                  "first"});
  }
  for (const ge::classic::CoopSetting& c : ge::classic::kCoopSettings)  // both games' (coop.hpp)
    s.cvars.add({.name = c.name,
                 .fallback = c.fallback,
                 .flags = con::kServer,
                 .help = c.help,
                 .values = c.values});
  s.cvars.add({.name = "sv_gravity",
               .fallback = "800",
               .flags = con::kServer,
               .help = "The pull down on players, in units a second a second.",
               .values = "N: that pull (800 the default)"});
  s.cvars.add({.name = "skill",
               .fallback = "1",
               .flags = con::kServer,
               .help = "Which entities a map spawns and how many powerups are held.",
               .values = "0: easy; 1: normal (the default); 2: hard; 3: hardest",
               .related = "coop"});
  s.cvars.add(
      {.name = "dmflags",
       .fallback = "0",
       .flags = con::kServer,
       .help = "Deathmatch's rule bits.",
       .values =
           "0: none (the default); N: the sum of the bits, such as 8192 for infinite ammunition",
       .related = "deathmatch"});
  s.cvars.add({.name = "fraglimit",
               .fallback = "0",
               .flags = con::kServer,
               .help = "The frags that end the level.",
               .values = "0: no limit (the default); 1..N: that many frags",
               .related = "timelimit deathmatch"});
  s.cvars.add({.name = "timelimit",
               .fallback = "0",
               .flags = con::kServer,
               .help = "The minutes that end the level.",
               .values = "0: no limit (the default); 1..N: that many minutes",
               .related = "fraglimit"});
  s.cvars.add(
      {.name = "sv_maplist",
       .fallback = "",
       .flags = con::kServer,
       .help = "The maps a level's end goes through in turn.",
       .kind = con::CvarKind::text,
       .values =
           "\"\": the same map again (the default); TEXT: these maps, spaces or commas between"});
  s.cvars.add({.name = "sv_wear",
               .fallback = "",
               .flags = con::kServer,
               .help = "Whose weapons, armour, ammunition and health the rules wear, from the next "
                       "map (classic remix).",
               .kind = con::CvarKind::text,
               .values = "\"\": the game's own (the default); q1: Quake's; q3: Quake III Arena's "
                         "weapons; rtcw: Return to Castle Wolfenstein's; se: Shooter's Edge's own, "
                         "in the places they have one for"});
  s.cvars.add({.name = "sv_grapple",
               .fallback = "",
               .flags = con::kServer,
               .help = "Whose grapple the players have, a hook on a cable that draws them to what "
                       "it bites, from the next map (classic remix). It is held as a weapon and "
                       "thrown by the key of +hook too.",
               .kind = con::CvarKind::text,
               .values = "\"\": the game's own, which is capture the flag's alone (the default); "
                         "q2: Quake II's in every match",
               .related = "sv_techs sv_wear"});
  s.cvars.add({.name = "sv_techs",
               .fallback = "",
               .flags = con::kServer,
               .help = "Whose techs lie on the map, four lasting powers of which a player carries "
                       "one, from the next map (classic remix).",
               .kind = con::CvarKind::text,
               .values = "\"\": the game's own, which are capture the flag's alone (the default); "
                         "q2: Quake II's in every match",
               .related = "sv_grapple sv_wear dmflags"});
  s.cvars.add({.name = "sv_body",
               .fallback = "",
               .flags = con::kServer,
               .help = "Whose boxes the players stand, duck and lie dead in, so they fit through "
                       "the gaps and under the ceilings that game's players would, from the next "
                       "map (classic remix).",
               .kind = con::CvarKind::text,
               .values = "\"\": the game's own (the default); q1: Quake's, which never ducks; q3: "
                         "Quake III Arena's; rtcw: Return to Castle Wolfenstein's"});
  s.cvars.add({.name = "sv_physics",
               .fallback = "",
               .flags = con::kServer,
               .help = "Whose physics the players' bodies take (running, friction, the air, the "
                       "landing, swimming, harm from a fall, the slide along walls and the steps "
                       "climbed) (classic remix).",
               .kind = con::CvarKind::text,
               .values = "\"\": the game's own (the default); q1: Quake's; q3: Quake III Arena's; "
                         "rtcw: Return to Castle Wolfenstein's"});
  s.cvars.add({.name = "sv_speedcheck",
               .fallback = "0",
               .flags = con::kServer,
               .help = "Whether a player whose moves add up to more time than passed is held back.",
               .values =
                   "0: not checked (the default; a server sets 1); 1: a move past his time budget "
                   "is not run"});
  s.cvars.add({.name = "sv_fps",
               .fallback = "10",
               .flags = con::kServer,
               .help = "The rules' frames a second, from the next map: the doors and lifts, the "
                       "shots and what falls step this often.",
               .values = "10: the classic beat (the default); 20, 30, 40, 50 or 60: that many "
                         "(another number is taken down to its ten, 10 to 60)"});
  s.cvars.add({.name = "k_midair",
               .fallback = "0",
               .flags = con::kServer,
               .help = "Whether rockets count only on a player in the air, in deathmatch.",
               .values = "0: every hit counts (the default); 1: midair only"});
  s.cvars.add(
      {.name = "k_midair_minheight",
       .fallback = "1",
       .flags = con::kServer,
       .help = "The least height a midair hit counts at.",
       .values =
           "0: 64 units; 1: 128 units (the default); 2: 256 units; 3: 512 units; 4: 1024 units"});
  // The jump's two leftovers lifted for clients that predict our move (q2_move_feel).
  s.cvars.add({.name = "sv_landjump",
               .fallback = "1",
               .flags = con::kServer,
               .help = "Whether a player may jump again at once after landing from a fast fall.",
               .values = "0: a landing faster than 200 units a second holds the next jump for 144 "
                         "or 200 ms; 1: no hold for players whose game predicts it (the default); "
                         "2: no hold for anyone"});
  s.cvars.add({.name = "sv_waterjump",
               .fallback = "1",
               .flags = con::kServer,
               .help = "Whether jump held under water lifts a swimmer at a fixed speed.",
               .values = "0: the fixed lift (100 in water, 80 in slime, 50 in lava); 1: only the "
                         "swim's own up move for players whose game predicts it (the default); 2: "
                         "the same for anyone"});
  s.cvars.add({.name = "sv_airaccelerate",
               .fallback = "0",
               .flags = con::kServer,
               .help = "The air move's acceleration in deathmatch.",
               .values = "0: the walking rule (the default); N: that acceleration"});
  s.cvars.add(
      {.name = "sv_aimhelp_x",
       .fallback = "24",
       .flags = con::kServer,
       .help = "The aim help's leeway sideways for a player granted it, in units at the target.",
       .values = "0: no sideways help; N: that many units (24 the default)"});
  s.cvars.add(
      {.name = "sv_aimhelp_y",
       .fallback = "48",
       .flags = con::kServer,
       .help = "The aim help's leeway up and down for a player granted it, in units at the target.",
       .values = "0: no vertical help; N: that many units (48 the default)"});
  // The view's motion (games/shooters_edge/games/q2/defs/q2_view.hpp): the run's tilt and the
  // stride's bob. The lean and the bob are off to begin with, as v_rollangle and v_bob are;
  // Q2ViewSettings keeps the original's.
  for (const auto& [name, fallback, help] :
       {std::tuple{"run_pitch", "0.002", "How far running forward dips the view, a unit of speed."},
        std::tuple{"run_roll", "0",
                   "How far running sideways rolls the view, a unit of speed (0.005 in the "
                   "original)."},
        std::tuple{"bob_up", "0",
                   "How far the stride lifts the eye, a unit of speed (0.005 in the original)."},
        std::tuple{"bob_pitch", "0",
                   "How far the stride nods the view, a unit of speed (0.002 in the original)."},
        std::tuple{"bob_roll", "0",
                   "How far the stride rocks the view, a unit of speed (0.002 in the original)."}})
    s.cvars.add({.name = name,
                 .fallback = fallback,
                 .flags = con::kServer,
                 .help = help,
                 .values = std::string("0: none; N: that much (") + fallback + " the default)"});
  add_rjump_settings(s.cvars);  // sv_rjump, sv_rrjump (rjump_rules.hpp)
  commands_cvars(s);            // cheats and the chat's flood guard (q2_commands.hpp)
  q2_save_cvars(s);             // sv_noreload (q2_save.hpp)
  const std::string share =
      ge::core::num::to_string(num::round(double(s.opt.speedjump) * 1000) / 1000);
  s.cvars.add({.name = "pm_speedjump",
               .fallback = share,
               .flags = con::kServer,
               .help = "The share of the best strafe's gain a client with cl_speedjump 1 strafes "
                       "at for its player.",
               .min = 0,
               .max = 1,
               .values = "0: off; 0..1: that share"});
  s.sv.set.move.speedjump = s.opt.speedjump;
  // What a player reads next after each of these (the Related line in their help).
  constexpr std::pair<const char*, const char*> kRelated[] = {
      {"bob_pitch", "bob_roll bob_up run_pitch"}, {"bob_roll", "bob_pitch bob_up run_roll"},
      {"bob_up", "bob_pitch bob_roll"},           {"run_pitch", "run_roll bob_pitch"},
      {"run_roll", "run_pitch bob_roll"},         {"sv_wear", "sv_physics"},
      {"sv_physics", "sv_playermove sv_wear"},    {"sv_maplist", "map timelimit fraglimit"},
      {"sv_rollspeed", "sv_rollangle"},           {"g_warmup_loadout", "sv_lobby warmup"},
  };
  for (const auto& [word, related] : kRelated)
    if (auto* cvar = s.cvars.find(word)) cvar->related = related;
}

}  // namespace detail::q2_server

namespace detail::q2_server {

// The squared distance from `p` to the nearest living player other than `skip`; huge for none.
double nearest_player(const Q2Server& s, sh::Vec3f p, int skip) {
  double best = 1e30;
  for (int i = 0; i < sh::kMaxClients; i++) {
    const Q2Player& o = s.players[i];
    if (i == skip || !s.clients[i].active || !o.alive) continue;
    const sh::Vec3f d = unpack(o.move.origin) - p;
    const double sq = double(d.x) * d.x + double(d.y) * d.y + double(d.z) * d.z;
    if (sq < best) best = sq;
  }
  return best;
}

// The spot a player spawns at: in deathmatch a random `info_player_deathmatch` not among a pair
// near a living player (any of them with two or fewer): walking the spots in map order, one
// nearer than the nearest so far takes its place, one nearer only than the second the second's;
// else, or with none, the
// first `info_player_start`; else the map's origin.
const Q2Entity* spawn_spot(Q2Server& s, int slot) {
  if (const Q2Entity* base = ctf_start_spot(s, slot)) return base;
  if (deathmatch(s)) {
    std::vector<const Q2Entity*> spots;
    for (const Q2Entity& e : s.entities)
      if (e.classname == "info_player_deathmatch") spots.push_back(&e);
    if (!spots.empty() && fight_dmflag(s, 512)) {  // spawn farthest from every living player
      const Q2Entity* best = spots[0];
      double far = -1;
      for (const Q2Entity* e : spots) {
        const double d = nearest_player(s, e->origin, slot);
        if (d > far) {
          far = d;
          best = e;
        }
      }
      return best;
    }
    // g_spawn_mode (a match server's): 0 the game's own pick, 1 the true two nearest left out,
    // 2 any spot at random.
    const con::Cvar* mode_cvar = s.cvars.find("g_spawn_mode");
    const int mode = mode_cvar != nullptr ? mode_cvar->integer() : 0;
    if (!spots.empty() && mode == 2) return spots[ge::core::pick_index(s.rng, spots.size())];
    if (!spots.empty()) {
      const Q2Entity* near1 = nullptr;
      const Q2Entity* near2 = nullptr;
      if (spots.size() > 2) {
        double d1 = 1e31, d2 = 1e31;
        for (const Q2Entity* e : spots) {
          const double d = nearest_player(s, e->origin, slot);
          if (d < d1) {  // mode 0: the old nearest is not moved to second, so the pair left out
            if (mode == 1) {  // is not always the two nearest; mode 1 moves it
              d2 = d1;
              near2 = near1;
            }
            d1 = d;
            near1 = e;
          } else if (d < d2) {
            d2 = d;
            near2 = e;
          }
        }
      }
      std::vector<const Q2Entity*> allowed;
      for (const Q2Entity* e : spots)
        if (e != near1 && e != near2) allowed.push_back(e);
      return allowed[ge::core::pick_index(s.rng, allowed.size())];
    }
  }
  return campaign_spot(s, slot);
}

// A match server's warmup (the lobby's phase in the local info, `ge_phase`, before the match)
// with `g_warmup_loadout` 1: every weapon but the BFG10K, each ammunition full and body armour,
// the rocket launcher in hand, so the warmup is spent fighting rather than gathering.
void warmup_kit(Q2Server& s, int slot) {
  const con::Cvar* on = s.cvars.find("g_warmup_loadout");
  Q2Player& p = s.players[slot];
  if (on == nullptr || !on->on() || !deathmatch(s) || !p.alive) return;
  std::string_view phase;
  for (const auto& [k, v] : s.localinfo)
    if (k == "ge_phase") phase = v;
  if (phase != "warmup" && phase != "countdown") return;
  for (const char* w :
       {"weapon_shotgun", "weapon_supershotgun", "weapon_machinegun", "weapon_chaingun",
        "weapon_grenadelauncher", "weapon_rocketlauncher", "weapon_hyperblaster", "weapon_railgun"})
    if (const int row = sq_item(w); row >= 0) p.body.counts[row] = 1;
  const std::pair<SqAmmo, int> full[] = {{SqAmmo::bullets, 200}, {SqAmmo::shells, 100},
                                         {SqAmmo::rockets, 50},  {SqAmmo::grenades, 50},
                                         {SqAmmo::cells, 200},   {SqAmmo::slugs, 50}};
  for (const auto& [kind, n] : full) {
    const auto k = static_cast<size_t>(kind);
    p.body.max_ammo[k] = std::max(p.body.max_ammo[k], n);
    p.body.ammo[k] = n;
  }
  p.body.armour = SqArmour::body;
  p.body.armour_count = 100;
  p.hand = SqHand{};
  p.hand.weapon = int(SqWeapon::rocket_launcher);
}

void spawn_player(Q2Server& s, int slot, bool respawn) {
  Q2Player& p = s.players[slot];
  if (respawn) fight_bury(s, slot);
  const SqBody died = p.body;  // a co-op respawn keeps the keys he held
  const Q2Entity* spot = spawn_spot(s, slot);
  const sh::Vec3f at = spot != nullptr ? spot->origin : sh::Vec3f{};
  const float yaw = spot != nullptr ? spot->angles.y : 0;
  ge::classic::Q2State st;
  st.type =
      s.clients[slot].spectator ? ge::classic::Q2Type::spectator : ge::classic::Q2Type::normal;
  st.gravity = static_cast<int16_t>(s.cvars.find("sv_gravity")->integer());
  // 9 above the spot, then 1 higher; packed to the eighth, truncated.
  const float pos[3] = {at.x, at.y, at.z + 9 + 1};
  for (int i = 0; i < 3; i++) st.origin[i] = static_cast<int16_t>(num::to_int32(pos[i] * 8));
  if (respawn && (deathmatch(s) || coop(s))) {
    st.flags |= ge::classic::kSqTimeTeleport;
    st.time = kRespawnHold;
    // The teleport's burst where he comes back, at his box's middle.
    if (!s.clients[slot].spectator) fight_effect(s, "te_teleport", {at.x, at.y, at.z + 10});
  }
  p.move = st;
  // The delta angles turn the player's own view to the spot's yaw.
  const int16_t want[3] = {0, to_short_angle(yaw), 0};
  turn_player(p, want);
  p.changed = true;
  p.alive = !s.clients[slot].spectator;
  p.health = p.alive ? kSpawnHealth : 0;
  p.spawned_at = s.level_time;
  p.respawn_time = respawn ? s.level_time : 0;  // a first placing counts from the map's start
  p.pressed = 0;
  p.view_angles = {0, yaw, 0};
  p.body = sq_new_body(s.things);
  if (s.things == gc::Q2Pack::ctf && !s.hooks)
    p.body.counts[sq_item("weapon_grapple", s.things)] = 0;    // the techs alone
  if (s.worn_arms == SqArsenal::quake) sq_quake_body(p.body);  // Quake's weapons
  if (s.worn_arms == SqArsenal::arena) sq_arena_body(p.body);  // Quake III Arena's
  if (s.worn_ours) sq_own_body(p.body);                        // our own
  if (s.lent != nullptr) sq_lent_body(p.body, *s.lent);        // another game's lent things
  p.body.health = static_cast<int>(p.health);
  p.mega = -1;
  p.taken.clear();
  const float half = s.body != nullptr ? s.body->half : 16;
  p.mins = {-half, -half, -24};
  p.maxs = {half, half, 32};
  p.view_height = 22;
  p.water_level = 0;
  p.on_ground = false;
  p.ground = -1;
  fight_spawn(s, slot);
  pose_spawn(s, slot);
  campaign_body(s, slot, respawn);
  gz_entered(s, slot);  // the pack's last level hands out the A-M bomb
  if (respawn && coop(s))
    for (int i = 0; i < kSqItemCount; i++)
      if (kSqItems[i].kind == SqKind::key) p.body.counts[i] = died.counts[i];
  fight_midair_kit(s, slot);
  warmup_kit(s, slot);
  q2_mods_spawn(s, slot);
  commands_spawn(s, slot);
  if (p.alive) targets_telefrag(s, slot);  // whatever stands where he appears dies
}

int skill(const Q2Server& s) {
  return std::clamp(static_cast<int>(s.cvars.find("skill")->number), 0, 3);
}

// Whether item row `item` is left out by `dmflags`: health (1), powerups (2), armour (2048), and
// with infinite ammo (8192) the ammo and the BFG.
// The bits of `g_removed_weapons` and `g_removed_powerups`, in the items' order.
constexpr std::string_view kRemovableWeapons[] = {"weapon_shotgun",        "weapon_supershotgun",
                                                  "weapon_machinegun",     "weapon_chaingun",
                                                  "ammo_grenades",         "weapon_grenadelauncher",
                                                  "weapon_rocketlauncher", "weapon_hyperblaster",
                                                  "weapon_railgun",        "weapon_bfg"};
constexpr std::string_view kRemovablePowerups[] = {
    "item_quad",     "item_invulnerability", "item_power_screen", "item_power_shield",
    "item_silencer", "item_breather",        "item_enviro"};

int removed_bits(const Q2Server& s, const char* setting) {
  const ge::console::Cvar* c = s.cvars.find(setting);
  return c != nullptr ? c->integer() : 0;
}

bool weapon_removed(int bits, std::string_view name) {
  for (size_t i = 0; i < std::size(kRemovableWeapons); i++)
    if (kRemovableWeapons[i] == name) return ((bits >> i) & 1) != 0;
  return false;
}

// A map's item a match server takes off it (`g_removed_weapons`, `g_removed_powerups`): a weapon
// or powerup named, and an ammunition box once nothing left on the map fires it (the hand
// grenades' box is their pickup: it goes with both grenade bits).
bool match_removed(const Q2Server& s, const SqItem& it) {
  const int w = removed_bits(s, "g_removed_weapons"), p = removed_bits(s, "g_removed_powerups");
  const std::string_view name = it.classname;
  if (w == 0 && p == 0) return false;
  for (size_t i = 0; i < std::size(kRemovablePowerups); i++)
    if (kRemovablePowerups[i] == name) return ((p >> i) & 1) != 0;
  if (it.kind == SqKind::weapon) return weapon_removed(w, name);
  if (it.kind != SqKind::ammo) return false;
  const auto both = [w](std::string_view a, std::string_view b) {
    return weapon_removed(w, a) && weapon_removed(w, b);
  };
  switch (it.ammo) {
    case SqAmmo::shells:
      return both("weapon_shotgun", "weapon_supershotgun");
    case SqAmmo::bullets:
      return both("weapon_machinegun", "weapon_chaingun");
    case SqAmmo::grenades:
      return both("ammo_grenades", "weapon_grenadelauncher");
    case SqAmmo::rockets:
      return weapon_removed(w, "weapon_rocketlauncher");
    case SqAmmo::slugs:
      return weapon_removed(w, "weapon_railgun");
    case SqAmmo::cells:
      return both("weapon_hyperblaster", "weapon_bfg") && ((p >> 2) & 3) == 3;
    default:
      return false;
  }
}

bool dm_left_out(const Q2Server& s, int item) {
  if (s.opt.pack == gc::Q2Pack::ground_zero && gz_left_out(s, item)) return true;  // in every mode
  if (item >= 0 && gz_tag_left_out(s, item)) return true;  // the tag token, outside tag
  if (tech_item(item)) return true;                        // the match places them (q2_techs.hpp)
  if (ctf_flag_item(item)) return !ctf_on(s);              // the flags, in plain deathmatch
  if (item < 0 || !deathmatch(s)) return false;
  if (fight_midair(s)) return true;  // nothing lies on the map in midair
  const SqItem& it = kSqItems[item];
  const std::string_view name = it.classname;
  return match_removed(s, it) || (fight_dmflag(s, 1) && it.kind == SqKind::health) ||
         (fight_dmflag(s, 2) && it.kind == SqKind::powerup) ||
         (fight_dmflag(s, 2048) &&
          (it.kind == SqKind::armour || it.kind == SqKind::power_armour)) ||
         (fight_dmflag(s, 8192) && (it.kind == SqKind::ammo || name == "weapon_bfg"));
}

// Whether the map's entity is left out in this mode by its spawn flags.
bool left_out(const Q2Server& s, int flags) {
  if (deathmatch(s)) return (flags & 0x800) != 0;
  if (const int gz = gz_coop_left_out(s, flags); gz >= 0) return gz != 0;  // Ground Zero's co-op
  const int k = skill(s);
  return (k == 0 && (flags & 0x100) != 0) || (k == 1 && (flags & 0x200) != 0) ||
         (k >= 2 && (flags & 0x400) != 0);
}

constexpr int kItemTargetsUsed = 0x10000;  // spawnflags: its first touch has fired its targets

// The first entity of the map (in its order) with this `team`, of any kind.
size_t team_master(const Q2Server& s, const std::string& team) {
  for (size_t i = 0; i < s.entities.size(); i++)
    if (s.entities[i].team == team) return i;
  return s.entities.size();
}

// An item shows again: alone, or for its team one member chosen at random (itself or another, a
// member removed at the start counted and showing nothing), with the respawn event.
void show_item(Q2Server& s, size_t i) {
  s.entities[i].respawn_at = 0;
  const std::string team = s.entities[i].team;
  size_t shown = i;
  if (!team.empty()) {
    std::vector<size_t> members;
    for (size_t k = 0; k < s.entities.size(); k++)
      if (s.entities[k].item >= 0 && s.entities[k].team == team) members.push_back(k);
    if (!members.empty()) shown = members[ge::core::pick_index(s.rng, members.size())];
  }
  Q2Entity& e = s.entities[shown];
  if (e.gone) return;
  e.hidden = false;
  e.back_frame = s.frame_number;
  if (gz_random_respawn(s, e) && dm_left_out(s, e.item)) e.gone = true;  // swapped for a banned one
}

// Each item dropped up to 128 units onto the floor, the map's or a solid mover's (a key resting on
// a train or a wall's ledge), 0.2 s into the level, once the trains stand at their first corners;
// one that starts in a solid is removed.
// Item `i` dropped up to `reach` units down onto the floor; removed, and said, if it starts in a
// solid. Whether it found a floor.
bool drop_item(Q2Server& s, size_t i, float reach) {
  const sh::Vec3f mins{-kSqItemHalf, -kSqItemHalf, -kSqItemHalf},
      maxs{kSqItemHalf, kSqItemHalf, kSqItemHalf};
  Q2Entity& e = s.entities[i];
  const ge::classic::Q2Trace t =
      map_trace(s, e.origin, mins, maxs, e.origin - sh::Vec3f{0, 0, reach},
                sh::kSqSolid | sh::kSqWindow, static_cast<int>(i));
  if (t.start_solid) {
    s.console.push_back("droptofloor: " + e.classname + " startsolid at " + q2_pos(e.origin));
    e.gone = true;
    return false;
  }
  e.origin = t.end;
  // Its row too (built as the map started, before the drop): drawn where it lies, as a loaded
  // game, whose rows are built after the drop, draws it.
  if (const size_t row = 1 + sh::kMaxClients + i; row < s.world.entities.size())
    s.world.entities[row].origin = e.origin;
  return t.fraction < 1;
}

// Ground Zero's item spawned by a trigger (TRIGGER_SPAWN, 1; never the power cube's): left where
// it was placed, unseen, until used.
bool gz_trigger_spawned(const Q2Server& s, const Q2Entity& e) {
  return s.opt.pack == gc::Q2Pack::ground_zero && e.item >= 0 && (e.spawnflags & 1) != 0 &&
         e.classname != "key_power_cube";
}

void drop_items(Q2Server& s) {
  for (size_t i = 0; i < s.entities.size(); i++) {
    const Q2Entity& e = s.entities[i];
    if (e.item >= 0 && !e.gone && !gz_trigger_spawned(s, e)) drop_item(s, i, 128);
  }
  // Item teams (items sharing a `team`): every member hidden as they land, and 0.1 s later the
  // team's first entity (when it is an item) shows one of them at random.
  for (int n = next_item(s, 0); n >= 0; n = next_item(s, n + 1)) {
    const auto i = static_cast<size_t>(n);
    Q2Entity& e = s.entities[i];
    if (e.item < 0 || e.team.empty()) continue;
    e.hidden = true;
    e.respawn_at = 0;
    if (team_master(s, e.team) == i && !e.gone) e.respawn_at = s.level_time + 0.1;
  }
}

}  // namespace detail::q2_server

void q2_item_used(Q2Server& s, size_t i) {
  Q2Entity& e = s.entities[i];
  if (!e.hidden || (e.spawnflags & 1) == 0) return;
  const bool dropped = gz_trigger_spawned(s, e);
  e.hidden = false;
  e.spawnflags &= ~1;
  // Ground Zero's drops now, once used: 128 units down, and on to the floor below if none is
  // that near (it falls; here it lands at once).
  if (dropped && !drop_item(s, i, 128) && !e.gone) drop_item(s, i, 8192);
}

namespace detail::q2_server {

// The items a living player's box touches, taken by their rule.
void touch_items(Q2Server& s, int slot) {
  Q2Player& p = s.players[slot];
  const sh::Vec3f at = unpack(p.move.origin);
  const sh::Vec3f lo = at + p.mins, hi = at + p.maxs;
  for (size_t i = 0; i < s.entities.size(); i++) {
    Q2Entity& e = s.entities[i];
    if (e.item < 0 || e.hidden || e.gone || (e.spawnflags & 2) != 0) continue;  // NO_TOUCH
    if (lo.x > e.origin.x + kSqItemReach || hi.x < e.origin.x - kSqItemReach ||
        lo.y > e.origin.y + kSqItemReach || hi.y < e.origin.y - kSqItemReach ||
        lo.z > e.origin.z + kSqItemReach || hi.z < e.origin.z - kSqItemReach)
      continue;
    // The first touch by a player fires the item's targets and message, taken or not, once.
    if ((e.spawnflags & kItemTargetsUsed) == 0) {
      e.spawnflags |= kItemTargetsUsed;
      if (!e.target.empty() || !e.message.empty()) {
        map_use_targets(s, static_cast<int>(i), slot);
        if (s.entities[i].gone || s.entities[i].hidden) continue;
      }
    }
    Q2Entity& item = s.entities[i];
    if (gz_tag_take(s, slot, item.item)) {  // Ground Zero's tag token: it never comes back
      item.gone = true;
      continue;
    }
    if (ctf_touch(s, slot, item.item, nullptr) != CtfTouch::not_ours) continue;
    const SqItem& it = kSqItems[item.item];
    // A weapon that stays (`dmflags` 4; always in coop) is refused to one who holds it, and stays
    // when taken; in coop with `coop_pickup_weapons` a holder may take a copy nobody has yet.
    const bool coop = !deathmatch(s) && s.cvars.find("coop")->on();
    const std::string_view cn = it.classname;
    const bool stays =
        (it.kind == SqKind::weapon && (fight_anyflag(s, 4) || coop)) ||
        (coop && (it.kind == SqKind::key || cn == "item_breather" || cn == "item_enviro"));
    const int cube = (item.spawnflags >> 8) & 0xff;  // a coop power cube's bit, once a player
    if (coop && it.kind == SqKind::key && item.classname == "key_power_cube") {
      if ((p.body.cubes & cube) != 0) continue;
    } else if (stays && p.body.counts[item.item] > 0 &&
               !(coop && it.kind == SqKind::weapon && !item.coop_taken &&
                 s.cvars.find("coop_pickup_weapons")->on())) {
      continue;
    }
    p.body.health = static_cast<int>(p.health);
    int count = 0;  // ammo the map gives a `count` of
    if (it.kind == SqKind::ammo && item.block >= 0 && size_t(item.block) < s.map->entities.size())
      count = std::atoi(s.map->entities[size_t(item.block)].get_any_case("count").c_str());
    const int grenades = p.body.ammo[static_cast<int>(it.ammo)];  // its kind's before
    if (s.opt.pack == gc::Q2Pack::ground_zero && gz_sphere_refused(s, slot, item.item)) continue;
    if (!sq_pick_up(item.item, p.body, deathmatch(s), skill(s), s.level_time, count)) continue;
    p.health = static_cast<float>(p.body.health);
    if (it.kind == SqKind::weapon && fight_anyflag(s, 8192)) {  // infinite ammo: a full stock
      const int k = static_cast<int>(it.ammo);
      p.body.ammo[k] = std::max(p.body.ammo[k], std::min(1000, p.body.max_ammo[k]));
    }
    if (coop && item.classname == "key_power_cube") p.body.cubes |= cube;
    p.taken.push_back(item.item);
    fight_taken_sound(s, slot, item.item);
    fight_took(s, slot, item.item, grenades);
    if (stays && coop) item.coop_taken = true;
    if (stays) continue;
    if (std::string_view(it.classname) == "item_health_mega") {
      item.hidden = true;  // shows again 20 s after its taker is back to his maximum
      item.respawn_at = 0;
      item.picked = true;
      p.mega = static_cast<int>(i);
      p.drained_at = s.level_time + 4;  // the first point goes 5 s after
    } else if (deathmatch(s) && it.respawn_s > 0) {
      item.hidden = true;
      item.respawn_at = s.level_time + it.respawn_s;
      item.picked = true;
    } else {
      item.gone = true;
    }
  }
  fight_touch_drops(s, slot);
}

// The frame's items: those whose time came show again; a mega counts its taker down, and so does
// any health of ours, or lent, over the full.
void item_frame(Q2Server& s) {
  for (size_t i = 0; i < s.entities.size(); i++) {
    const Q2Entity& e = s.entities[i];
    if (e.hidden && e.respawn_at > 0 && s.level_time + 0.001 >= e.respawn_at) show_item(s, i);
  }
  for (Q2Player& p : s.players) {
    if (p.mega < 0) {
      // Our own or lent health over the full goes a point a second, whichever item gave it.
      if (!s.worn_ours && s.lent == nullptr) continue;
      if (!p.alive || p.health <= float(p.body.max_health)) {
        p.drained_at = s.level_time;
      } else if (s.level_time + 0.001 >= p.drained_at + 1) {
        p.health -= 1;
        p.drained_at = s.level_time;
      }
      continue;
    }
    Q2Entity& mega = s.entities[size_t(p.mega)];
    if (p.alive && p.health > float(p.body.max_health)) {
      if (tech_of(s, static_cast<int>(&p - s.players)) == Q2Tech::autodoc) {
        p.drained_at = s.level_time;  // the AutoDoc holds it up
      } else if (s.level_time + 0.001 >= p.drained_at + 1) {
        p.health -= 1;
        p.drained_at = s.level_time;
      }
      continue;
    }
    if (deathmatch(s))
      mega.respawn_at = s.level_time + 20;
    else
      mega.gone = true;
    p.mega = -1;
  }
}

}  // namespace detail::q2_server

}  // namespace shooters_edge::server
