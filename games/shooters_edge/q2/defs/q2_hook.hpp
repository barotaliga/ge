// QUAKE II'S GRAPPLE, ONE CODE FOR EVERY RULES THAT THROW IT: how fast the hook flies, what it does
// where it meets something, how it draws its owner in, where its cable starts. Quake II's own rules
// throw it from the hand; other games' rules (classic remix's `cr_grapple q2`) from a key of its
// own. Each keeps the hook as one of its own missiles and asks here what becomes of it.
//
// `Vec` is any vector of floats x, y, z with + - and * float.
//
// ge:summary Quake II's grapple as one code for every game: flight, bite, pull, cable, its files
// ge:keywords q2_hook grapple grappling-hook cr_grapple sv_grapple hook-speed cable off-hand-hook
// ge:keywords one-path remix grpull-wav grfire-wav
// ge:skill shooter classic
// ge:test tests/shooters_edge_q2_hook_test.cpp
#pragma once

#include <cstdint>

#include "shooters_edge/classic/shot_axes.hpp"

namespace ge::classic {

inline constexpr float kQ2HookSpeed = 650;       // units/s, the hook's flight and its owner's pull
inline constexpr float kQ2HookNear = 64;         // units: he hangs, and the cable is not drawn
inline constexpr int kQ2HookHurts = 10;          // points, to what can be hurt
inline constexpr double kQ2HookSoft_s = 0.2;     // after letting go no fall hurts, this long
inline constexpr double kQ2HookCable_s = 0.1;    // the cable is told this often
inline constexpr float kQ2HookSag_s = 0.1f;      // of falling, taken off the pull's rise

enum class Q2Hook : uint8_t { none, flying, bitten, hanging };

constexpr bool q2_hook_holds(Q2Hook h) { return h == Q2Hook::bitten || h == Q2Hook::hanging; }

// What the hook met: something it hurts and the sky take it; anything else it bites.
enum class Q2HookMet : uint8_t { sky, flesh, solid };
constexpr bool q2_hook_bites(Q2HookMet met) { return met == Q2HookMet::solid; }

// The cable's effect by name, the words of a kill ("<victim> <words> <killer><tail>"), and what a
// player hears where there is no grapple.
inline constexpr const char* kQ2HookCable = "te_grapple_cable";
inline constexpr const char* kQ2HookKills = "was caught by";
inline constexpr const char* kQ2HookKillsTail = "'s grapple";
inline constexpr const char* kQ2HookNone = "There is no grapple in this match.\n";

// Its files, by what each is heard or seen for.
struct Q2HookFiles {
  const char *thrown, *bites, *draws, *hangs, *comes_back;  // sounds
  const char *hook, *cable;                                 // models: the hook, one link
};
inline constexpr Q2HookFiles kQ2HookFiles{
    "weapons/grapple/grfire.wav",        "weapons/grapple/grhit.wav",
    "weapons/grapple/grpull.wav",        "weapons/grapple/grhang.wav",
    "weapons/grapple/grreset.wav",       "models/weapons/grapple/hook/tris.md2",
    "models/ctf/segment/tris.md2"};

// Where the cable starts, off its owner's origin: ahead, to the gun's side (`side` 1 right, -1
// left, 0 the middle), and below his eyes, which are `eyes` over the origin.
template <class Vec>
constexpr Vec q2_hook_cable_from(const ShotAxes<Vec>& view, float side, float eyes) {
  return view.forward * 16.0f + view.right * (16.0f * side) + Vec{0, 0, eyes - 8.0f};
}

// What a hook that holds does to its owner's speed, his eyes `off` units from it along `way` (one
// long): towards it at its own speed, less what a moment's fall gives (`gravity`, units/s²).
template <class Vec>
constexpr Vec q2_hook_pull(Vec way, float gravity) {
  return way * kQ2HookSpeed - Vec{0, 0, gravity * kQ2HookSag_s};
}

// The state after a pull from `off` units away.
constexpr Q2Hook q2_hook_drawn(Q2Hook is, float off) {
  return is == Q2Hook::bitten && off < kQ2HookNear ? Q2Hook::hanging : is;
}

}  // namespace ge::classic
