// FACES AND LIMBS, directed (docs/movies.md § Faces): `knox smiles 0.8 over 0.5`, `knox eyes at
// rook`, `knox bends left elbow 60`. A line sets something to an amount over a time and it stays so
// until another line says otherwise, as a camera's zoom does. What is set lies in layers that add
// up: a mood (one at a time: a frown takes the smile's place), a squint, each brow, where the eyes
// look, each part moved by name; blinks and speech go on top. A limb is bent the same way, over
// whatever its animation does there.
//
// Every answer is a function of the time alone, so a film sought to shows the face it plays to.
//
// ge:summary A film's faces and limbs: the cues of each actor, their layers, and the sum at a time
// ge:keywords movie face expression smile blink gaze limb bend elbow head size cue layer mood
// ge:skill movie
// ge:test tests/movie_face_test.cpp
#pragma once

#include <functional>
#include <string>
#include <vector>

#include "face/expression.hpp"
#include "movie/plan.hpp"

namespace ge::movie {

struct Words;

// The rest of an actor's line when it is about its face or a limb, `smiles 0.8`; false when the
// line says neither, and then no word is taken. The refusals are as the reader's.
bool face_verb(Words& w, Direction& d);

// The line from `t` on. `aim` is what `eyes at` is on.
void direct_face(const Plan& plan, ActorTrack& a, const Direction& d, const Aim& aim, double t);

// Which way from the actor's own gaze an aim lies: radians to its left, and up.
struct Aside {
  double left = 0, up = 0;
};
using AsideAt = std::function<Aside(const Aim&)>;

// How far its mouth is open at `t`, 0..1: by its voice's loudness, or made up.
double mouth_at(const ActorTrack& a, double t, bool& speaking);

// What its face does at `t`, its speech (`mouth`, 0..1) with it.
face::Expression face_at(const Plan& plan, const ActorTrack& a, double t, double mouth,
                         const AsideAt& aside);
std::vector<ragdoll::Bent> limbs_at(const Plan& plan, const ActorTrack& a, double t);

}  // namespace ge::movie
