// A FRAME'S SPAN AGAINST ITS NEIGHBOURS', for a picture drawn on the curve through four frames
// (demo_lerp.hpp's THE CURVE): the two it is drawn between, the one before and the one after.
//
// ge:summary The lengths of the spans round two demo frames, as ratios, for the curve between them
// ge:keywords lerp-spans demo curve interpolation span ratio between-frames
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_lerp_test.cpp
#pragma once

namespace shooters_edge::client {

// This span's length over the one before's, and the one after's over this one's.
struct LerpSpans {
  float before = 1, after = 1;
};

}  // namespace shooters_edge::client
