// A SMALL NEURAL NET RUN ON THE CPU: dense layers of 32-bit floats, read from a weights file an
// offline trainer wrote (genres/shooterbots/train/botml_train.py) and run forward one input at a
// time. It is what a bot trained from recorded players thinks with (net_view.hpp: what goes in
// and what comes out; docs/goals/M82.md).
//
// THE FILE (`.genet`, little-endian):
//   8 bytes   the magic "GENET1\0\0"
//   u32       the view's version the net was trained on (net_view.hpp's `kNetViewVersion`)
//   u32       inputs
//   u32       layers (1..`kNetMostLayers`)
//   a layer:  u32 outputs (1..`kNetMostWide`), u32 activation (0 none, 1 relu),
//             outputs x inputs f32 weights (row by row: an output's weights over the layer's
//             inputs), outputs f32 biases
// A file that is short, long, names a size out of range or holds a number that is not finite is
// refused with what is wrong and the next step.
//
// THE RUN (`net_run`): each layer's output i is its bias plus the sum of its weights times the
// inputs, added in index order in float, then the activation. One fixed order of plain float
// operations, so the same weights and input give the same bits on every platform (the tree builds
// with no contraction and no fast-math). Allocation-free: the caller's `NetScratch` holds the
// layers' values.
//
// ge:summary A small dense neural net: the .genet weights file read and run forward, same bits
// ge:keywords net neural-net dense mlp weights genet read_net net_run inference relu layers
// ge:keywords bot-ml imitation behaviour-cloning deterministic scratch
// ge:skill shooterbots bots
// ge:test tests/shooterbots_net_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace ge::shooterbots {

inline constexpr uint32_t kNetMostLayers = 16;
inline constexpr uint32_t kNetMostWide = 4096;

struct NetLayer {
  uint32_t inputs = 0, outputs = 0;
  bool relu = false;
  std::vector<float> weights;  // outputs x inputs, row by row
  std::vector<float> biases;   // outputs
};

struct Net {
  uint32_t view_version = 0;
  uint32_t inputs = 0;
  std::vector<NetLayer> layers;
  uint32_t outputs() const { return layers.empty() ? 0 : layers.back().outputs; }
  uint32_t widest() const;
  uint64_t weights() const;  // every weight and bias
};

// The two rows of values a run swaps between.
struct NetScratch {
  std::vector<float> a, b;
};

// `bytes` read as a `.genet` file. False with the reason and the next step.
bool read_net(std::span<const uint8_t> bytes, Net& out, std::string& error);
// The file's bytes for `net` (tests and tools write nets with it).
std::vector<uint8_t> write_net(const Net& net);
// `scratch` sized for `net` (once; `net_run` then allocates nothing).
void net_prepare(const Net& net, NetScratch& scratch);
// `in` (`net.inputs` values) run through the net into `out` (`net.outputs()` values).
void net_run(const Net& net, std::span<const float> in, std::span<float> out, NetScratch& scratch);

}  // namespace ge::shooterbots
