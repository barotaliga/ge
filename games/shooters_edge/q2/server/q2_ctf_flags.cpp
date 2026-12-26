// Capture the flag's flags (q2_ctf.hpp): taken, dropped, brought back and captured, and the points
// each deed pays; the two in the world's rows, and the banners in their colours.
//
// The base's flag is the map's item, hidden while it is away; a fallen one is a dropped item
// (`Q2Drop`) the match sends home by itself after 30 s. Where each stands is read from those and
// the carriers every frame (`ctf_frame`), so whatever becomes of a flag, it ends up at home.
//
// ge:summary Capture the flag's flags on our Quake II server: take, drop, return, capture, points
// ge:keywords q2-ctf item_flag_team1 item_flag_team2 capture flag-return assist carrier-kill bonus
// ge:keywords base-defense misc_ctf_banner misc_ctf_small_banner ef-flag flag-model
// ge:skill shooter
// ge:test tests/shooters_edge_q2_ctf_test.cpp
#include <algorithm>
#include <string>

#include "core/prng.hpp"
#include "shooter/flag_rules.hpp"
#include "shooters_edge/q2/server/q2_ctf.hpp"
#include "shooters_edge/q2/server/q2_fight.hpp"
#include "shooters_edge/q2/server/q2_items.hpp"
#include "shooters_edge/q2/server/q2_map.hpp"
#include "shooters_edge/q2/server/q2_server.hpp"
#include "shooters_edge/q2/server/q2_server_internal.hpp"
#include "shooters_edge/q2/server/q2_techs.hpp"

namespace shooters_edge::server {

namespace rules = detail::q2_server;

namespace {

constexpr sh::FlagPoints kPays{.capture = 15,
                               .flag_brought_back = 1,
                               .carrier_killed = 2,
                               .carrier_avenged = 2,
                               .base_held = 1,
                               .carrier_guarded = 1,
                               .assist_by_return = 1,
                               .assist_by_kill = 2,
                               .mates = 10,
                               .taking = 0};
constexpr double kLies_s = 30;                // a fallen flag's time before it goes home
constexpr double kNotHisOwn_s = 2;            // and before the one who dropped it may take it again
constexpr float kGuardedWithin = 400;         // of a flag or its carrier
constexpr int kWavesFrom = 173, kWaves = 16;  // the flag's frames in the wind, at its base
constexpr int kBannerFrames = 16;
constexpr const char* kTakenSound = "ctf/flagtk.wav";
constexpr const char* kBackSound = "ctf/flagret.wav";
constexpr const char* kCaptureSound = "ctf/flagcap.wav";
// What the players' models carry on their backs, by side.
constexpr const char* kBorne[2] = {"players/male/flag1.md2", "players/male/flag2.md2"};
constexpr int kBorneEffect[2] = {0x00040000, 0x00080000};  // the light and trail of each colour
constexpr int kPowerEffects = 0x00008000 | 0x00010000;     // the quad's shell, the invulnerable's
constexpr int kPowerOfSide[2] = {0x00010000, 0x00008000};  // red, blue

double now_ms(const Q2Server& s) { return s.level_time * 1000; }
sh::Vec3f place(const Q2Player& p) { return rules::unpack(p.move.origin); }

CtfSide flag_side(int item) {
  if (!ctf_flag_item(item)) return CtfSide::none;
  return kSqItems[item].amount == 1 ? CtfSide::red : CtfSide::blue;
}
int flag_item(CtfSide side) {
  return sq_item(side == CtfSide::red ? "item_flag_team1" : "item_flag_team2", gc::Q2Pack::ctf);
}

// Heard over the whole map, from the player.
void herald(Q2Server& s, int slot, const char* sample) {
  constexpr int kVoice = 2;
  NetEvent ev;
  ev.kind = EventKind::sound;
  ev.to = 0xffffffffu;
  ev.reliable = true;
  ev.ent = slot + 1;
  ev.level = kVoice;
  ev.origin = place(s.players[slot]);
  ev.values[0] = 255;
  ev.values[1] = 0;  // no falling off
  ev.text = sample;
  ev.time = s.level_time;
  s.out.events.push_back(std::move(ev));
  s.out.events_total++;
}

void tell(Q2Server& s, int slot, const std::string& what) {
  fight_print(s, -1, rules::info_name(s, slot) + " " + what + "\n", 2);
}

std::string flag_named(CtfSide side) { return std::string("the ") + ctf_name(side) + " flag"; }

int carrier_of(const Q2Server& s, CtfSide flag) {
  for (int i = 0; i < sh::kMaxClients; i++)
    if (s.clients[i].active && s.players[i].ctf.carries == flag) return i;
  return -1;
}

Q2Drop* fallen(Q2Server& s, CtfSide flag) {
  const int item = flag_item(flag);
  for (Q2Drop& d : s.drops)
    if (d.live && d.item == item) return &d;
  return nullptr;
}

void set_home(Q2Server& s, CtfSide flag, bool home) {
  const int base = s.ctf.base[ctf_index(flag)];
  if (base < 0) return;
  Q2Entity& e = s.entities[size_t(base)];
  if (home && e.hidden) e.back_frame = s.frame_number;  // the glow of an item come back
  e.hidden = !home;
  e.respawn_at = 0;
}

void take_from_hands(Q2Player& p) {
  if (p.ctf.carries == CtfSide::none) return;
  p.body.counts[flag_item(p.ctf.carries)] = 0;
  p.ctf.carries = CtfSide::none;
}

// The other side's strikes on carriers, no longer anything to avenge.
void forgive(Q2Server& s, CtfSide side) {
  for (int i = 0; i < sh::kMaxClients; i++)
    if (ctf_side(s, i) == side) s.players[i].ctf.hurt_carrier_at = 0;
}

void capture(Q2Server& s, int slot) {
  Q2Player& p = s.players[slot];
  const CtfSide side = p.ctf.side, won = p.ctf.carries;
  take_from_hands(p);
  s.ctf.flag[ctf_index(won)] = CtfFlagAt::home;
  set_home(s, won, true);
  s.ctf.captures[ctf_index(side)]++;
  s.ctf.scored = side;
  s.ctf.scored_at = s.level_time;
  tell(s, slot, "captured " + flag_named(won) + "!");
  herald(s, slot, kCaptureSound);
  p.frags += float(kPays.capture);
  forgive(s, ctf_other(side));
  for (int i = 0; i < sh::kMaxClients; i++) {
    if (!ctf_mates(s, i, slot)) continue;
    Q2Player& mate = s.players[i];
    if (i != slot) mate.frags += float(kPays.mates);
    const sh::FlagHelp help =
        sh::flag_help(mate.ctf.returned_at * 1000, mate.ctf.killed_carrier_at * 1000, now_ms(s));
    if (help.returned) {
      tell(s, i, "gets an assist for returning the flag!");
      mate.frags += float(kPays.assist_by_return);
    }
    if (help.killed_carrier) {
      tell(s, i, "gets an assist for fragging the flag carrier!");
      mate.frags += float(kPays.assist_by_kill);
    }
  }
}

// Whether `b` is near `a`, or in plain view of it.
bool watches_over(const Q2Server& s, sh::Vec3f a, sh::Vec3f b) {
  return sh::length(b - a) < kGuardedWithin ||
         map_trace(s, a, {}, {}, b, sh::kSqSolid).fraction >= 1;
}

}  // namespace

bool ctf_flag_item(int item) {
  return item >= 0 && item < kSqItemCount && kSqItems[item].kind == SqKind::flag;
}

void ctf_ready(Q2Server& s) {
  if (!s.ctf.on) return;
  for (size_t i = 0; i < s.entities.size(); i++) {
    const CtfSide side = flag_side(s.entities[i].item);
    if (side == CtfSide::none || s.entities[i].gone) continue;
    int& base = s.ctf.base[ctf_index(side)];
    if (base < 0) base = static_cast<int>(i);
  }
  const auto list = [](std::vector<std::string>& names, const char* name) {
    if (std::find(names.begin(), names.end(), name) == names.end()) names.emplace_back(name);
  };
  for (const char* sample : {kTakenSound, kBackSound, kCaptureSound}) list(s.sounds, sample);
  for (const char* sample : tech_sounds()) list(s.sounds, sample);
  for (const char* sample : grapple_sounds()) list(s.sounds, sample);
}

CtfTouch ctf_touch(Q2Server& s, int slot, int item, const Q2Drop* drop) {
  const CtfSide flag = flag_side(item);
  if (flag == CtfSide::none) return CtfTouch::not_ours;
  Q2Player& p = s.players[slot];
  const CtfSide side = ctf_side(s, slot);
  if (side == CtfSide::none || !p.alive) return CtfTouch::stays;
  switch (sh::flag_touch(flag == side, drop != nullptr, p.ctf.carries != CtfSide::none)) {
    case sh::FlagTouch::nothing:
      return CtfTouch::stays;
    case sh::FlagTouch::capture:
      capture(s, slot);
      return CtfTouch::stays;  // his own flag, where it stands
    case sh::FlagTouch::bring_back:
      p.ctf.returned_at = s.level_time;
      p.frags += float(kPays.flag_brought_back);
      s.ctf.flag[ctf_index(flag)] = CtfFlagAt::home;
      set_home(s, flag, true);
      tell(s, slot, "returned " + flag_named(flag) + "!");
      herald(s, slot, kBackSound);
      return CtfTouch::taken;
    case sh::FlagTouch::take:
      break;
  }
  p.ctf.carries = flag;
  p.body.counts[item] = 1;
  p.taken.push_back(item);
  p.frags += float(kPays.taking);
  s.ctf.flag[ctf_index(flag)] = CtfFlagAt::carried;
  set_home(s, flag, false);
  fight_took(s, slot, item);
  tell(s, slot, "got " + flag_named(flag) + "!");
  herald(s, slot, kTakenSound);
  return CtfTouch::taken;
}

void ctf_struck(Q2Server& s, int attacker, int target) {
  if (!s.ctf.on || attacker < 0 || attacker == target || ctf_mates(s, attacker, target)) return;
  if (s.players[target].ctf.carries != CtfSide::none)
    s.players[attacker].ctf.hurt_carrier_at = s.level_time;
}

void ctf_killed(Q2Server& s, int slot, int killer) {
  if (!s.ctf.on) return;
  Q2Player& dead = s.players[slot];
  if (killer < 0 || killer == slot) return;
  Q2Player& k = s.players[killer];
  if (ctf_mates(s, killer, slot)) {
    // Stood on by a mate who came in where he was: he starts at the base again.
    if (k.spawned_at >= s.level_time) dead.ctf.fresh = true;
    return;
  }
  const CtfSide side = ctf_side(s, killer);
  if (side == CtfSide::none || ctf_side(s, slot) == CtfSide::none) return;
  const int guarded = carrier_of(s, ctf_other(side));  // the mate with the other side's flag
  const sh::Vec3f fell = place(dead), stood = place(k);
  const auto around = [&](sh::Vec3f at) {
    return watches_over(s, at, fell) || watches_over(s, at, stood);
  };
  const bool owed = k.ctf.carries == CtfSide::none &&
                    sh::flag_recent(dead.ctf.hurt_carrier_at * 1000, now_ms(s), sh::kFlagGrudgeMs);
  const int base = s.ctf.base[ctf_index(side)];
  const std::string ours = ctf_name(side);
  switch (sh::flag_kill(
      dead.ctf.carries != CtfSide::none, owed,
      [&] { return base >= 0 && around(s.entities[size_t(base)].origin); },
      [&] { return guarded >= 0 && guarded != killer && around(place(s.players[guarded])); })) {
    case sh::FlagKill::none:
      break;
    case sh::FlagKill::carrier_killed:
      k.ctf.killed_carrier_at = s.level_time;
      k.frags += float(kPays.carrier_killed);
      fight_print(s, killer,
                  "Enemy flag carrier fragged: " + std::to_string(kPays.carrier_killed) +
                      " bonus points.\n");
      forgive(s, side);
      break;
    case sh::FlagKill::carrier_avenged:
      dead.ctf.hurt_carrier_at = 0;
      k.frags += float(kPays.carrier_avenged);
      tell(s, killer, "defends " + ours + "'s flag carrier against an aggressive enemy.");
      break;
    case sh::FlagKill::base_held:
      k.frags += float(kPays.base_held);
      tell(s, killer,
           "defends the " + ours +
               (s.ctf.flag[ctf_index(side)] == CtfFlagAt::home ? " flag." : " base."));
      break;
    case sh::FlagKill::carrier_guarded:
      k.frags += float(kPays.carrier_guarded);
      tell(s, killer, "defends the " + ours + " flag carrier.");
      break;
  }
}

void ctf_let_go(Q2Server& s, int slot) {
  tech_lost(s, slot);
  grapple_let_go(s, slot);
  Q2Player& p = s.players[slot];
  const CtfSide flag = p.ctf.carries;
  if (!s.ctf.on || flag == CtfSide::none) return;
  take_from_hands(p);
  tell(s, slot, "lost " + flag_named(flag) + "!");
  Q2Drop* d = fight_toss(s, slot, flag_item(flag));
  if (d == nullptr) return;  // no room for it to lie: home at the frame's end
  d->takeable_at = s.level_time + kNotHisOwn_s;
  d->dies_at = s.level_time + kLies_s;
  s.ctf.flag[ctf_index(flag)] = CtfFlagAt::dropped;
}

void ctf_frame(Q2Server& s) {
  if (!s.ctf.on) return;
  for (const CtfSide side : kCtfSides) {
    CtfFlagAt& at = s.ctf.flag[ctf_index(side)];
    const CtfFlagAt is = carrier_of(s, side) >= 0     ? CtfFlagAt::carried
                         : fallen(s, side) != nullptr ? CtfFlagAt::dropped
                                                      : CtfFlagAt::home;
    if (is == CtfFlagAt::home && at != CtfFlagAt::home)
      fight_print(s, -1, "The " + std::string(ctf_name(side)) + " flag has returned!\n", 2);
    at = is;
    set_home(s, side, is == CtfFlagAt::home);
  }
}

bool ctf_limit(const Q2Server& s) {
  const int most = s.ctf.on ? s.cvars.find("capturelimit")->integer() : 0;
  return most > 0 && std::max(s.ctf.captures[0], s.ctf.captures[1]) >= most;
}

void ctf_rows(Q2Server& s) {
  if (s.opt.pack != gc::Q2Pack::ctf) return;
  RulesWorld& w = s.world;
  for (size_t i = 0; i < s.entities.size(); i++) {  // the banners in the wind
    const Q2Entity& e = s.entities[i];
    if (!ctf_banner(e.classname)) continue;
    WorldEntity& r = w.entities[1 + sh::kMaxClients + i];
    r.frame = static_cast<int>((e.frame + s.frame_number) % kBannerFrames);
    r.skin = e.spawnflags & 1;
  }
  if (!s.ctf.on) return;
  const int wave = kWavesFrom + static_cast<int>(s.frame_number % kWaves);
  for (const int base : s.ctf.base)
    if (base >= 0) w.entities[1 + sh::kMaxClients + size_t(base)].frame = wave;
  for (size_t k = 0; k < size_t(kQ2Drops); k++)
    if (s.drops[k].live && ctf_flag_item(s.drops[k].item))
      w.entities[fight_first_row(s) + kQ2Missiles + k].frame = wave;
  for (int i = 0; i < sh::kMaxClients; i++) {
    const CtfSide side = ctf_side(s, i), flag = s.players[i].ctf.carries;
    if (side == CtfSide::none || !s.players[i].alive || s.intermission_at > 0) continue;
    WorldEntity& r = w.entities[size_t(i) + 1];
    if ((r.effects & kPowerEffects) != 0)  // a power glows in its owner's colour
      r.effects = (r.effects & ~kPowerEffects) | kPowerOfSide[ctf_index(side)];
    if (flag == CtfSide::none) continue;
    r.effects |= kBorneEffect[ctf_index(flag)];
    const auto model = std::find(s.models.begin(), s.models.end(), kBorne[ctf_index(flag)]);
    if (model != s.models.end()) r.worn_model = static_cast<int>(model - s.models.begin());
  }
}

bool ctf_banner(std::string_view classname) {
  return classname == "misc_ctf_banner" || classname == "misc_ctf_small_banner";
}

bool ctf_banner_spawn(Q2Server& s, int i) {
  Q2Entity& e = s.entities[size_t(i)];
  if (s.opt.pack != gc::Q2Pack::ctf || !ctf_banner(e.classname)) return false;
  const std::string model = e.classname == "misc_ctf_banner" ? "models/ctf/banner/tris.md2"
                                                             : "models/ctf/banner/small.md2";
  const auto found = std::find(s.models.begin(), s.models.end(), model);
  e.modelindex = static_cast<int>(found - s.models.begin());
  if (found == s.models.end()) s.models.push_back(model);
  e.frame = ge::core::int_in(s.rng, 0, kBannerFrames - 1);  // no two in step
  return true;
}

}  // namespace shooters_edge::server
