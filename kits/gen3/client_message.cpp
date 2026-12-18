// A client's message written and read, and the key of its moves.
//
// ge:summary Client messages: the writers, the step readers, the moves' key
// ge:keywords client-message clc client-command hash-key move-key
// ge:skill gen3 net
// ge:test tests/gen3_client_message_test.cpp
#include "gen3/client_message.hpp"

namespace ge::gen3 {

std::string wire_text(std::string_view text) {
  std::string out(text.substr(0, kMaxString - 1));
  for (char& c : out)
    if (uint8_t(c) > 127 || c == '%') c = '.';
  return out;
}

int32_t hash_key(std::string_view text, int most) {
  // Each character counts as a signed byte, weighted by its place.
  int32_t hash = 0;
  for (int i = 0; i < most && size_t(i) < text.size() && text[size_t(i)] != '\0'; i++)
    hash += int32_t(int8_t(text[size_t(i)])) * (119 + i);
  return hash ^ (hash >> 10) ^ (hash >> 20);
}

uint32_t move_key(int32_t checksum_feed, int32_t message_acknowledged,
                  std::string_view server_command) {
  return uint32_t(checksum_feed) ^ uint32_t(message_acknowledged) ^
         uint32_t(hash_key(server_command));
}

void write_client_head(BitWriter& w, const ClientHead& head) {
  w.write_long(head.server_id);
  w.write_long(head.message_acknowledged);
  w.write_long(head.command_acknowledged);
}

void write_client_command(BitWriter& w, int32_t sequence, std::string_view text) {
  w.write_byte(kClcCommand);
  w.write_long(sequence);
  w.write_string(text);
}

void write_client_end(BitWriter& w) { w.write_byte(kClcEnd); }

void read_client_head(BitReader& r, ClientHead& head) {
  head.server_id = r.read_long();
  head.message_acknowledged = r.read_long();
  head.command_acknowledged = r.read_long();
}

int read_client_op(BitReader& r) { return r.read_byte(); }

void read_client_command(BitReader& r, int32_t& sequence, std::string& text) {
  sequence = r.read_long();
  text = r.read_string();
}

}  // namespace ge::gen3
