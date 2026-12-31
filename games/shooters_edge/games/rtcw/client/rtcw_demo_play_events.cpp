// What happens in a playback's snapshot: sounds started, the view shaken, pages opened, things
// picked up (rtcw_demo_play.hpp).
//
// ge:summary Return to Castle Wolfenstein's playback: events heard, felt and told to the HUD
// ge:keywords rtcw demo-play event event-ring sound-start named-sound global-sound rumble
// ge:keywords concussion pickup notebook popup landing shot-kick
// ge:skill shooter replay audio
// ge:test tests/rtcw_demo_play_test.cpp
#include <algorithm>
#include <cctype>
#include <cmath>

#include "gen3/oob.hpp"
#include "gen3/text.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_cvars_play.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_demo_play_internal.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_moments.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_player_entity.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_items.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_match_deaths.hpp"
#include "shooters_edge/profiles/thing_labels.hpp"

namespace shooters_edge::client::rtcw_play {

namespace {

// The events answered here, by the campaign's numbers; the rest are rtcw_event_sounds.hpp's.
enum Event : int32_t {  // NOLINT(performance-enum-size): compared with the state's 32 bits
  kSwimLast = 11,       // steps, splashes and strokes in water, up to here
  kStepUp = 12,         // a rise of 4 units, 8, 12 and 16, taken in one move
  kStepUpLast = 15,
  kFallSoft = 16,
  kFallHurt = 20,
  kFallHurtLast = 23,
  kEyesUnder = 28,
  kEyesOut = 29,
  kPickup = 30,
  kPickupQuiet = 31,
  kNamedSound = 68,
  kNamedEverywhere = 69,
  kBodyHit = 70,
  kWallHit = 71,
  kSoundEnds = 92,
  kStreamEnds = 93,
  kDied = 86,
  kBlownApart = 90,
  kConcussion = 130,
  kRumble = 132,
  kPageOpens = 136,
  kBookOpens = 137,
  kPageGiven = 138,
  kPagesClose = 139,
  kEventLast = 139,
};
constexpr int32_t kCountBits = 0x300;  // turned each time, so the same event twice is seen
constexpr int32_t kCountRound = 0x100, kRing = gc::kRtcwMaxEvents;
constexpr int32_t kStillBurningMs = 100;

struct Pair {
  int32_t multi, single;
};
constexpr Pair kWeapons[] = {
    {gc::kRtcwMpWeaponKnife, gc::kRtcwWeaponKnife},
    {gc::kRtcwMpWeaponKnife2, gc::kRtcwWeaponKnife},
    {gc::kRtcwMpWeaponLuger, gc::kRtcwWeaponLuger},
    {gc::kRtcwMpWeaponMp40, gc::kRtcwWeaponMp40},
    {gc::kRtcwMpWeaponMauser, gc::kRtcwWeaponMauser},
    {gc::kRtcwMpWeaponFg42, gc::kRtcwWeaponFg42},
    {gc::kRtcwMpWeaponGrenadeLauncher, gc::kRtcwWeaponGrenadeLauncher},
    {gc::kRtcwMpWeaponPanzerfaust, gc::kRtcwWeaponPanzerfaust},
    {gc::kRtcwMpWeaponVenom, gc::kRtcwWeaponVenom},
    {gc::kRtcwMpWeaponFlamethrower, gc::kRtcwWeaponFlamethrower},
    {gc::kRtcwMpWeaponTesla, gc::kRtcwWeaponTesla},
    {gc::kRtcwMpWeaponColt, gc::kRtcwWeaponColt},
    {gc::kRtcwMpWeaponThompson, gc::kRtcwWeaponThompson},
    {gc::kRtcwMpWeaponGarand, gc::kRtcwWeaponGarand},
    {gc::kRtcwMpWeaponGrenadePineapple, gc::kRtcwWeaponGrenadePineapple},
    {gc::kRtcwMpWeaponSniperrifle, gc::kRtcwWeaponSniperrifle},
    {gc::kRtcwMpWeaponSnooperscope, gc::kRtcwWeaponSnooperscope},
    {gc::kRtcwMpWeaponFg42scope, gc::kRtcwWeaponFg42scope},
    {gc::kRtcwMpWeaponSten, gc::kRtcwWeaponSten},
    {gc::kRtcwMpWeaponSilencer, gc::kRtcwWeaponSilencer},
    {gc::kRtcwMpWeaponAkimbo, gc::kRtcwWeaponAkimbo},
    {gc::kRtcwMpWeaponDynamite, gc::kRtcwWeaponDynamite},
    {gc::kRtcwMpWeaponDynamite2, gc::kRtcwWeaponDynamite},
    {gc::kRtcwMpWeaponMortar, gc::kRtcwWeaponMortar},
    {gc::kRtcwMpWeaponVeryBigExplosion, gc::kRtcwWeaponVeryBigExplosion},
};

struct Place {
  ge::shooter::Vec3f at;
  int32_t entity = kNowhere;
  float attenuation = 1;
};

Place place_of(const DemoState& s, RtcwCueFrom from, const Happened& h, float ahead) {
  constexpr float kFarther = 3;
  const ge::shooter::Vec3f there{h.at[0], h.at[1], h.at[2]}, way = there - s.eye;
  if (from == RtcwCueFrom::kEars) return {s.eye, s.player, 0};
  if (from == RtcwCueFrom::kThrice) return {s.eye + way * kFarther};
  if (from == RtcwCueFrom::kPlace) return {there};
  if (from == RtcwCueFrom::kToward) {
    const float far = std::sqrt(way.x * way.x + way.y * way.y + way.z * way.z);
    return {s.eye + way * (ahead / std::max(far, 1.0f))};
  }
  return {there, h.who != nullptr ? h.who->number : kNowhere};
}

// The voice file of whoever `h` happened to.
std::string voice_of(const Play& p, std::string_view cue, const Happened& h) {
  const int32_t client = h.who != nullptr ? h.who->client : -1;
  std::string model;
  if (client >= 0 && client < kClients)
    model = ge::gen3::packet_info_value(text_of(p, kTextPlayers + client), "model");
  model.resize(std::min(model.find('/'), model.size()));
  std::string file = rtcw_voice_file(model, cue);
  const bool there = !p.files || !p.files->has || p.files->has(file);
  return there ? file : rtcw_voice_stand_in(cue);
}

uint32_t roll_of(const Play& p, const Happened& h) {
  uint32_t r = uint32_t(p.time_ms) * 2654435761U;
  r ^= uint32_t(h.event) * 40503U + uint32_t(h.who != nullptr ? h.who->number : 0) * 2246822519U;
  return r ^ r >> 15;
}

float distance_of(const DemoState& s, const Happened& h) {
  const float x = h.at[0] - s.eye.x, y = h.at[1] - s.eye.y, z = h.at[2] - s.eye.z;
  return std::sqrt(x * x + y * y + z * z);
}

// How much of an item's kind one of it gives by the game's skill; 0: not told. A meal eaten in
// parts is told without.
int32_t amount_told(const Play& p, const gc::RtcwSpItem& item) {
  constexpr size_t kAmounts = std::size(decltype(item.by_skill){});
  const bool counted = item.kind == gc::kRtcwItemAmmo || item.kind == gc::kRtcwItemHealth ||
                       item.kind == gc::kRtcwItemPowerup;
  if (!counted || !item.models[2].empty()) return 0;
  const bool campaign = p.release == gc::RtcwRelease::kSingle;
  const std::string told{ge::gen3::packet_info_value((*p.texts)[kTextSystem], "g_gameskill")};
  const int32_t skill = !told.empty() ? ge::gen3::read_int(told) : campaign ? 2 : 3;
  const auto at = size_t(campaign ? skill : skill - 1);
  const int32_t amount = at < kAmounts ? item.by_skill[at] : 0;
  return campaign && amount <= 1 ? 0 : amount;
}

// What lies in an item's place out of the game worn; null: this game's own.
const gc::RtcwWornItem* worn_item(const Play& p, int32_t row) {
  return p.worn_heard ? gc::rtcw_worn_item(p.worn, row) : nullptr;
}

// Another game's item in its own words, and how much of it there is: "25  Health".
std::string worn_item_told(const Play& p, const gc::RtcwWornItem& item, int32_t row) {
  std::string_view model = item.model;
  if (item.gift == gc::RtcwWornGift::kWeapon) {
    const RtcwWornLook* look = rtcw_worn_look(p.worn, gc::rtcw_worn_item_weapon(p.worn, row));
    if (look != nullptr) model = look->view;
  }
  std::string name(profiles::thing_label(model, item.skin).name);
  const bool says = !name.empty() && std::isdigit(static_cast<unsigned char>(name[0])) != 0;
  if (!name.empty() && !says && item.gift != gc::RtcwWornGift::kWeapon)
    name.insert(0, std::to_string(item.amount).append("  "));
  return name;
}

// An item taken, as the player is told: "20  Med Health".
std::string item_told(const Play& p, int32_t row) {
  const bool campaign = p.release == gc::RtcwRelease::kSingle;
  const auto items = campaign ? gc::rtcw_sp_items() : gc::rtcw_mp_items();
  if (row <= 0 || size_t(row) >= items.size()) return {};
  const gc::RtcwSpItem& item = items[size_t(row)];
  if (const gc::RtcwWornItem* worn = worn_item(p, row); worn != nullptr)
    if (std::string name = worn_item_told(p, *worn, row); !name.empty()) return name;
  if (!campaign && item.kind == gc::kRtcwItemTeam && item.tag == gc::kRtcwMpPowerBlueflag)
    return "Objective";
  std::string name = campaign && p.files ? hud::rtcw_item_words(p.files->words, row)
                                         : std::string(item.pickup_name);
  if (const int32_t amount = amount_told(p, item); amount != 0 && !name.empty())
    name.insert(0, std::to_string(amount).append("  "));
  return name;
}

// The campaign's water has a fog of its own while the eyes are under it.
void water_fog(Play& p, bool under) {
  if (p.release != gc::RtcwRelease::kSingle || !p.map) return;
  if (!under) return fog_told(p);
  bool changes = false;
  const gc::RtcwFogTurn turn = gc::rtcw_water_fog(p.map->water, changes);
  if (changes) p.fade.turn(turn, gc::rtcw_map_fog(p.map->air).fog, p.time_ms);
}

// What the player feels and is told of their own.
void own_felt(DemoState& s, Play& p, const Happened& h) {
  constexpr float kRise = 4;
  const int32_t e = h.event;
  const int32_t now = h.ahead_ms != 0 ? h.ahead_ms : p.time_ms;
  // Between snapshots the eye is drawn from one height to the next: only a run ahead jumps.
  if (e >= kStepUp && e <= kStepUpLast && h.ahead_ms != 0)
    rtcw_eye_step(p.eye, kRise * float(e - kStepUp + 1), now);
  const bool hurts = e >= kFallHurt && e <= kFallHurtLast;
  if (e == kFallSoft || hurts) {
    rtcw_eye_land(p.eye, hurts ? RtcwFall(e - kFallHurt + 1) : RtcwFall::kSoft, h.at, now,
                  !(view_jolt_strength() > 0));
    knock_landing(s.knocks, std::exchange(p.falling, 0.0F));
  }
  if (e >= gc::kRtcwSpEventFire && e <= gc::kRtcwSpEventFireLast) {
    p.shot_ms = now;
    p.second_pistol = e != gc::kRtcwSpEventFireLeft;
    rtcw_eye_shot(p.eye, weapon_of(p.release, h.who->weapon), h.at, p.rng, now,
                  p.release == gc::RtcwRelease::kSingle);
  }
  if (e == kEyesUnder || e == kEyesOut) return water_fog(p, e == kEyesUnder);
  if (e != kPickup && e != kPickupQuiet) return;
  std::string name = item_told(p, h.parm);
  if (name.empty()) return;
  p.taken_item = h.parm;
  p.hud.taken = std::move(name);
  p.hud.taken_since = p.time_ms;
}

// A death for the match scan (rtcw_moments.hpp), and the score it makes: every enemy brought down
// one, a man of one's own side one less.
void death_counted(DemoState& s, Play& p, const Happened& h) {
  const int32_t dead = h.who->other_entity, by = h.who->other_entity2;
  const auto slot = [&s](int32_t n) { return n >= 0 && size_t(n) < s.frags.size(); };
  if (!slot(dead)) return;
  p.deaths.push_back({.dead = dead, .by = slot(by) ? by : -1, .cause = h.parm});
  take_notice(s, {.victim = dead,
                  .killer = slot(by) ? by : -1,
                  .what = rtcw_moment_word(h.parm, p.worn),
                  .at = {h.at[0], h.at[1], h.at[2]}});
  if (!slot(by) || by == dead) return;
  const std::string& side = s.teams[size_t(by)];
  s.frags[size_t(by)] += !side.empty() && side == s.teams[size_t(dead)] ? -1 : 1;
}

// Who died, how and by whom; the one who did it is told in the middle of the screen.
void death_told(DemoState& s, Play& p, const Happened& h) {
  if (!p.match.texts) return;
  const hud::RtcwDeathTold told = hud::rtcw_match_death(*p.match.texts, h.who->other_entity,
                                                        h.who->other_entity2, h.parm, s.player);
  if (!told.line.empty()) notice(s, p, told.line);
  if (!told.killer.empty()) match_centre(p, told.killer, 1, true);
  const int32_t dead = h.who->other_entity, by = h.who->other_entity2;
  const auto& players = p.match.texts->players;
  const auto side = [&players](int32_t n) {
    return n >= 0 && size_t(n) < players.size() ? players[size_t(n)].side : 0;
  };
  if (by == s.player && dead != by && side(dead) != side(by)) ++p.fight.kills;
  if (h.who->other_entity == s.player && by >= 0 && size_t(by) < players.size() &&
      players[size_t(by)].side != 0) {
    p.match.killed_by = players[size_t(by)].name;
    p.match.killed_at = p.time_ms;
  }
}

// The notebook and the papers; false: no event of theirs.
bool page_told(Play& p, const Happened& h) {
  if (h.event == kPageOpens || h.event == kBookOpens) {
    p.pages.page =
        h.event == kBookOpens ? "hbook" + std::to_string(h.parm) : text_of(p, kTextPages + h.parm);
    ++p.pages.opened;
  } else if (h.event == kPageGiven) {
    p.pages.held |= uint32_t(h.parm);
    p.pages.news = p.hud.note = 1;
    ++p.pages.told;
  } else if (h.event == kPagesClose) {
    ++p.pages.closed;
  } else {
    return false;
  }
  return true;
}

bool shoots(int32_t event) {
  return event >= gc::kRtcwSpEventFire && event <= gc::kRtcwSpEventFireLast;
}

// Whether a worn beam goes on from its last shot, and is due to be heard again.
void worn_beam_told(const Play& p, Seen& was, RtcwSoundAsk& ask) {
  constexpr int32_t kStillOnMs = 250;
  if (ask.worn->line != RtcwWornLine::kBeam) return;
  ask.already_firing =
      was.burned_ms != 0 && p.time_ms >= was.burned_ms && p.time_ms - was.burned_ms <= kStillOnMs;
  was.burned_ms = p.time_ms;
  if (ask.worn->again.empty() || ask.worn->again_ms <= 0) return;
  ask.hisses = !ask.already_firing || p.time_ms - was.hissed_ms >= ask.worn->again_ms;
  if (ask.hisses) was.hissed_ms = p.time_ms;
}

// The worn weapon that a round in a wall came from.
const RtcwWornLook* round_from(const DemoState& s, const Play& p, const Entity& hit) {
  const RtcwDemoView* v = rtcw_demo_view(s);
  if (v == nullptr || p.worn == nullptr) return nullptr;
  const auto who = std::ranges::find(v->entities, hit.other_entity, &Entity::number);
  return who != v->entities.end() ? worn_by(p, *who) : nullptr;
}

void event_heard(DemoState& s, Play& p, const Happened& h) {
  const Entity& e = *h.who;
  Seen& was = p.seen[size_t(e.number)];
  RtcwHeard heard;
  const int32_t weapon = rtcw_play_held(p.release, e.weapon);  // a thrown pack is heard too
  const uint32_t roll = roll_of(p, h);
  if (h.event == kWallHit || h.event == kRtcwMatchGunWall) {
    constexpr uint32_t kOneIn = 10;
    rtcw_wall_heard({.weapon = weapon,
                     .distance = distance_of(s, h),
                     .sparks = roll / 32 % kOneIn == 0,
                     .roll = roll,
                     .worn = round_from(s, p, e)},
                    heard);
  } else {
    RtcwSoundAsk ask;
    ask.event = h.event;
    ask.parm = h.parm;
    ask.weapon = weapon;
    if (p.release == gc::RtcwRelease::kSingle && e.ai_character > 0 &&
        e.ai_character < int32_t(gc::RtcwCastCharacter::kCount))
      ask.who = gc::RtcwCastCharacter(e.ai_character);
    ask.step = p.step.at;
    ask.own = h.own;
    ask.quad = (e.powerups & 1 << gc::kRtcwPowerQuad) != 0;
    ask.mounted = (e.flags & gc::kRtcwFlagMountedGun) != 0;
    ask.scripted_gun = h.scripted_gun;
    ask.already_firing = was.burned_ms != 0 && p.time_ms - was.burned_ms <= kStillBurningMs;
    ask.worn = worn_by(p, e);
    if (const gc::RtcwWornItem* took = worn_item(p, h.parm); took != nullptr)
      ask.picked = took->sound;
    if (ask.worn != nullptr && shoots(h.event)) worn_beam_told(p, was, ask);
    ask.low_throw = e.apos.base[0] > 0;
    ask.match = p.release == gc::RtcwRelease::kMulti;
    ask.distance = distance_of(s, h);
    ask.roll = roll;
    rtcw_event_heard(ask, heard);
    p.step.turn(roll);
  }
  if (h.event == gc::kRtcwSpEventFire && weapon == gc::kRtcwWeaponFlamethrower)
    was.burned_ms = p.time_ms;
  for (const RtcwCue& c : heard.cues) {
    const RtcwChannel channel = c.cuts ? c.channel : RtcwChannel::kAuto;
    start_sound(s, p, c.worn ? rtcw_guest_sound(c.name) : c.name, channel, c.from, h, c.ahead);
    if (c.after_s > 0 && !s.started.empty()) s.started.back().delay = c.after_s;
  }
  const bool jolted = view_jolt_strength() > 0;  // a blast is felt through v_jolt then
  for (const RtcwCueShake& k : heard.shakes)
    if (!k.blast || !jolted) rtcw_eye_shake(p.eye, k.strength, k.for_ms, h.at, k.radius, p.time_ms);
}

}  // namespace

int32_t event_of(gc::RtcwRelease release, int32_t told) {
  if (release == gc::RtcwRelease::kSingle || told == 0) return told;
  for (int32_t n = 1; n <= kEventLast; ++n)
    if (gc::rtcw_mp_event(n) == told) return n;
  for (const int32_t e :
       {kRtcwMatchGunMended, kRtcwMatchToldOne, kRtcwMatchGunFlesh, kRtcwMatchGunWall})
    if (e - kRtcwMatchOnly == told) return e;
  return 0;
}

const RtcwWornLook* worn_by(const Play& p, const Entity& e) {
  if (!p.worn_heard) return nullptr;
  const bool holds = e.type == gc::kRtcwTypePlayer && e.ai_character == 0 &&
                     (e.flags & gc::kRtcwFlagMountedGun) == 0;
  const bool sent = e.type != gc::kRtcwTypePlayer && e.damage_flags == gc::kRtcwWornMissile;
  return holds || sent ? rtcw_worn_look(p.worn, e.weapon) : nullptr;
}

int32_t weapon_of(gc::RtcwRelease release, int32_t told) {
  if (release == gc::RtcwRelease::kSingle) return told;
  for (const Pair& w : kWeapons)
    if (w.multi == told) return w.single;
  return gc::kRtcwWeaponNone;
}

void start_sound(DemoState& s, Play& p, std::string_view name, RtcwChannel channel,
                 RtcwCueFrom from, const Happened& h, float ahead) {
  std::string file(name);
  if (file.starts_with('*')) {
    file = voice_of(p, file, h);
  } else if (!rtcw_sound_is_file(file)) {
    RtcwSoundScript* script = p.sounds.find(file);
    if (script == nullptr) return;
    file = rtcw_sound_pick(*script, p.time_ms);
    channel = script->channel;
    if (script->everywhere) from = RtcwCueFrom::kEars;
    if (script->shake > 0)
      rtcw_eye_shake(p.eye, script->shake, script->shake_ms, h.at, script->shake_radius, p.time_ms);
  }
  constexpr std::string_view kFolder = "sound/";
  if (file.starts_with(kFolder)) file.erase(0, kFolder.size());
  if (file.empty()) return;
  const Place place = place_of(s, from, h, ahead);
  DemoSound sound;
  sound.entity = place.entity;
  sound.channel = int(channel);
  sound.name = kept_name(std::move(file));
  sound.attenuation = place.attenuation;
  sound.origin = place.at;
  s.started.push_back(sound);
}

void take_happened(DemoState& s, Play& p, const Happened& h) {
  if (h.event <= 0 || page_told(p, h)) return;
  const Entity& e = *h.who;
  if (h.event == kNamedSound || h.event == kNamedEverywhere) {
    const bool all = h.event == kNamedEverywhere;
    return start_sound(s, p, text_of(p, kTextSounds + h.parm),
                       all ? RtcwChannel::kAuto : RtcwChannel::kVoice,
                       all ? RtcwCueFrom::kEars : RtcwCueFrom::kEntity, h);
  }
  if (h.event == kRtcwMatchToldOne) {
    if (e.team != s.player) return;
    return start_sound(s, p, text_of(p, kTextSounds + h.parm), RtcwChannel::kAuto,
                       RtcwCueFrom::kEars, h);
  }
  if (h.event == kSoundEnds || h.event == kStreamEnds) {
    for (const RtcwChannel c : {RtcwChannel::kVoice, RtcwChannel::kWeapon})
      s.stopped.emplace_back(e.number, int(c));
    return;
  }
  if (p.release == gc::RtcwRelease::kMulti) {
    if (h.event == kDied) {
      death_counted(s, p, h);
      return death_told(s, p, h);
    }
    if (h.event == kBlownApart && e.number < kClients) p.torn.set(size_t(e.number));
  }
  if (h.event == kRumble) return rtcw_eye_rattle(p.eye, e.angles[0], e.angles[1], p.rng);
  if (h.event == kConcussion && view_jolt_strength() > 0) return;
  if (h.event == kConcussion) return rtcw_eye_blast(p.eye, distance_of(s, h), p.rng);
  if (h.event == kBodyHit && p.release == gc::RtcwRelease::kSingle && e.other_entity == s.player)
    ++p.fight.hits;
  if (h.own) own_felt(s, p, h);
  if (h.own && h.event <= kSwimLast) ++p.own_steps;
  if (h.event <= kSwimLast && !rtcw_own_view().footsteps) return;
  event_heard(s, p, h);
}

namespace {

// An owl, guns far off: a speaker told how much chance there is in its wait sounds on its own, as
// it is first seen and then after each wait (both in tenths of a second).
void speak(DemoState& s, Play& p, const Entity& e, const float (&at)[3]) {
  constexpr int32_t kSpeaker = 7, kTenthMs = 100;
  if (e.type != kSpeaker || e.client == 0) return;
  Seen& was = p.seen[size_t(e.number)];
  if (p.time_ms < was.speaks_ms) return;
  Happened h;
  h.who = &e;
  std::copy_n(at, 3, h.at);
  start_sound(s, p, text_of(p, kTextSounds + e.event_parm), RtcwChannel::kItem,
              RtcwCueFrom::kEntity, h);
  const double either_way = ge::core::next(p.rng) * 2 - 1;
  was.speaks_ms =
      p.time_ms + e.frame * kTenthMs + int32_t(double(e.client * kTenthMs) * either_way);
}

// Something the player's own move did, where the state `ps` has him.
Happened own_happened(const Entity& who, const Player& ps) {
  Happened h;
  h.who = &who;
  h.own = true;
  h.scripted_gun = ps.gun_fx != 0;
  std::copy_n(ps.origin, 3, h.at);
  return h;
}

}  // namespace

void take_entity_events(DemoState& s, Play& p, const Entity& e, const float (&at)[3]) {
  constexpr int32_t kAtAPlace = 40;  // an entity that is one event alone: its type, over this
  Seen& was = p.seen[size_t(e.number)];
  Happened h;
  h.who = &e;
  std::copy_n(at, 3, h.at);
  const auto take = [&](int32_t told, int32_t parm) {
    h.event = event_of(p.release, told & ~kCountBits);
    h.parm = parm;
    take_happened(s, p, h);
  };
  if (e.type > kAtAPlace) {
    if (was.event != e.type) take(e.type - kAtAPlace, e.event_parm);
    was.event = e.type;
    return;
  }
  speak(s, p, e, at);
  const bool old = was.here;  // what stood here before it was seen tells nothing
  int32_t fresh = (e.event_sequence - was.sequence) & (kCountRound - 1);
  if (!old || e.event_sequence == 0) fresh = 0;
  fresh = std::min(fresh, kRing);
  bool told_twice = false;
  for (int32_t n = e.event_sequence - fresh; n < e.event_sequence; ++n) {
    const auto slot = size_t(n & (kRing - 1));
    told_twice |= (e.events[slot] & ~kCountBits) == (e.event & ~kCountBits);
    take(e.events[slot], e.event_parms[slot]);
  }
  // The single event of a campaign's entity, unless the ring held it too.
  if (p.release == gc::RtcwRelease::kSingle && old && e.event != was.event && !told_twice)
    take(e.event, e.event_parm);
  was.sequence = e.event_sequence & (kCountRound - 1);
  was.event = e.event;
}

void take_own_events(DemoState& s, Play& p, const Player& ps) {
  // Another's eyes, or the first look: nothing old is told.
  if (!p.own_read || p.own_client != ps.client || p.own_events.answered > ps.event_sequence) {
    p.own_events = {.answered = ps.event_sequence};
    p.run_on = {};
  }
  p.own_read = true;
  p.own_client = ps.client;
  Happened h = own_happened(p.own, ps);
  ge::gen3::own_events_answered(p.own_events, ps, kCountBits, [&](int32_t event, int32_t parm) {
    h.event = event_of(p.release, event);
    h.parm = parm;
    take_happened(s, p, h);
  });
}

void hear_own_ahead(DemoState& s, Play& p, const Player& ps) {
  if (!p.own_read || p.own_client != ps.client) return;  // nothing told yet to run on from
  Entity me = p.own;
  me.weapon = ps.weapon;
  Happened h = own_happened(me, ps);
  h.ahead_ms = ps.command_time;
  ge::gen3::own_events_ahead(p.own_events, ps, kCountBits, [&](int32_t event, int32_t parm) {
    h.event = event_of(p.release, event);
    h.parm = parm;
    take_happened(s, p, h);
  });
}

}  // namespace shooters_edge::client::rtcw_play

namespace shooters_edge::client {

int32_t rtcw_play_event(ge::classic::RtcwRelease release, int32_t told) {
  return rtcw_play::event_of(release, told);
}
int32_t rtcw_play_weapon(ge::classic::RtcwRelease release, int32_t told) {
  return rtcw_play::weapon_of(release, told);
}
int32_t rtcw_play_held(ge::classic::RtcwRelease release, int32_t told) {
  namespace gc = ge::classic;
  using rtcw_play::Pair;
  static constexpr Pair kTools[] = {
      {gc::kRtcwMpWeaponMedicSyringe, kRtcwHeldSyringe},
      {gc::kRtcwMpWeaponMedkit, kRtcwHeldMedPack},
      {gc::kRtcwMpWeaponAmmo, kRtcwHeldAmmoPack},
      {gc::kRtcwMpWeaponPliers, kRtcwHeldPliers},
      {gc::kRtcwMpWeaponSmokeGrenade, kRtcwHeldSmokeGrenade},
  };
  if (release == gc::RtcwRelease::kMulti)
    for (const Pair& t : kTools)
      if (t.multi == told) return t.single;
  return rtcw_play::weapon_of(release, told);
}

}  // namespace shooters_edge::client
