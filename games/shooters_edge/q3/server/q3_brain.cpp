// Quake III Arena's own bot brain on the game's own rules: q3_brain.hpp says what it does. This
// file holds the library a match shares (lent the match's world, set up, its map read), the clock
// that spreads the bots' thoughts, what a mind reads before it thinks (its player, what it holds,
// what happened near it) and the hands that turn a thought into a player's command.
//
// ge:summary Quake III Arena's bot brain: the shared library, the clock, the senses, the hands
// ge:keywords q3 bot-brain brain-clock bot-thinktime brain-holdings brain-events brain-hands
// ge:keywords over-reaction-view q3_brain_think q3_brain_seat
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_brain_test.cpp
#include <algorithm>
#include <array>
#include <cstdlib>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "gen3/text.hpp"
#include "shooters_edge/q3/defs/q3_arms.hpp"
#include "shooters_edge/q3/defs/q3_items.hpp"
#include "shooters_edge/q3/defs/q3_player_entity.hpp"
#include "shooters_edge/q3/server/q3_brain_mind.hpp"
#include "shooters_edge/q3/server/q3_game.hpp"
#include "shooters_edge/q3/server/q3_rules.hpp"
#include "shooters_edge/q3/server/q3_server.hpp"

namespace shooters_edge::server {

namespace sh = ge::shooter;

namespace {

// What the chat says of each weapon's kills, and of the deaths no weapon deals.
void chat_rows(Q3BrainArms& a) {
  const auto names = [&a](std::string_view weapon, const std::vector<int32_t>& means,
                          const std::string& said, const std::string& boast) {
    for (Q3BrainArm& r : a.arms)
      if (r.weapon == weapon) {
        r.means = means;
        r.said = said;
        r.boast = boast;
      }
  };
  names("Gauntlet", {gc::kQ3MeansGauntlet}, "", "gauntlet");
  names("Machinegun", {gc::kQ3MeansMachinegun}, "", "");
  names("Shotgun", {gc::kQ3MeansShotgun}, "", "");
  names("Grenade Launcher", {gc::kQ3MeansGrenade, gc::kQ3MeansGrenadeSplash}, "", "");
  names("Rocket Launcher", {gc::kQ3MeansRocket, gc::kQ3MeansRocketSplash}, "", "");
  names("Lightning Gun", {gc::kQ3MeansLightning}, "", "");
  names("Railgun", {gc::kQ3MeansRailgun}, "", "rail");
  names("Plasma Gun", {gc::kQ3MeansPlasma, gc::kQ3MeansPlasmaSplash}, "Plasmagun", "");
  names("BFG10K", {gc::kQ3MeansBfg, gc::kQ3MeansBfgSplash}, "", "bfg");
  names("Nailgun", {gc::kQ3MeansNail}, "", "");
  names("Chaingun", {gc::kQ3MeansChaingun}, "", "");
  names("Prox Launcher", {gc::kQ3MeansProximityMine}, "Proximity Launcher", "");
  names("Prox mine", {gc::kQ3MeansJuiced}, "", "");
  const auto place = [&a](int32_t means, std::string death) {
    Q3BrainFate& f = a.fates.emplace_back();
    f.means = means;
    f.death = std::move(death);
    f.by_place = true;
  };
  place(gc::kQ3MeansWater, "death_drown");
  place(gc::kQ3MeansSlime, "death_slime");
  place(gc::kQ3MeansLava, "death_lava");
  place(gc::kQ3MeansFalling, "death_cratered");
  for (const int32_t own : {gc::kQ3MeansCrush, gc::kQ3MeansSuicide, gc::kQ3MeansTargetLaser,
                            gc::kQ3MeansTriggerHurt, gc::kQ3MeansUnknown}) {
    Q3BrainFate& f = a.fates.emplace_back();
    f.means = own;
    f.death = "death_suicide";
  }
  Q3BrainFate& telefrag = a.fates.emplace_back();
  telefrag.means = gc::kQ3MeansTelefrag;
  telefrag.death = "death_telefrag";
  telefrag.kill = "kill_telefrag";
  telefrag.names_killer = true;
  Q3BrainFate& blast = a.fates.emplace_back();  // said only when the chat has lines for it
  blast.means = gc::kQ3MeansKamikaze;
  blast.death = "death_kamikaze";
  blast.kill = "kill_kamikaze";
  blast.names_killer = true;
  blast.said = "Kamikaze";
  a.busy_powers = {"item_quad", "item_haste", "item_invis", "item_regen", "item_flight"};
}

}  // namespace

Q3BrainArms q3_brain_arms() {
  Q3BrainArms a;
  a.keen_power = "item_quad";
  a.held.push_back({"holdable_teleporter", 40, true});
  a.held.push_back({"holdable_medkit", 60, false});
  auto row = [&a](std::string weapon, std::string held, std::string ammo) -> Q3BrainArm& {
    Q3BrainArm& r = a.arms.emplace_back();
    r.weapon = std::move(weapon);
    r.held = std::move(held);
    r.ammo = std::move(ammo);
    return r;
  };
  Q3BrainArm& gauntlet = row("Gauntlet", "weapon_gauntlet", "");
  gauntlet.close = gauntlet.poor = true;
  Q3BrainArm& mg = row("Machinegun", "weapon_machinegun", "ammo_bullets");
  mg.opens = 1;
  mg.accuracy = kTraitAccuracyMachinegun;
  mg.line = mg.poor = true;
  Q3BrainArm& sg = row("Shotgun", "weapon_shotgun", "ammo_shells");
  sg.opens = 2;
  sg.accuracy = kTraitAccuracyShotgun;
  sg.line = true;
  sg.keen_above = 10;
  sg.keenness = 50;
  Q3BrainArm& gl = row("Grenade Launcher", "weapon_grenadelauncher", "ammo_grenades");
  gl.accuracy = kTraitAccuracyGrenade;
  gl.skill = kTraitSkillGrenade;
  gl.lobbed = gl.dodged = true;
  gl.keen_above = 10;
  gl.keenness = 80;
  Q3BrainArm& rl = row("Rocket Launcher", "weapon_rocketlauncher", "ammo_rockets");
  rl.opens = 8;
  rl.accuracy = kTraitAccuracyRocket;
  rl.skill = kTraitSkillRocket;
  rl.lobbed = rl.jumps = true;
  rl.keen_above = 5;
  rl.keenness = 90;
  rl.camps = true;
  rl.clears = 2;
  Q3BrainArm& lg = row("Lightning Gun", "weapon_lightning", "ammo_lightning");
  lg.opens = 4;
  lg.accuracy = kTraitAccuracyLightning;
  lg.line = true;
  lg.keen_above = 50;
  lg.keenness = 90;
  Q3BrainArm& rg = row("Railgun", "weapon_railgun", "ammo_slugs");
  rg.opens = 7;
  rg.accuracy = kTraitAccuracyRail;
  rg.line = true;
  rg.keen_above = 5;
  rg.keenness = 95;
  rg.camps = true;
  Q3BrainArm& pg = row("Plasma Gun", "weapon_plasmagun", "ammo_cells");
  pg.opens = 3;
  pg.accuracy = kTraitAccuracyPlasma;
  pg.skill = kTraitSkillPlasma;
  pg.keen_above = 40;
  pg.keenness = 85;
  pg.clears = 1;
  Q3BrainArm& bfg = row("BFG10K", "weapon_bfg", "ammo_bfg");
  bfg.opens = 9;
  bfg.accuracy = kTraitAccuracyBfg;
  bfg.skill = kTraitSkillBfg;
  bfg.lobbed = true;
  bfg.keen_above = 7;
  bfg.keenness = 100;
  bfg.camps = true;
  bfg.clears = 3;
  // Team Arena's weapons: fought with the general aim; the chaingun and the nailgun open buttons
  // after the lightning gun.
  row("Chaingun", "weapon_chaingun", "ammo_belt").opens = 5;
  row("Nailgun", "weapon_nailgun", "ammo_nails").opens = 6;
  row("Prox Launcher", "weapon_prox_launcher", "ammo_mines").lies = true;
  // Named in chat only: a mine that stuck to its victim.
  row("Prox mine", "", "");
  a.flags[0] = "Red Flag";
  a.flags[1] = "Blue Flag";
  a.neutral_flag = "Neutral Flag";
  a.obelisks = {"Red Obelisk", "Blue Obelisk", "Neutral Obelisk"};
  a.blast = "holdable_kamikaze";
  a.shield = "holdable_invulnerability";
  a.comebacks.push_back({"sound/items/poweruprespawn.wav",
                         {"Quad Damage", "Regeneration", "Battle Suit", "Speed", "Invisibility"},
                         true});
  a.comebacks.push_back({"sound/items/kamikazerespawn.wav", {"Kamikaze"}, false});
  a.fall_sound = "*falling1.wav";
  a.fall_saver = "holdable_teleporter";
  chat_rows(a);
  return a;
}

namespace {

constexpr int32_t kInventorySlots = 256;
constexpr int32_t kThinkMs = 100, kThinkMostMs = 200;
constexpr float kItemsEvery = 0.3f;  // seconds between looks at the level's items
constexpr float kGreetWithin = 8;    // seconds after joining in which a bot may still greet

// WHAT THE LIBRARY IS LENT: the match's world through its entities.

Q3Brains& brains_at(void* ctx) { return *static_cast<Q3Brains*>(ctx); }

int32_t world_contents(void* ctx, sh::Vec3f p) {
  const Q3Game& g = *brains_at(ctx).game;
  return q3_point_contents(g.space, g.ents, p, gc::kQ3EntityNone);
}

void world_line(void* ctx, sh::Vec3f from, sh::Vec3f mins, sh::Vec3f maxs, sh::Vec3f to,
                int32_t pass, int32_t mask, Q3AasWorldHit& hit) {
  const Q3Game& g = *brains_at(ctx).game;
  const gc::Q3Trace t = q3_trace(g.space, g.ents, from, mins, maxs, to, pass, mask);
  hit.start_solid = t.start_solid;
  hit.all_solid = t.all_solid;
  hit.fraction = t.fraction;
  hit.end = t.end;
  hit.entity = t.entity;
}

bool entity_line(void* ctx, int32_t n, sh::Vec3f from, sh::Vec3f mins, sh::Vec3f maxs, sh::Vec3f to,
                 Q3AasEntityHit& hit) {
  if (n < 0 || n >= gc::kQ3MaxEntities) return false;
  const Q3Game& g = *brains_at(ctx).game;
  const gc::Q3Trace t =
      q3_clip_to_entity(g.space, g.ents[n], from, to, mins, maxs, gc::kQ3Solid | gc::kQ3PlayerClip);
  if (t.fraction >= 1 && !t.start_solid) return false;
  hit.start_solid = t.start_solid;
  hit.fraction = t.fraction;
  hit.end = t.end;
  hit.entity = n;
  return true;
}

void lend(Q3Brains& br, const Q3Server& s) {
  Q3ModBots& b = br.lib;
  b.read = [read = s.opt.read](const std::string& path, std::string& bytes) {
    return read && read(path, bytes);
  };
  b.keep_folder = s.opt.folder;
  b.gear = q3_bot_blast_gear();
  b.world.context = &br;
  b.world.contents = &world_contents;
  b.world.trace = &world_line;
  b.clip = &entity_line;
  b.clip_world = &br;
  b.model_box = [&br](int32_t model, sh::Vec3f& mins, sh::Vec3f& maxs) {
    const Q3Collide& map = br.game->space.map;
    if (map.bounds == nullptr) return false;
    map.bounds(map.ctx, model, mins, maxs);
    return true;
  };
  b.command = [&br](int32_t client, const std::string& line) {
    const std::vector<std::string_view> words = ge::gen3::split_words(line);
    q3_client_typed(*br.game, client, words);
  };
  b.print = [&br](const std::string& line) { br.game->printed += line; };
  const std::string clients = std::to_string(gc::kQ3MaxClients);
  ge::gen3::bot_setting_set(b.settings, "maxclients", clients);
  ge::gen3::bot_setting_set(b.settings, "maxentities", std::to_string(gc::kQ3MaxEntities));
  ge::gen3::bot_setting_set(b.settings, "g_gametype", std::to_string(s.game.set.game_type));
  // bot_reloadcharacters, as the library is set up: each bot's character, weights and chat read
  // afresh rather than shared.
  const ge::console::Cvar* fresh = q3_settings_of(s).find("bot_reloadcharacters");
  ge::gen3::bot_setting_set(b.settings, "bot_reloadcharacters",
                            fresh != nullptr ? fresh->value : "0");
  br.lent = true;
}

}  // namespace

int32_t q3_brain_header_number(std::string_view header, std::string_view name) {
  size_t at = 0;
  while ((at = header.find(name, at)) != std::string_view::npos) {
    const bool starts = at > 0 && (header[at - 1] == ' ' || header[at - 1] == '\t');
    const size_t after = at + name.size();
    at = after;
    if (!starts || after >= header.size() || (header[after] != ' ' && header[after] != '\t'))
      continue;
    const std::string rest(header.substr(after, header.find('\n', after) - after));
    return std::atoi(rest.c_str());
  }
  return -1;
}

int32_t q3_brain_item_slot(const Q3Brains& br, std::string_view class_name) {
  for (const Q3BotItemKind& k : br.lib.items.kinds)
    if (k.classname == class_name) return k.slot;
  return -1;
}

namespace {

int32_t item_slot(const Q3Brains& br, std::string_view class_name) {
  return q3_brain_item_slot(br, class_name);
}

// What the brain needs of the bot folder beyond the library's own: the inventory's other slots,
// and each weapon's row.
bool learn_folder(Q3Brains& br) {
  std::string header;
  if (!br.lib.read || !br.lib.read("botfiles/inv.h", header)) return false;
  br.health_slot = q3_brain_header_number(header, "INVENTORY_HEALTH");
  br.armor_slot = q3_brain_header_number(header, "INVENTORY_ARMOR");
  br.suit_slot = q3_brain_header_number(header, "INVENTORY_ENVIRONMENTSUIT");
  br.enemy_far_slot = q3_brain_header_number(header, "ENEMY_HORIZONTAL_DIST");
  br.enemy_up_slot = q3_brain_header_number(header, "ENEMY_HEIGHT");
  br.keen_power_slot = item_slot(br, br.arms.keen_power);
  br.held_slots.clear();
  for (const Q3BrainHeld& h : br.arms.held) br.held_slots.push_back(item_slot(br, h.item));
  br.blast_slot = item_slot(br, br.arms.blast);
  br.shield_slot = item_slot(br, br.arms.shield);
  br.fall_saver_slot = item_slot(br, br.arms.fall_saver);
  br.busy_slots.clear();
  for (const std::string& power : br.arms.busy_powers)
    br.busy_slots.push_back(item_slot(br, power));
  br.chat_known = q3_brain_learn_chat(br);
  q3_brain_learn_team(br);
  br.folder_weapons = br.lib.weapons;
  q3_brain_know_arms(br);
  const auto in = [](int32_t slot) { return slot >= 0 && slot < kInventorySlots; };
  return in(br.health_slot) && in(br.armor_slot) && in(br.enemy_far_slot) && in(br.enemy_up_slot);
}

// Ready for the match's map: set up once, the bot map read when a map starts (a restart of the
// same map keeps it), every mind starting the map afresh.
bool ready(Q3Brains& br, Q3Server& s) {
  br.game = &s.game;
  br.server = &s;
  if (br.broken || s.map == nullptr) return false;
  if (!br.lent) lend(br, s);
  if (!br.lib.set_up) {
    if (ge::gen3::mod_bots_set_up(br.lib) != 0 || !learn_folder(br)) {
      br.broken = true;
      return false;
    }
  }
  if (br.map_start == s.starts) return br.map_ok;
  const bool later = br.map_start != 0;
  // The bot map is cut for the players' boxes (`sv_body`): other boxes load the map afresh.
  const bool same_body = br.lib.settings.body == s.game.set.body;
  br.lib.settings.body = s.game.set.body;
  const bool same_map = later && same_body && br.lib.loaded && br.lib.lib &&
                        s.game.set.map_name == ge::gen3::bot_setting(br.lib.settings, "mapname");
  br.map_start = s.starts;
  q3_brain_wear(br);
  for (auto& m : br.minds)  // the doors' areas opened again before the map starts afresh
    if (m && br.lib.lib) q3_brain_drop_openers(br, *m);
  if (br.lib.lib) q3_brain_drop_traps(br);
  if (br.lib.lib) q3_brain_drop_walls(br);
  if (!same_map) {
    br.lib.entities = s.entities.empty() ? s.map->entity_text : s.entities;
    ge::gen3::bot_setting_set(br.lib.settings, "mapname", s.game.set.map_name);
    br.map_ok = ge::gen3::mod_bots_load_map(br.lib, s.game.set.map_name) == 0;
  }
  q3_brain_wear_physics(br);
  br.frame_ms = -1;
  for (auto& m : br.minds)
    if (m) {
      q3_brain_reset(*m);
      m->setup_count = 4;
      // A later start: the bot begins it with no task, check point or mate led; a restart of the
      // same map keeps the last order it was given (taken up again once it decides), a new map
      // forgets it with everything else of the old map's.
      if (later) {
        const Q3TaskState kept = same_map ? m->last_order : Q3TaskState{};
        m->task = {};
        m->lead = {};
        m->checkpoints.clear();
        m->last_order = kept;
      }
    }
  return br.map_ok;
}

// THE REPORT: with `bot_report` on, each bot's line in its bot info string. Only the first two
// players' strings are the bots' own; the strings after them are the item list and the models,
// which a line there would overwrite, so a bot in a later slot reports nothing.
void report(Q3Server& s, Q3Brains& br, const Q3Mind& m, int slot) {
  const ge::console::Cvar* on = q3_settings_of(s).find("bot_report");
  if (on == nullptr || on->number == 0) return;
  if (kQ3CsBotInfo + slot >= kQ3CsItems) return;
  q3_set_config(s.game, kQ3CsBotInfo + slot, q3_brain_report_line(br, m));
}

// THE CLOCK.

int32_t think_ms(const Q3Server& s) {
  const ge::console::Cvar* c = q3_settings_of(s).find("bot_thinktime");
  const int32_t ms = c != nullptr ? static_cast<int32_t>(c->number) : kThinkMs;
  return std::clamp(ms, 1, kThinkMostMs);
}

// The minds' thoughts spread over a think time.
void spread(Q3Brains& br, int32_t ms) {
  int32_t count = 0;
  for (const auto& m : br.minds) count += m ? 1 : 0;
  int32_t k = 0;
  for (auto& m : br.minds)
    if (m) m->think_left_ms = count > 0 ? ms * k++ / count : 0;
}

// Entity `n` as the library is told it, or null when the bots should not see it.
bool entity_state(const Q3Ent& e, int32_t n, Q3BotEntityState& out) {
  if (!e.in_use || !e.r.linked || (e.r.sv_flags & kQ3SvNoClient) != 0) return false;
  if (e.s.type == gc::kQ3KindMissile && e.s.weapon != gc::kQ3GrapplingHook) return false;
  if (e.s.type > gc::kQ3KindEvents) return false;
  out.origin = e.r.origin;
  out.angles = n < gc::kQ3MaxClients
                   ? sh::Vec3f{e.s.apos.base[0], e.s.apos.base[1], e.s.apos.base[2]}
                   : e.r.angles;
  out.old_origin = {e.s.origin2[0], e.s.origin2[1], e.s.origin2[2]};
  out.mins = e.r.mins;
  out.maxs = e.r.maxs;
  out.kind = e.s.type;
  out.flags = e.s.flags;
  out.solid = e.r.brush_model ? q3bsolid::kModel : q3bsolid::kBox;
  out.ground = e.s.ground_entity;
  out.model = e.s.model;
  out.model2 = e.s.model2;
  out.frame = e.s.frame;
  out.event = e.s.event;
  out.event_parm = e.s.event_parm;
  out.powerups = e.s.powerups;
  out.legs = e.s.legs_anim;
  out.torso = e.s.torso_anim;
  out.weapon = e.s.weapon;
  return true;
}

// A library frame: begun at the level's time, every entity handed over.
void library_frame(Q3Brains& br, const Q3Server& s) {
  ge::gen3::mod_bots_start_frame(br.lib, static_cast<float>(s.time_ms) * 0.001f);
  const Q3Game& g = s.game;
  for (int32_t n = 0; n < gc::kQ3MaxEntities; ++n) {
    Q3BotEntityState st;
    const bool seen = entity_state(g.ents[n], n, st);
    ge::gen3::mod_bots_hand_over(br.lib, n, seen ? &st : nullptr);
  }
  const float now = q3_brain_now(br);
  if (br.items_at < now) {
    ge::gen3::bot_update_items(br.lib.items, *br.lib.lib);
    br.items_at = now + kItemsEvery;
  }
}

// WHAT A MIND READS BEFORE IT THINKS.

// What the player holds, by item class name, into the inventory's slots.
void read_holdings(Q3Brains& br, Q3Mind& m) {
  const gc::Q3PlayerState& ps = m.ps;
  std::fill(m.inventory.begin(), m.inventory.end(), 0);
  const auto items = gc::q3_items(br.game != nullptr && br.game->set.team_arena);
  const int32_t side = q3_brain_side(br, m);
  for (size_t i = 1; i < items.size(); ++i) {
    const gc::Q3Item& it = items[i];
    int32_t count = 0;
    switch (it.kind) {
      case gc::kQ3ItemPersistantPowerup:
        count = ps.stats[gc::kQ3StatPersistent] == static_cast<int32_t>(i) ? 1 : 0;
        break;
      case gc::kQ3ItemTeam:  // a flag held is its power; cubes are counted for its side's colour
        if (it.tag > 0)
          count = ps.powerups[it.tag] != 0 ? 1 : 0;
        else if (side >= 0 && it.class_name == (side == 0 ? "item_redcube" : "item_bluecube"))
          count = ps.generic1;
        break;
      case gc::kQ3ItemWeapon:
        count = (ps.stats[gc::kQ3StatWeapons] >> it.tag) & 1;
        break;
      case gc::kQ3ItemAmmo:
        count = ps.ammo[it.tag];
        break;
      case gc::kQ3ItemPowerup:
        count = ps.powerups[it.tag] != 0 ? 1 : 0;
        break;
      case gc::kQ3ItemHoldable:
        count = ps.stats[gc::kQ3StatHoldable] == static_cast<int32_t>(i) ? 1 : 0;
        break;
      default:
        continue;
    }
    const int32_t slot = item_slot(br, it.class_name);
    if (slot > 0 && slot < kInventorySlots) m.inventory[static_cast<size_t>(slot)] = count;
  }
  m.inventory[static_cast<size_t>(br.health_slot)] = ps.stats[gc::kQ3StatHealth];
  m.inventory[static_cast<size_t>(br.armor_slot)] = ps.stats[gc::kQ3StatArmor];
}

// The sound numbered `n` in the match's list, "" for none.
std::string_view sound_of(const Q3Brains& br, int32_t n) {
  if (n <= 0 || n >= kQ3MaxSounds) return {};
  return br.game->config[static_cast<size_t>(kQ3CsSounds + n)];
}

// A sound heard everywhere: items coming back are wanted again.
void heard_everywhere(Q3Brains& br, Q3Mind& m, std::string_view sound, float now) {
  for (const Q3BrainArms::Comeback& back : br.arms.comebacks) {
    if (sound.empty() || sound != back.sound) continue;
    for (const std::string& name : back.items) {
      Q3BotGoal goal;
      for (int32_t n = ge::gen3::bot_level_item_goal(br.lib.items, -1, name, goal); n >= 0;
           n = ge::gen3::bot_level_item_goal(br.lib.items, n, name, goal))
        ge::gen3::bot_forget_avoid_goal(m.goals, goal.number, now);
    }
    if (back.long_goal_again) m.long_until = 0;
  }
}

// What happened near the mind since it last looked: kills, a teleport's arrival, grenades to walk
// round, mines and bodies in its way; its own player's event too.
void read_events(Q3Brains& br, Q3Mind& m) {
  const Q3Game& g = *br.game;
  ge::gen3::bot_add_avoid_spot(m.move, {}, 0, kQ3AvoidClear);
  m.mines.clear();
  m.blast_body = -1;
  for (int32_t n = 0; n < gc::kQ3MaxEntities; ++n) {
    const Q3Ent& e = g.ents[n];
    if (!e.in_use) continue;
    if (e.s.type == gc::kQ3KindMissile) {
      const Q3BrainArm* arm = q3_brain_arm(br, e.s.weapon);
      if (arm != nullptr && arm->dodged)
        ge::gen3::bot_add_avoid_spot(m.move, {e.s.pos.base[0], e.s.pos.base[1], e.s.pos.base[2]},
                                     160, kQ3AvoidAlways);
    }
    q3_brain_see_hazard(br, m, e);
    if (m.events_seen[static_cast<size_t>(n)] == e.event_time) continue;
    m.events_seen[static_cast<size_t>(n)] = e.event_time;
    const int32_t event = e.s.type > gc::kQ3KindEvents ? (e.s.type - gc::kQ3KindEvents) : e.s.event;
    q3_brain_read_event(br, m, event & ~gc::kQ3EventBits, e.s);
  }
}

void read_air(Q3Brains& br, Q3Mind& m) {
  const bool suited = br.suit_slot >= 0 && m.inventory[static_cast<size_t>(br.suit_slot)] > 0;
  if (!suited && (q3_brain_contents(br, m.eye) & gc::kQ3MaskWater) != 0) return;
  m.air_at = q3_brain_now(br);
}

// Settled in, it joins the team its call named, or in a team game the one the rules would pick
// (a tournament seats its players itself).
void join_team(Q3Brains& br, const Q3Mind& m) {
  const Q3Game& g = *br.game;
  if (g.set.game_type == gc::kQ3GameTournament || !br.lib.command) return;
  std::string team = ge::gen3::info_get(g.user_info[m.client], "team");
  if (team.empty() && g.set.game_type >= gc::kQ3GameTeam)
    team = q3_pick_team(g, m.client) == gc::kQ3TeamRed ? "red" : "blue";
  if (!team.empty()) br.lib.command(m.client, "team " + team);
}

// ONE THOUGHT.

void thought(Q3Brains& br, Q3Mind& m, float seconds) {
  Q3BotHands& hands = br.lib.lib->hands[static_cast<size_t>(m.client)];
  ge::gen3::bot_hands_reset(hands);
  m.ps = br.game->clients[m.client].ps;
  m.think = seconds;
  m.clock = q3_brain_now(br);
  m.origin = {m.ps.origin[0], m.ps.origin[1], m.ps.origin[2]};
  m.eye = m.origin;
  m.eye.z += static_cast<float>(m.ps.view_height);
  m.area = q3_brain_area(br, m.origin);
  if (m.setup_count > 0) {  // the first thoughts after it joins only look
    if (--m.setup_count > 0) return;
    // Its character's gender is its sex in the player info too (the roster's line rarely names
    // one, so a she or an it would otherwise join as he).
    if (br.server != nullptr)
      q3_set_player_info(*br.server, m.client, "sex",
                         ge::gen3::bot_trait_text(br.lib.characters, m.character, kTraitGender));
    join_team(br, m);
    read_holdings(br, m);
    m.health_last_thought = m.inventory[static_cast<size_t>(br.health_slot)];
    m.hits_last_thought = m.ps.persistant[gc::kQ3PersHits];
    m.held_item = m.ps.stats[gc::kQ3StatHoldable];
    m.worn_item = m.ps.stats[gc::kQ3StatPersistent];
  }
  m.bits &= ~q3mind::kViewSet;
  const bool paused = m.ps.move_type == gc::kQ3MoveFreeze ||
                      m.ps.move_type == gc::kQ3MoveIntermission ||
                      br.game->level.intermission_time != 0;
  if (!paused) {
    if (((m.ps.entity_flags ^ m.last_flags) & gc::kQ3EfTeleportBit) != 0)
      m.teleported_at = q3_brain_now(br);
    m.last_flags = m.ps.entity_flags;
    read_holdings(br, m);
    q3_brain_power_wish(br, m);
    read_events(br, m);
    read_air(br, m);
  }
  const float now = q3_brain_now(br);
  if (q3_brain_read_heard(br, m)) {  // it stands to type its answer
    m.stand_until = now + q3_brain_chat_seconds();
    m.mood = Q3Mood::standing;
    m.entered_at = now;
  }
  if (!paused && m.mood != Q3Mood::watching) q3_brain_team(br, m);
  if (!m.greeted && m.joined_at > now - kGreetWithin) {
    if (q3_brain_chat(br, m, Q3ChatCause::joined)) {
      m.stand_until = now + q3_brain_chat_seconds();
      m.mood = Q3Mood::standing;
      m.entered_at = now;
    }
    m.greeted = true;
  }
  q3_brain_moods(br, m);
  q3_brain_keep_off(br, m);
  m.health_last_thought = m.inventory[static_cast<size_t>(br.health_slot)];
  m.hits_last_thought = m.ps.persistant[gc::kQ3PersHits];
  hands.weapon = m.weapon;
}

// THE HANDS.

float angle_mod(float a) { return gc::q3_short_to_angle(gc::q3_angle_to_short(a) & 0xffff); }

// The turn from `from` to `to` the short way round, in (-180, 180].
float turn_between(float from, float to) {
  float d = to - from;
  if (d > 180) d -= 360;
  if (d < -180) d += 360;
  return d;
}

// How a bot's view turns: the feel it has when calm, and the bounds its character's traits stay in.
struct TurnFeel {
  float factor;  // share of the gap the view reaches for each think
  float most;    // degrees a second it may swing
};
constexpr TurnFeel kCalmTurn{0.05f, 360.0f};
constexpr float kFactorLow = 0.01f;
constexpr float kFactorHigh = 1.0f;
constexpr float kMostLow = 1.0f;
constexpr float kMostHigh = 1800.0f;
constexpr float kMostFloor = 240.0f;  // no bot swings slower than this in a fight
constexpr float kSnapAbove = 180.0f;  // a speed past this jumps to the most at once
constexpr float kDamping = 0.45f;     // what is left of the speed after each step

TurnFeel turn_feel(Q3Brains& br, const Q3Mind& m, float seconds) {
  TurnFeel f = kCalmTurn;
  if (m.enemy >= 0) {
    f.factor = q3_brain_trait(br, m, kTraitViewFactor, kFactorLow, kFactorHigh);
    f.most = q3_brain_trait(br, m, kTraitViewMost, kMostLow, kMostHigh);
  }
  f.most = std::max(f.most, kMostFloor) * seconds;
  return f;
}

// One axis of the view eased toward its ideal: the speed reaches for the gap scaled by the
// factor, overshoots by its own amount (the over-reaction a bot shows), snaps to the most when
// it runs away, moves the view and is damped for the next think.
void ease_axis(float& view, float& ideal, float& speed, const TurnFeel& f) {
  ideal = angle_mod(ideal);
  view = angle_mod(view);
  const float reach = f.factor * turn_between(ideal, view);  // the gap, view less ideal
  speed = 2 * speed - reach;
  if (std::abs(speed) > kSnapAbove) speed = speed > 0 ? f.most : -f.most;
  view = angle_mod(view + std::clamp(speed, -f.most, f.most));
  speed *= kDamping * (1 - f.factor);
}

// `bot_challenge`'s turn: the view glides toward its ideal at a speed that slows as the gap
// closes, never past it.
void glide_axis(float& view, float ideal, const TurnFeel& f) {
  ideal = angle_mod(ideal);
  view = angle_mod(view);
  const float gap = -turn_between(ideal, view);  // the way to the ideal
  const float step = std::min(std::abs(gap) * f.factor, f.most);
  view = angle_mod(view + std::clamp(gap, -step, step));
}

// Signed pitch: looking up is negative, never past half a turn.
float signed_pitch(float pitch) { return pitch > 180 ? pitch - 360 : pitch; }

void turn_view(Q3Brains& br, Q3Mind& m, float seconds) {
  m.ideal.x = signed_pitch(m.ideal.x);
  const TurnFeel feel = turn_feel(br, m, seconds);
  if (br.challenge) {
    glide_axis(m.view.y, m.ideal.y, feel);
    glide_axis(m.view.x, m.ideal.x, feel);
  } else {
    ease_axis(m.view.y, m.ideal.y, m.turn_speed.y, feel);
    ease_axis(m.view.x, m.ideal.x, m.turn_speed.x, feel);
  }
  m.view.x = signed_pitch(m.view.x);
}

int16_t push(float units) { return static_cast<int16_t>(std::clamp(units, -400.0f, 400.0f)); }

// The command the hands make: the view, the move along the view's axes at up to 400 units, the
// buttons; a respawn press is let go every other frame so it counts.
// The game's buttons the hands hold that the move command does not carry.
int32_t q3_brain_buttons(int32_t act) {
  constexpr std::array<std::pair<int32_t, int32_t>, 5> kButtons = {{
      {q3act::kTalk, gc::kQ3ButtonTalk},
      {q3act::kGesture, gc::kQ3ButtonGesture},
      {q3act::kAffirmative, gc::kQ3ButtonAffirmative},
      {q3act::kNegative, gc::kQ3ButtonNegative},
      {q3act::kGetFlag, gc::kQ3ButtonGetFlag},
  }};
  int32_t buttons = 0;
  for (const auto& [action, button] : kButtons)
    if ((act & action) != 0) buttons |= button;
  return buttons;
}

sh::MoveCmd command_of(Q3Mind& m, Q3BotHands& h, int msec) {
  sh::MoveCmd cmd;
  cmd.msec = static_cast<uint8_t>(std::clamp(msec, 0, 255));
  int32_t act = h.actions;
  if ((act & q3act::kDelayedJump) != 0) act = (act | q3act::kJump) & ~q3act::kDelayedJump;
  if ((act & q3act::kRespawn) != 0 && m.held_attack) act &= ~(q3act::kRespawn | q3act::kAttack);
  if ((act & (q3act::kAttack | q3act::kRespawn)) != 0) cmd.buttons |= sh::kButtonAttack;
  if ((act & q3act::kUse) != 0) cmd.buttons |= sh::kButtonUse;
  if ((act & q3act::kJump) != 0) cmd.buttons |= sh::kButtonJump;
  cmd.angles = m.view;
  const sh::Vec3f facing{h.dir.z != 0 ? m.view.x : 0, m.view.y, 0};
  const sh::ViewAxes ax = sh::angle_vectors(facing);
  float forward = sh::dot(ax.forward, h.dir) * h.speed;
  float side = sh::dot(ax.right, h.dir) * h.speed;
  float up = std::abs(ax.forward.z) * h.dir.z * h.speed;
  if ((act & q3act::kForward) != 0) forward += 400;
  if ((act & q3act::kBack) != 0) forward -= 400;
  if ((act & q3act::kLeft) != 0) side -= 400;
  if ((act & q3act::kRight) != 0) side += 400;
  if ((act & q3act::kCrouch) != 0) up -= 400;
  cmd.forward = push(forward);
  cmd.side = push(side);
  cmd.up = push(up);
  cmd.impulse = static_cast<uint8_t>(h.weapon > 0 && h.weapon < 10 ? h.weapon : 0);
  m.held_attack = (cmd.buttons & sh::kButtonAttack) != 0;
  return cmd;
}

}  // namespace

void q3_brain_turn_view(Q3Brains& br, Q3Mind& m, float seconds) { turn_view(br, m, seconds); }

void q3_brain_read_event(Q3Brains& br, Q3Mind& m, int32_t event, const gc::Q3EntityState& s) {
  const float now = q3_brain_now(br);
  switch (event) {
    case gc::kQ3EvObituary: {
      const int32_t target = s.other_entity, attacker = s.other_entity2;
      if (target == m.client) {  // its own death, for what it says of it
        m.death_means = s.event_parm;
        m.killed_by = attacker;
        m.own_death =
            attacker == target || attacker == gc::kQ3EntityNone || attacker == gc::kQ3EntityWorld;
      } else if (attacker == m.client) {
        m.killed = target;
        m.killed_enemy_at = now;
        m.kill_means = s.event_parm;
      } else if (attacker == m.enemy && target == attacker) {
        m.enemy_suicide = true;
      }
      q3_brain_one_flag_died(br, m, target);  // an enemy holding the one flag drops it
      break;
    }
    case gc::kQ3EvGlobalTeamSound:
      if (q3_brain_flag_game(br)) q3_brain_flag_call(br, m, s.event_parm);
      if (br.game->set.game_type == gc::kQ3GameOneFlag) q3_brain_one_flag_call(br, m, s.event_parm);
      break;
    case gc::kQ3EvGlobalSound:
      heard_everywhere(br, m, sound_of(br, s.event_parm), now);
      break;
    case gc::kQ3EvGeneralSound:  // a sound on its own body: the scream of a fall into a pit
      if (s.number == m.client && sound_of(br, s.event_parm) == br.arms.fall_sound &&
          q3_brain_held(br, m, br.fall_saver_slot) > 0)
        ge::gen3::bot_act(br.lib.lib->hands[static_cast<size_t>(m.client)], q3act::kUse);
      break;
    case gc::kQ3EvPlayerTeleportIn:
      br.teleport_spot = {s.origin[0], s.origin[1], s.origin[2]};
      br.teleport_at = now;
      break;
    default:
      break;
  }
}

// SHARED CALLS.

float q3_brain_random(Q3Brains& br) { return static_cast<float>(ge::core::next(br.rng)); }
float q3_brain_spread(Q3Brains& br) { return 2 * (q3_brain_random(br) - 0.5f); }

float q3_brain_trait(Q3Brains& br, const Q3Mind& m, int32_t trait, float least, float most) {
  return ge::gen3::bot_trait_fraction(br.lib.characters, m.character, trait, least, most);
}

int32_t q3_brain_area(Q3Brains& br, sh::Vec3f p) {
  if (!br.map_ok) return 0;
  if (const int32_t a = ge::gen3::aas_area_at(*br.lib.aas, p)) return a;
  sh::Vec3f up = p;
  up.z += 10;
  const std::vector<Q3AasCrossing> c = ge::gen3::aas_trace_areas(*br.lib.aas, p, up, 10);
  return c.empty() ? 0 : c.front().area;
}

int32_t q3_brain_contents(Q3Brains& br, sh::Vec3f p) { return world_contents(&br, p); }

gc::Q3Trace q3_brain_trace(Q3Brains& br, sh::Vec3f from, sh::Vec3f mins, sh::Vec3f maxs,
                           sh::Vec3f to, int32_t pass, int32_t mask) {
  return q3_trace(br.game->space, br.game->ents, from, mins, maxs, to, pass, mask);
}

const Q3BotEntity* q3_brain_entity(const Q3Brains& br, int32_t n) {
  if (!br.lib.lib || n < 0 || n >= static_cast<int32_t>(br.lib.lib->entities.entities.size()))
    return nullptr;
  return &br.lib.lib->entities.entities[static_cast<size_t>(n)];
}

bool q3_brain_is_dead(const Q3Brains& br, int32_t n) {
  return n >= 0 && n < gc::kQ3MaxClients && br.game->clients[n].ps.move_type != gc::kQ3MoveNormal;
}

bool q3_brain_same_team(const Q3Brains& br, const Q3Mind& m, int32_t n) {
  if (n < 0 || n >= gc::kQ3MaxClients || br.game->set.game_type < gc::kQ3GameTeam) return false;
  return br.game->clients[n].sess.team == br.game->clients[m.client].sess.team;
}

int32_t q3_brain_held(const Q3Brains&, const Q3Mind& m, int32_t slot) {
  return slot >= 0 && slot < static_cast<int32_t>(m.inventory.size())
             ? m.inventory[static_cast<size_t>(slot)]
             : 0;
}

void q3_brain_ready_move(Q3Brains&, Q3Mind& m) {
  Q3BotMoveInit init;
  init.origin = m.origin;
  init.velocity = {m.ps.velocity[0], m.ps.velocity[1], m.ps.velocity[2]};
  init.view_offset = {0, 0, static_cast<float>(m.ps.view_height)};
  init.entity = init.client = m.client;
  init.think_time = m.think;
  if (m.ps.ground_entity != gc::kQ3EntityNone) init.flags |= q3mfl::kOnGround;
  if (m.ps.move_time > 0) {
    if ((m.ps.move_flags & gc::kQ3MfTimeKnockback) != 0) init.flags |= q3mfl::kTeleported;
    if ((m.ps.move_flags & gc::kQ3MfTimeWaterJump) != 0) init.flags |= q3mfl::kWaterJump;
  }
  init.presence =
      (m.ps.move_flags & gc::kQ3MfDucked) != 0 ? kQ3AasPresenceCrouch : kQ3AasPresenceStand;
  if (m.walker > 0.5f) init.flags |= q3mfl::kWalk;
  if ((m.ps.move_flags & gc::kQ3MfGrapplePull) != 0) init.flags |= q3mfl::kGrapplePull;
  init.view = m.view;
  ge::gen3::bot_move_begin(m.move, init);
}

const Q3BotWeapon* q3_brain_weapon(const Q3Brains& br, int32_t number) {
  return ge::gen3::bot_weapon(br.lib.weapons, number);
}

const Q3BrainArm* q3_brain_arm(const Q3Brains& br, int32_t number) {
  return number >= 0 && number < static_cast<int32_t>(br.known.size())
             ? br.known[static_cast<size_t>(number)].row
             : nullptr;
}

void q3_brain_choose_weapon(Q3Brains& br, Q3Mind& m) {
  if (m.ps.weapon_state != gc::kQ3WeaponRaising && m.ps.weapon_state != gc::kQ3WeaponDropping) {
    const int32_t best = q3_brain_best_weapon(br, m);
    if (best != m.weapon) m.weapon_changed_at = q3_brain_now(br);
    m.weapon = best;
  }
  br.lib.lib->hands[static_cast<size_t>(m.client)].weapon = m.weapon;
}

void q3_brain_measure_enemy(Q3Brains& br, Q3Mind& m, int32_t enemy) {
  const Q3BotEntity* e = q3_brain_entity(br, enemy);
  if (e == nullptr) return;
  sh::Vec3f d = e->state.origin - m.origin;
  m.inventory[static_cast<size_t>(br.enemy_up_slot)] = static_cast<int32_t>(d.z);
  d.z = 0;
  m.inventory[static_cast<size_t>(br.enemy_far_slot)] = static_cast<int32_t>(sh::length(d));
}

// THE SERVER'S CALLS.

std::weak_ptr<Q3Brains> q3_brains_of(const Q3Server& s) { return s.brains; }

bool q3_brain_folder_missing(const Q3Server& s) { return s.brains && s.brains->broken; }

bool q3_brain_seat(Q3Server& s, int slot, const std::string& character, float skill,
                   std::string& why) {
  if (slot < 0 || slot >= gc::kQ3MaxClients) {
    why = "no such player slot";
    return false;
  }
  if (!s.brains) s.brains = std::make_shared<Q3Brains>();
  Q3Brains& br = *s.brains;
  if (!ready(br, s)) {
    why = br.broken ? "the bot folder could not be read" : "this map has no bot map";
    return false;
  }
  auto m = std::make_unique<Q3Mind>();
  m->client = slot;
  m->skill = skill;
  m->character = ge::gen3::bot_load_character(br.lib.characters, character, skill);
  if (m->character == 0) {
    why = "the character " + character + " could not be read";
    return false;
  }
  m->goals.client = slot;
  const std::string items =
      ge::gen3::bot_trait_text(br.lib.characters, m->character, kTraitItemWeights);
  const std::string arms =
      ge::gen3::bot_trait_text(br.lib.characters, m->character, kTraitWeaponWeights);
  if (!ge::gen3::bot_goal_weights(m->goals, br.lib.weights, br.lib.items, items) ||
      !ge::gen3::bot_weapon_weights(m->weapons, br.lib.weights, br.lib.weapons, arms)) {
    ge::gen3::bot_free_character(br.lib.characters, m->character);
    why = "the character " + character + "'s weights could not be read";
    return false;
  }
  m->inventory.assign(kInventorySlots, 0);
  m->events_seen.assign(gc::kQ3MaxEntities, 0);
  m->walker = q3_brain_trait(br, *m, kTraitWalker);
  m->entered_at = q3_brain_now(br);
  if (!q3_brain_chat_seat(br, *m, why)) {
    ge::gen3::bot_free_character(br.lib.characters, m->character);
    return false;
  }
  if (br.minds[static_cast<size_t>(slot)])
    ge::gen3::bot_free_character(br.lib.characters, br.minds[static_cast<size_t>(slot)]->character);
  br.minds[static_cast<size_t>(slot)] = std::move(m);
  spread(br, think_ms(s));
  return true;
}

sh::MoveCmd q3_brain_think(Q3Server& s, int slot, int msec, const sh::Vec3f* turned) {
  sh::MoveCmd idle;
  idle.msec = static_cast<uint8_t>(std::clamp(msec, 0, 255));
  if (!s.brains || slot < 0 || slot >= gc::kQ3MaxClients) return idle;
  Q3Brains& br = *s.brains;
  Q3Mind* m = br.minds[static_cast<size_t>(slot)].get();
  if (m == nullptr) return idle;
  const gc::Q3PlayerState& ps = s.game.clients[slot].ps;
  if (!m->view_known || turned != nullptr) {
    m->view = turned != nullptr
                  ? *turned
                  : sh::Vec3f{ps.view_angles[0], ps.view_angles[1], ps.view_angles[2]};
    m->ideal = m->view;
    m->view_known = true;
  }
  idle.angles = m->view;
  // `bot_pause`: the bots stand where they are, looking where they looked, and do not think.
  const ge::console::Cvar* paused = q3_settings_of(s).find("bot_pause");
  if (paused != nullptr && paused->number != 0) return idle;
  if (!ready(br, s)) return idle;
  const ge::console::Cvar* jumps = q3_settings_of(s).find("bot_rocketjump");
  br.rocket_jumps = jumps == nullptr || jumps->number != 0;
  const ge::console::Cvar* sp_skill = q3_settings_of(s).find("g_spSkill");
  br.sp_skill = sp_skill == nullptr ? 2 : static_cast<int32_t>(sp_skill->number);
  const ge::console::Cvar* hook = q3_settings_of(s).find("bot_grapple");
  br.grapples = hook != nullptr && hook->number != 0;
  const ge::console::Cvar* quiet = q3_settings_of(s).find("bot_nochat");
  const ge::console::Cvar* fast = q3_settings_of(s).find("bot_fastchat");
  br.no_chat = quiet != nullptr && quiet->number != 0;
  br.fast_chat = fast != nullptr && fast->number != 0;
  const ge::console::Cvar* hard = q3_settings_of(s).find("bot_challenge");
  const ge::console::Cvar* doors = q3_settings_of(s).find("bot_predictobstacles");
  br.challenge = hard != nullptr && hard->number != 0;
  br.foresee_doors = doors == nullptr || doors->number != 0;
  br.tricks.on = q3_brain_tricks(q3_settings_of(s));
  const int32_t every = think_ms(s);
  if (br.frame_ms != s.time_ms) {  // the first bot this frame begins the library's
    const int32_t elapsed = br.frame_ms < 0 ? every : s.time_ms - br.frame_ms;
    br.frame_ms = s.time_ms;
    br.lib_left_ms -= elapsed;
    if (br.lib_left_ms <= 0) {
      br.lib_left_ms += std::max(every, elapsed);
      library_frame(br, s);
      q3_brain_watch_traps(br);
      q3_brain_watch_walls(br);
    }
  }
  const int32_t elapsed = m->last_ms == 0 ? msec : s.time_ms - m->last_ms;
  m->last_ms = s.time_ms;
  m->think_left_ms -= elapsed;
  if (m->think_left_ms <= 0 && br.lib.ready) {
    const int32_t step = std::max(every, elapsed);
    m->think_left_ms += step;
    q3_brain_traps_for(br, slot, true);
    thought(br, *m, static_cast<float>(step) * 0.001f);
    q3_brain_traps_for(br, slot, false);
    report(s, br, *m, slot);
  }
  turn_view(br, *m, static_cast<float>(elapsed) * 0.001f);
  Q3BotHands& hands = br.lib.lib->hands[static_cast<size_t>(slot)];
  hands.view = m->view;
  s.hands[slot].buttons = q3_brain_buttons(hands.actions);
  return command_of(*m, hands, msec);
}

void q3_brain_leave(const std::weak_ptr<Q3Brains>& brains, int slot) {
  const std::shared_ptr<Q3Brains> br = brains.lock();
  if (!br || slot < 0 || slot >= gc::kQ3MaxClients || !br->minds[static_cast<size_t>(slot)]) return;
  Q3Mind& m = *br->minds[static_cast<size_t>(slot)];
  if (br->lib.lib) q3_brain_drop_openers(*br, m);
  if (br->lib.lib && q3_brain_chat(*br, m, Q3ChatCause::leaving)) q3_brain_say(*br, m);
  ge::gen3::bot_clear_console(br->lib.chat, m.chat);
  ge::gen3::bot_free_character(br->lib.characters, m.character);
  br->minds[static_cast<size_t>(slot)].reset();
}

}  // namespace shooters_edge::server
