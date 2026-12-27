// H.264 AND HEVC BITSTREAMS AS A FILE CARRIES THEM (docs/replays.md § The platform's encoders). An
// encoder outside Apple's hands its pictures back as an ANNEX B stream: NAL units, each led by a
// start code (00 00 01 or 00 00 00 01), with the parameter sets in the stream before a keyframe. A
// Matroska or MP4 track, and an FLV stream, carry them otherwise: each NAL unit led by its 4-byte
// length, and the parameter sets once, in the track's record (`avcC` for H.264, `hvcC` for
// HEVC). This turns the first into the second, for every platform encoder that needs it.
//
//   nal_units        the NAL units of an Annex B stream, as views into it, start codes left out
//   to_track         one picture's stream as the track's packet: the parameter sets, the access
//                    unit delimiter and the filler dropped, the rest led by its length
//   ParameterSets    the parameter sets met in a stream, and the record built from them
//   without_escapes  a NAL unit's bytes with the emulation prevention bytes (00 00 03) taken out
//
// ge:summary Annex B H.264 and HEVC to length-prefixed packets, and the avcC and hvcC records
// ge:keywords annex-b start-code nal nal-unit length-prefixed avcc hvcc sps pps vps parameter-sets
// ge:keywords h264 hevc emulation-prevention codec-private decoder-configuration-record
// ge:skill replay
// ge:test tests/capture_h264_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

namespace ge::capture {

enum class PlatformCodec : uint8_t { kH264, kHevc };

std::vector<std::span<const uint8_t>> nal_units(std::span<const uint8_t> annex_b);
// The NAL unit's type (H.264's 5 bits, HEVC's 6); -1 for an empty one.
int nal_type(PlatformCodec c, std::span<const uint8_t> nal);

struct ParameterSets {
  std::vector<uint8_t> vps, sps, pps;  // whole NAL units, HEVC's vps empty for H.264

  // The parameter sets in `annex_b` (each kind's last one kept).
  void take(PlatformCodec c, std::span<const uint8_t> annex_b);
  bool complete(PlatformCodec c) const {
    return sps.size() > 3 && !pps.empty() && (c == PlatformCodec::kH264 || !vps.empty());
  }
  // The `avcC` (H.264) or `hvcC` (HEVC) record, 4-byte lengths, 8-bit 4:2:0; empty when a set is
  // missing.
  std::vector<uint8_t> record(PlatformCodec c) const;
};

// The parameter sets a record names, as an Annex B stream (what a decoder outside Apple's is fed
// before the first picture); empty when it does not read.
std::vector<uint8_t> record_to_annex_b(PlatformCodec c, std::span<const uint8_t> record);
// A track's packet (length-prefixed) as Annex B; empty when a length runs past its end.
std::vector<uint8_t> track_to_annex_b(std::span<const uint8_t> packet);

// One picture's Annex B stream as a track's packet, appended to `out`; whether it is a keyframe
// a player can start at (an IDR picture, or HEVC's IDR and CRA).
bool to_track(PlatformCodec c, std::span<const uint8_t> annex_b, std::vector<uint8_t>& out);

std::vector<uint8_t> without_escapes(std::span<const uint8_t> nal);

}  // namespace ge::capture
