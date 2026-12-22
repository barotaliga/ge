// The remote console's packets (server_asks.hpp).
//
// ge:summary The remote console's request, one for every classic game, and the print answer read
// ge:keywords pack_rcon read_print_packet rcon remote-console
// ge:skill net shooter
// ge:test tests/shooters_edge_game_module_test.cpp
#include "shooters_edge/net/server_asks.hpp"

#include <algorithm>

namespace shooters_edge::net {

namespace {

constexpr std::string_view kOutOfBand = "\xff\xff\xff\xff";

}  // namespace

size_t pack_rcon(std::string_view password, std::string_view command, uint8_t* out, size_t cap) {
  const std::string_view quote = password.find(' ') != std::string_view::npos ? "\"" : "";
  std::string text(kOutOfBand);
  for (const std::string_view part :
       {std::string_view("rcon "), quote, password, quote, std::string_view(" "), command})
    text += part;
  text += '\0';
  if (text.size() > cap) return 0;
  std::copy(text.begin(), text.end(), out);
  return text.size();
}

bool read_print_packet(const uint8_t* data, size_t size, std::string& text) {
  const std::string_view packet(reinterpret_cast<const char*>(data), size);
  const std::string head = std::string(kOutOfBand) + "print\n";
  if (packet.substr(0, head.size()) != head) return false;
  const std::string_view said = packet.substr(head.size());
  text = said.substr(0, said.find('\0'));
  return true;
}

}  // namespace shooters_edge::net
