// The remote console's working at a server end (server_end.hpp): one packet's password checked and
// its line kept for the host, and what the line printed sent back in packets. Part of
// server_end_impl.hpp, which includes it.
//
// ge:summary The server end's remote console: the password, the line kept, the answer in packets
// ge:keywords server-rcon rcon remote-console rcon-line password server_rcon_answer
// ge:skill gen3 net
// ge:test tests/gen3_server_end_test.cpp
#pragma once

#include "gen3/oob.hpp"
#include "gen3/server_end.hpp"

namespace ge::gen3 {

namespace server_end_detail {
template <class G>
void put_text(ServerEnd<G>& end, const ge::net::Address& to, std::string_view text);
}

namespace server_end_detail {

// What follows the password in an `rcon` packet's line, as written: the line the console runs.
inline std::string_view rcon_line(std::string_view text) {
  const auto blanks = [&text] {
    while (!text.empty() && static_cast<unsigned char>(text.front()) <= ' ') text.remove_prefix(1);
  };
  const auto word = [&text] {
    if (!text.empty() && text.front() == '"') {
      const size_t close = text.find('"', 1);
      text.remove_prefix(close == std::string_view::npos ? text.size() : close + 1);
      return;
    }
    while (!text.empty() && static_cast<unsigned char>(text.front()) > ' ') text.remove_prefix(1);
  };
  blanks(), word();  // the packet's own word
  blanks(), word();  // the password
  blanks();
  return text;
}

template <class G>
void take_rcon(ServerEnd<G>& end, const ge::net::Address& from, const OobPacket& packet,
               int32_t now_ms) {
  if (end.rcon_read && now_ms - end.rcon_ms < end.config.rcon_gap_ms) return;  // guesses, slowed
  end.rcon_read = true;
  end.rcon_ms = now_ms;
  const std::string line(rcon_line(packet.line));
  const std::string& password = end.config.rcon_password;
  if (password.empty() || packet.word(1) != password) {
    end.rcon_refused++;
    end.rcon_notes.push_back("Bad rcon from " + ge::net::to_string(from) + ": " + line);
    put_text(end, from,
             password.empty() ? "print\nNo rconpassword set on the server.\n"
                              : "print\nBad rconpassword.\n");
    return;
  }
  end.rcon_runs++;
  end.rcon_notes.push_back("Rcon from " + ge::net::to_string(from) + ": " + line);
  end.rcon_asked.push_back({from, line});
}

}  // namespace server_end_detail

template <class G>
void server_rcon_answer(ServerEnd<G>& end, const ge::net::Address& to, std::string_view text) {
  std::string packet;
  const auto flush = [&] {
    server_end_detail::put_text(end, to, "print\n" + packet);
    packet.clear();
  };
  bool sent = false;
  while (!text.empty()) {
    const size_t stop = text.find('\n');
    std::string_view row = text.substr(0, stop == std::string_view::npos ? text.size() : stop + 1);
    text.remove_prefix(row.size());
    if (!packet.empty() && packet.size() + row.size() > kRconPacket) flush(), sent = true;
    for (; row.size() > kRconPacket; row.remove_prefix(kRconPacket)) {  // one line too long
      packet = row.substr(0, kRconPacket);
      flush(), sent = true;
    }
    packet += row;
  }
  if (!packet.empty() || !sent) flush();
}

}  // namespace ge::gen3
