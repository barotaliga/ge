// THE SIGNS OVER PLAYERS' HEADS: a small picture turned to whoever looks, over a player who calls
// something out, has a chat line or a menu up, was not heard from for a while, cannot be hurt yet
// or waits for help. One sign a player at a time.
//
// - WHAT A PLAYER IS UP TO (`SignFacts`) is what a game knows of him; `sign_marks` turns it into a
//   word of bits at a moment (a call lasts `SignTimes::call_s`; silence counts after `quiet_s`). A
//   game that keeps such a word already hands its own bits over instead.
// - WHO SEES WHAT is a table the game fills (`SignRule`, `kSigns` when it has no wishes of its
//   own): a row holds when any of its bits do, for everyone or for the player's own side alone, and
//   names the picture. The first row that holds and that the viewer may see is the sign
//   (`sign_over`). A row with no bits always holds (a team mate's own mark, at the table's end).
//   Nobody sees his own.
// - WHERE IT HANGS (`sign_lift`): its middle this far over the player's origin, clear of the top of
//   the box he is in now, so it comes down with him as he crouches; `below` is the height of
//   whatever already hangs there (a carried objective's mark), which it clears too.
//
// How the pictures look and how they are drawn is the game's
// (games/shooters_edge/client/hud/signs.hpp).
//
// ge:summary Signs over players' heads: calling, typing, quiet, unhurtable, waiting; who sees each
// ge:keywords signs player-signs overhead sign_over sign_marks sign_lift call-out typing balloon
// ge:keywords lagging unheard connection spawn-shield waiting-for-help team-mate mark over-head
// ge:skill shooter
// ge:test tests/shooter_signs_test.cpp
#pragma once

#include <cstdint>
#include <limits>
#include <span>

namespace ge::shooter {

// The shared bits; a game's own marks may use any others.
inline constexpr uint32_t kSignCall = 1u << 0;    // he called something out just now
inline constexpr uint32_t kSignTyping = 1u << 1;  // a chat line, a menu or the console has his keys
inline constexpr uint32_t kSignQuiet = 1u << 2;   // his machine was not heard from
inline constexpr uint32_t kSignGuarded = 1u << 3;  // he cannot be hurt yet
inline constexpr uint32_t kSignWaiting = 1u << 4;  // he waits for someone's help

// The pictures the shared table names; a game's own table numbers its own.
enum class SignPicture : uint8_t { call, typing, quiet, guarded, waiting, count };

inline constexpr int kNoSign = -1;

struct SignTimes {
  double call_s = 2;   // how long a call-out's sign stands
  double quiet_s = 1;  // silence shorter than this is no silence
};

struct SignFacts {
  double called_s = -std::numeric_limits<double>::infinity();  // when he last called something out
  double heard_s = std::numeric_limits<double>::infinity();    // when his machine last spoke; not
                                                               // known: never thought silent
  bool typing = false, guarded = false, waiting = false;
};

constexpr uint32_t sign_marks(const SignFacts& f, double now_s, const SignTimes& times = {}) {
  uint32_t m = 0;
  // A call from a later moment than now is another level's or a recording wound back.
  if (f.called_s <= now_s && now_s - f.called_s < times.call_s) m |= kSignCall;
  if (now_s - f.heard_s > times.quiet_s) m |= kSignQuiet;
  if (f.typing) m |= kSignTyping;
  if (f.guarded) m |= kSignGuarded;
  if (f.waiting) m |= kSignWaiting;
  return m;
}

enum class SignSeen : uint8_t { all, side };  // everyone, or the player's own side

struct SignRule {
  uint32_t when = 0;  // any of these bits; 0: always
  int picture = kNoSign;
  SignSeen seen = SignSeen::all;
  bool living = false;  // not over the dead
};

// A lost connection explains everything else, so it comes first; who waits for help is his side's
// business.
inline constexpr SignRule kSigns[] = {
    {kSignQuiet, int(SignPicture::quiet), SignSeen::all, false},
    {kSignWaiting, int(SignPicture::waiting), SignSeen::side, false},
    {kSignCall, int(SignPicture::call), SignSeen::all, false},
    {kSignTyping, int(SignPicture::typing), SignSeen::all, false},
    {kSignGuarded, int(SignPicture::guarded), SignSeen::all, true},
};

struct SignPlayer {
  uint32_t marks = 0;
  bool ally = false;  // on the viewer's side (never in a game without sides)
  bool dead = false;
  bool own = false;  // the viewer himself
};

constexpr int sign_over(std::span<const SignRule> rules, const SignPlayer& p) {
  if (p.own) return kNoSign;
  for (const SignRule& r : rules) {
    if (r.when != 0 && (p.marks & r.when) == 0) continue;
    if (r.seen == SignSeen::side && !p.ally) continue;
    if (r.living && p.dead) continue;
    return r.picture;
  }
  return kNoSign;
}

// How a sign hangs, units: half its height, and the air between it and what is under it.
struct SignShape {
  float radius = 7, gap = 4;
};

constexpr float sign_lift(float box_top, const SignShape& s, float below = 0) {
  return box_top + below + s.gap + s.radius;
}
// The height a hung sign takes up, for the next one's `below`.
constexpr float sign_height(const SignShape& s) { return s.gap + 2 * s.radius; }

}  // namespace ge::shooter
