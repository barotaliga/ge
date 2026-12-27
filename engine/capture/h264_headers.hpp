// THE HEADERS OF AN H.264 STREAM, WRITTEN HERE (docs/replays.md § The platform's encoders). VA-API
// on Linux hands the graphics card's encoder a picture and takes its coded macroblocks, but the
// stream's headers are the caller's: the sequence and picture parameter sets (what a player reads
// to set its decoder up) and the head of every slice. The syntax is ITU-T H.264 § 7.3; the
// stream is the plain one every player takes: progressive 8-bit 4:2:0, one slice a picture, one
// reference picture, no B-frames (the colours BT.709 at limited range, capture/yuv.hpp).
//
// The sizes are the picture's own; a side that is no multiple of 16 is coded up to the next one
// and cropped back by the parameter set. The decoder is told that nothing is reordered, so it shows
// each picture as soon as it has it.
//
// ge:summary H.264's parameter sets and slice header written bit by bit, for an encoder without
// ge:keywords h264 sps pps slice-header exp-golomb bit-writer packed-header level cropping vui
// ge:keywords cabac cavlc frame-num pic-order-cnt emulation-prevention
// ge:skill replay
// ge:test tests/capture_h264_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace ge::capture {

// Bits written most significant first, and the standard's variable-length numbers.
class BitWriter {
 public:
  void u(uint32_t value, int bits);
  void flag(bool on) { u(on ? 1U : 0U, 1); }
  void ue(uint32_t value);                   // unsigned Exp-Golomb
  void se(int32_t value);                    // signed Exp-Golomb
  void raw(std::span<const uint8_t> bytes);  // whole bytes, at a byte's start
  void stop();                               // the stop bit, then zeros to the byte's end
  size_t bits() const { return bits_; }
  const std::vector<uint8_t>& bytes() const { return bytes_; }

 private:
  std::vector<uint8_t> bytes_;
  size_t bits_ = 0;
};

struct H264Stream {
  int width = 0, height = 0;  // both even
  double fps = 30;
  int64_t bitrate = 0;
  int profile = 100;  // 100 High, 77 Main, 66 Constrained Baseline
  int level = 0;      // level_idc; `h264_level` picks it
  bool cabac = true;  // the entropy coder: CABAC, or CAVLC (all Baseline has)

  int mb_width() const { return (width + 15) / 16; }
  int mb_height() const { return (height + 15) / 16; }
};

// frame_num and the picture order count wrap at these many bits.
constexpr int kH264FrameNumBits = 8;
constexpr int kH264OrderBits = 9;
constexpr int kH264InitQp = 26;

// The lowest level_idc (the standard's table A-1) whose picture size, macroblock rate and
// bitrate hold the stream; 62, the highest, when none does.
int h264_level(const H264Stream& s);

struct H264Slice {
  bool key = false;    // an IDR picture's I slice, else a P slice off the picture before
  uint32_t frame = 0;  // pictures since the last IDR picture
  uint32_t idr = 0;    // the IDR picture's id, differing from the one before
  int qp_delta = 0;    // the slice's quantiser over kH264InitQp
};

// Whole NAL units (their header byte, emulation prevention bytes in), with no start code.
std::vector<uint8_t> h264_sps(const H264Stream& s);
std::vector<uint8_t> h264_pps(const H264Stream& s);
// The slice's NAL header and slice header, up to where the macroblocks start: `bits` of them
// are the header's (the last byte padded with zeros), before any emulation prevention.
std::vector<uint8_t> h264_slice_header(const H264Stream& s, const H264Slice& slice, size_t& bits);

// `rbsp` with an emulation prevention byte (03) wherever two zeros are followed by 0..3, so no
// start code can appear inside a NAL unit.
std::vector<uint8_t> with_escapes(const std::vector<uint8_t>& rbsp);

}  // namespace ge::capture
