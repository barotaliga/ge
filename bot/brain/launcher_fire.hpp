// THE LAUNCHERS FIRED OUT OF SIGHT, AS PEOPLE FIRE THEM (docs/goals/M18r.md § 18b): what a
// fighter fires with nobody in its sights, and the ledger of its finger by range.
//
// - THE ROCKET AFTER HIM (`afterfire`): the one aimed at gone from sight within `kAfter_s`, the
//   aim holding where he is carried, the launcher up and its refire over: fired once the
//   crosshair's burst lands within `kAfterReach` of where he is believed, the burst no nearer the
//   shooter than `kBlastNear` (`blastsafe`'s rule) and no mate by it; `kAfterShots` a loss.
// - THE ROCKET AT A SOUND (`earfire`): an enemy heard within `kEar_s` and not in sight, the
//   launcher up and ready: fired once the crosshair's burst lands within `kEarReach` of where he
//   was heard with a clear line to it (the view swiped there by `listen`); one a sound.
// - THE LOB ROUND A CORNER (`earlob`): the lob carried and loaded, an enemy heard or lost from
//   sight within `kLob_s`, `kLobNear` to `kLobFar` off, with no straight line to him (a rocket
//   cannot reach him): the throw's pitch off the arc (`lob_pitch`), the grenade FLOWN through the
//   world from the shooter's feet, and thrown only when its first impact lands within
//   `kLobReach` of him, no nearer the shooter than the blast's reach nor by a mate. The lob taken
//   up for it (the launcher's choice held off meanwhile), the view turned there on the hand, the
//   throw flown again from where it stands when it fires; one a sound or a loss. People fire 56 %
//   of their grenades with no enemy in view and 20 % just after losing one (se-people `gl.*`).
//
// Deterministic: pure functions of the fighter's beliefs, the map and the server's state.
//
// ge:summary The launchers fired out of sight: a rocket after one lost, at a sound, a lob round a
// ge:summary corner; the finger's ledger by range
// ge:keywords afterfire earfire earlob lob grenade round-corner heard sound lost-from-sight
// ge:keywords blind-fire finger-ledger launcher rocket arc lob_pitch
// ge:skill shooterbots bots
// ge:test tests/shooters_edge_team_test.cpp
// ge:test tests/shooterbots_launcher_fire_test.cpp
#pragma once

#include "bot/brain/fighter.hpp"
#include "shooter/usercmd.hpp"

namespace ge::shooterbots {

constexpr double kAfter_s = 1.2;  // (`afterfire`) a rocket after one lost this long ago at most, s
constexpr float kAfterReach = 100;  // its burst this near where he is believed, units
constexpr int32_t kAfterShots = 2;  // this many a loss
constexpr double kEar_s = 1.0;      // (`earfire`) a rocket at a sound this fresh at most, s
constexpr float kEarReach = 150;    // its burst this near where it was, units
constexpr double kLob_s = 1.5;      // (`earlob`) a lob at a sound or a loss this fresh at most, s
constexpr float kLobNear = 200, kLobFar = 700;  // thrown at one this far off, units
constexpr float kLobReach = 120;     // its first impact this near him, units (the blast's 120)
constexpr double kLobHold_s = 1.5;   // the throw given up when not made in this long, s
constexpr float kLobClosing = 240;   // a lob at a monster nearer than this meets it at his feet
constexpr double kRangeKept_s = 2;   // the last foe's range is his weapon's this long after him, s
constexpr double kCloseAsk_s = 0.5;  // a weapon asked for is up by then, s
constexpr float kLobOn = 3;          // thrown with the view this near the throw's, degrees

// Whether the launcher is in hand for a rocket jump, and (`rjready`) can fire this command: raised,
// its refire over.
bool launcher_up(const Fighter& f, const Stats& st, double t);
// The weapon's rhythm noted this command (`Fighter::ready_at`): after a shot (its ammunition gone
// down) its refire, after coming to hand its raising. Returns whether a shot was seen to leave it.
bool weapon_rhythm(Fighter& f, const Stats& st, const BotWeapon& held, double t);
// (`afterfire`) After the command: the rocket at one just lost, into `cmd`.
void after_fire(Fighter& f, const ge::shooterbots::BotView& s, int me, const Stats& st,
                const BotWeapon* held, double t, ge::shooter::MoveCmd& cmd);
// (`earfire`) After the command: the rocket at a sound, into `cmd`.
void ear_fire(Fighter& f, const ge::shooterbots::BotView& s, int me, const Stats& st,
              const BotWeapon* held, double t, ge::shooter::MoveCmd& cmd);
// (`earlob`) Before the command: a throw chosen or kept (the lob asked for, the view's look set).
void lob_look(Fighter& f, const ge::shooterbots::BotView& s, int me, const Stats& st, double t);
// (`earlob`) After the command: the throw made once the lob is up, ready and the view on it.
void lob_fire(Fighter& f, const ge::shooterbots::BotView& s, int me, const Stats& st, double t,
              ge::shooter::MoveCmd& cmd);
// (`blastsafe`) The last word on a command: a trigger pressed while a blast is asked for (the shot
// may be that blast's, the change being over first) with its burst by himself is let go.
void blast_ask_held(const Fighter& f, const ge::shooterbots::BotView& s, int me, const Stats& st,
                    double t, ge::shooter::MoveCmd& cmd);
// How near a foe is too near for a blast from his hands: `kBlastNear`, and for a lob at a monster
// that comes at him `kLobClosing`, which it has crossed by the time the grenade is down. One only a
// blast puts down is thrown at from as near as is safe.
float blast_room(const Fighter& f, const ge::shooterbots::BotView& s,
                 const ge::shooterbots::Contact* c);
// Both rooms for this command, `Fighter::blast_near` and `lob_room`: wider with the quad on him.
void blast_rooms(Fighter& f, const ge::shooterbots::BotView& s, const Stats& st,
                 const ge::shooterbots::Contact* c);
// How much farther than its room a foe must be for blast weapon `w` to be taken up (campaigns), a
// gun loaded to go on with: a fiend that ran in and out over that line had him change weapons
// every half second and hardly fire (e1m5). None for the one in hand.
constexpr float kBlastTakeUp = 128;
float blast_margin(const Fighter& f, const Stats& st, const BotWeapon& w);
// The range his weapon is chosen for: the foe's he knows of, for `kRangeKept_s` the last one's
// (one behind the corner is as near as he was), else a room's.
float weapon_range(Fighter& f, const ge::shooterbots::Contact* c, float range, double t);
// What `w`, loaded, is worth on one only a blast puts down (`Fighter::foe_undead`): the blast with
// room for it, else the heaviest blow, which lays it down for a while; a stream only wakes it.
double undead_score(const BotWeapon& w);
// One blow's gun at arm's length: the double barrel, else the single; -1 none loaded, or in hand.
int one_blow_gun(const Stats& st);
// What a shot at something right before him is fired with when a blast would burst by himself: that
// gun, else any other loaded one, else the blade; -1 none.
int close_gun(const Stats& st);
// A blast in his hands, or asked for within `kCloseAsk_s`: it may be by the time he fires.
bool blast_in_hand(const Fighter& f, const Stats& st, double t);
// The weapon of a blow struck at a monster against him, for a command that presses the trigger:
// one blow's gun is taken up, and while a blast is in his hands the trigger is let go.
void close_blow(Fighter& f, const ge::shooterbots::BotView& s, int me, double t,
                ge::shooter::MoveCmd& cmd);
// How far off him (degrees) the view may be for the finger to click gun `w` at range `d`: roughly
// on him, swept onto him, for what fires again at once or is lobbed; well within its blast for a
// rocket, and on his body for one that hits at once and is slow to fire again (a shotgun, a rail):
// their every shot is waited for. `slack`: how loose the hand's trigger is, `tol`: the trigger's
// own tolerance.
float click_wide(const BotWeapon& w, float d, double slack, float tol);
// How far over its origin the monster aimed at has its middle (`BotArsenal::middle`), units.
float foe_middle(const Fighter& f, const ge::shooterbots::BotView& s);
// How much higher he aims at the one in his sight whose middle a sill keeps from his gun: held
// under his eye, it meets what he looks over (bunk1's low guard post: fifteen seconds of shells
// into the ledge before a guard whose chest he saw over it). The lowest height whose line is clear,
// 0 when the one he aims at is, or none is. For a gun that hits at once or flies straight.
float over_sill(const Fighter& f, const ge::shooterbots::BotView& s, int me, float dz);
// How far the gun he fires has climbed (`BotWeapon::climb`), degrees the view is pulled down by:
// against monsters only, as the game climbs it. By his ammunition: a round gone is one more in a
// row, none for `kClimbOver_s` and it is level again.
float gun_climb(Fighter& f, const BotWeapon* held, const Stats& st, double t);
// 18b's ledger by range: with the one aimed at in sight (`c`), the finger pressing (or between
// its clicks), held for the burst, or another weapon up, in the band of his range (kFingerBands).
void finger_band(Fighter& f, const ge::shooterbots::BotView& s, int me,
                 const ge::shooterbots::Contact* c, FingerWhy why);

}  // namespace ge::shooterbots
