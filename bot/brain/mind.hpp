// A FIGHTER'S OWN MIND IN A TEAM GAME: everything one player believes of his teammates and of the
// game's plan, which he learns only from what he sees and from the team's messages (talk.hpp), as
// a player at a keyboard does. No two fighters share anything: each one reads the team lines his
// own client is sent (a person's as well as a bot's), keeps his own picture of where his mates are
// and what they have, and decides his own role from it.
//
// READING by how well he plays (his map sense, knowledge.hpp): an EXPERT reads every line; an
// AVERAGE player misses about half of the lines said once but reads a line said again within
// `kRepeatWindow_s`, and misses more while fighting; a NOVICE is busy staying alive, reads one
// line in six and a line only once it has been said three times, and none while fighting. What a
// line says, once read:
// - a place (`[ra]`, or an item word) is where its speaker is, or where the enemy is;
// - a status (`ra:150 h:100 rl`) is the speaker's strength, `quaded` or `have quad` his quad;
// - `took X`, `X in N`: X's timer (exact as said; `took` counted from now by the item's own time);
// - `coming X`: the speaker goes for X, so this player does not; `safe [X]`: the speaker holds X;
//   `lost [X]`: X's holder is gone and the enemy is there; `help [X]`: a call to answer;
// - `X at [Y]`, a POINT: "you take X", taken by the player who believes he is the nearest of his
//   team to it; `get quad`: the quad is due.
//
// THE ROLE each player plans every `kPlan_s` from his own beliefs (team.hpp names the roles):
// carry with the quad; rush when he believes the quad due within `kRushAhead_s` and himself one of
// the two of his team nearest it; push when his team takes the base back together (below); hold
// the key area he claimed (at the start the nearest of the
// rocket launcher, the best armour and the quad that no teammate said he is coming for, called
// with `coming X`, then held with `safe [X]`); free otherwise. A player gives an item up to a
// teammate in sight near it when he has no use for it (the armour no better than his own, a weapon
// he holds, rockets he is full on) or when a teammate has the quad (the best armour, the rocket
// launcher, the lightning gun), and points at it with his status. The quad's carrier sweeps the
// key areas. The calls that matter most (the quad's and the shield's) are said again more often
// when he believes no teammate is near them.
//
// THE OPENING, THE TAKER, THE PUSH and THE STRATEGY: at the top of the namespace below.
// ge:summary A fighter's own mind: team lines read by skill, its role chosen alone, its calls
// ge:keywords mind team-message read-by-skill beliefs mates claims timers role rush hold carry
// ge:keywords point give-up opening-rush safe report spam quad-call separate-brains
// ge:keywords push attack gather regroup retake-together base-lost staging
// ge:skill shooterbots bots
// ge:test tests/shooters_edge_team_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "ai/why.hpp"
#include "bot/brain/bot_view.hpp"
#include "bot/brain/features.hpp"
#include "shooter/places.hpp"
#include "shooter/vec.hpp"
#include "shooterbots/net.hpp"
#include "shooterbots/roles.hpp"
#include "shooterbots/team_talk.hpp"

namespace ge::shooterbots {

// THE OPENING: at the match's start every player first says where he spawned (his status with
// his place); at his next plan, the team's spawns read, the two of a team who believe themselves
// nearest the quad (a mate's spawn as he said it) claim it and rush it, and the rest claim the
// nearest of the launcher and the best armour: the quad, where a map has one, is taken first. A
// rusher whose quad is gone claims the nearest of those two no mate holds, as at the opening.
//
// THE TAKER (`fetch`): the team's armour (the one it holds) is taken by whoever needs it, not left
// lying under a holder who cannot take it. A player whose own armour is worse than it, as it comes
// up (believed there, or due within `kFetchAhead_s`), with no mate said to be going for it, who
// believes himself the nearest of his team that needs it (a mate's status said his armour; one
// whose armour he does not know counted as needing it) says `coming X` and goes, the trip held
// (no short goals, no other item) until he wears it, believes it taken, backs off, dies or
// `kFetch_s` has passed.
//
// THE HOLDER POINTS (`holdpoint`, the maintainer's rule): a holder of the red or yellow armour's
// area or a launcher's leaves its item to a mate (stands off it, points at it) while its own armour
// is `kHolderArmour` or more (an armour), or it has the launcher with `kHolderRockets` rockets or
// more, or fewer with a box of them believed there within `kHolderBoxNear` (a launcher); it takes
// it with an enemy seen or heard within `kDenyFresh_s` and `kDenyNear` of the item (denied him).
//
// THE LAUNCHER'S TAKER (`rlfetch`): the same for a launcher, by a player with none: one there or
// due within `kRlFetchAhead_s`, no mate said to be going for it, he the nearest by his run of his
// team without one (a mate's status says his best weapon; one not heard from lately counted as
// without), says `coming rl` and waits on it until he has one, it is believed taken, he dies, he
// carries or rushes the quad, or `kRlFetch_s` has passed.
//
// THE PUSH: a team that loses its base (the map plan's held armour) takes it back together, not
// one by one as each comes back in (one at a time feeds the holders a frag apiece). A strong
// player who believes the base the enemy's (an enemy seen or called out in it within
// `kLostFresh_s` and no mate believed there, or worked out lost) calls `attack ya [X]`, X a place
// outside one of the base's ways in (the map plan's entries), the one nearest him. Each mate who
// reads it and is strong enough goes there too, the base's own holder among them; once a mate is
// there with him (or `kGather_s` has passed) he goes in, and the push holds until he stands on
// the base with no enemy seen for a while, or `kPush_s` has passed.
//
// THE TEAM'S PLAN: a plan line (`lets take quad`, `camp ra and rl`, `free play`), from a mate bot
// or person, read as any line is, sets the team's objectives for this player: TAKE claims the item
// (the quad rushed when due) for `kTake_s`; CAMP holds the area of the first item or the second,
// the roster split by slot order (the first, third ... the first item), until another plan; FREE
// plays its own plan again. Taken up from someone else it says "ok" now and then, as people do.
//
// Deterministic: a pure function of what the fighter saw, heard and drew from its own stream.
//

constexpr double kRepeatWindow_s = 12;     // a line said again within this reads as a repeat
constexpr double kTake_s = 45;             // a TAKE plan holds this long
constexpr double kCamp_s = 300;            // a CAMP plan this long, unless another is said
constexpr double kAckChance = 0.35;        // a plan read from a mate is answered "ok" this often
constexpr double kMateFresh_s = 15;        // a mate's place or status this old is still believed
constexpr double kExpertMateFresh_s = 10;  // an expert drops a mate's place this old
constexpr double kReport_s[3] = {40, 20, 12};  // a report this often: novice, average, expert

// What a player believes of one teammate.
struct Mate {
  std::string name;
  ge::shooter::Vec3f at;     // where he was last seen or said to be
  double at_t = -1e9;        // when
  double strength_t = -1e9;  // when his status was last read
  double quad_t = -1e9;      // when he was last believed to have the quad
  double going_t = -1e9;     // when he said where he is going
  double weapon_t = -1e9;    // when his status last said his best weapon
  bool has_rl = false;       // and whether it was the launcher
  double holds_t = -1e9;     // when he last said his area is safe
  float strength = 100;      // health plus armour's protection, a launcher counted extra
  float armour = -1;         // his armour's protection as his status said it (-1: never said)
  int32_t going = -1;        // the item he said he is coming for
  int32_t holds = -1;        // the key item whose area he holds
  int slot = -1;             // his player slot, once seen
  bool quad = false;
  bool pent = false;  // (`boregive`) believed to have the pent, since `pent_t`
  double pent_t = -1e9;
};

// A line it was sent, kept a while to know a repeat.
struct HeardLine {
  std::string text;
  double t = 0;
  int count = 1;
};

struct Mind {  // NOLINT(clang-analyzer-optin.performance.Padding): one a bot, read by name
  std::vector<Mate> mates;
  std::vector<HeardLine> heard;
  ge::shooter::Vec3f enemy_at;  // where the enemy was last called out (heard or seen)
  ge::shooter::Vec3f help_at;   // where a mate last called for help
  ge::shooter::Vec3f pack_at;   // where a pack worth having was called (`rl pack [mh]`)
  double pack_t = -1e9;         // when
  double pack_claim_t = -1e9;   // a mate's `coming [ga]` right after it: he takes it
  double pack_answered = -1e9;  // the call (its `pack_t`) this player said `coming` to
  bool pack_rl = false;         // a launcher in it
  double enemy_t = -1e9;
  int players = 0;  // in the match (spectators left out), counted at each plan; 0 not yet
  double help_until = -1e9;
  double told_t = -1e9;        // when it was pointed at `told`
  double next_plan = 0;        // its own planning clock
  double reported_at = -1e9;   // its last status report
  double safe_at = -1e9;       // its last `safe`
  double quad_call_at = -1e9;  // its last call of the quad
  double pent_call_at = -1e9;
  double timer_call_at = -1e9;
  double gave_at = -1e9;       // its last point at an item it gave up
  double help_said_at = -1e9;  // its last call for help
  // THE PUSH: its team's attack on the base it believes the enemy's.
  ge::shooter::Vec3f push_at;     // where the team gathers before it goes in
  ge::shooter::Vec3f sighted_at;  // where it last saw an enemy itself
  double sighted_t = -1e9;
  double push_t = -1e9;          // when the push was called (said or read)
  double push_go_t = -1e9;       // when the gather was over and it went in (-1e9: not yet)
  double push_said_at = -1e9;    // its last call of a push
  int32_t push_item = -1;        // the key item the push is for (-1: none)
  bool push_gang = false;        // (the labs' record) the push is on a launcher's holder (`rlgang`)
  int64_t read = 0, missed = 0;  // team lines read and missed
  int32_t told = -1;             // an item a mate pointed it at ("you take it")
  int32_t claim = -1;            // the key item whose area it claimed (-1: none)
  double rush_since = -1e9;      // when its rush for the quad began (`rushhold`)
  int32_t gave = -1;             // the item it gave up last
  int32_t retake = -1;           // a key area believed lost: to take back (-1: none)
  // THE TAKER (`fetch`): the armour it goes for as its team's taker (-1: none), since when.
  int32_t fetch = -1;
  double fetch_t = -1e9;
  // (`rlfetch`) THE LAUNCHER'S TAKER: the launcher it goes to wait on (-1: none), since when.
  int32_t rl_fetch = -1;
  double rl_fetch_t = -1e9;
  double retake_t = -1e9;  // when it was last believed lost
  // THE TEAM'S PLAN (talk.hpp `Plan`), as its leader last said it and this player read
  // it: the items it is about (-1: none), when it was taken up, and an "ok" owed for it.
  Plan plan = Plan::none;
  int32_t plan_items[2] = {-1, -1};
  double plan_t = -1e9;
  bool ack_due = false;
  bool claimed_said = false;
  bool opened = false;       // its first plan alive is behind it (its spawn said)
  bool opening_due = false;  // the next plan is the match's opening: the claims, the quad first
  // THE WHERE HEAD (where.hpp; sebot's `--where`): with a trained head, the key area it claims
  // after the opening is the kind the head picks for what it sees, and the head may move it on to
  // another kind or let it roam; its own places at each plan over the last kWhereTrack_s are the
  // track its held area is read off, as a recorded player's is.
  std::shared_ptr<const ge::shooterbots::Net> where;
  ge::shooterbots::NetScratch where_scratch;
  std::vector<ge::shooterbots::RolePoint> where_track;
  int where_kind = -1;  // the kind the head last picked (-1: not asked)
};

struct Fighter;
struct Stats;

// the team's plan `said` (a plan) taken up at `t`; false when it names no item this player
// knows (a take or a camp) or is no plan.
bool mind_take_plan(Fighter& f, const Said& said, double t);

// A team line this player's client was sent, from the player named `from`: read or missed by its
// skill, and what it says taken into its beliefs when read. `exact`, when given, is the point the
// speaker meant (the squad's voice carries it), taken in place of the place its words name.
// `voice`: heard by voice rather than read on the screen, so caught even in a fight (a novice
// still misses some).
void mind_hear(Fighter& f, const std::string& from, const std::string& text, double t,
               const ge::shooter::Vec3f* exact = nullptr, bool voice = false);

// Whether a server line's rest after a player's name reads as his death ("was nailed by", ...).
bool death_words(std::string_view rest);

// A line its client was printed that is not a team line: when it is a teammate's obituary (his name
// first, then the words of a death: "was", "ate", "sleeps", ...), where he was last believed to be
// (his own news, or seen, while still fresh) is a danger spot (`mind_danger`). True when it was.
bool mind_obituary(Fighter& f, const std::string& line, double t);
// A place it should not heal at for a while: where it died, where a mate died (his last status or
// sighting placed him, then his obituary), an area called lost, where a mate called for help (kept
// the last 12; `best_item` reads them while it retreats to heal).
void mind_danger(Fighter& f, ge::shooter::Vec3f at, double t);

// (`duelhunt`) A duel or a 2on2: at most `kSmallMatch` players in the match (before the first
// count, a squad of two or fewer). Every game the bots play counts its players the same way.
inline constexpr int kSmallMatch = 4;
bool small_match(const Fighter& f);
// Whether feature `x` is on for it: switched on, or a habit `armfirst` brings to a small match.
bool small_habit(const Fighter& f, Feature x);

// How far from its area a holder goes for items: 0.6 of the leash; (`duelhunt`) in a duel quiet
// past 15 s, that once more every 15 s, up to four times (the camped area widened as nobody shows).
float hold_reach(const Fighter& f, double t);

// The role and the calls, every `kPlan_s`, off its own beliefs (`me` is its entity).
// The plan's role is recorded on `why` as the decision `role` (the quad's due, the rush's lead,
// its place among the nearest, the hold) when a trace asks.
void mind_plan(Fighter& f, const ge::shooterbots::BotView& s, int me, const Stats& st, double t,
               ge::ai::Why* why = nullptr);

// A team message from this player, its place filled in from where it stands (`at`).
bool mind_say(Fighter& f, double t, Said said, ge::shooter::Vec3f at);

// The name of the place `p` is in ("" with no place names).
std::string place_of(const Fighter& f, ge::shooter::Vec3f p);

// Whether the player at `at` (weak or not) should call for help: an expert only over his own key
// area being lost (two enemies on it, or one while he is low), an average player whenever an enemy
// threatens him by a key item, a novice never.
bool wants_help(const Fighter& f, ge::shooter::Vec3f at, bool weak, double t);

// Calls for it over the team's say when he should, once in a while.
void call_for_help(Fighter& f, const Stats& st, ge::shooter::Vec3f at, bool weak, double t);

// Whether a teammate is believed to be going for item `i` now.
bool mate_going(const Fighter& f, int32_t i, double t);

// Whether item `i` is left to a teammate (no use to this player, or the quad's carrier's due).
bool gives_up(const Fighter& f, const ge::shooterbots::BotView& s, int me, int32_t i,
              const Stats& st, double t);

// (`rushdetour`) For a rusher waiting on quad item `quad`: the key item (a red or yellow armour,
// a mega) of use to him that he reaches as it shows, or there now, and from which he is on the
// quad before it is due, the most worth first; -1 none.
int32_t rush_detour(Fighter& f, const Stats& st, double t, int32_t quad);

// This player's status as a message carries it.
SayStatus status_of(const Stats& st);

}  // namespace ge::shooterbots
