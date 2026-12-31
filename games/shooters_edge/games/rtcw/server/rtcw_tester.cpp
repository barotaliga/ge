// The campaign's level as the shared campaign player's host (rtcw_tester.hpp).
//
// ge:summary The solo host of a Return to Castle Wolfenstein level: his state, scenes, saves, end
// ge:keywords rtcw tester solo_view solo_self scene start-camera camera-interrupt save load habits
// ge:skill shooter bots shooterbots
// ge:test tests/rtcw_tester_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_tester.hpp"

#include <algorithm>
#include <utility>

#include "shooters_edge/games/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_camera.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_hints.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_save.hpp"

namespace shooters_edge::server {
namespace {

constexpr int32_t kWatchMs = 1000;   // of a scene before he cuts it
constexpr int32_t kSceneMs = 30000;  // a scene whose length is not known
constexpr int32_t kCutAgainMs = 1000;
constexpr int32_t kKeepsMs = 3000;  // one out of sight is still who he fights
constexpr int32_t kTold = 8;        // how many guards on the way of an alarm are followed
constexpr int32_t kSavesHurt = 55, kNearlyHot = 235, kCoolsMs = 4000, kHosedMs = 300,
                  kSavesHurtMs = 180000;
constexpr int32_t kGiant = 600;    // the health of one whose fall is worth a save however he is
constexpr int32_t kWonMs = 10000;  // so long after it
constexpr int32_t kHale = 100;
constexpr int kMostSettling = 1200;  // steps
constexpr float kOverBumps = 40;     // no higher over the floor than this he still runs along it
constexpr int32_t kJumpingMs = 700;  // so long after a jump he is in the air for good reason
constexpr float kFallingFast = 300;  // units a second: no moment to save in
constexpr int32_t kMe = 0;
constexpr float kHandReach = 128;
constexpr int32_t kHands =
    gc::kRtcwSolid | gc::kRtcwBody | gc::kRtcwCorpse | gc::kRtcwTrigger;  // what the use key meets

sh::Vec3f vec(const float (&v)[3]) { return {v[0], v[1], v[2]}; }

RtcwTester& of(void* ctx) { return *static_cast<RtcwTester*>(ctx); }

}  // namespace

sb::SoloRules rtcw_tester_rules() {
  sb::SoloRules rules;
  rules.msec = kRtcwTesterStepMs;
  rules.saves_every = 10;
  rules.quiet = 1.5f;
  rules.well = 0.3f;  // under half of it seldom: `RtcwTester::save`
  rules.tries = 4;
  rules.loads = 600;
  rules.step_s = 3600;  // a fight takes many a load
  return rules;
}

sb::SoloHabits rtcw_tester_habits() {
  sb::SoloHabits habits;
  habits.turn = 500;
  habits.sees = 3000;
  habits.stands_for = 3000;  // from far off he kneels and takes aim (rtcw_tester_keys.cpp)
  habits.let_be = 60;
  habits.hides_under = 0.35f;
  return habits;
}

RtcwTester::RtcwTester(std::unique_ptr<RtcwGameRules> rules, Starts starts)
    : rules_(std::move(rules)), starts_(std::move(starts)) {
  view_ = vec(rules_->game.clients[kMe].view_angles);
  memory_.begin(*rules_);
}

void RtcwTester::settle() {
  sb::SoloKeys still;
  still.yaw = view_.y;
  std::vector<uint8_t> first;
  for (int i = 0; i < kMostSettling && (rules_->campaign.gathering || !save(first)); ++i)
    play(still, kRtcwTesterStepMs);
}

// The scenes the level sends word of, watched and cut short.
void RtcwTester::scenes() {
  RtcwGameRules& r = *rules_;
  const int32_t now = r.game.level_time;
  for (const RtcwClientText& sent : std::exchange(r.out, {})) {
    if (sent.text.starts_with("startCam ")) {
      const std::string_view told = std::string_view(sent.text).substr(9);
      scene_ends_ = now + (scene_ms ? scene_ms(told.substr(0, told.find(' '))) : kSceneMs);
      rtcw_rules_typed(r, kMe, {"startCamera"});
    }
    if (sent.text == "stopCam") rtcw_rules_typed(r, kMe, {"stopCamera"});
  }
  // Not at once: what a scene sets up in its first moments is done by the time a hand cuts it. He
  // keeps asking: a level may let a scene's start be seen before it lets go.
  if (!rtcw_watches(r)) watched_ = now;
  if (now - watched_ <= kWatchMs) {
    cut_again_ = 0;
  } else if (now >= cut_again_) {
    rtcw_rules_typed(r, kMe, {"cameraInterrupt"});
    cut_again_ = now + kCutAgainMs;
  }
  // One that no hand can cut runs to its end.
  if (rtcw_watches(r) && now >= scene_ends_) rtcw_rules_typed(r, kMe, {"stopCamera"});
}

void RtcwTester::read_self(sb::SoloSelf& me) {
  const RtcwGameRules& r = *rules_;
  const gc::RtcwPlayerState& ps = r.game.clients[kMe];
  const int32_t now = r.game.level_time;
  me = {};
  me.at = vec(ps.origin);
  me.velocity = vec(ps.velocity);
  me.eyes = float(ps.view_height);
  me.held = r.campaign.gathering || rtcw_watches(r);
  me.dead = ps.stats[gc::kRtcwStatHealth] <= 0;
  if (me.held || me.dead) view_ = vec(ps.view_angles);
  me.yaw = view_.y;
  me.pitch = view_.x;
  me.health = float(ps.stats[gc::kRtcwStatHealth]);
  me.most_health = float(ps.stats[gc::kRtcwStatMaxHealth]);
  me.armour = float(ps.stats[gc::kRtcwStatArmor]);
  me.gun = 1 << ps.weapon;
  me.water = rtcw_way_swims(r, me.at);
  me.under = rtcw_way_swims(r, me.eye() - sh::Vec3f{0, 0, rtcw_way_body().waist});
  me.ground = ps.ground_entity != gc::kRtcwEntityNone;
  if (me.ground && ps.ground_entity < gc::kRtcwEntityWorld && ps.ground_entity >= kRtcwGameClients)
    me.on = ps.ground_entity;
  // Off a bump at a run he is in the air a while: he runs along that floor all the same.
  if (!me.ground && !me.water && now - r.seats[kMe].keep.jump_time > kJumpingMs) {
    const RtcwTrace under = ge::gen3::space_trace_capsule(
        r.space, r.game.ents.data(), me.at, vec(ps.mins), vec(ps.maxs),
        me.at - sh::Vec3f{0, 0, kOverBumps}, kMe, gc::kRtcwMaskPlayerSolid);
    me.ground = !under.start_solid && under.fraction < 1;
    if (me.ground && under.entity < gc::kRtcwEntityWorld && under.entity >= kRtcwGameClients)
      me.on = under.entity;
  }
  me.loading = ps.weapon_state == gc::kRtcwSpHandsReloading ||
               ps.weapon_state == gc::kRtcwSpHandsDroppingToReload ||
               ps.weapon_state == gc::kRtcwSpHandsRaisingToReload;
  me.busy = me.loading || ps.weapon_state == gc::kRtcwSpHandsRaising ||
            ps.weapon_state == gc::kRtcwSpHandsDropping;
  // A corner is the place for him too while his big gun cools, and once one that has come up to
  // speed hits him: out of its sight it runs down again.
  me.loading = me.loading || now < cools_ || now - hosed_ < kHosedMs;
}

void RtcwTester::look(sb::SoloView& out) {
  const RtcwGameRules& r = *rules_;
  out.now = double(r.game.level_time) * 0.001;
  out.body = rtcw_way_body();
  out.way = level_.read(r, kMe);
  memory_.sees(r);
  rtcw_tester_things(r, kMe, out.way, memory_, things_);
  if (unseen)
    std::erase_if(things_, [](const sb::SoloThing& t) { return t.kind == sb::SoloKind::foe; });
  out.things = things_;
  read_self(out.me);
  if (foe_.slot >= 0 && foe_.stands >= kGiant &&
      r.game.clients[size_t(foe_.slot)].stats[gc::kRtcwStatHealth] <= 0)
    won_ = r.game.level_time;
  // One just lost from sight, behind a door perhaps, is still who he has his gun out for.
  if (const RtcwTesterFoe foe = rtcw_tester_foe(r, kMe, foe_.slot); foe.slot >= 0) {
    foe_ = foe;
    met_ = r.game.level_time;
  } else if (foe_.slot >= 0 &&
             (r.game.level_time - met_ > kKeepsMs || !rtcw_tester_enemy(r, foe_.slot))) {
    foe_ = {};
  } else {
    foe_.shows = false;
  }
  const gc::RtcwPlayerState& me = r.game.clients[kMe];
  if (me.weapon == gc::kRtcwWeaponVenom && me.weapon_heat > kNearlyHot)
    cools_ = r.game.level_time + kCoolsMs;
  foe_.hot = r.game.level_time < cools_;
  const int32_t health = me.stats[gc::kRtcwStatHealth];
  if (health < health_ && foe_.shows &&
      r.game.clients[size_t(foe_.slot)].weapon == gc::kRtcwWeaponVenom)
    hosed_ = r.game.level_time;
  health_ = health;
  chosen_ = rtcw_tester_worn_gun(r, kMe, foe_);
  if (chosen_ > 0) {
    rtcw_tester_worn_arsenal(r, kMe, chosen_, guns_);
  } else {
    chosen_ = rtcw_tester_gun(me, foe_);
    rtcw_tester_arsenal(me, chosen_, guns_);
  }
  out.guns = guns_;
  out.ctx = this;
  out.meets = [](const void* ctx, sh::Vec3f from, sh::Vec3f to) {
    return rtcw_tester_meets(static_cast<const RtcwTester*>(ctx)->rules(), kMe, from, to);
  };
}

void RtcwTester::play(const sb::SoloKeys& keys, int msec) {
  RtcwGameRules& r = *rules_;
  if (hale && r.game.clients[kMe].stats[gc::kRtcwStatHealth] > 0)
    r.game.clients[kMe].stats[gc::kRtcwStatHealth] = kHale;
  if (unseen) r.campaign.marks[size_t(kMe)].not_target = true;
  const gc::RtcwCommand cmd = command(keys);
  const int64_t used = r.switches.used;
  rtcw_rules_move(r, kMe, cmd);
  if (r.switches.used != used)
    memory_.pressed.push_back(
        {rtcw_look_ahead(r, kMe, kHandReach, kHands).entity, r.game.level_time});
  rtcw_rules_frame(r, r.game.level_time + msec);
  scenes();
}

// Whether the event a script is in, from action `at` on, still comes to losing the mission, by
// itself or through the events it sets off in others: a guard who runs to tell the next one, or who
// is told to shoot at one that must live.
static bool comes_to_loss(const RtcwCampaign& c, const RtcwScript& s, int32_t event, size_t at,
                          int32_t deep) {
  if (event < 0 || size_t(event) >= s.events.size() || deep > kTold) return false;
  const auto& does = s.events[size_t(event)].actions;
  for (size_t i = at; i < does.size(); ++i) {
    const RtcwScriptAction& one = does[i];
    if (one.name == "missionfailed") return true;
    if (one.name == "wait" && one.text.starts_with("forever")) return false;
    const bool sets_off = one.name == "trigger", shoots = one.name == "fireattarget";
    if ((!sets_off && !shoots) || one.words.empty()) continue;
    for (const RtcwCampaignScript& to : c.scripts) {
      const bool other = shoots || one.words.size() > 1;
      if (other ? to.script.name != one.words[0] : &to.script != &s) continue;
      for (size_t e = 0; e < to.script.events.size(); ++e) {
        const RtcwScriptEvent& his = to.script.events[e];
        const bool meant = shoots ? int32_t(&to - c.scripts.data()) >= c.entity_scripts &&
                                        his.kind == uint8_t(RtcwCastEvent::kDeath)
                                  : his.params == one.words.back();
        if (meant && comes_to_loss(c, to.script, int32_t(e), 0, deep + 1)) return true;
      }
    }
  }
  return false;
}

// The mission is lost already, or will be unless someone is stopped: no moment to go on from.
static bool called_off(const RtcwCampaign& c) {
  if (c.mission.leaving != RtcwLeaving::kNone && c.mission.leave_at != 0) return true;
  return std::ranges::any_of(c.scripts, [&c](const RtcwCampaignScript& one) {
    const auto& run = one.script.status.run;
    return comes_to_loss(c, one.script, run.event, size_t(std::max(run.action, 0)), 0);
  });
}

bool RtcwTester::save(std::vector<uint8_t>& out) {
  const gc::RtcwPlayerState& ps = rules_->game.clients[kMe];
  const int32_t now = rules_->game.level_time;
  if (ps.velocity[2] < -kFallingFast || called_off(rules_->campaign)) return false;
  // Badly hurt he goes on from there only if he got a good way since the last one, or has just put
  // down a giant whom he would have to fight all over again.
  const bool won = won_ > saved_ && now - won_ < kWonMs;
  if (ps.stats[gc::kRtcwStatHealth] < kSavesHurt && now - saved_ < kSavesHurtMs && !won)
    return false;
  out.clear();
  if (!rtcw_save(*rules_, 1, out, fault_)) return false;
  saved_ = now;
  return true;
}

bool RtcwTester::load(const std::vector<uint8_t>& from) {
  std::unique_ptr<RtcwGameRules> again = starts_ ? starts_(fault_) : nullptr;
  if (again == nullptr || !rtcw_load(*again, from, "the tester's save", fault_)) return false;
  rtcw_rules_resume(*again, kMe);
  rules_ = std::move(again);
  // The level goes its own way each time: the same luck would bring him to the same end for ever.
  const uint32_t stir = ++loads_ * 0x9e3779b9U;
  rules_->dice = ge::core::make_rng(rules_->dice.a ^ stir);
  rules_->campaign.rng = ge::core::make_rng(rules_->campaign.rng.a ^ stir);
  const int32_t now = rules_->game.level_time;
  view_ = vec(rules_->game.clients[kMe].view_angles);
  foe_ = {};
  for (Hurt& h : hurts_) h.at = now;
  memory_.back_to(now);
  holds_since_ = -1;
  won_ = 0;
  saved_ = watched_ = breathed_ = hovers_ = hung_ = pushed_ = now;
  cools_ = hosed_ = -kHosedMs;
  cut_again_ = 0;
  scene_ends_ = now + kSceneMs;
  return true;
}

sb::SoloEnd RtcwTester::end() const {
  const RtcwLeaveNow leave = rules_->campaign.leave;
  if (leave == RtcwLeaveNow::kNextMap || leave == RtcwLeaveNow::kCredits) return sb::SoloEnd::out;
  return leave == RtcwLeaveNow::kRestart ? sb::SoloEnd::lost : sb::SoloEnd::plays_on;
}

sb::SoloHost RtcwTester::host() {
  sb::SoloHost h;
  h.ctx = this;
  h.look = [](void* ctx, sb::SoloView& out) {
    of(ctx).look(out);
    return true;
  };
  h.play = [](void* ctx, const sb::SoloKeys& keys, int msec) {
    of(ctx).play(keys, msec);
    return true;
  };
  h.save = [](void* ctx, std::vector<uint8_t>& out) { return of(ctx).save(out); };
  h.load = [](void* ctx, const std::vector<uint8_t>& from) { return of(ctx).load(from); };
  h.end = [](void* ctx) { return of(ctx).end(); };
  h.fault = [](void* ctx) { return of(ctx).fault_; };
  return h;
}

}  // namespace shooters_edge::server
