// The client's own recording: the packets it was sent, its commands and its own voice
// (qw_record.hpp).
//
// ge:summary The client's recording written: the packets it read, its commands, its own voice
// ge:keywords record_start record_packet record_command record_own_voice client-recording
// ge:skill net shooter
// ge:test tests/shooters_edge_qw_record_test.cpp
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/games/q1/net/qw_record.hpp"
#include "shooters_edge/games/q1/net/qw_record_bytes.hpp"
#include "shooters_edge/net/protocol.hpp"

namespace shooters_edge::net {

namespace cl = shooters_edge::client;
using namespace record_bytes;  // NOLINT(google-build-using-namespace): the shared writers

namespace {
constexpr int kRecRead = 1;                 // a record of the packets read
constexpr size_t kRecordPacketMost = 1450;  // what a classic client reads of a packet, bytes
}  // namespace

void record_start(ClientRecorder& r, bool voice, int pack_level) {
  r = ClientRecorder{};
  r.voice = voice;
  if (voice) r.bytes = cl::voice_header(cl::DemoFormat::client);
  begin_pack(r, pack_level);
}

void record_stop(ClientRecorder& r) { end_pack(r); }

void record_packet(ClientRecorder& r, double time, std::span<const uint8_t> header,
                   std::span<const uint8_t> payload,
                   std::span<const std::pair<size_t, size_t>> messages) {
  std::vector<uint8_t> kept(header.begin(), header.end());
  for (const auto& [from, to] : messages) {
    // The settings sheet and a download's archive are the client's alone (QwClientEnd::sheet,
    // the download it is fetching): no window or file reads them, and the window's reader refuses
    // a message it does not know, dropping the join.
    if (payload[from] == svc::ge_sheet || payload[from] == svc::ge_origin ||
        payload[from] == svc::ge_moved ||
        ((payload[from] == svc::ge_point || payload[from] == svc::ge_trail ||
          payload[from] == svc::ge_aim || payload[from] == svc::ge_hit ||
          payload[from] == svc::ge_back || payload[from] == svc::ge_watched) &&
         !r.live)) {
      r.stripped++;
      continue;
    }
    if (payload[from] == svc::voice) {
      if (!r.voice && !r.live) {
        r.stripped++;
        continue;
      }
      r.voice_messages++;
    }
    kept.insert(kept.end(), payload.begin() + static_cast<std::ptrdiff_t>(from),
                payload.begin() + static_cast<std::ptrdiff_t>(to));
  }
  kept.insert(kept.end(), r.own.begin(), r.own.end());
  r.own.clear();
  // Its message is the line stuffed: the id, the text, the zero.
  if (!r.start_line.empty() && !header.empty() &&
      kept.size() + r.start_line.size() + 2 <= kRecordPacketMost) {
    kept.push_back(svc::stufftext);
    kept.insert(kept.end(), r.start_line.begin(), r.start_line.end());
    kept.push_back(0);
    r.start_line.clear();
  }
  put_f32(r.bytes, static_cast<float>(time));
  put_u8(r.bytes, kRecRead);
  put_i32(r.bytes, static_cast<int32_t>(kept.size()));
  r.bytes.insert(r.bytes.end(), kept.begin(), kept.end());
  r.packets++;
  feed(r);
}

void record_command(ClientRecorder& r, double time, const sh::MoveCmd& cmd) {
  put_f32(r.bytes, static_cast<float>(time));
  put_u8(r.bytes, 0);
  // The command struct: msec, three bytes of padding, the angles, the moves, buttons, impulse.
  put_u8(r.bytes, cmd.msec);
  for (int i = 0; i < 3; i++) put_u8(r.bytes, 0);
  for (int i = 0; i < 3; i++) put_f32(r.bytes, cmd.angles[i]);
  put_i16(r.bytes, cmd.forward);
  put_i16(r.bytes, cmd.side);
  put_i16(r.bytes, cmd.up);
  put_u8(r.bytes, cmd.buttons);
  put_u8(r.bytes, cmd.impulse);
  for (int i = 0; i < 3; i++) put_f32(r.bytes, cmd.angles[i]);  // the view's
  r.commands++;
  feed(r);
}

void record_own_voice(ClientRecorder& r, int slot, const ClcMsg& m) {
  if (!r.voice || slot < 0) return;
  SvcMsg v;
  v.id = svc::voice;
  v.ints = {slot, m.gen, m.seq};
  v.data = m.data;
  Scratch o;
  write_svc(o.w, v, WireCtx{});
  const std::span<const uint8_t> b = o.bytes();
  r.own.insert(r.own.end(), b.begin(), b.end());
  r.own_messages++;
}

}  // namespace shooters_edge::net
