// RETURN TO CASTLE WOLFENSTEIN'S CAMPAIGN STEP: the single player half of a level's frame, run
// over the game's state (rtcw_game.hpp) after the level's time has advanced and before the
// entities think.
//
// - **The start** (`rtcw_campaign_start`): every scripted entity's block from the map's entity
//   script and the player's block from the cast script become scripts, each entity action read
//   once into its command (rtcw_script_entity.hpp) with its names found; every character is set
//   up from its spawner and its block (rtcw_cast.hpp) and queued to join (rtcw_cast_join.hpp);
//   the level's secrets and treasure are counted; then every scripted entity gets its `spawn`
//   event, in entity number order, at the level's time. The level's two bot maps, when given, are
//   read with a bot library over each; each character moves over its box's.
// - **A frame** (`rtcw_campaign_frame`): the mission's play time ages and its leaving mark moves
//   on; the sight pass runs over the player and the joined characters in the entity space
//   (rtcw_cast_watch.hpp: its script events go to the scripts at once, a friend's alarm changes
//   the mood); the player's script runs on; each awake living joined character thinks
//   (rtcw_campaign_think.hpp): in query it does only that, taking up the fight when it ends in
//   combat; else, unless it is paused, it does what it is at (rest, chase, fight:
//   rtcw_campaign_fight.hpp), looking out as part of it, what it turns to starting on the next
//   frame; then its script runs on, which may hold it in its place or send it back there
//   (rtcw_campaign_orders.hpp); then each scripted entity's script, in number order: each keeps
//   what its run stood at as the frame began, carries on a move under way, and runs on
//   (rtcw_script_run.hpp). Nothing runs while the mission's figures are on the screen. An event
//   that runs to its end at once (most `spawn` events) puts the run back as it was, flags and all,
//   so a move it started beside the script goes on as the entity's path alone, with nothing waiting
//   on its arrival. Last, the characters due join: each is seated in its client slot
//   (`rtcw_cast_seat`), its script made, and, unless it waits asleep, sent `spawn`.
// - **After a client's move** (`rtcw_campaign_moved`, called by the game after each single player
//   move, the player's and each character's): rtcw_cast_block.hpp's after-move half; the brush
//   movers a character is to use are left in `uses` for the game to use and clear.
// - **The player's orders** (`rtcw_campaign_used`, when the player uses a character) and the
//   doorways characters stand in (`rtcw_campaign_at_door`): rtcw_campaign_company.hpp and
//   rtcw_campaign_doorway.hpp.
// - **What characters hear** (`rtcw_campaign_bullet`, `rtcw_campaign_noise`, called by the game
//   when a bullet flies and a noise is made; `rtcw_campaign_fired`, when a client fires):
//   rtcw_cast_hear.hpp over the joined characters, whose look-out then has them look into it
//   (rtcw_campaign_think.hpp).
// - **What characters run from** (rtcw_campaign_danger.hpp): once everyone has looked, the weapons
//   in others' hands and fire on themselves; and the missiles under way, which the game reports
//   each frame (`rtcw_campaign_missile`).
// - **Hurt and killed** (rtcw_campaign_harm.hpp): the game tells each hit that hurt and each that
//   left no health (`rtcw_campaign_hurt`, `rtcw_campaign_died`); the fallen neither think nor act.
// - **The characters' commands**: last, every awake living joined character turns its view
//   towards where it wants to look and makes its client's command (rtcw_cast_hands.hpp), left in
//   `cast_commands` for the game's move to run, from the hands its move left (its stride and the
//   pace its chase slowed to, its view locked where a way set it).
// - **The scripts' commands** (rtcw_campaign_host.hpp lists those it does): any other finishes at
//   once and is counted in `waiting` until the step that does it lands (cameras, saves).
// - **Bodies**: each character wears its skin's figure as it joins (`game.anims`, whose files the
//   game hands in before the start), and the campaign plays its events on it.
//
// ge:summary Return to Castle Wolfenstein's campaign step over the game: scripts started and run
// ge:keywords rtcw campaign campaign-frame rtcw_campaign_frame rtcw_campaign_start level-script
// ge:keywords gotomarker trigger missionsuccess missionfailed spawn-event script-frame cast-join
// ge:keywords sight-pass gotocast followcast bullet-impact audible-event
// ge:skill shooter
// ge:test tests/rtcw_campaign_frame_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "core/prng.hpp"
#include "gen3/aas_cache.hpp"
#include "gen3/bot_spots.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_arms.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_block.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_cover.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_danger.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_fight.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_hands.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_harm.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_hear.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_idle.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_join.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_mood.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_move.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_pain.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_watch.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_passage.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_script.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_script_entity.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_script_run.hpp"

namespace shooters_edge::server {

// One script and what the campaign keeps beside it.
struct RtcwCampaignScript {
  RtcwScript script;
  int32_t number = -1;  // its entity (the player: slot 0)
  // An entity script's commands, one per action, in order; `first[e]` is event e's first.
  std::vector<RtcwEntityCommand> commands;
  std::vector<int32_t> first;
  int32_t plays_on = -1;  // its command whose clip goes on beside the script
};

// What a joined character's hands keep between frames.
struct RtcwCastDrive {
  ge::shooter::Vec3f view, ideal;  // where it looks, where it wants to
  RtcwPace pace;
  ge::gen3::BotHands hands;
};

// One character of the level, from its spawner to its slot.
struct RtcwCampaignCast {
  int32_t spawner = -1;     // the spawner's entity number
  int32_t slot = -1;        // its client slot once joined
  int32_t script = -1;      // its script once joined (none: no block)
  std::string name;         // its `ainame`
  std::string target_name;  // its spawner's, which it keeps
  std::string target;       // what it uses as it dies
  RtcwCastSetup setup;
  RtcwScriptRead read;  // its block in the cast script
  int32_t world = 0;    // its bot map: 0 the small box's, 1 the large box's
  int32_t guest = 0;    // the older game's monster it stands as (rtcw_worn_casts.hpp); 0: itself
  float harm = 1;       // and what each of that one's hits is worth, times its own points
};

// The level's two bot maps' bytes (`maps/<map>_b0.aas`, `_b1.aas`): the small box's and the
// large box's. Either may be empty: its characters then stand where they are.
struct RtcwBotMaps {
  std::span<const uint8_t> small, large;
};
// Their route caches' bytes (`maps/<map>_b0.rcd`, `_b1.rcd`), whose area sight finds the first
// point of a route a character sees; empty or not made for its bot map, that look is not taken.
struct RtcwRouteCaches {
  std::span<const uint8_t> small, large;
};

// A bot map read, the bot library over it and its route cache.
struct RtcwBotWorld {
  std::unique_ptr<ge::gen3::Aas> aas;
  std::unique_ptr<ge::gen3::BotLib> lib;
  std::unique_ptr<ge::gen3::AasCache> routes;  // none when not given or not made for it
  ge::gen3::BotHideWork hide;                  // the searches' buffers
  ge::gen3::BotAttackWork attack;
};

// A brush mover a character's move touched, for the game to use as the character (doors open).
struct RtcwUse {
  int32_t entity = 0;
  int32_t user = 0;  // the character's slot
};

// A thing a script's `alertentity` names, for the game to use with nobody using it.
struct RtcwAlert {
  int32_t entity = 0;
  bool by_cast = false;  // a character's script asked: only some kinds of things answer those
};

// A `trigger` event a thing of the map sends the script of the character, or the `player`, named.
struct RtcwCastCall {
  std::string name, event;
};

// What befell a thing of the map (hurt, broken), for its own script to hear.
struct RtcwThingCall {
  int32_t entity = 0;
  RtcwEntityEvent event = RtcwEntityEvent::kPain;
  std::string params;
};

// What a multiplayer map's script asked of the match (rtcw_match_script.hpp does it).
struct RtcwMatchOrder {
  RtcwEntityAction op = RtcwEntityAction::kAnnounce;
  int32_t entity = 0;              // whose script asked
  std::vector<std::string> words;  // what followed the command
};

// A weapon a dying character let go of, for the game to put in the world.
struct RtcwDrop {
  int32_t slot = 0;  // whose, lying where it fell
  int32_t weapon = 0;
};

// A blow a monster's own move landed on its enemy, for the game to harm it with; or a blast: with a
// `reach` it harms everyone else in sight of `at` within it, less with distance.
struct RtcwStrike {
  int32_t slot = 0;    // whose
  int32_t target = 0;  // -1: a blast's
  int32_t damage = 0;
  float reach = 0;
  int32_t cause = gc::kRtcwDeathGauntlet;
  ge::shooter::Vec3f way;         // the way it drives the body (zero: it does not)
  ge::shooter::Vec3f at, normal;  // where it struck, for the blood
  ge::shooter::Vec3f thrown;      // the speed it gives the body besides
};

// What a character does by a monster's attack (rtcw_campaign_blows.hpp).
struct RtcwOwnMove {
  gc::RtcwCastAttack move = gc::RtcwCastAttack::kNone;
  int32_t struck = 0;   // its blows so far
  int32_t act = 0;      // which of his Heinrich does
  bool landed = false;  // from its leap
};

// How a warrior zombie holds its shield (rtcw_campaign_guard.hpp): rounds hit it; two in three
// glance off; it is not harmed at all and every round glances off.
enum class RtcwGuard : uint8_t { kNone, kMost, kWhole };

// What the level keeps of Heinrich (rtcw_campaign_heinrich.hpp; times are ms of level time).
struct RtcwHeinrich {
  int32_t stomped_at = 0;
  int32_t taunted_at = 0;
  int32_t raised_at = 0;
  int32_t kills_at = 0;        // dying, he kills the warriors still up again from then on
  int32_t to_raise = 0;        // the warriors his gesture is still to raise
  bool spirits_loose = false;  // the level's spirit spawners (`func_bats`, flag 4) are to run
};

// Its cry as it attacks.
struct RtcwCry {
  int32_t next_at = 0;  // ms: not before
  bool due = false;     // it fired
};

// A character held where it stands by its script's `wait`.
struct RtcwHold {
  int32_t still_until = 0;  // ms: it does not move through this time
  int32_t back_until = 0;   // ms: it goes back to its place through this time
  bool goes_back = false;   // this frame it does
  ge::shooter::Vec3f at;    // its place
};

// What a character keeps of the grenades it throws and kicks back (times are ms of level time).
struct RtcwToss {
  int32_t flushed_at = 0;  // it last set about flushing its enemy out, or may from 3 s later
  int32_t throws = 0;      // the grenade it takes in hand to throw, 0 while it looks for a throw
  int32_t grenade = -1;    // the entity it went to kick back
  int32_t bursts = 0;      // when that one does
  bool foot_back = false;  // it is about to kick
  bool kicked = false;
};

// What a character's body plays by its script, and its pain (rtcw_campaign_anims.hpp; ms of level
// time).
struct RtcwActing {
  int32_t clip_until = 0;       // its script's last clip is over then
  int32_t clip = -1;            // that clip
  int32_t view_until = 0;       // while the clip has its legs, it looks along `view`
  int32_t view_held_until = 0;  // its view does not turn at all through
  ge::shooter::Vec3f view;
  RtcwPain pain;
};

// What scripts switch on a client (rtcw_campaign_scene.hpp).
struct RtcwMarks {
  bool unharmed = false;    // blows take nothing from it: the game asks
  bool not_target = false;  // no one sees or hears it
  bool steady = false;      // a blow does not drive it: the game asks
  bool zooming = false;
  bool routed = false;  // it walks straight at markers
  bool parachute = false;
};

// Whom a character follows (rtcw_campaign_company.hpp).
struct RtcwCompany {
  int32_t leader = -1;            // a client's slot
  int32_t asked_at = kRtcwNever;  // ms: the player last gave it an order
};

// A guest's duck from a shot, named as Quake II's shared code names it (its `Q2Ducking`; seconds of
// level time).
struct RtcwGuestDuck {
  int32_t duck_frame = -1;  // the duck's frame; -1: it does not duck
  bool duck_fresh = false;  // not played yet: a held one is shown again, still
  bool duck_shoot = false;  // it fires from down there
  bool ducked = false;      // it is down
  double duck_hold = 0;     // it stays low until
};

// The older game's monster a character stands as (rtcw_campaign_guest.hpp; ms of level time).
struct RtcwGuestNow {
  // The attack in hand, named as the older games' shared code names it (rtcw_guest_acts.hpp); its
  // times are seconds of level time.
  int32_t attack = -1;      // which; -1: none
  int32_t burst_frame = 0;  // the step it is at
  int32_t loops = 0;        // how many it has been round again; a shambler's claw
  bool aimed = false;       // `aim_at` is taken
  bool struck = false;      // a blow of it struck
  bool leapt = false;       // it is in the air
  double fire_at = 0, burst_until = 0, busy_until = 0;
  double attack_finished = 0;  // it does not shoot again before
  ge::shooter::Vec3f aim_at;

  int32_t guest = 0;       // which (rtcw_worn_casts.hpp); 0: it is itself
  int32_t thought_at = 0;  // ms: the last tenth of its attack
  int32_t asked_at = 0;    // it last asked itself whether to attack
  int32_t feels_at = 0;    // it does not cry out again before
  float strides = 0;       // it goes at him this fast, units a second
  // The run of frames it is in the middle of, an attack's or a flinch's; `last` under 0: none.
  int32_t run_first = 0, run_last = -1, run_frame = 0;
  int32_t held = -1;     // the frame it holds while its shots go
  int32_t posed_at = 0;  // ms: the frame was last changed
  int32_t falls = 0;     // which of its deaths it dies
  bool bursts = false;   // it came apart, `fell_by` how hard by its game's own measure
  int32_t fell_by = 0;
  float gait = 0;  // ms into its walk, run or stand
  // What each of its hits is worth, times its own points (rtcw_cast_might.hpp), and the part of a
  // point the last ones left over.
  float harm = 1, harm_left = 0;
  RtcwGuestDuck duck;
};

// What a guest let go, for the game to do after each frame. The lines of one shot come one after
// another.
struct RtcwGuestShot {
  enum class What : uint8_t { kRound, kRail, kStroke, kTongue, kSent };
  What what = What::kRound;
  int32_t slot = 0;
  int32_t attack = 0;            // kSent: which sent it
  int32_t damage = 0;            // a line's
  float reach = 0;               // a line's; 0: as far as a round goes
  ge::shooter::Vec3f from, way;  // kTongue: `way` is where it ends
};

// The door a character waits for (rtcw_campaign_doorway.hpp).
struct RtcwDoorway {
  int32_t marker = -1, door = -1;             // entities: where it waits, and for what
  int32_t asked_at = kRtcwNever;              // ms: it was last sent there
  RtcwCastFunc resume = RtcwCastFunc::kIdle;  // what it takes up again
};

// An entity that bars routes, and the areas it does in each bot map (rtcw_campaign_barred.hpp).
struct RtcwBarred {
  int32_t entity = 0;
  std::array<std::vector<int32_t>, 2> areas;
};

// What scripts left the game to pass on, which it clears once it has.
struct RtcwScene {
  struct Loop {
    int32_t entity = 0;
    std::string sound;  // it makes over and over; empty: none any more
  };
  struct Setting {
    std::string name, value;
  };
  // `entity` hangs on the point `tag` of `on`'s model from now on.
  struct Hanging {
    int32_t entity = 0, on = 0;
    std::string tag;
  };
  std::vector<Loop> loops;
  std::vector<Hanging> hangings;
  std::vector<std::string> words;  // sent to every client, in order
  std::vector<std::string> music;  // the tracks to follow the one playing: the last counts
  std::vector<Setting> settings;
  std::string fade;    // the screen's fade to be set (rtcw_passage.hpp); empty: none new
  bool stats = false;  // the mission's figures are to be sent anew
};

struct RtcwCampaign {
  RtcwMission mission;
  std::vector<RtcwCampaignScript> scripts;      // the entities' (by number), then the casts'
  std::vector<int32_t> script_of;               // by entity number: its script, -1 for none
  std::vector<int32_t> number_of;               // by the level's entity index: its number
  int32_t entity_scripts = 0;                   // the first scripts are the entities'
  RtcwLeaveNow leave = RtcwLeaveNow::kNothing;  // what the last frame's mission tick said
  // The level has not begun: its characters join, and nothing else goes on (rtcw_opening.hpp).
  bool gathering = false;
  bool warriors_sink = false;  // dead warrior zombies sink away: the last level raises many
  std::string track;           // the music the clients were last told to play; empty: the map's own
  RtcwLuggage carried;  // what the player takes to the next level, once this one is being left
  int32_t waiting = 0;  // commands finished at once, their step not in yet
  std::vector<std::string> faults;  // scripts that could not go on
  size_t faults_told = 0;           // of those, how many the host's console has been told
  ge::core::Rng rng = ge::core::make_rng(1);
  std::vector<RtcwCampaignCast> casts;             // in spawn order
  std::vector<int32_t> cast_of;                    // by spawner number: its cast, -1 for none
  std::array<int32_t, kRtcwWatchSlots> cast_in{};  // by client slot: its cast, -1 for none
  // By client slot, how deep in water its last move left it: 1 the feet, 2 the middle, 3 the eyes.
  std::array<int32_t, kRtcwWatchSlots> depths{};
  RtcwCastQueue queue;
  std::array<RtcwWatchMind, kRtcwWatchSlots> minds{};
  RtcwWatchCursor watch;
  std::array<RtcwMood, kRtcwWatchSlots> moods{};
  std::array<bool, kRtcwWatchSlots> denied{};  // the slot's script denied the last action asked
  std::array<RtcwCastDrive, kRtcwWatchSlots> drives{};
  std::array<RtcwCastThink, kRtcwWatchSlots> thinks{};
  std::array<RtcwCastMove, kRtcwWatchSlots> moves{};
  std::array<RtcwBotWorld, 2> worlds;
  std::array<RtcwBlock, kRtcwWatchSlots> blocks{};
  std::array<RtcwIdle, kRtcwWatchSlots> idles{};
  std::array<RtcwHearing, kRtcwWatchSlots> hearings{};
  std::array<RtcwArms, kRtcwWatchSlots> arms{};
  std::array<RtcwFight, kRtcwWatchSlots> fights{};
  std::array<RtcwHold, kRtcwWatchSlots> holds{};
  std::array<RtcwCover, kRtcwWatchSlots> covers{};
  std::array<RtcwDanger, kRtcwWatchSlots> dangers{};
  std::array<RtcwLife, kRtcwWatchSlots> lives{};
  std::array<RtcwToss, kRtcwWatchSlots> tosses{};
  std::array<RtcwActing, kRtcwWatchSlots> acting{};
  std::array<int32_t, kRtcwWatchSlots> dodged_at{};  // ms: it last rolled, or looked whether to
  std::array<bool, kRtcwWatchSlots> waking{};        // woken, and waiting for room to appear
  std::array<RtcwOwnMove, kRtcwWatchSlots> own_moves{};
  std::array<RtcwGuard, kRtcwWatchSlots> guards{};  // the game asks it of a body it would harm
  std::array<RtcwCry, kRtcwWatchSlots> cries{};
  std::array<RtcwMarks, kRtcwWatchSlots> marks{};
  std::array<RtcwCompany, kRtcwWatchSlots> company{};
  std::array<RtcwDoorway, kRtcwWatchSlots> doorways{};
  std::array<bool, kRtcwWatchSlots> dismounting{};  // leaving the mounted gun it holds
  std::array<RtcwGuestNow, kRtcwWatchSlots> guests{};
  RtcwHeinrich heinrich;
  int32_t spirits_at = kRtcwNever;  // ms: a zombie last had spirits out
  int32_t guarded_at = kRtcwNever;  // ms: a warrior last raised its shield, or thought of it
  int32_t flushed_at = 0;           // ms: anyone last set about flushing an enemy out
  int32_t kicked_at = 0;            // ms: anyone last went for a grenade, or gave one up
  int32_t spot_asked_at = 0;        // ms: one character a frame looks for a spot to attack from
  RtcwBlockShared block_shared;
  int32_t player_buttons = 0;  // of the player's last command: the game leaves them here
  // Each joined character's command this frame, by client slot, for the game's move to run;
  // `cast_fresh` marks the slots given one this frame. The game leaves the player's last command
  // in the first, for characters to see where it is going.
  std::array<gc::RtcwCommand, kRtcwGameClients> cast_commands{};
  std::array<bool, kRtcwGameClients> cast_fresh{};
  // What characters' moves and deaths left to use; the game uses and clears them.
  std::vector<RtcwUse> uses;
  std::vector<RtcwAlert> alerts;
  std::vector<int32_t> presses;        // slots whose use key goes down; the game clears them
  std::vector<RtcwCastCall> calls;     // the game adds them; the frame runs them
  std::vector<RtcwThingCall> things;   // so too
  std::vector<RtcwMatchOrder> orders;  // multiplayer: the match does them and clears them
  std::vector<RtcwDrop> drops;         // the game puts them in the world and clears them
  std::vector<int32_t> bursts;         // bodies' slots the game bursts now, and clears
  RtcwScene scene;
  std::vector<RtcwStrike> strikes;  // the game harms with them after each frame and clears them
  std::vector<RtcwGuestShot> guest_shots;  // so too
  std::vector<RtcwBarred> barred;
};

// The level's scripts set up from its spawned entities (`level`, already in `game.sp`) and its two
// script files, and every scripted entity sent its `spawn` event. `guests`: the older game whose
// monsters stand in for the enemies ("q1", "q2"; empty: none); `guests_match`: each as hard as the
// one whose place it takes, else by its own numbers.
void rtcw_campaign_start(RtcwGame& game, RtcwCampaign& campaign, const RtcwSpLevel& level,
                         const RtcwScriptFile& entity_file, const RtcwScriptFile& cast_file,
                         const RtcwBotMaps& maps = {}, const RtcwRouteCaches& routes = {},
                         std::string_view guests = {}, bool guests_match = true);

// The player has come in: his script is sent `spawn`, which runs at once, while the level gathers.
void rtcw_campaign_player_spawns(RtcwGame& game, RtcwCampaign& campaign);

// The player's script sent `playerstart`, which it first runs in the next frame: a save made in
// between has it still to come.
void rtcw_campaign_player_starts(const RtcwGame& game, RtcwCampaign& campaign);

// One frame of the campaign at `game.level_time`.
// `steps`: where each step a match's scripts come to is written, a line each (null: nowhere).
void rtcw_campaign_frame(RtcwGame& game, RtcwCampaign& campaign, std::string* steps = nullptr);

// After the move of the client in `slot` (the player or a character) touched `touched` (its
// move's touches): touched characters see it and may make way, touched brush movers it is to
// use go into `uses`. Single player only.
void rtcw_campaign_moved(RtcwGame& game, RtcwCampaign& campaign, int32_t slot,
                         std::span<const int32_t> touched);

// The player in `by` used the character in `slot`: an order (rtcw_campaign_company.hpp).
void rtcw_campaign_used(RtcwGame& game, RtcwCampaign& campaign, int32_t slot, int32_t by);

// A bullet `from` fired from `start` struck or ended at `end`: the characters who hear it
// (rtcw_cast_hear.hpp) and whose script does not deny `bulletimpact` will look into it.
struct RtcwShot {
  int32_t from = 0;
  ge::shooter::Vec3f start, end;
};
void rtcw_campaign_bullet(RtcwGame& game, RtcwCampaign& campaign, const RtcwShot& shot);

// A noise of `range` that `from` made at `at` (a footstep, a door, a blast): the characters who
// hear it will look into it. A source marked not to be targeted makes none.
struct RtcwNoise {
  int32_t from = 0;
  ge::shooter::Vec3f at;
  float range = 0;
  bool not_target = false;
};
void rtcw_campaign_noise(RtcwGame& game, RtcwCampaign& campaign, const RtcwNoise& noise);

// A missile under way, reported by the game each frame it flies or lies: the characters near where
// it will burst run from it. One that will not burst is not reported.
struct RtcwMissile {
  int32_t entity = 0;
  ge::shooter::Vec3f at;         // where it is
  ge::shooter::Vec3f bursts_at;  // where it will be then
  int32_t bursts_ms = 0;         // the level time it bursts
  float range = 0;               // its blast's radius
  std::string_view name;         // what scripts call it: `grenade`, `rocket`, `dynamite`
};
void rtcw_campaign_missile(RtcwGame& game, RtcwCampaign& campaign, const RtcwMissile& missile);

// A hit by `attacker` (a client's slot, or the entity that did it) that took `take` from the client
// in `slot`, told once its health is written: `rtcw_campaign_hurt` when it lives,
// `rtcw_campaign_died` when it has none left, a fallen character's body hit again included.
struct RtcwHurt {
  int32_t slot = 0;
  int32_t attacker = 0;
  int32_t take = 0;
  ge::shooter::Vec3f at;   // where it struck
  bool blast = false;      // done by something thrown or fired, not by hand or bullet
  int32_t inflictor = -1;  // the missile that struck, -1 when the attacker did itself
  // The part struck: 1 head, 2 chest, 3 gut, 4 groin, 5 and 6 the right and left shoulders, 7 and
  // 8 the right and left knees; 0 when it is not known.
  int32_t part = 0;
  int32_t cause = 0;  // what did it (`RtcwDeath`)
};
void rtcw_campaign_hurt(RtcwGame& game, RtcwCampaign& campaign, const RtcwHurt& hurt);
// What becomes of the body: its health is written back where the fall changed it.
RtcwFall rtcw_campaign_died(RtcwGame& game, RtcwCampaign& campaign, const RtcwHurt& hurt);

// The client in `slot` fired `weapon` this frame: its shot is heard as far as that weapon's is,
// and a character's special attack waits from now.
void rtcw_campaign_fired(RtcwGame& game, RtcwCampaign& campaign, int32_t slot, int32_t weapon);

}  // namespace shooters_edge::server
