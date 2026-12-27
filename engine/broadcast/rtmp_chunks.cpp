// RTMP's chunks (rtmp_chunks.hpp).
//
// ge:summary The chunk writer and the reader that takes every header form
// ge:keywords rtmp chunk header fmt extended-timestamp abort message assembly
// ge:skill replay net
// ge:test tests/broadcast_rtmp_test.cpp
#include "broadcast/rtmp_chunks.hpp"

#include <algorithm>
#include <utility>

namespace ge::broadcast {

namespace {

constexpr uint32_t kExtended = 0xFFFFFF;
constexpr size_t kMostChannels = 64;

// The chunk stream each kind of message goes on: control on 2 by the protocol, the rest as every
// encoder does, so a picture's chunks never sit in a command's.
uint8_t channel_of(uint8_t type) {
  switch (type) {
    case kRtmpCommand:
      return 3;
    case kRtmpAudio:
      return 4;
    case kRtmpVideo:
      return 6;
    case kRtmpData:
      return 5;
    default:
      return 2;
  }
}

}  // namespace

void put_be(std::vector<uint8_t>& out, uint64_t v, int bytes) {
  for (int i = bytes - 1; i >= 0; i--) out.push_back(static_cast<uint8_t>(v >> (8 * i)));
}

uint32_t get_be(std::span<const uint8_t> in, size_t at, int bytes) {
  uint32_t v = 0;
  for (int i = 0; i < bytes; i++) v = v << 8 | in[at + static_cast<size_t>(i)];
  return v;
}

void RtmpChunkWriter::set_chunk_size(uint32_t size, std::vector<uint8_t>& out) {
  std::vector<uint8_t> v;
  put_be(v, size, 4);
  write(kRtmpChunkSize, 0, 0, v, out);
  chunk_ = size;
}

void RtmpChunkWriter::write(uint8_t type, uint32_t stream, uint32_t ms,
                            std::span<const uint8_t> data, std::vector<uint8_t>& out) const {
  const uint8_t channel = channel_of(type);
  const bool extended = ms >= kExtended;
  out.reserve(out.size() + data.size() + data.size() / chunk_ * 5 + 16);
  out.push_back(channel);  // form 0, the full header
  put_be(out, extended ? kExtended : ms, 3);
  put_be(out, data.size(), 3);
  out.push_back(type);
  for (int i = 0; i < 4; i++) out.push_back(static_cast<uint8_t>(stream >> (8 * i)));
  if (extended) put_be(out, ms, 4);
  for (size_t at = 0;;) {
    const size_t n = std::min<size_t>(chunk_, data.size() - at);
    out.insert(out.end(), data.begin() + static_cast<ptrdiff_t>(at),
               data.begin() + static_cast<ptrdiff_t>(at + n));
    at += n;
    if (at >= data.size()) return;
    out.push_back(static_cast<uint8_t>(3 << 6 | channel));
    if (extended) put_be(out, ms, 4);
  }
}

void RtmpChunkReader::put(std::span<const uint8_t> bytes) {
  // What was read leaves the front now and then, so a long stream moves its bytes once.
  if (at_ > 4096 && at_ * 2 > in_.size()) {
    in_.erase(in_.begin(), in_.begin() + static_cast<ptrdiff_t>(at_));
    at_ = 0;
  }
  in_.insert(in_.end(), bytes.begin(), bytes.end());
}

bool RtmpChunkReader::next(RtmpMessage& out) {
  while (!broken_) {
    bool whole = false;
    if (!chunk(whole, out)) return false;
    if (!whole) continue;
    if (out.type == kRtmpChunkSize && out.data.size() >= 4) {
      const uint32_t size = get_be(out.data, 0, 4) & 0x7FFFFFFF;
      if (size == 0) {
        broken_ = true;
        return false;
      }
      chunk_ = std::min(size, kExtended);
      continue;
    }
    if (out.type == kRtmpAbort && out.data.size() >= 4) {
      const auto it = channels_.find(get_be(out.data, 0, 4));
      if (it != channels_.end()) it->second.data.clear();
      continue;
    }
    return true;
  }
  return false;
}

// One chunk taken off the front, if it is all there; `whole` when it ended a message.
bool RtmpChunkReader::chunk(bool& whole, RtmpMessage& out) {
  const std::span<const uint8_t> in = std::span(in_).subspan(at_);
  if (in.empty()) return false;
  const int form = in[0] >> 6;
  uint32_t id = in[0] & 63;
  size_t at = 1;
  if (id < 2) {  // ids over 63 take one or two bytes more
    const size_t more = id + 1;
    if (in.size() < 1 + more) return false;
    id = 64U + in[1] + (more == 2 ? 256U * in[2] : 0U);
    at += more;
  }
  const size_t head = form == 0 ? 11 : form == 1 ? 7 : form == 2 ? 3 : 0;
  if (in.size() < at + head) return false;
  const auto it = channels_.find(id);
  const Channel* had = it == channels_.end() ? nullptr : &it->second;
  if ((form != 0 && !had) || (!had && channels_.size() >= kMostChannels)) {
    broken_ = true;
    return false;
  }
  Channel now;  // the header's fields; the bytes gathered stay where they are
  if (had) {
    now.ms = had->ms;
    now.delta = had->delta;
    now.length = had->length;
    now.stream = had->stream;
    now.type = had->type;
    now.extended = had->extended;
  }
  uint32_t time = 0;
  if (form <= 2) time = get_be(in, at, 3);
  if (form <= 1) {
    now.length = get_be(in, at + 3, 3);
    now.type = in[at + 6];
  }
  if (form == 0) {
    now.stream = in[at + 7] | static_cast<uint32_t>(in[at + 8]) << 8 |
                 static_cast<uint32_t>(in[at + 9]) << 16 | static_cast<uint32_t>(in[at + 10]) << 24;
  }
  at += head;
  if (form <= 2) now.extended = time == kExtended;
  if (now.extended) {
    if (in.size() < at + 4) return false;
    if (form <= 2) time = get_be(in, at, 4);
    at += 4;
  }
  const size_t gathered = had ? had->data.size() : 0;
  if (now.length > most_ || gathered > now.length) {
    broken_ = true;
    return false;
  }
  const size_t n = std::min<size_t>(chunk_, now.length - gathered);
  if (in.size() < at + n) return false;

  Channel& c = channels_[id];
  if (gathered == 0) {  // a message begins: its time
    if (form == 0) {
      now.ms = time;
      now.delta = 0;
    } else {
      if (form <= 2) now.delta = time;
      now.ms += now.delta;
    }
  }
  now.data = std::move(c.data);
  c = std::move(now);
  c.data.insert(c.data.end(), in.begin() + static_cast<ptrdiff_t>(at),
                in.begin() + static_cast<ptrdiff_t>(at + n));
  at_ += at + n;
  whole = c.data.size() == c.length;
  if (whole) {
    out.type = c.type;
    out.stream = c.stream;
    out.ms = c.ms;
    out.data = std::move(c.data);
    c.data = {};
  }
  return true;
}

}  // namespace ge::broadcast
