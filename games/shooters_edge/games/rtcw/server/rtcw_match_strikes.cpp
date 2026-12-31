// Return to Castle Wolfenstein's airstrike and artillery (rtcw_match_strikes.hpp).
//
// ge:summary Return to Castle Wolfenstein's bombs and shells called, answered, dropped and burst
// ge:keywords rtcw match lieutenant airstrike artillery binoculars spotter-round falling-shell
// ge:skill shooter
// ge:test tests/rtcw_match_strikes_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_match_strikes.hpp"

#include <cmath>
#include <optional>
#include <string>
#include <string_view>

#include "gen3/angles.hpp"
#include "shooters_edge/classic/protocol/directions.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_shots.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_missiles.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_missile_path.hpp"

namespace shooters_edge::server {

namespace {

constexpr int32_t kSky = 0x10;     // a surface that swallows what meets it
constexpr int32_t kOneHears = 69;  // multiplayer's own event: a sound in one client's ears
constexpr int32_t kEarlyMs = 500;  // a shell is heard this long before it lands
constexpr int32_t kSmallBurst = 107, kLargeBurst = 108;

float either_way(RtcwGameRules& r) { return float(ge::core::range(r.dice, -1, 1)); }

RtcwTrace look(const RtcwGameRules& r, sh::Vec3f from, sh::Vec3f to, int32_t past) {
  return ge::gen3::space_trace(r.space, r.game.ents.data(), from, {}, {}, to, past,
                               gc::rtcw_mask_shot(false));
}

// How high above `at` the sky opens; none when something is in the way.
std::optional<float> sky_over(const RtcwGameRules& r, sh::Vec3f at, int32_t past) {
  constexpr float kHigh = 4096;
  const RtcwTrace up = look(r, at, at + sh::Vec3f{0, 0, kHigh}, past);
  if (up.fraction < 1 && (up.surface_flags & kSky) == 0) return std::nullopt;
  return up.end.z;
}

// Where something let fall over `at` from as high as `from` lands.
sh::Vec3f landing(const RtcwGameRules& r, sh::Vec3f at, float from, int32_t past) {
  constexpr float kDeep = 8192;
  const RtcwTrace down = look(r, {at.x, at.y, from}, {at.x, at.y, from - kDeep}, past);
  return down.fraction < 1 ? down.end : at;
}

// `speaker` says `words` to the caller, who hears them in their side's tongue.
void answered(RtcwGameRules& r, int32_t slot, std::string_view speaker, std::string_view words,
              std::string_view axis, std::string_view allies) {
  if (!words.empty())
    r.out.push_back({slot, "chat \"" + std::string(speaker) + "^3" + std::string(words) + "\" 1"});
  const bool ours = r.seats[size_t(slot)].team == kRtcwTeamAllies;
  RtcwEnt& told = rtcw_tell(r, r.game.ents[size_t(slot)].r.origin, kRtcwSpEventSoundAll);
  told.s.type = kRtcwTypeEvents + kOneHears;
  told.s.event_parm =
      rtcw_file_number(r, kRtcwSpTextSounds,
                       "sound/multiplayer/" + std::string(ours ? "allies/a-" : "axis/g-") +
                           std::string(ours ? allies : axis) + ".wav");
  told.s.team = slot;
}

// The spotter's round throws seven trails of smoke about.
void trails(RtcwGameRules& r, const RtcwShell& shell) {
  constexpr int kTrails = 7;
  constexpr float kSlow = 500, kFaster = 500;
  static constexpr gc::RtcwCharge kTrail{.name = "WP", .weapon = gc::kRtcwMpWeaponSmoketrail};
  for (int i = 0; i < kTrails; ++i) {
    const float x = either_way(r), y = either_way(r);
    sh::Vec3f way{x, y, 1};
    sh::normalize(way);
    way.z = 1;
    way = way * (kSlow + float(ge::core::next(r.dice)) * kFaster);
    RtcwMissileInAir m;
    m.charge = &kTrail;
    m.shooter = shell.shooter;
    m.trail = true;
    m.bursts_ms = r.game.level_time + 1000 + ge::core::int_in(r.dice, 0, 299);
    RtcwFlight go;
    go.at = shell.at;
    go.owner = shell.shooter;
    go.flags = kRtcwMissileBounces;
    go.path.kind = gc::kRtcwTrGravity;
    go.path.time = r.game.level_time;
    for (int k = 0; k < 3; ++k) {
      go.path.base[k] = shell.at[k];
      go.path.delta[k] = std::trunc(way[k]);
    }
    rtcw_missile_send(r, m, go).s.other_entity2 = shell.axis ? 1 : 0;
  }
}

void lands(RtcwGameRules& r, const RtcwShell& shell) {
  constexpr int32_t kBlast = 400, kSpotBlast = 90;
  constexpr float kSpotReach = 50, kShakes = 4;
  constexpr float kUp[3] = {0, 0, 1};
  if (shell.spots) trails(r, shell);
  RtcwEnt& told = rtcw_tell(r, shell.at, shell.spots ? kSmallBurst : kLargeBurst);
  told.s.event_parm = gc::protocol::direction_index(kUp);
  told.s.weapon = gc::kRtcwMpWeaponArty;
  told.s.other_entity2 = shell.spots && shell.axis ? 1 : 0;
  told.r.sv_flags |= kRtcwSvBroadcast;
  const int32_t blast = shell.spots ? kSpotBlast : kBlast;
  rtcw_blast(r, {.at = shell.at,
                 .shooter = shell.shooter,
                 .damage = blast,
                 .reach = shell.spots ? kSpotReach : float(kBlast),
                 .cause = gc::kRtcwMpDeathAirstrike});
  rtcw_match_shake(r, shell.at, kShakes * float(blast));
}

}  // namespace

bool rtcw_match_call_artillery(RtcwGameRules& r, int32_t slot) {
  constexpr int32_t kLooksThrough = 0x400000;
  constexpr float kSees = 8192, kSpotOff = 50, kOff = 250;
  constexpr int kRounds = 4;
  constexpr int32_t kSpotMs = 5000, kFirstMs = 8950, kEachMs = 2000, kAboutMs = 800;
  gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  if ((ps.entity_flags & kLooksThrough) == 0 ||
      (ps.stats[gc::kRtcwStatKeys] & 1 << gc::kRtcwMpKeyBinocs) == 0 ||
      ps.weapon == gc::kRtcwMpWeaponSniperrifle)
    return false;
  const int32_t now = r.game.level_time;
  if (ps.lean != 0 || r.match.players[size_t(slot)].play_as != gc::kRtcwMpLieutenant ||
      now - ps.class_weapon_time <= r.set.lieutenant_charge_ms)
    return true;
  const sh::Vec3f eye = r.game.ents[size_t(slot)].r.origin + sh::Vec3f{0, 0, float(ps.view_height)};
  const sh::Vec3f way =
      sh::angle_vectors({ps.view_angles[0], ps.view_angles[1], ps.view_angles[2]}).forward;
  const RtcwTrace seen = look(r, eye, eye + way * kSees, slot);
  if ((seen.surface_flags & kSky) != 0) return true;
  constexpr std::string_view kSpeaker = "Fire Mission: ";
  const std::optional<float> sky = sky_over(r, seen.end, slot);
  if (!sky) {
    answered(r, slot, kSpeaker, "Aborting, can't see target.", "art_abort", "art_abort");
    return true;
  }
  answered(r, slot, kSpeaker, "Firing for effect!", "firing", "firing");
  const bool axis = r.seats[size_t(slot)].team == kRtcwTeamAxis;
  for (int i = 0; i <= kRounds; ++i) {
    const bool spots = i == 0;
    const float off = spots ? kSpotOff : kOff;
    const float x = either_way(r) * off, y = either_way(r) * off;
    const int32_t ms =
        spots ? kSpotMs : kFirstMs + kEachMs * i + int32_t(either_way(r) * float(kAboutMs));
    r.match.shells.push_back({.at = landing(r, seen.end + sh::Vec3f{x, y, 0}, *sky, slot),
                              .lands_ms = now + ms,
                              .shooter = slot,
                              .axis = axis,
                              .spots = spots,
                              .whistles = true});
  }
  ps.class_weapon_time = now;
  return true;
}

void rtcw_match_call_bombs(RtcwGameRules& r, RtcwMissileInAir& m) {
  constexpr int kBombs = 10;
  constexpr float kApart = 150, kSlant = 30, kAcross = 90;
  constexpr int32_t kEachMs = 100, kFirstMs = 1000, kSmokeMs = 950, kAboutMs = 50;
  const int32_t slot = m.shooter, now = r.game.level_time;
  const auto about = [&] { return int32_t(either_way(r) * float(kAboutMs)); };
  m.calls = false;
  // One who has left the fight calls nobody down on their old side.
  if (!r.set.friendly_fire && r.seats[size_t(slot)].team == kRtcwTeamSpectator) {
    m.load.blast = 0;
    m.bursts_ms = now + about();
    return;
  }
  m.bursts_ms = now + kSmokeMs + kBombs * kEachMs + about();
  const sh::Vec3f at = r.game.ents[size_t(m.entity)].r.origin;
  const std::optional<float> sky = sky_over(r, at, m.entity);
  if (!sky) {
    answered(r, slot, "Pilot: ", "Aborting, can't see target.", "aborting", "aborting");
    return;
  }
  answered(r, slot, {}, {}, "affirmative_omw", "affirmative_omw");
  // The row lies across the way from the caller to the smoke, a little askew, from either end.
  const float turn =
      (ge::core::next(r.dice) < 0.5 ? -1.0f : 1.0f) * (kAcross + either_way(r) * kSlant);
  const float yaw = ge::gen3::yaw_of(at - r.game.ents[size_t(slot)].r.origin) + turn;
  const sh::Vec3f along = sh::angle_vectors({0, yaw, 0}).forward;
  const bool axis = r.seats[size_t(slot)].team == kRtcwTeamAxis;
  for (int i = 0; i < kBombs; ++i) {
    const float x = either_way(r) * kApart / 2, y = either_way(r) * kApart / 2;
    const sh::Vec3f over =
        at + along * ((float(i) - float(kBombs) / 2) * kApart) + sh::Vec3f{x, y, 0};
    r.match.shells.push_back({.at = landing(r, over, *sky, m.entity),
                              .lands_ms = now + kFirstMs + i * kEachMs + about() + kAboutMs,
                              .shooter = slot,
                              .axis = axis});
  }
}

void rtcw_match_strikes_frame(RtcwGameRules& r) {
  const int32_t now = r.game.level_time;
  // A shell that lands calls no other: the list keeps its length here.
  for (RtcwShell& s : r.match.shells) {
    if (s.whistles && now >= s.lands_ms - kEarlyMs) {
      s.whistles = false;
      RtcwEnt& told = rtcw_tell(r, s.at, kRtcwSpEventSound);
      told.s.event_parm =
          rtcw_file_number(r, kRtcwSpTextSounds, "sound/multiplayer/artillery_01.wav");
      told.r.sv_flags |= kRtcwSvBroadcast;
    }
    if (now >= s.lands_ms) lands(r, s);
  }
  std::erase_if(r.match.shells, [&](const RtcwShell& s) { return now >= s.lands_ms; });
}

}  // namespace shooters_edge::server
