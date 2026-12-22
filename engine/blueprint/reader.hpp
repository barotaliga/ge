// THE READER: a small network that looks at an old, small texture and says what was painted there,
// eight times finer: the picture before it was shrunk and palettised, how the painter's lamp fell
// on it, how high it stands, how rough it is, where it is metal, and what each texel is made of.
//
// It learnt that from the painter (painter/painter.hpp) and from nothing else: millions of surfaces
// invented with their truth known, painted small as the old games' artists did. No game's texture
// and no photograph is in it. Every layer wraps, so what tiles goes on tiling. Plain floats, the
// same bits everywhere; its weights are built in (reader.weights, written by train/train.py).
//
// ge:summary A small wrapping network: an old texture in, its fine colour, light, height, metal out
// ge:keywords reader network inference unet wrap upscale blueprint weights height normal delight
// ge:skill textures
// ge:test tests/blueprint_reader_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "blueprint/colour.hpp"
#include "blueprint/material.hpp"

namespace ge::blueprint {

inline constexpr int kReaderScale = 8;
inline constexpr size_t kKinds = static_cast<size_t>(Kind::count);

struct Reading {
  int scale = kReaderScale;  // how many times the source's sides every plane but `kind` is
  LabPlanes colour;          // as painted, lamp and all
  Plane light;         // the lamp in it: divide the colour by this and it lies flat. 1 on a face
  Plane height;        // texels of the source
  Plane rough, metal;  // 0..1
  std::array<Plane, kKinds> kind;  // 0..1 a texel of the source: how likely it is each material
};

class Reader {
 public:
  // The one built into the engine.
  static const Reader& standard();
  // From a weights file's bytes; `error` says what is wrong with them when it returns nothing.
  static std::unique_ptr<Reader> from(std::span<const unsigned char> bytes, std::string* error);

  // `hint`: what the texture's name says it is, Kind::unknown when nothing.
  // `scale`: 1, 2, 4 or 8. It draws at 8 whatever is asked, and gives the mean of that.
  Reading read(const LabPlanes& source, Kind hint, int scale = kReaderScale) const;

  struct Layer {
    int in = 0, out = 0, k = 0;
    std::vector<float> weight;  // out, in, k, k
    std::vector<float> bias;
  };

 private:
  std::array<int, 4> wide_{};
  std::array<int, 2> up_{};
  int deep_ = 0;
  std::vector<Layer> layers_;
};

}  // namespace ge::blueprint
