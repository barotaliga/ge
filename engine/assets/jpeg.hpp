// THE JPEG A MODEL CARRIES: a photograph-like picture (paint, scratches, a normal map with grain)
// is a fifth of its PNG's size, so a big one keeps a committed .glb small. Read by stb_image's
// decoder, built with nothing but JPEG in it: baseline and progressive, grey or colour, the
// chroma at full size (4:4:4) or halved (4:2:0), restart markers taken. Integers throughout, so a
// file reads to the same bytes on every platform. A 2040 x 1020 picture takes about 12 ms.
//
// WHICH TO WRITE: JPEG throws detail away. A colour picture keeps its look at quality 90 and
// 4:2:0. A picture that holds DATA (a normal map; occlusion, roughness and metal) has a different
// thing in each channel, so write it at 4:4:4 and 95 or more; one with flat areas and hard edges
// is better, and often smaller, as a PNG. JPEG has no alpha: every texel reads opaque.
//
// `capture::decode_jpeg` is another reader, the one that measures the engine's own encoder.
//
// ge:summary The JPEG a model carries, read into an RGBA8 image (stb_image, JPEG alone)
// ge:keywords assets jpeg jpg decode texture picture glb decode_jpeg stb_image 444 420 progressive
// ge:skill assets
// ge:test tests/assets_texture_test.cpp
#pragma once

#include <cstdint>
#include <optional>
#include <span>

#include "assets/image.hpp"

namespace ge::assets {

// The image a JPEG holds, opaque, or nothing when the bytes are not a JPEG, are damaged at the
// header, or name a side over 16384.
std::optional<Image> decode_jpeg(std::span<const uint8_t> bytes);

}  // namespace ge::assets
