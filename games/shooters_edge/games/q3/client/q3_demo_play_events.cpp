// Quake III Arena's recording read into the shared demo state, its events (q3_demo_play.hpp):
// each entity's event heard and shown, the watched player's warnings and announcements, and the
// view handed to the drawing.
//
// ge:summary Quake III Arena's recording: entity events, warnings, announcements and the view
// ge:keywords q3 demo entity-event general-sound announcer warnings own-view
// ge:skill shooter replay
// ge:test tests/shooters_edge_q3_demo_play_test.cpp
#include "shooters_edge/client/view/view_jolt.hpp"
#include "shooters_edge/games/q3/client/q3_demo_play_internal.hpp"
#include "shooters_edge/games/q3/client/q3_heard.hpp"
#include "shooters_edge/games/q3/server/q3_lent_wear.hpp"

namespace shooters_edge::client {

using namespace detail::q3_demo_play;

namespace detail::q3_demo_play {

// Each event's name for the debugging print, by its number (`Q3Event`'s order).
constexpr std::array<std::string_view, size_t(gc::kQ3EventCount)> kEventWords = [] {
  std::array<std::string_view, size_t(gc::kQ3EventCount)> w{};
  const auto name = [&w](gc::Q3Event e, std::string_view word) { w[size_t(e)] = word; };
  name(gc::kQ3EvNone, "nothing");
  name(gc::kQ3EvFootstep, "footstep");
  name(gc::kQ3EvFootstepMetal, "footstep on metal");
  name(gc::kQ3EvFootSplash, "foot splash");
  name(gc::kQ3EvFootWade, "foot wade");
  name(gc::kQ3EvSwim, "swim stroke");
  name(gc::kQ3EvStep4, "step up 4");
  name(gc::kQ3EvStep8, "step up 8");
  name(gc::kQ3EvStep12, "step up 12");
  name(gc::kQ3EvStep16, "step up 16");
  name(gc::kQ3EvFallShort, "short fall");
  name(gc::kQ3EvFallMedium, "medium fall");
  name(gc::kQ3EvFallFar, "far fall");
  name(gc::kQ3EvJumpPad, "jump pad");
  name(gc::kQ3EvJump, "jump");
  name(gc::kQ3EvWaterTouch, "feet in water");
  name(gc::kQ3EvWaterLeave, "feet out of water");
  name(gc::kQ3EvWaterUnder, "head under water");
  name(gc::kQ3EvWaterClear, "head out of water");
  name(gc::kQ3EvItemPickup, "item picked up");
  name(gc::kQ3EvGlobalItemPickup, "item picked up, heard by all");
  name(gc::kQ3EvNoAmmo, "out of ammo");
  name(gc::kQ3EvChangeWeapon, "weapon changed");
  name(gc::kQ3EvFireWeapon, "weapon fired");
  for (int32_t i = 0; i <= 15; ++i) w[size_t(gc::kQ3EvUseItem0) + size_t(i)] = "held item used";
  name(gc::kQ3EvItemRespawn, "item back");
  name(gc::kQ3EvItemPop, "item popped");
  name(gc::kQ3EvPlayerTeleportIn, "teleported in");
  name(gc::kQ3EvPlayerTeleportOut, "teleported out");
  name(gc::kQ3EvGrenadeBounce, "grenade bounced");
  name(gc::kQ3EvGeneralSound, "sound");
  name(gc::kQ3EvGlobalSound, "sound heard by all");
  name(gc::kQ3EvGlobalTeamSound, "team call");
  name(gc::kQ3EvBulletHitFlesh, "bullet hit a body");
  name(gc::kQ3EvBulletHitWall, "bullet hit a wall");
  name(gc::kQ3EvMissileHit, "missile hit a body");
  name(gc::kQ3EvMissileMiss, "missile hit a wall");
  name(gc::kQ3EvMissileMissMetal, "missile hit metal");
  name(gc::kQ3EvRailTrail, "rail");
  name(gc::kQ3EvShotgun, "shotgun blast");
  name(gc::kQ3EvBullet, "bullet");
  name(gc::kQ3EvPain, "pain");
  name(gc::kQ3EvDeath1, "death 1");
  name(gc::kQ3EvDeath2, "death 2");
  name(gc::kQ3EvDeath3, "death 3");
  name(gc::kQ3EvObituary, "obituary");
  name(gc::kQ3EvPowerupQuad, "quad hit");
  name(gc::kQ3EvPowerupBattleSuit, "battle suit hit");
  name(gc::kQ3EvPowerupRegeneration, "regeneration");
  name(gc::kQ3EvGibPlayer, "gibbed");
  name(gc::kQ3EvScorePlum, "score plum");
  name(gc::kQ3EvProximityMineStick, "mine stuck");
  name(gc::kQ3EvProximityMineTrigger, "mine set off");
  name(gc::kQ3EvKamikaze, "kamikaze");
  name(gc::kQ3EvObeliskExplode, "obelisk blown up");
  name(gc::kQ3EvObeliskPain, "obelisk hit");
  name(gc::kQ3EvInvulnerabilityImpact, "invulnerability hit");
  name(gc::kQ3EvJuiced, "juiced");
  name(gc::kQ3EvLightningBolt, "lightning bolt");
  name(gc::kQ3EvDebugLine, "debug line");
  name(gc::kQ3EvStopLoopingSound, "loop stopped");
  name(gc::kQ3EvTaunt, "taunt");
  name(gc::kQ3EvTauntYes, "taunt: yes");
  name(gc::kQ3EvTauntNo, "taunt: no");
  name(gc::kQ3EvTauntFollowMe, "taunt: follow me");
  name(gc::kQ3EvTauntGetFlag, "taunt: get the flag");
  name(gc::kQ3EvTauntGuardBase, "taunt: guard the base");
  name(gc::kQ3EvTauntPatrol, "taunt: patrol");
  return w;
}();

// cg_debugevents: the event's line, `entity <n> event <n> <name>`.
std::string event_line(int32_t entity, int32_t event) {
  const std::string_view word = event >= 0 && event < gc::kQ3EventCount
                                    ? kEventWords[size_t(event)]
                                    : std::string_view("unknown");
  return "entity " + std::to_string(entity) + " event " + std::to_string(event) + " " +
         std::string(word) + "\n";
}

// An event new this frame: its sounds are started. The map's own by the sound list, the
// game's by the event (q3_event_sounds.hpp), a player's voice by the figure.
void take_event(DemoState& s, Play& p, const Happened& h, int32_t time) {
  if (h.event == int32_t(gc::kQ3EvUseItem0) + int32_t(gc::kQ3HoldMedkit) && h.entity >= 0 &&
      h.entity < gc::kQ3MaxEntities)
    p.healed[size_t(h.entity)] = time;
  if (h.event == gc::kQ3EvFireWeapon && h.entity >= 0 && h.entity < gc::kQ3MaxEntities) {
    p.fired[size_t(h.entity)] = time;  // the flash at its muzzle
    if (size_t(h.entity) < kSlots) s.fired[size_t(h.entity)] = s.time;
  }
  // A pickup, for the item's way back (r_respawns): matched to the item gone from the frame.
  if ((h.event == gc::kQ3EvItemPickup || h.event == gc::kQ3EvGlobalItemPickup) && h.parm > 0 &&
      p.picked.size() < kPickedKept)
    p.picked.push_back({h.parm, h.at, time});
  if (const float dip = gc::q3_fall_dip(h.event); h.own && dip != 0) {
    p.landed = time, p.land_dip = dip;  // the watched player's view dips
    knock_landing(s.knocks, p.falling);
  }
  if (p.hosted) return;  // the mod's client game starts its own
  if (q3_play_switches().debug_events) s.prints.push_back({2, event_line(h.entity, h.event)});
  if (!q3_play_switches().footsteps &&
      (h.event == gc::kQ3EvFootstep || h.event == gc::kQ3EvFootstepMetal ||
       h.event == gc::kQ3EvFootSplash || h.event == gc::kQ3EvFootWade || h.event == gc::kQ3EvSwim))
    return;  // steps and strokes not heard
  DemoSound sound;
  sound.entity = h.entity;
  sound.origin = h.at;
  if (h.event ==
      gc::kQ3EvGlobalTeamSound) {  // said on the announcer's line, by the listener's side
    const net::Q3PlayerState& me = p.reader.stream.newest.player;
    const std::string& info = p.reader.stream.game.strings[size_t(net::kQ3CsServerInfo)];
    Q3TeamCallAsk ask;
    ask.call = h.parm;
    ask.team = me.persistant[gc::kQ3PersTeam];
    ask.red_flag = me.powerups[gc::kQ3PowerRedFlag] != 0;
    ask.blue_flag = me.powerups[gc::kQ3PowerBlueFlag] != 0;
    ask.neutral_flag = me.powerups[gc::kQ3PowerNeutralFlag] != 0;
    ask.flags = ge::gen3::packet_number(info_get(info, "g_gametype")) == gc::kQ3GameCaptureTheFlag;
    std::vector<Q3SoundCue> said, now;
    q3_team_call(ask, said);
    q3_speak(p.line, std::move(said), time, now);
    sound.entity = me.client;
    sound.origin = s.eye;
    sound.attenuation = 0.0f;
    for (const Q3SoundCue& cue : now) {
      sound.name = kept_name(cue.name);
      sound.channel = cue.channel;
      s.started.push_back(sound);
    }
    return;
  }
  if (h.event == gc::kQ3EvGeneralSound || h.event == gc::kQ3EvGlobalSound) {
    if (h.parm <= 0 || h.parm >= kQ3NamedSounds) return;
    sound.sound = h.parm;
    // A `*` name is said in a figure's own voice: the entity's when it is a player, else the
    // first player's.
    if (const std::string& named = s.sounds[size_t(h.parm)]; named.starts_with('*')) {
      const size_t speaker = h.entity >= 0 && h.entity < gc::kQ3MaxClients ? size_t(h.entity) : 0;
      sound.sound = 0;
      sound.name = kept_name(q3_voice_file(s.figures[speaker % kSlots], named));
    }
    sound.channel = h.event == gc::kQ3EvGlobalSound ? kQ3ChanAny : kQ3ChanVoice;
    sound.attenuation = h.event == gc::kQ3EvGlobalSound ? 0.0f : 1.0f;
    s.started.push_back(sound);
    return;
  }
  const bool voiced = h.voice >= 0 && h.voice < gc::kQ3MaxClients;
  // A far fall's cry is the last for a while: no cry of pain right after it.
  if (h.event == gc::kQ3EvFallFar && voiced) p.pained[size_t(h.voice)] = time;
  if (h.event == gc::kQ3EvPain && voiced) {  // at most two cries a second
    int32_t& last = p.pained[size_t(h.voice)];
    if (last != 0 && time >= last && time - last < kPainGapMs) return;
    last = time;
  }
  Q3SoundAsk ask;
  ask.event = h.event, ask.parm = h.parm, ask.weapon = h.weapon, ask.quad = h.quad;
  if (p.wear != nullptr && h.weapon > gc::kQ3WeaponNone && h.weapon < gc::kQ3WeaponCount)
    ask.worn = p.wear->arm[size_t(h.weapon)];
  ask.held_beam = h.entity >= 0 && h.entity < gc::kQ3MaxClients && p.firing[size_t(h.entity)];
  // A lent arc or fire is heard over again while it is held, not at each of its shots.
  if (const ge::classic::LentArm* lent = server::q3_lent_arm(p.wear, h.weapon);
      lent != nullptr && h.event == gc::kQ3EvFireWeapon && h.entity >= 0 &&
      h.entity < gc::kQ3MaxClients &&
      (lent->shot == ge::classic::LentShot::arc || lent->shot == ge::classic::LentShot::flame)) {
    constexpr int32_t kRoarMs = 600;
    int32_t& last = p.roared[size_t(h.entity)];
    if (last != 0 && time >= last && time - last < kRoarMs) return;
    last = time;
    ask.held_beam = false;
  }
  // The chance: folded from the moment and the entity, the same on every playing.
  ask.roll = (uint32_t(time) * 2654435761u ^ uint32_t(h.entity) * 40503u ^ uint32_t(h.event)) >> 7;
  std::vector<Q3SoundCue> cues;
  q3_event_cues(ask, cues);
  // Another game's items in the places of Quake III Arena's are taken and come back with its
  // sounds.
  if (p.wear != nullptr && p.wear->items != nullptr &&
      (h.event == gc::kQ3EvItemPickup || h.event == gc::kQ3EvGlobalItemPickup ||
       h.event == gc::kQ3EvItemRespawn))
    for (Q3SoundCue& cue : cues) cue.name = q3_heard_as(cue.name, p.wear->id);
  for (const Q3SoundCue& cue : cues) {
    const bool voice = cue.name.starts_with('*');
    if (voice && !voiced) continue;
    sound.name =
        kept_name(voice ? q3_voice_file(s.figures[size_t(h.voice) % kSlots], cue.name) : cue.name);
    sound.channel = cue.channel;
    sound.entity = cue.from == Q3CueFrom::place ? 0 : h.entity;
    sound.attenuation = cue.from == Q3CueFrom::listener ? 0.0f : 1.0f;
    s.started.push_back(sound);
  }
}

// A level's speaker that sounds by itself (its `client` the spread, its `frame` the wait, both
// in tenths of a second; `event_parm` the sound): its sound again once the wait is up, the next
// wait spread either way by a chance folded from the moment and the speaker.
void speak(DemoState& s, Play& p, const net::Q3EntityState& e, const ge::shooter::Vec3f& at,
           int32_t time) {
  if (e.client == 0 || e.number < 0 || e.number >= gc::kQ3MaxEntities) return;
  constexpr int32_t kTenthMs = 100;
  int32_t& next = p.speaker_next[size_t(e.number)];
  const int32_t longest = (e.frame + std::abs(e.client)) * kTenthMs;
  if (next > time + longest) next = 0;  // the clock ran back: heard at once
  if (time < next) return;
  if (e.event_parm > 0 && e.event_parm < kQ3NamedSounds) {
    DemoSound sound;
    sound.entity = e.number;
    sound.origin = at;
    sound.sound = e.event_parm;
    sound.channel = kQ3ChanItem;
    s.started.push_back(sound);
  }
  const uint32_t roll = (uint32_t(time) * 2654435761u ^ uint32_t(e.number) * 40503u) >> 8;
  const double spread = double(roll % 2001u) / 1000.0 - 1.0;  // -1..1
  next = time + e.frame * kTenthMs + int32_t(double(e.client * kTenthMs) * spread);
}

// The watched player's own warnings: a click when the ammunition runs low or out (not when it
// comes back), and a beep at each of the last five whole seconds of every power held.
void warn(DemoState& s, Play& p, const gc::Q3PlayerState& me, int32_t time) {
  constexpr int32_t kBeepsMs = 5000;
  const int32_t before = std::exchange(p.warned_at, time);
  const int32_t was = p.ammo_warning;
  p.ammo_warning = hud::q3_ammo_warning(me);
  if (p.hosted || before < 0) return;  // the mod's client game warns for itself
  DemoSound sound;
  sound.entity = me.client;
  sound.origin = {me.origin[0], me.origin[1], me.origin[2]};
  sound.attenuation = 0.0f;
  if (p.ammo_warning != 0 && p.ammo_warning != was) {
    sound.name = kept_name("weapons/noammo.wav");
    sound.channel = kQ3ChanLocal;
    s.started.push_back(sound);
  }
  for (const int32_t ends : me.powerups) {
    if (ends <= time || ends - time >= kBeepsMs || (ends - time) / 1000 == (ends - before) / 1000)
      continue;
    sound.name = kept_name("items/wearoff.wav");
    sound.channel = kQ3ChanItem;
    s.started.push_back(sound);
  }
}

// What the announcer says of the watched player this frame (q3_announcer.hpp), heard at their
// own head. A frame that watches someone new only notes how they stand.
void announce(DemoState& s, Play& p, const gc::Q3PlayerState& me, int32_t time) {
  Q3AnnounceAsk ask;
  for (size_t i = 0; i < ask.now.counts.size() && i < std::size(me.persistant); i++)
    ask.now.counts[i] = me.persistant[i];
  ask.now.flag = me.powerups[gc::kQ3PowerRedFlag] != 0 || me.powerups[gc::kQ3PowerBlueFlag] != 0 ||
                 me.powerups[gc::kQ3PowerNeutralFlag] != 0;
  ask.before = p.stood;
  const bool known = p.stood_for == me.client;
  p.stood = ask.now;
  p.stood_for = me.client;
  const std::vector<std::string>& words = p.reader.stream.game.strings;
  std::vector<Q3SoundCue> cues;
  q3_count_down(ge::gen3::packet_number(words[size_t(kQ3CsWarmUp)]), time, p.count_down, cues);
  const std::string& info = words[size_t(net::kQ3CsServerInfo)];
  const int32_t game_type = ge::gen3::packet_number(info_get(info, "g_gametype"));
  ask.teams = game_type >= gc::kQ3GameTeam;
  ask.flags = game_type >= gc::kQ3GameCaptureTheFlag;
  ask.warm_up = ge::gen3::packet_number(words[size_t(kQ3CsWarmUp)]) != 0;
  ask.ending = s.intermission;
  ask.played_ms = time - ge::gen3::packet_number(words[size_t(kQ3CsLevelStart)]);
  ask.time_limit = ge::gen3::packet_number(info_get(info, "timelimit"));
  ask.frag_limit = ge::gen3::packet_number(info_get(info, "fraglimit"));
  ask.top_score = ge::gen3::packet_number(words[size_t(kQ3CsScores1)]);
  if (known) q3_announce(ask, p.announced, cues);
  // The hit marker's count: the player's own row of hits, up by one a hit on an enemy (down for one
  // on a teammate). A mod's own client game may keep another number there: none told.
  const auto hits = [](const auto& stood) { return stood.counts[size_t(gc::kQ3PersHits)]; };
  if (known && !p.hosted && hits(ask.now) > hits(ask.before))
    s.hits += hits(ask.now) - hits(ask.before);
  std::vector<Q3SoundCue> fresh = std::move(cues);
  cues.clear();
  q3_speak(p.line, std::move(fresh), time, cues);
  if (p.hosted) return;  // the mod's client game speaks for itself
  DemoSound sound;
  sound.entity = me.client;
  sound.origin = {me.origin[0], me.origin[1], me.origin[2]};
  sound.attenuation = 0.0f;
  for (const Q3SoundCue& cue : cues) {
    sound.name = kept_name(cue.name);
    sound.channel = cue.channel;
    s.started.push_back(sound);
  }
}

// The watched player's own events: the state keeps the last two the move made, counted, and
// one put on it from outside; each is heard once.
void take_own_events(DemoState& s, Play& p, const gc::Q3PlayerState& me, int32_t time) {
  Happened h;
  h.entity = me.client;
  h.voice = me.client;
  h.own = true;
  h.weapon = me.weapon;
  h.quad = me.powerups[gc::kQ3PowerQuad] != 0;
  h.at = {me.origin[0], me.origin[1], me.origin[2]};
  if (me.external_event != 0 && me.external_event != p.own_outside) {
    h.event = me.external_event & ~gc::kQ3EventBits;
    h.parm = me.external_event_parm;
    take_event(s, p, h, time);
  }
  p.own_outside = me.external_event;
  ge::gen3::own_events_answered(p.own, me, gc::kQ3EventBits, [&](int32_t event, int32_t parm) {
    h.event = event;
    h.parm = parm;
    take_event(s, p, h, time);
  });
}

// The frame for the game's own HUD: the player's state and the match's words as they stand.
std::shared_ptr<Q3DemoView> own_view(const Play& p) {
  const net::Q3ServerStream& stream = p.reader.stream;
  auto view = std::make_shared<Q3DemoView>();
  view->scores = p.scores;
  view->red_score = p.team_scores[0];
  view->blue_score = p.team_scores[1];
  view->killer = p.killer;
  view->team_said = p.team_said;
  view->team_lines = p.team_lines;
  view->mates = p.mates;
  view->killed_at = p.killed_at;
  const std::vector<std::string>& words = stream.game.strings;
  const auto number = [&](int index) { return ge::gen3::packet_number(words[size_t(index)]); };
  const std::string& info = words[size_t(net::kQ3CsServerInfo)];
  view->stream = &stream;
  view->player = net::q3_player_of(stream);
  view->server_time = stream.newest.server_time;
  view->snapshot_message = stream.newest.message;
  view->server_commands = stream.command_sequence;
  view->held_back = (stream.newest.flags & ge::gen3::kSnapRateDelayed) != 0;
  view->game_type = ge::gen3::packet_number(info_get(info, "g_gametype"));
  view->frag_limit = ge::gen3::packet_number(info_get(info, "fraglimit"));
  view->capture_limit = ge::gen3::packet_number(info_get(info, "capturelimit"));
  if (!words[size_t(kQ3CsScores1)].empty()) view->leader = number(kQ3CsScores1);
  if (!words[size_t(kQ3CsScores2)].empty()) view->runner_up = number(kQ3CsScores2);
  view->level_start = number(kQ3CsLevelStart);
  view->warm_up = number(kQ3CsWarmUp);
  view->vote_since = number(kQ3CsVoteTime);
  view->vote_yes = number(kQ3CsVoteYes);
  view->vote_no = number(kQ3CsVoteNo);
  view->vote_text = words[size_t(kQ3CsVoteText)];
  view->motd = words[size_t(kQ3CsMotd)];
  view->places.assign(size_t(kQ3LocationsMost), std::string());
  for (size_t i = 1; i < size_t(kQ3LocationsMost); ++i)
    view->places[i] = words[size_t(kQ3CsLocations) + i];
  view->fights = p.fights;
  view->level_shot = p.level_shot;
  if (const int side = own_vote_side(stream.game); side >= 0) {
    view->team_vote_since = number(kQ3CsTeamVoteTime + side);
    view->team_vote_yes = number(kQ3CsTeamVoteYes + side);
    view->team_vote_no = number(kQ3CsTeamVoteNo + side);
    view->team_vote_text = words[size_t(kQ3CsTeamVoteText) + size_t(side)];
  }
  view->material_swaps = words[size_t(kQ3CsShaderState)] + p.said_swaps;
  // The flags' states are two digits, red's then blue's.
  const std::string& flags = words[size_t(kQ3CsFlagStatus)];
  if (flags.size() >= 2) {
    view->red_flag = flags[0] - '0';
    view->blue_flag = flags[1] - '0';
  }
  for (size_t c = 0; c < view->cards.size(); c++) {
    const std::string& who = words[size_t(kQ3CsPlayers) + c];
    if (who.empty()) continue;
    Q3PlayerCard& card = view->cards[c];
    card.team = ge::gen3::packet_number(info_get(who, "t"));
    card.bot_skill = ge::gen3::packet_number(info_get(who, "skill"));
    card.handicap = ge::gen3::packet_number(info_get(who, "hc"));
    card.wins = ge::gen3::packet_number(info_get(who, "w"));
    card.losses = ge::gen3::packet_number(info_get(who, "l"));
  }
  return view;
}

// The view's motion on the watched player at `time` (games/q3/defs/q3_view.hpp), its view at
// `angles`.
gc::Q3ViewMotion motion_of(const Play& p, const gc::Q3PlayerState& me, ge::shooter::Vec3f angles,
                           int32_t time) {
  gc::Q3ViewIn in;
  in.velocity = {me.velocity[0], me.velocity[1], me.velocity[2]};
  in.view_angles = angles;
  in.bob_cycle = me.bob_cycle;
  in.crouched = (me.move_flags & gc::kQ3MfDucked) != 0;
  in.dead = me.stats[gc::kQ3StatHealth] <= 0;
  in.dead_yaw = float(me.stats[gc::kQ3StatDeadYaw]);
  if (!(view_jolt_strength() > 0)) in.blow = p.blow;  // v_jolt tips the head in its place
  in.now_ms = time;
  return gc::q3_view_motion(in, q3_view_feel());
}

// Where a bullet left `shooter`'s weapon, as its tracer is drawn from: 14 units ahead of the
// eye (the watched player's own state, another's entity crouched or standing). False when the
// shooter is not in the snapshot.
bool muzzle_of(const net::Q3ServerStream& stream, const net::Q3Snapshot& snap, int32_t shooter,
               ge::shooter::Vec3f& out) {
  const net::Q3PlayerState& me = snap.player;
  if (shooter == me.client) {
    const ge::shooter::Vec3f eye = {me.origin[0], me.origin[1],
                                    me.origin[2] + float(me.view_height)};
    const ge::shooter::Vec3f view = {me.view_angles[0], me.view_angles[1], me.view_angles[2]};
    out = ge::shooter::mad(eye, kMuzzleAhead, ge::shooter::angle_vectors(view).forward);
    return true;
  }
  for (int i = 0; i < snap.entity_count; i++) {
    const net::Q3EntityState& e = stream.entity(snap, i);
    if (e.number != shooter) continue;
    const int32_t legs = e.legs_anim & ~gc::kQ3AnimToggle;
    const bool low = legs == gc::kQ3LegsWalkCrouched || legs == gc::kQ3LegsIdleCrouched;
    ge::shooter::Vec3f eye = {e.pos.base[0], e.pos.base[1], e.pos.base[2]};
    eye.z += low ? kCrouchedEye : kStandingEye;
    const ge::shooter::Vec3f view = {e.apos.base[0], e.apos.base[1], e.apos.base[2]};
    out = ge::shooter::mad(eye, kMuzzleAhead, ge::shooter::angle_vectors(view).forward);
    return true;
  }
  return false;
}

}  // namespace detail::q3_demo_play

}  // namespace shooters_edge::client
