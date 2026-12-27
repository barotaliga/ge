// A track's packets as FLV tags (flv.hpp).
//
// ge:summary FLV tag headers written and read, legacy and Enhanced RTMP's, and the .flv file
// ge:keywords flv tag enhanced-rtmp fourcc composition-time sequence-start coded-frames
// ge:skill replay
// ge:test tests/broadcast_rtmp_test.cpp
#include "broadcast/flv.hpp"

#include <algorithm>

#include "broadcast/amf0.hpp"

namespace ge::broadcast {

namespace {

// The first byte of an enhanced video tag: the marker, the frame's type, the packet's type.
constexpr uint8_t kExVideo = 0x80;
constexpr uint8_t kKey = 1, kInter = 2;
constexpr uint8_t kStart = 0;    // the codec's record
constexpr uint8_t kFrames = 1;   // a picture with its composition time (H.264, HEVC)
constexpr uint8_t kFramesX = 3;  // a picture shown when it is decoded: no composition time
// The sound's: format 9 is the marker, the low bits the packet's type.
constexpr uint8_t kExAudio = 0x90;
constexpr uint8_t kAacHead = 0xAF;  // AAC; the rate, depth and channels are fixed by the format

std::vector<uint8_t> with(std::vector<uint8_t> head, std::string_view letters,
                          std::span<const uint8_t> data) {
  head.reserve(head.size() + letters.size() + data.size());
  head.insert(head.end(), letters.begin(), letters.end());
  head.insert(head.end(), data.begin(), data.end());
  return head;
}

bool letters_are(std::span<const uint8_t> m, size_t at, std::string_view cc) {
  return m.size() >= at + 4 &&
         std::equal(cc.begin(), cc.end(), m.begin() + static_cast<ptrdiff_t>(at));
}

}  // namespace

FlvVideo flv_video(std::string_view codec) {
  if (codec == "V_MPEG4/ISO/AVC") return FlvVideo::kH264;
  if (codec == "V_MPEGH/ISO/HEVC") return FlvVideo::kHevc;
  if (codec == "V_AV1") return FlvVideo::kAv1;
  return FlvVideo::kNone;
}

FlvAudio flv_audio(std::string_view codec) {
  if (codec == "A_AAC") return FlvAudio::kAac;
  if (codec == "A_OPUS") return FlvAudio::kOpus;
  return FlvAudio::kNone;
}

std::string_view fourcc(FlvVideo v) {
  switch (v) {
    case FlvVideo::kH264:
      return "avc1";
    case FlvVideo::kHevc:
      return "hvc1";
    case FlvVideo::kAv1:
      return "av01";
    case FlvVideo::kNone:
      break;
  }
  return "";
}

std::string_view fourcc(FlvAudio a) {
  return a == FlvAudio::kAac ? "mp4a" : a == FlvAudio::kOpus ? "Opus" : "";
}

std::vector<uint8_t> flv_video_record(FlvVideo c, std::span<const uint8_t> codec_private) {
  if (c == FlvVideo::kH264) return with({kKey << 4 | 7, 0, 0, 0, 0}, "", codec_private);
  // AV1's record in the container has the sequence header after its four bytes; so has the tag.
  return with({kExVideo | kKey << 4 | kStart}, fourcc(c), codec_private);
}

std::vector<uint8_t> flv_audio_record(FlvAudio c, std::span<const uint8_t> codec_private) {
  if (c == FlvAudio::kAac) return with({kAacHead, 0}, "", codec_private);
  return with({kExAudio | kStart}, fourcc(c), codec_private);
}

std::vector<uint8_t> flv_video_packet(FlvVideo c, bool key, std::span<const uint8_t> data) {
  const uint8_t frame = key ? kKey : kInter;
  // Pictures are shown in the order they are coded: every composition time is 0.
  if (c == FlvVideo::kH264) {
    return with({static_cast<uint8_t>(frame << 4 | 7), 1, 0, 0, 0}, "", data);
  }
  const uint8_t type = c == FlvVideo::kHevc ? kFramesX : kFrames;
  return with({static_cast<uint8_t>(kExVideo | frame << 4 | type)}, fourcc(c), data);
}

std::vector<uint8_t> flv_audio_packet(FlvAudio c, std::span<const uint8_t> data) {
  if (c == FlvAudio::kAac) return with({kAacHead, 1}, "", data);
  return with({kExAudio | kFrames}, fourcc(c), data);
}

bool read_flv_video(std::span<const uint8_t> m, FlvTag& out) {
  out = {};
  if (m.size() < 5) return false;
  out.key = (m[0] >> 4 & 7) == kKey;
  if ((m[0] & kExVideo) == 0) {
    if ((m[0] & 15) != 7 || m[1] > 1) return false;
    out.video = FlvVideo::kH264;
    out.record = m[1] == 0;
    out.data = m.subspan(5);
    return true;
  }
  const uint8_t type = m[0] & 15;
  for (const FlvVideo c : {FlvVideo::kH264, FlvVideo::kHevc, FlvVideo::kAv1}) {
    if (letters_are(m, 1, fourcc(c))) out.video = c;
  }
  const size_t times = type == kFrames && out.video != FlvVideo::kAv1 ? 3 : 0;
  if (out.video == FlvVideo::kNone || m.size() < 5 + times ||
      (type != kStart && type != kFrames && type != kFramesX)) {
    return false;
  }
  out.record = type == kStart;
  out.data = m.subspan(5 + times);
  return true;
}

bool read_flv_audio(std::span<const uint8_t> m, FlvTag& out) {
  out = {};
  if (m.size() < 2) return false;
  if (m[0] >> 4 == 10) {
    out.audio = FlvAudio::kAac;
    out.record = m[1] == 0;
    out.data = m.subspan(2);
    return m[1] <= 1;
  }
  if ((m[0] & 0xF0) != kExAudio || !letters_are(m, 1, fourcc(FlvAudio::kOpus))) return false;
  out.audio = FlvAudio::kOpus;
  out.record = (m[0] & 15) == kStart;
  out.data = m.subspan(5);
  return (m[0] & 15) <= kFrames;
}

std::vector<uint8_t> flv_metadata(const capture::MatroskaOptions& tracks, int64_t video_bitrate,
                                  int64_t audio_bitrate) {
  // A codec's number where FLV has one, else its four letters read as a number.
  const auto letters = [](std::string_view cc) {
    uint32_t v = 0;
    for (const char c : cc) v = v << 8 | static_cast<uint8_t>(c);
    return static_cast<double>(v);
  };
  std::vector<std::pair<std::string, Amf>> f;
  f.emplace_back("duration", Amf::of(0.0));
  if (tracks.video) {
    const FlvVideo c = flv_video(tracks.video->codec);
    f.emplace_back("width", Amf::of(static_cast<double>(tracks.video->width)));
    f.emplace_back("height", Amf::of(static_cast<double>(tracks.video->height)));
    f.emplace_back("framerate", Amf::of(tracks.video->fps));
    f.emplace_back("videodatarate", Amf::of(static_cast<double>(video_bitrate) / 1000));
    f.emplace_back("videocodecid", Amf::of(c == FlvVideo::kH264 ? 7.0 : letters(fourcc(c))));
  }
  if (tracks.audio) {
    const FlvAudio c = flv_audio(tracks.audio->codec);
    f.emplace_back("audiosamplerate", Amf::of(static_cast<double>(tracks.audio->rate)));
    f.emplace_back("audiosamplesize", Amf::of(16.0));
    f.emplace_back("stereo", Amf::of(tracks.audio->channels == 2));
    f.emplace_back("audiodatarate", Amf::of(static_cast<double>(audio_bitrate) / 1000));
    f.emplace_back("audiocodecid", Amf::of(c == FlvAudio::kAac ? 10.0 : letters(fourcc(c))));
  }
  f.emplace_back("encoder", Amf::of(tracks.app));
  std::vector<uint8_t> out;
  amf_write(out, Amf::of("onMetaData"));
  amf_write(out, Amf::ecma(std::move(f)));
  return out;
}

FlvFile::FlvFile() : bytes_{'F', 'L', 'V', 1, 5, 0, 0, 0, 9, 0, 0, 0, 0} {}

void FlvFile::tag(uint8_t type, uint32_t ms, std::span<const uint8_t> m) {
  const auto put = [this](size_t v, int bytes) {
    while (bytes-- > 0) bytes_.push_back(static_cast<uint8_t>(v >> (8 * bytes)));
  };
  put(type, 1);
  put(m.size(), 3);
  put(ms, 3);
  put(ms >> 24, 1);  // the time's top byte comes last
  put(0, 3);         // the message stream, always 0 in a file
  bytes_.insert(bytes_.end(), m.begin(), m.end());
  put(m.size() + 11, 4);
}

}  // namespace ge::broadcast
