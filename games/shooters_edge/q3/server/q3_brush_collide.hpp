// THE MAP'S HALF OF QUAKE III ARENA'S ENTITY SPACE OVER A BRUSH TRACER (q3_space.hpp's
// `Q3Collide`): a map's brushes swept by `ge::brush::BrushTracer`, each brush model in its own
// frame (moved by its entity's origin, turned by its angles: shooter/turned.hpp), with the game's
// own box clip for the entities that are boxes. The tests' and the recorded matches' world.
//
// ge:summary Quake III Arena's entity space over a brush tracer: models moved and turned, boxes
// ge:keywords q3 q3-collide brush-tracer brush-model turned-model box-clip collide-seam fixture
// ge:skill shooter classic brush
// ge:test tests/shooters_edge_q3_space_test.cpp
#pragma once

#include "shooters_edge/q3/server/q3_space.hpp"

namespace ge::brush {
class BrushTracer;
}

namespace shooters_edge::server {

// `tracer` must outlive what the answer is given to.
Q3Collide q3_brush_collide(ge::brush::BrushTracer& tracer);

}  // namespace shooters_edge::server
