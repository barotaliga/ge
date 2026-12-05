// The dense net's file and its forward run (net.hpp).
//
// ge:summary The .genet weights file read, written and run forward layer by layer
// ge:keywords net neural-net read_net write_net net_run dense relu genet
// ge:skill shooterbots bots
// ge:test tests/shooterbots_net_test.cpp
#include "shooterbots/net.hpp"

#include <algorithm>
#include <cstring>

namespace ge::shooterbots {

namespace {

constexpr char kMagic[8] = {'G', 'E', 'N', 'E', 'T', '1', 0, 0};

uint32_t u32_at(std::span<const uint8_t> b, size_t at) {
  return static_cast<uint32_t>(b[at]) | static_cast<uint32_t>(b[at + 1]) << 8 |
         static_cast<uint32_t>(b[at + 2]) << 16 | static_cast<uint32_t>(b[at + 3]) << 24;
}

void put_u32(std::vector<uint8_t>& b, uint32_t v) {
  for (int i = 0; i < 4; ++i) b.push_back(static_cast<uint8_t>(v >> (8 * i)));
}

// Whether the float of these bits is finite (its exponent is not all ones).
bool finite_bits(uint32_t bits) { return (bits & 0x7F800000u) != 0x7F800000u; }

bool read_floats(std::span<const uint8_t> b, size_t& at, size_t count, std::vector<float>& out,
                 const std::string& what, std::string& error) {
  if (count > (b.size() - at) / 4) {
    error = "the net file ends inside " + what + " (" + std::to_string(count) +
            " numbers wanted at byte " + std::to_string(at) +
            "); next: write it again with the trainer, the copy is cut short";
    return false;
  }
  out.resize(count);
  for (size_t i = 0; i < count; ++i) {
    const uint32_t bits = u32_at(b, at + 4 * i);
    if (!finite_bits(bits)) {
      error = what + " holds a number that is not finite (its number " + std::to_string(i) +
              "); next: train again, the training diverged";
      return false;
    }
    std::memcpy(&out[i], &bits, 4);
  }
  at += 4 * count;
  return true;
}

}  // namespace

uint32_t Net::widest() const {
  uint32_t w = inputs;
  for (const NetLayer& l : layers) w = std::max(w, l.outputs);
  return w;
}

uint64_t Net::weights() const {
  uint64_t n = 0;
  for (const NetLayer& l : layers) n += l.weights.size() + l.biases.size();
  return n;
}

bool read_net(std::span<const uint8_t> bytes, Net& out, std::string& error) {
  out = {};
  if (bytes.size() < 20 || std::memcmp(bytes.data(), kMagic, 8) != 0) {
    error =
        "not a net file: it does not start with GENET1; next: name a .genet file the trainer "
        "wrote (genres/shooterbots/train/botml_train.py)";
    return false;
  }
  out.view_version = u32_at(bytes, 8);
  out.inputs = u32_at(bytes, 12);
  const uint32_t layers = u32_at(bytes, 16);
  if (out.inputs == 0 || out.inputs > kNetMostWide || layers == 0 || layers > kNetMostLayers) {
    error = "the net file names " + std::to_string(out.inputs) + " inputs and " +
            std::to_string(layers) + " layers, out of range (1.." + std::to_string(kNetMostWide) +
            " and 1.." + std::to_string(kNetMostLayers) +
            "); next: write it again with the trainer";
    return false;
  }
  size_t at = 20;
  uint32_t in = out.inputs;
  for (uint32_t k = 0; k < layers; ++k) {
    const std::string what = "layer " + std::to_string(k);
    if (bytes.size() - at < 8) {
      error = "the net file ends before " + what + "; next: write it again with the trainer";
      return false;
    }
    NetLayer l;
    l.inputs = in;
    l.outputs = u32_at(bytes, at);
    const uint32_t act = u32_at(bytes, at + 4);
    at += 8;
    if (l.outputs == 0 || l.outputs > kNetMostWide || act > 1) {
      error = what + " names " + std::to_string(l.outputs) + " outputs and activation " +
              std::to_string(act) + ", out of range; next: write the file again with the trainer";
      return false;
    }
    l.relu = act == 1;
    if (!read_floats(bytes, at, static_cast<size_t>(l.outputs) * l.inputs, l.weights,
                     what + "'s weights", error) ||
        !read_floats(bytes, at, l.outputs, l.biases, what + "'s biases", error))
      return false;
    in = l.outputs;
    out.layers.push_back(std::move(l));
  }
  if (at != bytes.size()) {
    error = "the net file has " + std::to_string(bytes.size() - at) +
            " bytes after its last layer; next: write it again with the trainer";
    return false;
  }
  return true;
}

std::vector<uint8_t> write_net(const Net& net) {
  std::vector<uint8_t> b(kMagic, kMagic + 8);
  put_u32(b, net.view_version);
  put_u32(b, net.inputs);
  put_u32(b, static_cast<uint32_t>(net.layers.size()));
  const auto put_floats = [&](const std::vector<float>& v) {
    for (float f : v) {
      uint32_t bits = 0;
      std::memcpy(&bits, &f, 4);
      put_u32(b, bits);
    }
  };
  for (const NetLayer& l : net.layers) {
    put_u32(b, l.outputs);
    put_u32(b, l.relu ? 1 : 0);
    put_floats(l.weights);
    put_floats(l.biases);
  }
  return b;
}

void net_prepare(const Net& net, NetScratch& scratch) {
  scratch.a.assign(net.widest(), 0.0f);
  scratch.b.assign(net.widest(), 0.0f);
}

void net_run(const Net& net, std::span<const float> in, std::span<float> out, NetScratch& scratch) {
  float* from = scratch.a.data();
  float* to = scratch.b.data();
  for (uint32_t i = 0; i < net.inputs; ++i) from[i] = in[i];
  for (const NetLayer& l : net.layers) {
    const float* w = l.weights.data();
    for (uint32_t o = 0; o < l.outputs; ++o, w += l.inputs) {
      float sum = l.biases[o];
      for (uint32_t i = 0; i < l.inputs; ++i) sum += w[i] * from[i];
      to[o] = l.relu && sum < 0 ? 0.0f : sum;
    }
    std::swap(from, to);
  }
  const uint32_t n = net.outputs();
  for (uint32_t i = 0; i < n; ++i) out[i] = from[i];
}

}  // namespace ge::shooterbots
