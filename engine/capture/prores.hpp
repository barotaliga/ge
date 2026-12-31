// APPLE PRORES for a film that goes on to a video editor (docs/movies.md § Saved for an editor): a
// sixth or less of the lossless file's size with nothing the eye finds missing, every picture a
// key picture. By the system's own encoder on a Mac (VideoToolbox, on the chip's media engine where
// it has one) and nowhere else: the format is public (SMPTE RDD 36) but encoders are Apple's to
// license, so there is none of our own, and `prores_encoder_name` is "" on Windows and Linux.
//
// The pictures go in at 10 bits a channel, BT.709 at video range, worked out here from the drawn
// 8-bit ones: 4:2:2 for the 422 kinds, 4:4:4 for 4444 (whose colours are as sharp as its light).
//
// ge:summary Apple ProRes 422, 422 HQ and 4444 by macOS's own encoder; none on other systems
// ge:keywords prores 422 422hq 4444 videotoolbox editor mov p210 p410 ten-bit bt709 four-cc
// ge:skill replay movie
// ge:test tests/capture_prores_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "lab/raster.hpp"

namespace ge::capture {

enum class ProRes : uint8_t { k422, k422Hq, k4444 };

const char* prores_four_cc(ProRes kind);                           // apcn, apch, ap4h
std::string_view prores_title(ProRes kind);                        // "Apple ProRes 422 HQ"
int64_t prores_picture_bytes(ProRes kind, int width, int height);  // about, at its usual rate

// "videotoolbox", or "" where the system has none.
std::string_view prores_encoder_name();

// The light plane, then the plane of paired colours, each value in the top 10 of 16 bits; the
// colours at half the width when `half`, centred on every other pixel. `out`: 2 * (w * h) values,
// or
// 3. Strides are in values.
void ten_bit_planes(const lab::Picture& p, bool half, uint16_t* light, size_t light_stride,
                    uint16_t* colour, size_t colour_stride);

class ProResEncoder {
 public:
  ProResEncoder();
  ~ProResEncoder();
  ProResEncoder(const ProResEncoder&) = delete;
  ProResEncoder& operator=(const ProResEncoder&) = delete;

  bool open(ProRes kind, int width, int height, double fps, std::string& error);
  // One picture's packet appended to `out`.
  bool encode(const lab::Picture& p, std::vector<uint8_t>& out, std::string& error);
  bool hardware() const { return hardware_; }

  struct Impl;

 private:
  std::unique_ptr<Impl> impl_;
  bool hardware_ = false;
};

}  // namespace ge::capture
