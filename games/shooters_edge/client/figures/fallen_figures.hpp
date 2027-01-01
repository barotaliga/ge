// THE FALLEN AMONG THE FIGURES (v_ragdoll) of the vertex-animated models' pass: which of a frame's
// figures die in it, the body each leaves (fallen.hpp), and the frame's list with the bodies in the
// place of the dead. Everything that draws or measures figures after it reads that list, so a
// body is lit, shaded, burnt, bled on and splashed as any figure is.
//
// - A FIGURE FALLS when it comes into its death frames, from the pose it stood in the frame before
//   with the way its limbs were going, or, first seen dying, from the pose it is then in. One first
//   seen dead lies as the game has it.
// - A FIGURE KILLED OUTRIGHT (its game puts pieces where it stood, `gibbed`) falls the same and is
//   torn apart at once; so is a body its game tears later.
// - IN A FILM'S OWN SCENE (`FallIn::told`) the figures told dead fall (Placed::death), each from
// the
//   pose its frames hold, and nobody else does.
// - WHAT A BODY IS DRAWN AS is kept from the last frame its entity was drawn, so it lies on in its
//   own skin and colours when its entity is gone, is another thing now, or lives again.
//
// ge:summary v_ragdoll: each frame's dead figures taken over by their bodies in the list drawn
// ge:keywords ragdoll fall_models fallen figures gibbed living pose death_steps make_up_kind
// ge:skill shooter render
// ge:test tests/shooters_edge_fallen_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/world/world_models.hpp"

namespace ge::morph {
struct Model;
}

namespace shooters_edge::client {

// Each frame's step in its run of death frames (1 the first), 0 for a frame of anything else. A run
// goes on while the names' stems hold and their numbers count up by one. The frames of `path`'s
// that `acts` lists are of a death it still acts in: 0, the first step the one after them.
std::vector<uint8_t> death_steps(std::span<const std::string> names, std::string_view path = {},
                                 std::span<const DyingAct> acts = {});

// `k` (drawn as `mesh`, read from `model` at `path`) made up for the body it leaves
// (fallen_makeup.hpp), on a thread of its own unless `memo` has it by `kept_as`. A figure without
// death frames, or that no game's marks name, is left alone; `own`: a figure of our own, by its
// skeleton.
void make_up_kind(ModelKind& k, const ge::render::MorphModel& mesh, const ge::morph::Model& model,
                  std::string_view path, const std::string& kept_as, ModelMemo* memo,
                  const ge::classic::OwnFigure* own = nullptr);

// `placed` with each dead figure that left a body the body itself, and the bodies nobody is any
// more after them (Placed::fallen); stepped to `t` in `world` (null: v_ragdoll off, no bodies, the
// list as it is). `gibbed`: the entities their game tore apart this frame. `own`: whose eyes these
// are; his body is not drawn round them. `device` null: the CPU's shapes alone.
struct FallIn {
  const FallenWorld* world = nullptr;
  std::span<const int> gibbed;
  int own = 0;
  double t = 0;
  const double* eye = nullptr;
  uint32_t jumps = 0;  // FxFrame::jumps: another number than last frame's, nobody is known
  bool told = false;   // a film's own scene
};
std::span<const Placed> fall_models(ge::gpu::Device* device, WorldModels& m,
                                    const ge::bsp::Map& map, std::span<const Placed> placed,
                                    const FallIn& in);

// A film's told dead alone, brought to `t`: what `fall_models` draws, for the effects before it.
// In full gravity, so each comes down where the film's own flight does.
void fall_told(WorldModels& m, const ge::bsp::Map& map, std::span<const Placed> placed,
               const FallenWorld& world, double t);

// Whether `entity`, whose entity is `modelindex` now, was a living figure the last frame that a
// body can be made of (its game has just put a piece where it stood).
bool killed_outright(const WorldModels& m, int entity, int modelindex);

}  // namespace shooters_edge::client
