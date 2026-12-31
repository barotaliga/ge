// The campaign's characters' bodies played (rtcw_campaign_anims.hpp).
//
// ge:summary Return to Castle Wolfenstein's campaign pain, death and scripted clips carried out
// ge:keywords rtcw campaign animation pain death playanim clearanim anim_condition resetscript
// ge:skill shooter
// ge:test tests/rtcw_campaign_anims_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_campaign_anims.hpp"

#include <algorithm>
#include <limits>

#include "gen3/angles.hpp"
#include "gen3/text.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_guest.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_scene.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_voice.hpp"

namespace shooters_edge::server {

namespace {

namespace sh = ge::shooter;
using A = gc::RtcwCastAttribute;
using Act = RtcwCastAction;
using ge::gen3::same_text;

constexpr int32_t kForever = std::numeric_limits<int32_t>::max();
constexpr int32_t kLoopMs = 9999;  // a timer that never runs out while it is set again
constexpr int32_t kHeldMs = 400;   // a held frame's timer, enough for the next order

bool a_client(int32_t n) { return n >= 0 && n < kRtcwWatchSlots; }

// What `number` strikes with: a client's weapon in hand, a missile's own.
int32_t weapon_of(const RtcwGame& game, int32_t number) {
  const auto at = static_cast<size_t>(number);
  return a_client(number) ? game.clients[at].weapon : game.ents[at].s.weapon;
}

// The side of the client in `slot` the entity `other` is on.
int32_t side_of(const RtcwGame& game, int32_t slot, int32_t other) {
  const gc::RtcwPlayerState& ps = game.clients[static_cast<size_t>(slot)];
  const sh::Vec3f view{ps.view_angles[0], ps.view_angles[1], ps.view_angles[2]};
  const sh::Vec3f to = game.ents[static_cast<size_t>(other)].r.origin -
                       game.ents[static_cast<size_t>(slot)].r.origin;
  return sh::dot(to, sh::angle_vectors(view).forward) > 0 ? gc::kRtcwEnemyInFront
                                                          : gc::kRtcwEnemyBehind;
}

int32_t health_level(const RtcwThinker& t) {
  constexpr float kHalf = 0.5F, kQuarter = 0.25F;
  const float first = t.attribute(A::kStartingHealth);
  const auto health = static_cast<float>(t.ps().stats[gc::kRtcwStatHealth]);
  if (health <= kQuarter * first) return 2;
  return health <= kHalf * first ? 1 : 0;
}

RtcwPainHit pain_hit(const RtcwThinker& t, const RtcwHurt& hurt) {
  constexpr float kHardest = 3;
  const auto by = static_cast<size_t>(hurt.attacker);
  const int32_t weapon = weapon_of(t.game, hurt.attacker);
  RtcwPainHit hit;
  hit.now = t.now();
  hit.take = hurt.take;
  hit.skill = static_cast<float>(t.game.skill) / kHardest;
  hit.threshold_scale = t.attribute(A::kPainThresholdScale);
  hit.attack_skill = t.attribute(A::kAttackSkill);
  hit.at = t.game.ents[t.at()].r.origin;
  hit.attacker_turns = t.game.ents[by].r.angles;
  hit.flame = weapon == gc::kRtcwWeaponFlamethrower && !t.marked(gc::kRtcwCastFlameProof);
  hit.tesla = weapon == gc::kRtcwWeaponTesla;
  hit.statue = !a_client(hurt.attacker) && by < t.game.sp.size() &&
               same_text(t.game.sp[by].class_name, "props_statue");
  return hit;
}

// The character is held for as long as its pain plays.
void held_by_pain(const RtcwThinker& t, int32_t plays) {
  constexpr int32_t kAfterMs = 250, kDownAfterMs = 500;
  const int32_t over = t.now() + plays + kAfterMs;
  t.mood().pause_until = over;
  t.c.acting[t.at()].view_held_until = over;
  RtcwFight& f = t.fight();
  f.released_until = over;
  const bool down = static_cast<float>(t.ps().view_height) == t.ps().crouch_view_height;
  f.crouch_until = down ? over + kDownAfterMs : 0;
}

// `playanim`'s words.
struct Clip {
  std::string_view name;
  int8_t part = -1;  // an RtcwBodyPart
  bool holds = false, forever = false;
  int32_t times = 1;
  std::string_view faces;

  bool torso_only() const { return part == gc::kRtcwPartTorso; }
  bool takes(int8_t p) const { return part == p || part == gc::kRtcwPartBoth; }
};

int8_t part_named(std::string_view word) {
  if (same_text(word, "legs")) return gc::kRtcwPartLegs;
  if (same_text(word, "torso")) return gc::kRtcwPartTorso;
  return same_text(word, "both") ? gc::kRtcwPartBoth : -1;
}

bool read_clip(const std::vector<std::string>& words, Clip& clip) {
  if (words.size() < 2) return false;
  clip.name = words[0];
  clip.part = part_named(words[1]);
  size_t next = 2;
  if (next < words.size() && same_text(words[next], "holdframe")) {
    clip.holds = true;
    ++next;
  }
  if (next < words.size()) {
    clip.forever = same_text(words[next], "forever");
    const int32_t times = clip.forever ? 1 : rtcw_script_detail::read_whole(words[next]);
    if (times != 0) {  // else it is the target's name
      clip.times = times;
      ++next;
    }
  }
  if (next < words.size()) clip.faces = words[next];
  return clip.part > 0;
}

// The timers of the parts a clip plays on.
template <class F>
void each_timer(gc::RtcwPlayerState& ps, const Clip& clip, const F& f) {
  if (clip.takes(gc::kRtcwPartLegs)) f(ps.legs_timer);
  if (clip.takes(gc::kRtcwPartTorso)) f(ps.torso_timer);
}

// The clip begins: false when the body has no such clip.
bool begin_clip(const RtcwOrder& o, const Clip& clip) {
  const auto at = static_cast<size_t>(o.slot);
  gc::RtcwPlayerState& ps = o.game.clients[at];
  RtcwActing& acting = o.c.acting[at];
  const int32_t now = o.game.level_time;
  int32_t ms = 0;
  if (!rtcw_anims_clip(o.game.anims, ps, clip.name, clip.part, ms)) return false;
  acting.clip_until = clip.forever ? kForever : now + clip.times * ms;
  constexpr int32_t kIndex = gc::kRtcwAnimToggle - 1;
  acting.clip = (clip.torso_only() ? ps.torso_anim : ps.legs_anim) & kIndex;
  if (!clip.torso_only()) {
    o.c.holds[at].still_until = acting.clip_until;
    if (clip.faces.empty() && acting.view_until < now) acting.view = o.c.drives[at].ideal;
    acting.view_until = acting.clip_until;
  }
  // a torso clip alone counts one time more than it is asked for
  const int32_t more = clip.times > 1 ? ms * (clip.times - (clip.torso_only() ? 0 : 1)) : 0;
  each_timer(ps, clip, [&](int32_t& timer) { timer = clip.forever ? kLoopMs : timer + more; });
  return true;
}

bool play(const RtcwOrder& o, std::string& fault) {
  Clip clip;
  if (!read_clip(o.action.words, clip)) {
    fault = "must name a clip and legs, torso or both";
    return true;
  }
  const auto at = static_cast<size_t>(o.slot);
  RtcwActing& acting = o.c.acting[at];
  gc::RtcwPlayerState& ps = o.game.clients[at];
  if (!clip.faces.empty()) {
    const int32_t to = rtcw_campaign_named(o.game, o.c, clip.faces);
    if (to < 0) {
      fault = "nothing is named " + std::string(clip.faces);
      return true;
    }
    sh::Vec3f way = o.game.ents[static_cast<size_t>(to)].r.origin -
                    sh::Vec3f{ps.origin[0], ps.origin[1], ps.origin[2]};
    sh::normalize(way);
    acting.view = o.c.drives[at].ideal = ge::gen3::to_angles(way);
  }
  if ((o.script.status.flags & kRtcwScriptFirstCall) != 0) {
    if (begin_clip(o, clip)) return false;
    // a figure that never read has said so already
    if (rtcw_anims_reads(o.game.anims, o.slot))
      fault = "its figure has no clip named " + std::string(clip.name);
    return true;
  }
  if (clip.holds) each_timer(ps, clip, [](int32_t& ms) { ms = std::max(ms, kHeldMs); });
  if (clip.forever) {
    each_timer(ps, clip, [](int32_t& ms) { ms = kLoopMs; });
    return false;
  }
  return acting.clip_until <= o.game.level_time;
}

void clear(const RtcwOrder& o) {
  gc::RtcwPlayerState& ps = o.game.clients[static_cast<size_t>(o.slot)];
  ps.legs_timer = ps.torso_timer = 0;
  o.c.holds[static_cast<size_t>(o.slot)].still_until = 0;
}

void tell(const RtcwOrder& o, std::string& fault) {
  int cond = 0, value = 0;
  const std::vector<std::string>& w = o.action.words;
  if (w.size() < 2 ||
      !gc::rtcw_anim_condition_named(o.game.anims.release, w[0], w[1], &cond, &value)) {
    fault = "must name an animation condition and one of its values";
    return;
  }
  rtcw_anims_tell(o.game.anims, o.slot, cond, value);
}

bool reset(const RtcwOrder& o) {
  const auto at = static_cast<size_t>(o.slot);
  gc::RtcwPlayerState& ps = o.game.clients[at];
  RtcwActing& acting = o.c.acting[at];
  constexpr int32_t kIndex = gc::kRtcwAnimToggle - 1;
  const auto stop = [&](int32_t anim, int32_t& timer) {
    const bool runs_on = int64_t{timer} > int64_t{o.game.level_time} - acting.clip_until;
    if (runs_on && (anim & kIndex) == acting.clip) timer = 0;
  };
  stop(ps.torso_anim, ps.torso_timer);
  stop(ps.legs_anim, ps.legs_timer);
  o.c.holds[at].still_until = 0;
  acting.view_until = 0;
  o.c.thinks[at].follow = -1;
  o.game.anims.sounds.push_back({o.slot, "Blank"});  // which ends what it was saying
  if ((o.script.status.flags & kRtcwScriptFirstCall) != 0) return false;
  o.c.marks[at].zooming = false;
  ps.entity_flags &= ~kRtcwFlagSmokes;
  return true;
}

}  // namespace

void rtcw_campaign_body_begins(const RtcwThinker& t) {
  RtcwBodyAnims& anims = t.game.anims;
  t.ps().ai_state = static_cast<int32_t>(t.mind().state);
  rtcw_anims_tell(anims, t.slot, gc::kRtcwCondSecondLife, t.c.lives[t.at()].last ? 1 : 0);
  rtcw_anims_tell(anims, t.slot, gc::kRtcwCondHealthLevel, health_level(t));
  rtcw_anims_tell(anims, t.slot, gc::kRtcwCondParachute, t.c.marks[t.at()].parachute ? 1 : 0);
  const int32_t enemy = t.mood().enemy;
  rtcw_anims_tell(anims, t.slot, gc::kRtcwCondEnemyPosition,
                  enemy < 0 ? int32_t{gc::kRtcwEnemyNone} : side_of(t.game, t.slot, enemy));
}

void rtcw_campaign_shows_pain(const RtcwThinker& t, const RtcwHurt& hurt) {
  constexpr int32_t kSkillMs = 1000;
  if (t.c.guests[t.at()].guest != 0) return rtcw_campaign_guest_feels(t, hurt);
  gc::RtcwPlayerState& ps = t.ps();
  RtcwPain& pain = t.c.acting[t.at()].pain;
  if (t.now() < pain.free_at || ps.torso_timer != 0 || ps.legs_timer != 0 || ps.weapon_delay != 0)
    return;
  const RtcwPainHit hit = pain_hit(t, hurt);
  const RtcwPainShown shown = rtcw_cast_feels(pain, hit, t.c.rng);
  if (!shown.shows) return;
  RtcwBodyAnims& anims = t.game.anims;
  if (shown.stunned) rtcw_anims_tell(anims, t.slot, gc::kRtcwCondStunned, 1);
  if (a_client(hurt.attacker))
    rtcw_anims_tell(anims, t.slot, gc::kRtcwCondEnemyWeapon, weapon_of(t.game, hurt.attacker));
  rtcw_anims_tell(anims, t.slot, gc::kRtcwCondImpactPoint, hurt.part);
  const size_t said = anims.sounds.size();
  const int32_t plays = rtcw_anims_event(anims, ps, gc::kRtcwEventPain, false, true);
  for (const int32_t cond :
       {gc::kRtcwCondStunned, gc::kRtcwCondEnemyWeapon, gc::kRtcwCondImpactPoint})
    rtcw_anims_forget(anims, t.slot, cond);
  if (plays >= 0) held_by_pain(t, plays);
  if (anims.sounds.size() == said)
    rtcw_campaign_voice(t.game, t.c, t.slot, gc::RtcwCastSound::kPain);
  pain.free_at = t.mood().pause_until + static_cast<int32_t>(kSkillMs * hit.skill);
}

void rtcw_campaign_shows_death(RtcwGame& game, const RtcwHurt& hurt) {
  RtcwBodyAnims& anims = game.anims;
  const int32_t with = hurt.inflictor < 0 ? hurt.attacker : hurt.inflictor;
  rtcw_anims_forget(anims, hurt.slot, gc::kRtcwCondEnemyWeapon);
  if (a_client(hurt.attacker))
    rtcw_anims_tell(anims, hurt.slot, gc::kRtcwCondEnemyWeapon, weapon_of(game, with));
  rtcw_anims_tell(anims, hurt.slot, gc::kRtcwCondEnemyPosition, side_of(game, hurt.slot, with));
  rtcw_anims_event(anims, game.clients[static_cast<size_t>(hurt.slot)], gc::kRtcwEventDeath, false,
                   true);
}

bool rtcw_campaign_anim_order(const RtcwOrder& o, bool& done, std::string& fault) {
  done = true;
  switch (static_cast<Act>(o.action.op)) {
    case Act::kPlayAnim:
      done = play(o, fault);
      return true;
    case Act::kClearAnim:
      clear(o);
      return true;
    case Act::kAnimCondition:
      tell(o, fault);
      return true;
    case Act::kResetScript:
      done = reset(o);
      return true;
    default:
      return false;
  }
}

void rtcw_campaign_clip_view(RtcwActing& acting, const gc::RtcwPlayerState& ps, int32_t now,
                             sh::Vec3f& ideal) {
  if (acting.view_until < now) return;
  if (ps.legs_timer == 0)
    acting.view_until = 0;
  else
    ideal = acting.view;
}

}  // namespace shooters_edge::server
