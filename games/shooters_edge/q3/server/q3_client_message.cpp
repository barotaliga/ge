// A client's message written and read, and the key of its moves.
//
// ge:summary Quake III Arena's client messages: the writers, the step readers, the moves' key
// ge:keywords q3 client-message clc usercmd move client-command hash-key move-key
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_client_message_test.cpp
#include "shooters_edge/q3/server/q3_client_message.hpp"

namespace shooters_edge::net {

std::string q3_wire_text(std::string_view text) {
  std::string out(text.substr(0, ge::gen3::kMaxString - 1));
  for (char& c : out)
    if (uint8_t(c) > 127 || c == '%') c = '.';
  return out;
}

int32_t q3_hash_key(std::string_view text, int most) {
  // Each character counts as a signed byte, weighted by its place.
  int32_t hash = 0;
  for (int i = 0; i < most && size_t(i) < text.size() && text[size_t(i)] != '\0'; i++)
    hash += int32_t(int8_t(text[size_t(i)])) * (119 + i);
  return hash ^ (hash >> 10) ^ (hash >> 20);
}

uint32_t q3_move_key(int32_t checksum_feed, int32_t message_acknowledged,
                     std::string_view server_command) {
  return uint32_t(checksum_feed) ^ uint32_t(message_acknowledged) ^
         uint32_t(q3_hash_key(server_command));
}

void q3_write_client_head(ge::gen3::BitWriter& w, const Q3ClientHead& head) {
  w.write_long(head.server_id);
  w.write_long(head.message_acknowledged);
  w.write_long(head.command_acknowledged);
}

void q3_write_client_command(ge::gen3::BitWriter& w, int32_t sequence, std::string_view text) {
  w.write_byte(kQ3ClcCommand);
  w.write_long(sequence);
  w.write_string(text);
}

void q3_write_client_moves(ge::gen3::BitWriter& w, bool delta, uint32_t key,
                           std::span<const Q3Command> moves) {
  if (moves.empty()) return;
  if (moves.size() > size_t(kQ3MovesAMessage)) moves = moves.last(size_t(kQ3MovesAMessage));
  w.write_byte(delta ? kQ3ClcMove : kQ3ClcMoveNoDelta);
  w.write_byte(int(moves.size()));
  Q3Command from = {};
  for (const Q3Command& move : moves) {
    q3_write_command_keyed(w, key, from, move);
    from = move;
  }
}

void q3_write_client_end(ge::gen3::BitWriter& w) { w.write_byte(kQ3ClcEnd); }

void q3_read_client_head(ge::gen3::BitReader& r, Q3ClientHead& head) {
  head.server_id = r.read_long();
  head.message_acknowledged = r.read_long();
  head.command_acknowledged = r.read_long();
}

int q3_read_client_op(ge::gen3::BitReader& r) { return r.read_byte(); }

void q3_read_client_command(ge::gen3::BitReader& r, int32_t& sequence, std::string& text) {
  sequence = r.read_long();
  text = r.read_string();
}

int q3_read_client_moves(ge::gen3::BitReader& r, uint32_t key, std::span<Q3Command> moves) {
  const int count = r.read_byte();
  if (count < 1 || count > kQ3MovesAMessage || size_t(count) > moves.size()) return 0;
  Q3Command from = {};
  for (int i = 0; i < count; i++) {
    q3_read_command_keyed(r, key, from, moves[size_t(i)]);
    from = moves[size_t(i)];
  }
  return count;
}

}  // namespace shooters_edge::net
