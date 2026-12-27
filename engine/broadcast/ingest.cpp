// The lab's own ingest (ingest.hpp).
//
// ge:summary The ingest's handshake, its answers to a publisher and its record
// ge:keywords ingest rtmp server handshake publish record
// ge:skill replay labs
// ge:test tests/broadcast_stream_test.cpp
#include "broadcast/ingest.hpp"

#include <utility>

namespace ge::broadcast {

namespace {

constexpr size_t kHelloBytes = 1536;

Amf status(std::string_view level, std::string_view code, std::string_view description) {
  return Amf::object(
      {{"level", Amf::of(level)}, {"code", Amf::of(code)}, {"description", Amf::of(description)}});
}

}  // namespace

void LabIngest::take(std::vector<uint8_t>& out) {
  out.insert(out.end(), out_.begin(), out_.end());
  out_.clear();
}

void LabIngest::put(std::span<const uint8_t> bytes, int64_t now_ms) {
  if (closing_) return;
  received_ += bytes.size();
  if (said_hello_ < 2) {
    hello_.insert(hello_.end(), bytes.begin(), bytes.end());
    if (said_hello_ == 0 && hello_.size() >= 1 + kHelloBytes) {
      out_.push_back(3);
      for (size_t i = 0; i < kHelloBytes; i++) {
        out_.push_back(i < 8 ? uint8_t{0} : static_cast<uint8_t>(i * 29));
      }
      out_.insert(out_.end(), hello_.begin() + 1, hello_.begin() + 1 + kHelloBytes);
      said_hello_ = 1;
    }
    if (hello_.size() < 1 + 2 * kHelloBytes) return;
    said_hello_ = 2;
    reader_.put(std::span(hello_).subspan(1 + 2 * kHelloBytes));
    hello_.clear();
  } else {
    reader_.put(bytes);
  }
  RtmpMessage m;
  while (!closing_ && reader_.next(m)) message(m, now_ms);
  if (reader_.broken()) closing_ = true;
  if (rules_.window > 0 && received_ - told_ >= rules_.window) {
    told_ = received_;
    std::vector<uint8_t> v;
    put_be(v, received_ & 0xFFFFFFFF, 4);
    writer_.write(kRtmpAck, 0, 0, v, out_);
  }
}

void LabIngest::say(const std::vector<Amf>& v, uint32_t stream) {
  std::vector<uint8_t> body;
  for (const Amf& a : v) amf_write(body, a);
  writer_.write(kRtmpCommand, stream, 0, body, out_);
}

void LabIngest::message(const RtmpMessage& m, int64_t now_ms) {
  FlvTag tag;
  switch (m.type) {
    case kRtmpCommand: {
      std::vector<Amf> v;
      if (amf_read_all(m.data, v) && v.size() >= 2) command(v, m.stream);
      break;
    }
    case kRtmpVideo:
      if (!live_ || !read_flv_video(m.data, tag)) break;
      record_.file.tag(kRtmpVideo, m.ms, m.data);
      if (tag.record) {
        record_.records++;
      } else {
        record_.pictures.push_back(
            {static_cast<int64_t>(m.ms), now_ms, record_.connections, tag.key, tag.data.size()});
      }
      break;
    case kRtmpAudio:
      if (!live_ || !read_flv_audio(m.data, tag)) break;
      record_.file.tag(kRtmpAudio, m.ms, m.data);
      (tag.record ? record_.records : record_.sounds)++;
      break;
    case kRtmpData: {
      // "@setDataFrame" in front of what the file keeps.
      Amf first;
      size_t at = 0;
      if (!live_ || !amf_read(m.data, at, first) || first.text != "@setDataFrame") break;
      record_.file.tag(kRtmpData, m.ms, std::span(m.data).subspan(at));
      record_.records++;
      break;
    }
    case kRtmpControl:
      if (m.data.size() >= 6 && get_be(m.data, 0, 2) == 7 && get_be(m.data, 2, 4) == 4242) {
        record_.pongs++;
      }
      break;
    default:
      break;
  }
}

void LabIngest::command(const std::vector<Amf>& v, uint32_t stream) {
  const std::string_view name = v[0].text;
  const Amf& number = v[1];
  const std::string_view key = v.size() > 3 ? std::string_view(v[3].text) : std::string_view();
  if (name == "connect") {
    if (rules_.window > 0) {
      std::vector<uint8_t> w;
      put_be(w, rules_.window, 4);
      writer_.write(kRtmpWindow, 0, 0, w, out_);
      w.push_back(2);
      writer_.write(kRtmpBandwidth, 0, 0, w, out_);
    }
    writer_.set_chunk_size(4096, out_);
    Amf info = status("status", "NetConnection.Connect.Success", "Connection succeeded.");
    if (!rules_.codecs.empty()) {
      std::vector<Amf> list;
      list.reserve(rules_.codecs.size());
      for (const std::string& c : rules_.codecs) list.push_back(Amf::of(c));
      info.add("fourCcList", Amf::array(std::move(list)));
    }
    say({Amf::of("_result"), number, Amf::object({{"fmsVer", Amf::of("ge-lab")}}), info}, 0);
  } else if (name == "createStream") {
    say({Amf::of("_result"), number, Amf::null(), Amf::of(1.0)}, 0);
  } else if (name == "releaseStream" || name == "FCPublish") {
    // Many servers do not know these; an error is the harder answer to take.
    say({Amf::of("_error"), number, Amf::null(),
         status("error", "NetConnection.Call.Failed", "unknown call")},
        0);
  } else if (name == "publish") {
    record_.wrong_key = !rules_.key.empty() && StreamKey(key) != rules_.key;
    if (rules_.refuse || record_.wrong_key) {
      std::string why = "Stream ";
      why.append(key).append(" is not allowed.");
      say({Amf::of("onStatus"), Amf::of(0.0), Amf::null(),
           status("error", "NetStream.Publish.BadName", why)},
          stream);
      closing_ = true;
      return;
    }
    live_ = true;
    record_.connections++;
    say({Amf::of("onStatus"), Amf::of(0.0), Amf::null(),
         status("status", "NetStream.Publish.Start", "Publishing.")},
        stream);
    if (rules_.ping) {
      std::vector<uint8_t> p;
      put_be(p, 6, 2);
      put_be(p, 4242, 4);
      writer_.write(kRtmpControl, 0, 0, p, out_);
    }
  } else if (name == "deleteStream") {
    record_.goodbye = true;
    live_ = false;
    closing_ = true;
  }
}

}  // namespace ge::broadcast
