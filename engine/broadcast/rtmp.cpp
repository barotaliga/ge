// The RTMP client (rtmp.hpp).
//
// ge:summary The client's handshake, its commands and what it does with a server's answers
// ge:keywords rtmp client handshake commands onstatus ping acknowledgement window refused
// ge:skill replay net
// ge:test tests/broadcast_rtmp_test.cpp
#include "broadcast/rtmp.hpp"

#include <utility>

namespace ge::broadcast {

namespace {

constexpr uint8_t kVersion = 3;
constexpr size_t kHelloBytes = 1536;
constexpr uint32_t kChunk = 4096;
// The calls' numbers, by which the answers name them.
constexpr double kConnect = 1, kRelease = 2, kPublishAhead = 3, kCreate = 4, kPublish = 5;
// Enhanced RTMP's word for "this end can encode it".
constexpr double kCanEncode = 2;

bool wants_enhanced(FlvVideo v) { return v == FlvVideo::kHevc || v == FlvVideo::kAv1; }

}  // namespace

RtmpClient::RtmpClient(const Ingest& to, const StreamKey& key, FlvVideo video, FlvAudio audio)
    : to_(to), key_(key), video_(video), audio_(audio) {
  out_.reserve(1 + kHelloBytes);
  out_.push_back(kVersion);
  // A time of 0, four zeros, then bytes a server only repeats: nothing depends on what they are.
  for (size_t i = 0; i < kHelloBytes; i++) {
    out_.push_back(i < 8 ? uint8_t{0} : static_cast<uint8_t>(i * 151 >> 3));
  }
}

void RtmpClient::take(std::vector<uint8_t>& out) {
  out.insert(out.end(), out_.begin(), out_.end());
  out_.clear();
}

void RtmpClient::end(const std::string& why, bool refused) {
  if (state_ == RtmpState::kEnded) return;
  state_ = RtmpState::kEnded;
  why_ = redact(why, key_);
  refused_ = refused;
}

void RtmpClient::put(std::span<const uint8_t> bytes) {
  received_ += bytes.size();
  if (state_ == RtmpState::kHello) {
    hello_.insert(hello_.end(), bytes.begin(), bytes.end());
    hello();
    return;
  }
  reader_.put(bytes);
  RtmpMessage m;
  while (state_ != RtmpState::kEnded && reader_.next(m)) message(m);
  if (reader_.broken()) end("the server's answer is not a video stream's", false);
  // Acknowledged at half the window, so a server that waits for it never does.
  if (window_ > 0 && received_ - told_ >= window_ / 2) {
    told_ = received_;
    std::vector<uint8_t> v;
    put_be(v, received_ & 0xFFFFFFFF, 4);
    writer_.write(kRtmpAck, 0, 0, v, out_);
  }
}

void RtmpClient::hello() {
  if (!hello_.empty() && hello_[0] != kVersion) {
    end("the server does not speak RTMP", false);
    return;
  }
  // The version, the server's block, and ours given back.
  if (hello_.size() < 1 + 2 * kHelloBytes) return;
  out_.insert(out_.end(), hello_.begin() + 1, hello_.begin() + 1 + kHelloBytes);
  state_ = RtmpState::kAsking;
  writer_.set_chunk_size(kChunk, out_);

  std::vector<std::pair<std::string, Amf>> o;
  o.emplace_back("app", Amf::of(to_.app));
  o.emplace_back("type", Amf::of("nonprivate"));
  o.emplace_back("flashVer", Amf::of("FMLE/3.0 (compatible; ge)"));
  o.emplace_back("tcUrl", Amf::of(to_.url()));
  std::vector<Amf> list;
  if (wants_enhanced(video_)) {
    list.push_back(Amf::of(fourcc(video_)));
    o.emplace_back("videoFourCcInfoMap",
                   Amf::object({{std::string(fourcc(video_)), Amf::of(kCanEncode)}}));
  }
  if (audio_ == FlvAudio::kOpus) {
    list.push_back(Amf::of(fourcc(audio_)));
    o.emplace_back("audioFourCcInfoMap",
                   Amf::object({{std::string(fourcc(audio_)), Amf::of(kCanEncode)}}));
  }
  if (!list.empty()) o.emplace_back("fourCcList", Amf::array(std::move(list)));
  std::vector<Amf> v{Amf::of("connect"), Amf::of(kConnect), Amf::object(std::move(o))};
  call(v, 0);

  const std::vector<uint8_t> rest(hello_.begin() + 1 + 2 * kHelloBytes, hello_.end());
  hello_.clear();
  hello_.shrink_to_fit();
  if (rest.empty()) return;
  received_ -= rest.size();
  put(rest);
}

void RtmpClient::call(const std::vector<Amf>& v, uint32_t stream) {
  std::vector<uint8_t> body;
  for (const Amf& a : v) amf_write(body, a);
  writer_.write(kRtmpCommand, stream, 0, body, out_);
}

void RtmpClient::message(const RtmpMessage& m) {
  switch (m.type) {
    case kRtmpAck:
      if (m.data.size() >= 4) {
        // 32 bits that wrap: the count moves on by the difference.
        const uint32_t now = get_be(m.data, 0, 4);
        acknowledged_ += static_cast<uint32_t>(now - static_cast<uint32_t>(acknowledged_));
      }
      break;
    case kRtmpWindow:
      if (m.data.size() >= 4) window_ = get_be(m.data, 0, 4);
      break;
    case kRtmpBandwidth:
      // Our own window, said back.
      if (m.data.size() >= 4) {
        writer_.write(kRtmpWindow, 0, 0, std::span(m.data).first(4), out_);
      }
      break;
    case kRtmpControl:
      if (m.data.size() >= 6 && get_be(m.data, 0, 2) == 6) {  // a ping: the same time as a pong
        std::vector<uint8_t> v;
        put_be(v, 7, 2);
        v.insert(v.end(), m.data.begin() + 2, m.data.begin() + 6);
        writer_.write(kRtmpControl, 0, 0, v, out_);
      }
      break;
    case kRtmpCommand: {
      std::vector<Amf> v;
      if (amf_read_all(m.data, v) && v.size() >= 2) command(v);
      break;
    }
    default:
      break;
  }
}

bool RtmpClient::takes_codecs(const Amf& info) {
  const auto has = [&](std::string_view map, std::string_view cc) {
    const Amf* m = info.find(map);
    const Amf* list = info.find("fourCcList");
    if (!m && (!list || list->items.empty())) return true;  // it does not say
    if (m && (m->find(cc) || m->find("*"))) return true;
    if (!list) return false;
    for (const Amf& i : list->items) {
      if (i.text == cc || i.text == "*") return true;
    }
    return false;
  };
  if (wants_enhanced(video_) && !has("videoFourCcInfoMap", fourcc(video_))) {
    end(video_ == FlvVideo::kHevc ? "the service does not take HEVC pictures; stream as H.264"
                                  : "the service does not take AV1 pictures; stream as H.264",
        true);
    return false;
  }
  if (audio_ == FlvAudio::kOpus && !has("audioFourCcInfoMap", fourcc(audio_))) {
    end("the service does not take Opus sound, and this system has no AAC encoder", true);
    return false;
  }
  return true;
}

void RtmpClient::command(const std::vector<Amf>& v) {
  const std::string_view name = v[0].text;
  const double number = v[1].number;
  const Amf none;
  const Amf& info = v.size() > 3 ? v[3] : none;
  const auto says = [&] {
    const std::string_view d = info.words("description");
    const std::string_view c = info.words("code");
    std::string s(d.empty() ? c : d);
    return s.empty() ? std::string("it gave no reason") : s;
  };
  if (name == "_result" && number == kConnect) {
    if (!takes_codecs(info)) return;
    const std::string stream(key_.secret());
    call({Amf::of("releaseStream"), Amf::of(kRelease), Amf::null(), Amf::of(stream)}, 0);
    call({Amf::of("FCPublish"), Amf::of(kPublishAhead), Amf::null(), Amf::of(stream)}, 0);
    call({Amf::of("createStream"), Amf::of(kCreate), Amf::null()}, 0);
  } else if (name == "_result" && number == kCreate) {
    stream_ =
        info.number >= 1 && info.number < 4294967295.0 ? static_cast<uint32_t>(info.number) : 1;
    call({Amf::of("publish"), Amf::of(kPublish), Amf::null(), Amf::of(key_.secret()),
          Amf::of("live")},
         stream_);
  } else if (name == "_error" && (number == kConnect || number == kCreate || number == kPublish)) {
    // `releaseStream` and `FCPublish` are courtesies many servers do not know.
    end("the service refused the stream: " + says(), true);
  } else if (name == "onStatus") {
    const std::string_view code = info.words("code");
    if (code == "NetStream.Publish.Start") {
      if (state_ == RtmpState::kAsking) state_ = RtmpState::kLive;
    } else if (info.words("level") == "error") {
      end("the service ended the stream: " + says(), true);
    }
  } else if (name == "close") {
    end("the service closed the stream", false);
  }
}

void RtmpClient::send(uint8_t type, uint32_t ms, std::span<const uint8_t> data) {
  if (state_ == RtmpState::kLive) writer_.write(type, stream_, ms, data, out_);
}

void RtmpClient::finish() {
  if (state_ != RtmpState::kLive) return;
  call({Amf::of("FCUnpublish"), Amf::of(6.0), Amf::null(), Amf::of(key_.secret())}, 0);
  call({Amf::of("deleteStream"), Amf::of(7.0), Amf::null(), Amf::of(static_cast<double>(stream_))},
       0);
  state_ = RtmpState::kEnded;
  why_.clear();
}

}  // namespace ge::broadcast
