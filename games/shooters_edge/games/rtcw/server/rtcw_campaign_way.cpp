// Return to Castle Wolfenstein's character way over the game (rtcw_campaign_way.hpp).
//
// ge:summary Return to Castle Wolfenstein's character way: the straight run and the blocked look
// ge:keywords rtcw cast straight-run blocked avoid step-aside
// ge:skill shooter
// ge:test tests/rtcw_campaign_frame_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_campaign_way.hpp"

#include "gen3/aas_route.hpp"
#include "gen3/angles.hpp"
#include "gen3/bot_seen_route.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_fight.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_think.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_block.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_run.hpp"

namespace shooters_edge::server {

namespace {

namespace sh = ge::shooter;
namespace gc = ge::classic;

sh::Vec3f to_vec(const float v[3]) { return {v[0], v[1], v[2]}; }

// The straight run's trial over the level's space: the capsule a single player body is, the
// character's hands making each command.
struct RunWorld {
  const RtcwGame* game;
  RtcwHandsOf of;
  int32_t weapon;
};

gc::RtcwTrace run_trace(void* ctx, sh::Vec3f start, sh::Vec3f mins, sh::Vec3f maxs, sh::Vec3f end,
                        int32_t pass, int32_t mask) {
  const RtcwGame& game = *static_cast<const RunWorld*>(ctx)->game;
  const RtcwTrace t = ge::gen3::space_trace_capsule(*game.space, game.ents.data(), start, mins,
                                                    maxs, end, pass, mask);
  gc::RtcwTrace out;
  out.all_solid = t.all_solid;
  out.start_solid = t.start_solid;
  out.fraction = t.fraction;
  out.end = t.end;
  out.normal = t.normal;
  out.surface_flags = t.surface_flags;
  out.contents = t.contents;
  out.entity = t.entity;
  return out;
}

int32_t run_contents(void* ctx, sh::Vec3f point, int32_t pass) {
  const RtcwGame& game = *static_cast<const RunWorld*>(ctx)->game;
  return ge::gen3::space_point_contents(*game.space, game.ents.data(), point, pass);
}

// A mover's entity type.
constexpr int32_t kMoverType = 4;

bool run_stops(void* ctx, int32_t entity) {
  const RtcwGame& game = *static_cast<const RunWorld*>(ctx)->game;
  if (entity < kRtcwGameClients) return true;
  const RtcwEnt& e = game.ents[static_cast<size_t>(entity)];
  if (e.s.type != kMoverType || e.s.pos.kind != gc::kRtcwTrStationary) return true;
  return game.sp[static_cast<size_t>(entity)].spawn == kRtcwSpawnScriptMover;
}

gc::RtcwCommand run_command(void* ctx, sh::Vec3f dir, float speed) {
  const auto& w = *static_cast<const RunWorld*>(ctx);
  ge::gen3::BotHands h;
  ge::gen3::bot_hands_reset(h);
  ge::gen3::bot_move(h, dir, speed);
  h.view = w.of.view;
  h.weapon = w.weapon;
  return rtcw_cast_command(h, w.of);
}

// The trials' host over the level.
RtcwRunHost run_host(RunWorld& w, int32_t depth) {
  return {&w, {&w, run_trace, run_contents}, run_stops, run_command, depth};
}

// The blocked look over the level: the character's bot map for route times to its goal, the
// level's characters and entities as blockers, and the script's ear.
struct BlockWorld {
  RtcwGame* game;
  RtcwCampaign* c;
  RtcwBotWorld* bots;
  int32_t goal_area;
  int32_t slot;
  RtcwBlockedEar ear;
  RtcwCastEar bodies{};  // the frame's bodies, for the fight's questions; it calls nobody
};

int32_t block_travel(void* ctx, sh::Vec3f from) {
  const auto& w = *static_cast<const BlockWorld*>(ctx);
  if (w.bots->lib == nullptr || w.goal_area == 0) return 0;
  const int32_t area = rtcw_cast_point_area(*w.bots->aas, from);
  int32_t time = 0, way = 0;
  if (area == 0 || !ge::gen3::aas_route(w.bots->lib->routes, area, &from, w.goal_area,
                                        rtcw_cast_ways(), time, way))
    return 0;
  return time;
}

RtcwBlockHost::Blocker block_blocker(void* ctx, int32_t entity) {
  using Kind = RtcwBlockHost::Blocker::Kind;
  const auto& w = *static_cast<const BlockWorld*>(ctx);
  const RtcwGame& game = *w.game;
  RtcwBlockHost::Blocker b;
  if (entity >= kRtcwGameClients) {
    b.origin = game.ents[static_cast<size_t>(entity)].r.origin;
    b.kind = game.sp[static_cast<size_t>(entity)].spawn == kRtcwSpawnScriptMover
                 ? Kind::kScriptMover
                 : Kind::kEntity;
    return b;
  }
  const gc::RtcwPlayerState& ps = game.clients[static_cast<size_t>(entity)];
  b.origin = to_vec(ps.origin);
  b.velocity = to_vec(ps.velocity);
  b.kind = Kind::kPlayer;
  b.named = entity == 0;
  if (entity > 0 && entity < kRtcwWatchSlots && w.c->cast_in[static_cast<size_t>(entity)] >= 0) {
    b.kind = Kind::kCharacter;
    b.named = true;
    b.block = &w.c->blocks[static_cast<size_t>(entity)];
  }
  return b;
}

bool block_heard(void* ctx, int32_t entity) {
  const auto& w = *static_cast<const BlockWorld*>(ctx);
  return w.ear.heard(w.ear.ctx, w.slot, entity);
}

// The character looking, as its fight asks after it.
RtcwThinker fighter(const BlockWorld& w) {
  const auto cast = static_cast<size_t>(w.c->cast_in[static_cast<size_t>(w.slot)]);
  return {*w.game, *w.c, w.c->casts[cast], w.slot, w.bodies};
}

// Whether the character looking may step to `at`: anywhere, unless it can hit its enemy now (kept
// for the frame), and then only where it still could.
bool block_hits(void* ctx, sh::Vec3f at) {
  const RtcwThinker t = fighter(*static_cast<const BlockWorld*>(ctx));
  const int32_t enemy = t.mood().enemy;
  return enemy < 0 || !rtcw_campaign_can_hit(t, enemy) ||
         rtcw_campaign_hits_from(t, enemy, at, t.ps().stand_view_height);
}

// The search of the character in `entity` for somewhere to step aside to: with no goal, or a
// follower's on towards its leader.
bool search_aside(RtcwGame& game, RtcwCampaign& c, std::span<const RtcwWatchBody> bodies,
                  int32_t entity, RtcwAside to, sh::Vec3f& at) {
  RunWorld run{&game, {}, 0};
  BlockWorld block{&game, &c, nullptr, 0, entity, {}};
  block.bodies.bodies = bodies;
  RtcwBlockHost host;
  host.ctx = &block;
  host.run = run_host(run, c.depths[static_cast<size_t>(entity)]);
  RtcwAvoidAsk ask;
  ask.ps = game.clients[static_cast<size_t>(entity)];
  ask.cmd = c.cast_commands[static_cast<size_t>(entity)];
  ask.now = game.level_time;
  const RtcwDanger& d = c.dangers[static_cast<size_t>(entity)];
  ask.averts = d.on(game.level_time);
  ask.danger = d.at;
  const int32_t leader = c.company[static_cast<size_t>(entity)].leader;
  const int32_t cast = c.cast_in[static_cast<size_t>(entity)];
  if (to == RtcwAside::kOnWay && leader >= 0 && cast >= 0) {
    block.bots = &c.worlds[static_cast<size_t>(c.casts[static_cast<size_t>(cast)].world)];
    ask.has_goal = true;
    ask.goal = game.ents[static_cast<size_t>(leader)].r.origin;
    if (block.bots->aas != nullptr)
      block.goal_area = rtcw_cast_goal_area(*block.bots->aas, &c.moves[static_cast<size_t>(leader)],
                                            game.level_time, ask.goal);
    host.travel = block_travel;
  }
  if (cast >= 0) host.hits = block_hits;
  return rtcw_cast_avoid(c.blocks[static_cast<size_t>(entity)], c.block_shared, ask, host, c.rng,
                         at);
}

bool block_ask(void* ctx, int32_t entity, sh::Vec3f& at) {
  const auto& w = *static_cast<const BlockWorld*>(ctx);
  return search_aside(*w.game, *w.c, w.bodies.bodies, entity, RtcwAside::kOnWay, at);
}

}  // namespace

bool rtcw_campaign_run_straight(const RtcwGame& game, RtcwCampaign& c, const RtcwCampaignCast& cast,
                                int32_t slot, const RtcwHandsOf& of, ge::gen3::BotHands& hands) {
  using A = gc::RtcwCastAttribute;
  const RtcwCastThink& t = c.thinks[static_cast<size_t>(slot)];
  const gc::RtcwPlayerState& ps = game.clients[static_cast<size_t>(slot)];
  if (game.space == nullptr) return false;
  const sh::Vec3f origin = to_vec(ps.origin);
  const sh::Vec3f at = rtcw_campaign_followed_at(game, c, slot);
  const float running = cast.setup.attributes[static_cast<size_t>(A::kRunningSpeed)];
  const bool afoot = rtcw_campaign_afoot(game, c, slot);
  if (!afoot) return false;
  bool clear = false;
  if (running >= kRtcwRunSlowRunner) {
    const RtcwTrace line = ge::gen3::space_trace(*game.space, game.ents.data(), origin, {}, {}, at,
                                                 slot, gc::kRtcwMaskPlayerSolid);
    clear = line.entity == t.follow || line.fraction == 1;
  }
  if (!rtcw_cast_run_tries(afoot, running, clear)) return false;
  RunWorld w{&game, of, ps.weapon};
  const RtcwRunHost host = run_host(w, c.depths[static_cast<size_t>(slot)]);
  sh::Vec3f dir;
  const float distance = rtcw_cast_run_way(origin, at, host.depth > 0, dir);
  RtcwRunGoal goal;
  goal.entity = t.follow;
  goal.at = at;
  goal.marker = t.follow != kRtcwFollowsPlace &&
                game.sp[static_cast<size_t>(t.follow)].spawn == kRtcwSpawnAiMarker;
  const RtcwRunTrial trial = rtcw_cast_run_trial(ps, goal, host.depth > 0, host);
  if (!rtcw_cast_run_taken(trial, distance, static_cast<float>(ps.speed), ps.run_speed_scale))
    return false;
  ge::gen3::bot_move(hands, dir, kRtcwRunSpeed);
  c.drives[static_cast<size_t>(slot)].ideal = ge::gen3::to_angles(dir);
  return true;
}

bool rtcw_campaign_run_at(const RtcwGame& game, RtcwCampaign& c, int32_t slot,
                          const RtcwHandsOf& of, int32_t enemy, ge::gen3::BotHands& hands) {
  constexpr int32_t kFrames = 5, kFrameMs = 2000;
  constexpr float kStill = 50, kCornerGap = 10;
  constexpr int32_t kSidleMs = 6000, kSidleRightMs = 2000;
  const gc::RtcwPlayerState& ps = game.clients[static_cast<size_t>(slot)];
  if (game.space == nullptr || !rtcw_campaign_afoot(game, c, slot)) return false;
  const sh::Vec3f origin = to_vec(ps.origin);
  const RtcwEnt& foe = game.ents[static_cast<size_t>(enemy)];
  const auto reaches = [&](sh::Vec3f mins, sh::Vec3f maxs) {
    return ge::gen3::space_trace(*game.space, game.ents.data(), origin, mins, maxs, foe.r.origin,
                                 slot, gc::kRtcwMaskPlayerSolid)
               .entity == enemy;
  };
  if (!reaches({}, {})) return false;
  sh::Vec3f dir = foe.r.origin - origin;
  const float away = sh::normalize(dir);
  RunWorld w{&game, of, ps.weapon};
  const RtcwRunHost host = run_host(w, c.depths[static_cast<size_t>(slot)]);
  if (host.depth == 0) dir.z = 0;
  const gc::RtcwCommand cmd = host.command(host.ctx, dir, kRtcwRunSpeed);
  if (rtcw_cast_predict(ps, cmd, kFrames, kFrameMs, enemy, host, &foe.r.origin).stop !=
      RtcwRunStop::kReached)
    return false;
  ge::gen3::bot_move(hands, dir, kRtcwRunSpeed);
  c.drives[static_cast<size_t>(slot)].ideal = ge::gen3::to_angles(dir);
  // the two boxes' half diagonals and a little
  constexpr float kHalfDiagonal = 1.41421356F;
  const float touching = kCornerGap + kHalfDiagonal * (ps.maxs[0] + foe.r.maxs.x);
  const bool still = sh::length(to_vec(game.clients[static_cast<size_t>(enemy)].velocity)) < kStill;
  if (still && away < touching && !reaches(to_vec(ps.mins), to_vec(ps.maxs)))
    ge::gen3::bot_act(hands, game.level_time % kSidleMs < kSidleRightMs ? ge::gen3::botact::kRight
                                                                        : ge::gen3::botact::kLeft);
  return true;
}

RtcwPredict rtcw_campaign_carry_on(const RtcwGame& game, const RtcwCampaign& c, int32_t slot,
                                   int32_t frame_ms, int32_t hit, int32_t runs) {
  const gc::RtcwPlayerState& ps = game.clients[static_cast<size_t>(slot)];
  RtcwPredict out;
  out.end = to_vec(ps.origin);
  if (game.space == nullptr) return out;
  RunWorld w{&game, {}, ps.weapon};
  return rtcw_cast_predict(ps, c.cast_commands[static_cast<size_t>(slot)], runs, frame_ms, hit,
                           run_host(w, c.depths[static_cast<size_t>(slot)]));
}

RtcwPredict rtcw_campaign_swerve(const RtcwGame& game, const RtcwCampaign& c, int32_t slot,
                                 const RtcwHandsOf& of, sh::Vec3f dir, int32_t runs, int32_t run_ms,
                                 int32_t enemy) {
  const gc::RtcwPlayerState& ps = game.clients[static_cast<size_t>(slot)];
  RtcwPredict out;
  out.end = to_vec(ps.origin);
  if (game.space == nullptr) return out;
  RunWorld w{&game, of, ps.weapon};
  const RtcwRunHost host = run_host(w, c.depths[static_cast<size_t>(slot)]);
  return rtcw_cast_predict(ps, host.command(host.ctx, dir, kRtcwRunSpeed), runs, run_ms, enemy,
                           host, &game.ents[static_cast<size_t>(enemy)].r.origin);
}

RtcwSightWorld rtcw_campaign_sight(const RtcwGame& game) {
  RtcwSightWorld w;
  w.ctx = &game;
  w.trace = [](const void* ctx, sh::Vec3f a, sh::Vec3f b, int32_t pass, int32_t mask) {
    const auto& g = *static_cast<const RtcwGame*>(ctx);
    return ge::gen3::space_trace(*g.space, g.ents.data(), a, {}, {}, b, pass, mask);
  };
  w.contents = [](const void* ctx, sh::Vec3f p, int32_t pass) {
    const auto& g = *static_cast<const RtcwGame*>(ctx);
    return ge::gen3::space_point_contents(*g.space, g.ents.data(), p, pass);
  };
  w.joined = [](const void* ctx, sh::Vec3f a, sh::Vec3f b) {
    return rtcw_sees(static_cast<const RtcwGame*>(ctx)->sight, a, b);
  };
  return w;
}

void rtcw_campaign_look_blocked(RtcwGame& game, RtcwCampaign& c, const RtcwCampaignCast& cast,
                                int32_t slot, const RtcwHandsOf& of, const RtcwMoveGoal& goal,
                                bool on_obstacle, std::span<const RtcwWatchBody> bodies,
                                RtcwBlockedEar ear) {
  RtcwBotWorld& bots = c.worlds[static_cast<size_t>(cast.world)];
  if (game.space == nullptr || bots.lib == nullptr) return;
  ge::gen3::BotHands& hands = bots.lib->hands[static_cast<size_t>(slot)];
  const gc::RtcwPlayerState& ps = game.clients[static_cast<size_t>(slot)];
  RunWorld run{&game, of, ps.weapon};
  BlockWorld w{&game, &c, &bots, goal.area, slot, ear};
  w.bodies.bodies = bodies;
  RtcwBlockHost host;
  host.ctx = &w;
  host.run = run_host(run, c.depths[static_cast<size_t>(slot)]);
  host.hits = block_hits;
  host.travel = block_travel;
  host.blocker = block_blocker;
  host.ask = block_ask;
  host.heard = block_heard;
  RtcwBlockNow now;
  now.ps = ps;
  now.cmd = rtcw_cast_command(hands, of);
  now.last_cmd = c.cast_commands[static_cast<size_t>(slot)];
  now.now = game.level_time;
  now.self = slot;
  now.follow = c.thinks[static_cast<size_t>(slot)].follow;
  now.goal_entity = goal.entity;
  now.has_goal = true;
  now.goal = goal.at;
  now.averts = c.dangers[static_cast<size_t>(slot)].on(game.level_time);
  now.danger = c.dangers[static_cast<size_t>(slot)].at;
  sh::Vec3f dir;
  if (!rtcw_cast_blocked(c.blocks[static_cast<size_t>(slot)], c.block_shared, now, host, c.rng,
                         dir))
    return;
  if (on_obstacle) ge::gen3::bot_act(hands, ge::gen3::botact::kJump);
  ge::gen3::bot_move(hands, dir, kRtcwStepAsideSpeed);
  c.drives[static_cast<size_t>(slot)].ideal = ge::gen3::to_angles(dir);
}

bool rtcw_campaign_way_off(RtcwGame& game, RtcwCampaign& c, std::span<const RtcwWatchBody> bodies,
                           int32_t slot, sh::Vec3f& at) {
  return game.space != nullptr && search_aside(game, c, bodies, slot, RtcwAside::kAnywhere, at);
}

bool rtcw_campaign_ask_aside(RtcwGame& game, RtcwCampaign& c, std::span<const RtcwWatchBody> bodies,
                             int32_t entity, RtcwAside to) {
  RtcwBlock& b = c.blocks[static_cast<size_t>(entity)];
  if (game.space == nullptr || !search_aside(game, c, bodies, entity, to, b.aside_at)) return false;
  b.aside_until = game.level_time + kRtcwAsideMs;
  return true;
}

bool rtcw_campaign_first_seen(RtcwCampaign& c, const RtcwCampaignCast& cast, sh::Vec3f from,
                              sh::Vec3f viewer, sh::Vec3f& at) {
  RtcwBotWorld& w = c.worlds[static_cast<size_t>(cast.world)];
  if (w.lib == nullptr || w.routes == nullptr) return false;
  return ge::gen3::bot_first_seen(*w.lib, *w.routes, from, viewer, rtcw_cast_ways(), at);
}

namespace {

bool is_prop(const RtcwSpEntity& e) {
  return e.spawn >= kRtcwSpawnPropsBox32 && e.spawn <= kRtcwSpawnPropsDecorationScale;
}

}  // namespace

bool rtcw_campaign_live_prop(const RtcwGame& game, int32_t entity) {
  if (entity < kRtcwGameClients || entity >= static_cast<int32_t>(game.sp.size())) return false;
  const RtcwSpEntity& e = game.sp[static_cast<size_t>(entity)];
  return is_prop(e) && e.health > 0;
}

RtcwTouchedMover rtcw_campaign_touched_mover(const RtcwGame& game, int32_t entity) {
  const RtcwEnt& e = game.ents[static_cast<size_t>(entity)];
  const RtcwSpEntity& sp = game.sp[static_cast<size_t>(entity)];
  constexpr int32_t kTramLeader = 8;
  RtcwTouchedMover m;
  m.brush = e.s.type == kMoverType && e.s.model > 0;
  m.fixed = sp.spawn == kRtcwSpawnFuncStatic || sp.spawn == kRtcwSpawnFuncButton;
  m.prop = is_prop(sp);
  m.tram = sp.spawn == kRtcwSpawnFuncTramcar && (sp.spawnflags & kTramLeader) != 0;
  m.health = sp.health;
  return m;
}

}  // namespace shooters_edge::server
