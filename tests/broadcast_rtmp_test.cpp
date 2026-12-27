// RTMP and FLV as bytes: AMF0 round trips, chunks put together again from any cut and any header
// form, the tags of every codec, and a client played through a whole session by hand.
//
// ge:summary AMF0, RTMP's chunks, FLV and Enhanced RTMP tags, the client's session byte by byte
// ge:keywords broadcast rtmp amf0 chunk flv enhanced-rtmp client test
// ge:skill replay net
#include <algorithm>
#include <span>
#include <string>
#include <vector>

#include "broadcast/amf0.hpp"
#include "broadcast/flv.hpp"
#include "broadcast/ingest.hpp"
#include "broadcast/rtmp.hpp"
#include "broadcast/rtmp_chunks.hpp"
#include "check.hpp"

using namespace ge::broadcast;

namespace {

std::vector<uint8_t> bytes_of(size_t n, uint8_t first) {
  std::vector<uint8_t> v(n);
  for (size_t i = 0; i < n; i++) v[i] = static_cast<uint8_t>(first + i * 7);
  return v;
}

// Client and ingest passed each other's bytes until neither has more to say.
void talk(RtmpClient& c, LabIngest& s, std::string* seen = nullptr) {
  for (int i = 0; i < 20; i++) {
    std::vector<uint8_t> there, back;
    c.take(there);
    if (!there.empty()) s.put(there, i);
    s.take(back);
    if (seen) seen->append(back.begin(), back.end());
    if (!back.empty()) c.put(back);
    if (there.empty() && back.empty()) return;
  }
}

const Ingest kTo{true, "ingest.test", 443, "app"};

}  // namespace

TEST(broadcast_amf0_round_trip) {
  std::vector<uint8_t> v;
  amf_write(v, Amf::of("onStatus"));
  amf_write(v, Amf::of(5.5));
  amf_write(v, Amf::null());
  amf_write(v, Amf::object({{"level", Amf::of("status")},
                            {"live", Amf::of(true)},
                            {"list", Amf::array({Amf::of("av01"), Amf::of("hvc1")})}}));
  amf_write(v, Amf::ecma({{"width", Amf::of(1280.0)}}));
  std::vector<Amf> back;
  CHECK(amf_read_all(v, back));
  CHECK((back.size()) == (size_t{5}));
  CHECK((back[0].text) == (std::string("onStatus")));
  CHECK_BITS(back[1].number, 5.5);
  CHECK(back[3].words("level") == "status");
  CHECK(back[3].find("live")->yes);
  CHECK((back[3].find("list")->items[1].text) == (std::string("hvc1")));
  CHECK_BITS(back[4].find("width")->number, 1280.0);
  // Cut anywhere but between values, it does not read, and nothing past the end is looked at.
  int whole = 0;
  for (size_t n = 0; n < v.size(); n++) {
    whole += amf_read_all(std::span(v).first(n), back) ? 1 : 0;
  }
  CHECK(whole == 5);  // nothing at all, and after each of the first four
}

TEST(broadcast_rtmp_chunks_from_any_cut) {
  RtmpChunkWriter w;
  std::vector<uint8_t> wire;
  const std::vector<uint8_t> small = bytes_of(40, 1), large = bytes_of(10'000, 9);
  w.write(kRtmpAudio, 1, 20, small, wire);
  w.set_chunk_size(4096, wire);
  w.write(kRtmpVideo, 1, 0x1234567, large, wire);  // a time past 24 bits, in three chunks
  w.write(kRtmpAudio, 1, 40, small, wire);
  w.write(kRtmpData, 1, 0, {}, wire);
  for (const size_t cut : {size_t{1}, size_t{3}, size_t{700}, wire.size()}) {
    RtmpChunkReader r;
    std::vector<RtmpMessage> got;
    for (size_t at = 0; at < wire.size(); at += cut) {
      r.put(std::span(wire).subspan(at, std::min(cut, wire.size() - at)));
      RtmpMessage m;
      while (r.next(m)) got.push_back(m);
    }
    CHECK(!r.broken());
    CHECK((got.size()) == (size_t{4}));
    if (got.size() != 4) continue;
    CHECK(got[0].data == small && got[0].ms == 20 && got[0].type == kRtmpAudio);
    CHECK(got[1].data == large && got[1].ms == 0x1234567 && got[1].stream == 1);
    CHECK(got[2].ms == 40);
    CHECK(got[3].data.empty());
  }
}

TEST(broadcast_rtmp_chunks_with_short_headers) {
  // Two sounds and a picture's chunk between them, as a service may send: full, the same but for
  // the time (form 2), and nothing new (form 3: the same step again).
  const std::vector<uint8_t> wire = {
      0x04, 0,    0,    100, 0,    0,    2, 8, 1,   0, 0, 0, 0xAA, 0xBB,  // 100 ms
      0x84, 0,    0,    23,  0xCC, 0xDD,                                  // 23 later
      0xC4, 0xEE, 0xFF,                                                   // and 23 more
      0x44, 0,    0,    7,   0,    0,    1, 9, 0x11};  // form 1: another length and type
  RtmpChunkReader r;
  r.put(wire);
  RtmpMessage m;
  std::vector<uint32_t> times;
  while (r.next(m)) times.push_back(m.ms);
  CHECK(times == (std::vector<uint32_t>{100, 123, 146, 153}));
  CHECK(m.type == kRtmpVideo && m.data == std::vector<uint8_t>{0x11});
  // A later chunk of a stream that never began, or a message past the most: refused, not read.
  RtmpChunkReader bad;
  bad.put(std::vector<uint8_t>{0xC7, 1, 2, 3});
  CHECK(!bad.next(m) && bad.broken());
  RtmpChunkReader tight(1);
  tight.put(wire);
  CHECK(!tight.next(m) && tight.broken());
}

TEST(broadcast_flv_tags_of_every_codec) {
  const std::vector<uint8_t> data = bytes_of(33, 3);
  for (const FlvVideo c : {FlvVideo::kH264, FlvVideo::kHevc, FlvVideo::kAv1}) {
    FlvTag t;
    const auto record = flv_video_record(c, data);
    CHECK(read_flv_video(record, t) && t.record && t.video == c);
    CHECK(std::equal(t.data.begin(), t.data.end(), data.begin(), data.end()));
    for (const bool key : {true, false}) {
      const auto packet = flv_video_packet(c, key, data);
      CHECK(read_flv_video(packet, t) && !t.record && t.video == c && t.key == key);
      CHECK(std::equal(t.data.begin(), t.data.end(), data.begin(), data.end()));
    }
  }
  for (const FlvAudio c : {FlvAudio::kAac, FlvAudio::kOpus}) {
    FlvTag t;
    const auto record = flv_audio_record(c, data), packet = flv_audio_packet(c, data);
    CHECK(read_flv_audio(record, t) && t.record && t.audio == c);
    CHECK(read_flv_audio(packet, t) && !t.record && t.audio == c);
    CHECK(std::equal(t.data.begin(), t.data.end(), data.begin(), data.end()));
  }
  // The first bytes as the specifications give them.
  CHECK(flv_video_packet(FlvVideo::kH264, true, {}) == (std::vector<uint8_t>{0x17, 1, 0, 0, 0}));
  CHECK(flv_video_packet(FlvVideo::kHevc, false, {}) ==
        (std::vector<uint8_t>{0xA3, 'h', 'v', 'c', '1'}));
  CHECK(flv_video_record(FlvVideo::kAv1, {}) == (std::vector<uint8_t>{0x90, 'a', 'v', '0', '1'}));
  CHECK(flv_audio_packet(FlvAudio::kOpus, {}) == (std::vector<uint8_t>{0x91, 'O', 'p', 'u', 's'}));
}

TEST(broadcast_rtmp_client_publishes) {
  const StreamKey key("abcd-1234-efgh");
  IngestRules rules;
  rules.key = key;
  rules.window = 2000;
  rules.ping = true;
  IngestRecord record;
  LabIngest server(rules, record);
  RtmpClient client(kTo, key, FlvVideo::kH264, FlvAudio::kAac);
  talk(client, server);
  CHECK(client.state() == RtmpState::kLive);
  const std::vector<uint8_t> picture = bytes_of(9000, 5);
  client.send(kRtmpVideo, 0, flv_video_packet(FlvVideo::kH264, true, picture));
  client.send(kRtmpAudio, 3, flv_audio_packet(FlvAudio::kAac, bytes_of(100, 8)));
  talk(client, server);
  CHECK((record.pictures.size()) == (size_t{1}));
  CHECK(record.pictures.size() == 1 && record.pictures[0].bytes == picture.size());
  CHECK((record.sounds) == (int64_t{1}));
  CHECK((record.pongs) == (int64_t{1}));
  CHECK(client.acknowledged() > 9000);
  client.finish();
  talk(client, server);
  CHECK(record.goodbye && client.state() == RtmpState::kEnded && client.why().empty());
}

TEST(broadcast_rtmp_refusals_hide_the_key) {
  const StreamKey key("abcd-1234-efgh?bandwidthtest=true");
  IngestRules rules;
  rules.refuse = true;
  IngestRecord record;
  LabIngest server(rules, record);
  RtmpClient client(kTo, key, FlvVideo::kH264, FlvAudio::kAac);
  std::string seen;
  talk(client, server, &seen);
  CHECK(seen.find("abcd-1234") != std::string::npos);  // the server did say it
  CHECK(client.state() == RtmpState::kEnded && client.refused());
  CHECK(client.why() == "the service ended the stream: Stream <key hidden> is not allowed.");

  // A service that lists its codecs and leaves ours out is not sent any.
  rules = {};
  rules.codecs = {"hvc1"};
  LabIngest picky(rules, record);
  RtmpClient av1(kTo, key, FlvVideo::kAv1, FlvAudio::kAac);
  talk(av1, picky);
  CHECK(av1.refused() && av1.why().find("AV1") != std::string::npos);
  LabIngest takes(rules, record);
  RtmpClient hevc(kTo, key, FlvVideo::kHevc, FlvAudio::kAac);
  talk(hevc, takes);
  CHECK(hevc.state() == RtmpState::kLive);
  // Not RTMP at all.
  RtmpClient web(kTo, key, FlvVideo::kH264, FlvAudio::kAac);
  const std::string html = "HTTP/1.1 400 Bad Request";
  web.put(std::vector<uint8_t>(html.begin(), html.end()));
  CHECK(web.state() == RtmpState::kEnded && !web.refused());
}
