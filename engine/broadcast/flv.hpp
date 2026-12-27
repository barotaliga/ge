// FLV'S TAGS, which are RTMP's audio and video messages byte for byte: a track's packet (the form
// Matroska and MP4 carry, capture/mux.hpp) with the few bytes in front of it that say its codec,
// its keyframe and whether it is the codec's own record.
//
//   H.264, AAC        the tags every service has taken since FLV was new: the codec's number, then
//                     "record" or "packet"
//   HEVC, AV1, Opus   ENHANCED RTMP's (Veovera's published extension, v1 for the video and v2 for
//                     the sound): a marker bit and the codec's four letters
//
// `FlvFile` writes the same tags as an .flv file, the form the lab's own ingest keeps what it was
// sent in, which ffmpeg reads.
//
// ge:summary A track's packets as FLV tags: H.264, AAC, and Enhanced RTMP's HEVC, AV1 and Opus
// ge:keywords flv tag enhanced-rtmp fourcc hvc1 av01 opus avc aac sequence-header onmetadata
// ge:skill replay
// ge:test tests/broadcast_rtmp_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "capture/matroska.hpp"

namespace ge::broadcast {

enum class FlvVideo : uint8_t { kNone, kH264, kHevc, kAv1 };
enum class FlvAudio : uint8_t { kNone, kAac, kOpus };

// By the track's codec id (V_MPEG4/ISO/AVC, A_AAC, …); kNone for one a stream cannot carry.
FlvVideo flv_video(std::string_view codec);
FlvAudio flv_audio(std::string_view codec);
// The codec's four letters: "avc1", "hvc1", "av01", "mp4a", "Opus".
std::string_view fourcc(FlvVideo v);
std::string_view fourcc(FlvAudio a);

// The message that opens a track: the codec's own record (its codec private).
std::vector<uint8_t> flv_video_record(FlvVideo c, std::span<const uint8_t> codec_private);
std::vector<uint8_t> flv_audio_record(FlvAudio c, std::span<const uint8_t> codec_private);
// One packet.
std::vector<uint8_t> flv_video_packet(FlvVideo c, bool key, std::span<const uint8_t> data);
std::vector<uint8_t> flv_audio_packet(FlvAudio c, std::span<const uint8_t> data);

// A message read back: what the ingest and the tests see.
struct FlvTag {
  FlvVideo video = FlvVideo::kNone;
  FlvAudio audio = FlvAudio::kNone;
  bool record = false;
  bool key = false;
  std::span<const uint8_t> data;
};
bool read_flv_video(std::span<const uint8_t> message, FlvTag& out);
bool read_flv_audio(std::span<const uint8_t> message, FlvTag& out);

// `onMetaData`'s value: the size, the rates and the codecs.
std::vector<uint8_t> flv_metadata(const capture::MatroskaOptions& tracks, int64_t video_bitrate,
                                  int64_t audio_bitrate);

// An .flv in memory.
class FlvFile {
 public:
  FlvFile();
  // Tag types: 8 audio, 9 video, 18 metadata.
  void tag(uint8_t type, uint32_t ms, std::span<const uint8_t> message);
  const std::vector<uint8_t>& bytes() const { return bytes_; }

 private:
  std::vector<uint8_t> bytes_;
};

}  // namespace ge::broadcast
