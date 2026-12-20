// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// THE MAP'S HALF OF THE ENTITY SPACE OVER A BRUSH TRACER (space.hpp's `Collide`): a map's brushes
// swept by `ge::brush::BrushTracer`, each brush model in its own frame (moved by its entity's
// origin, turned by its angles: shooter/turned.hpp), with the space's own box clip for the
// entities that are boxes. A map of the version 38 family carries its ladder bit. A capsule's
// sweep (`Collide::sweep_capsule`) is the tracer's `trace_capsule`, its up turned with the model.
//
// The game's trace (`G::Trace`, the space's contract) also holds `surface_flags`, the flags of the
// surface hit. The template is defined in brush_collide_impl.hpp: a game includes it in one file
// and instantiates it.
//
// ge:summary The entity space over a brush tracer: brush models moved and turned, boxes clipped
// ge:keywords collide brush-tracer brush-model turned-model box-clip collide-seam ladder capsule
// ge:skill gen3 brush
// ge:test tests/shooters_edge_q3_space_test.cpp
#pragma once

#include "gen3/space.hpp"

namespace ge::brush {
class BrushTracer;
}

namespace ge::gen3 {

// `tracer` must outlive what the answer is given to.
template <class G>
Collide<typename G::Trace> brush_collide(ge::brush::BrushTracer& tracer);

}  // namespace ge::gen3
