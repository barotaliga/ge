// KEEPING AN AREA SAFE: an expert holding a key area with its item gone and not due for a while
// steps out to a spot near it and fires rockets at the places enemies come in by, the teleporters'
// exits and the powers' spawns, so whoever comes out there meets a rocket before he reaches the
// area; he is back on his area before its item is due.
//
// Only with rockets to spare (`kSpamRockets` or more, the launcher held or carried), only with no
// one in sight, never at a spot a teammate is believed near, a rocket every `kSpamGap_s`.
//
// The SPOTS are read off the map once (`spam_init`); the place each is fired from is found once a
// claim, among the nodes within the holder's leash of his area that see the spot from far enough
// for a rocket to arm and near enough to land (`spam_plan`).
//
// SPAM AT SHOW-UP SPOTS (`spamshow`): with no news, the same holder fires now and then at a spot
// enemies show up at, ahead of the way it runs (`kShowAhead`): a way into its area, a teleporter's
// exit, a power's spawn, a key item's spot; one every `kShowGap_s`, a spot not again within
// `kShowAgain_s`, the nearest to straight ahead.
//
// SPAM AT NEWS: anyone with the launcher and rockets to spare (`kNewsRocketsMost` less its
// aggression trait, 10 for the most aggressive to 19 for the least), nobody in sight, fires at the
// outer end of a way into the area he stands in (the map plan's entries) that leads from somewhere
// unsafe: an enemy seen, heard or called out within `kNewsNear` beyond it in the last
// `kNews_s`, or where a teammate died lately. The view turns there on the bot's hands (its `look`),
// the rocket goes once the aim is on it, at most `kNewsShots` a piece of news, one every
// `kSpamGap_s`; never at a spot a teammate is near or with one in the line, never nearer than
// `kSpamNear` (its own blast).
//
// SPOTS THE MAP'S RECORDED GAMES NAME (`hotspam`): where people were hit and killed most in the
// games recorded on this server (`hotspots/<map>.hot`, kits/shooterbots/hotspots.hpp) is where
// enemies stand and run through, so a holder's blind rockets go there too: the victims' ends of
// the file's hits and kills merged within `kHotMerge` into spots (`hot_spam_targets`), the
// heaviest `kHotMost` with `kHotLeast` hits or more, each fired at on its floor. They join the
// show-up spots, fired at from where the holder stands and taken up to `kHotAhead` off the way
// it runs; nobody walks out of his area for one (a first try that walked out for them too lost
// its side frags on dm2). A map with no file plays as before. Not a place to keep away from: a
// place to put rockets in.
//
// Deterministic: pure functions of the fighter's beliefs, the map and the server's state.
//
// ge:summary An expert holder fires rockets at teleporter exits and power spawns near his area
// ge:keywords spam rocket-spam area-control teleport-exit power-spawn hold leash spam_plan
// ge:keywords spam_fire spam_init spam-at-news unsafe-area ways-in rockets-to-spare aggression
// ge:keywords spam_news_look spam_news_fire hotspam hot_spam_targets hot-file danger-spots
// ge:keywords blind-rockets guard defensive
// ge:skill shooterbots bots
// ge:test tests/shooters_edge_team_test.cpp
#pragma once

#include <vector>

#include "bot/brain/fighter.hpp"
#include "shooter/usercmd.hpp"
#include "shooterbots/hotspots.hpp"

namespace ge::shooterbots {

constexpr float kSpamRockets = 20;  // rockets carried before any is spent on a spot
constexpr double kSpamGap_s = 1.5;  // a rocket at a spot this often
constexpr double kSpamBack_s = 5;   // back on the area this long before its item is due
constexpr float kSpamNear = 250, kSpamFar = 1400;  // a spot fired at from this far, units
constexpr float kNewsRocketsMost = 20;  // rockets to spare at news: this less the aggression trait
constexpr double kNews_s = 8;           // news of an enemy this old still makes a way in unsafe
constexpr float kNewsNear = 1000;       // and this near beyond it
constexpr int kNewsShots = 3;           // rockets a piece of news is worth
constexpr double kShowGap_s = 4;        // (`spamshow`) a rocket at a show-up spot this often
constexpr double kShowRockets = 25;     // (`duelhunt`) rockets past this shorten the gap
constexpr double kShowAgain_s = 10;     // and the same spot not again within this
constexpr double kShowAhead = 60;       // and only one this near the way it runs, degrees
constexpr double kRaiseGap_s = 0.5;     // and the launcher raised for it no sooner after a switch
constexpr double kRaiseHold_s = 2;      // nor lowered again (`hide`) within this of the raise
constexpr float kHotMerge = 160;        // (`hotspam`) victims' ends this near are one spot, units
constexpr size_t kHotMost = 8;          // and at most this many spots a map
constexpr double kHotAhead = 110;       // and one this near the way it runs, degrees
constexpr int32_t kHotLeast = 6;        // each with this many hits and kills at least

// (`hotspam`) The spots a map's hot file names for blind rockets: where its recorded games' hits
// and kills landed most (the victims' ends, weighted by the damage, a kill `kKillWeight`), merged
// within `kHotMerge`, the heaviest first, the floor under each (the file keeps player origins).
std::vector<ge::shooter::Vec3f> hot_spam_targets(const HotSpots& hot);

constexpr float kHotJumpMerge = 96;  // (`hotjumps`) rocket jumps this near at both ends are one
constexpr int kHotJumpLeast = 2;     // and one people made this often at least
constexpr size_t kHotJumpMost = 24;  // at most this many a map, the most made first
constexpr float kHotJumpPitch = 50;  // the shot tried first, degrees down (the file keeps none)

// (`hotjumps`) The rocket jumps a map's hot file recorded, as tricks for the nav to prove
// (`nav_add_tricks`): the takeoffs and the landings merged within `kHotJumpMerge` at both ends,
// those made `kHotJumpLeast` times or more, the most made first, each tried forward and as the
// flip (the file keeps no shot, run or flip) at the middle level, marked `hot`.
std::vector<NavTrick> hot_tricks(const HotSpots& hot);

constexpr float kHotJumpTwosLife = 150;  // (`hotjumps`) in a 2on2: health and armour at least

// (`hotjumps`) Whether a bot with `life` (health and armour) takes the hot file's rocket jumps:
// never in a duel (dm6, 24 seeds: the side taking them lost 4 to 7 frags a match, proven from a
// run or standing), in a 2on2 (`small_match`) only with `kHotJumpTwosLife`, in a team game on the
// jump's own terms (`NavJumper`).
bool hot_jump_ok(const Fighter& f, float life);

constexpr float kCampNear = 420;    // (`hotcamp`) a camping spot this near a held item is its
constexpr double kCampDuel_s = 5;   // in a duel left for the item this long before it is due
constexpr double kCampTwos_s = 15;  // in a 2on2 (an item kept more: back to it sooner)
constexpr size_t kCampMost = 16;    // at most this many camping spots a map

// (`hotcamp`) The camping spots a map's hot file names: attackers' ends with `kCampKills` kills or
// more, merged within `kHotMerge`, the heaviest first. Their speed is not asked: QuakeWorld's
// players fire on the move (the files' spots average 230-320 units/s), so `is_camp`'s slow
// attacker finds one spot on dm6 and none on dm2 or e1m2.
std::vector<ge::shooter::Vec3f> hot_camp_spots(const HotSpots& hot);

// (`hotcamp`) A holder waiting on its item away, by the match's size (Niclas 2026-12-20: "4on4
// should not leave its good items of course. But 2on2 and duels should ... 2on2 should keep it
// more than duels"): in a duel or a 2on2 (`small_match`), its item gone and not due within
// `kCampDuel_s` (a duel) or `kCampTwos_s` (a 2on2), to the hot file's camping spot nearest the
// item within `kCampNear`, where the kills are made from; false (the item waited on) otherwise.
bool hold_camp(Fighter& f, int32_t area, double t);

// The map's spots worth a rocket (teleporters' exits, the powers' spawns), off its entity text.
void spam_init(Fighter& f, const char* entities);

// Whether the holder should be out firing at a spot now; sets `spam_node` (where it fires from)
// and `spam_spot` (what at) when so, and clears them when not.
bool spam_plan(Fighter& f, const ge::shooterbots::BotView& s, const Stats& st, double t);

// The rocket itself, when the holder stands where it fires from with no one in sight: the view on
// the spot and the trigger, into `cmd`. True when it fired.
bool spam_fire(Fighter& f, const ge::shooterbots::BotView& s, int me, const Stats& st, double t,
               ge::shooter::MoveCmd& cmd);
// Spam at news, before the command is made: the way in to fire at turned to (`f.bot.look`), or
// nothing. After it is made, `spam_news_fire` presses the trigger once the view is on it.
void spam_news_look(Fighter& f, const ge::shooterbots::BotView& s, int me, const Stats& st,
                    double t);
bool spam_news_fire(Fighter& f, const ge::shooterbots::BotView& s, int me, const Stats& st,
                    double t, ge::shooter::MoveCmd& cmd);

}  // namespace ge::shooterbots
