// QUAKE III ARENA'S CONNECTIONLESS PACKETS: the datagrams outside any channel, each four 0xFF
// bytes and then plain text, a command word and its arguments, with no end byte. They carry the
// handshake that opens a channel, a server's refusals, and the queries a browser sends.
//
// THE HANDSHAKE, a client's side first:
//
//   getchallenge                 ->
//                                <-  challengeResponse <number>
//   connect "<the client's info>" ->         (the info packed: § CONNECT)
//                                <-  connectResponse
//                                <-  print\n<why not>          (a refusal, in place of it)
//
// The challenge proves the client reads what is sent to its address; it comes back in the info
// (`challenge`), beside `protocol` (68) and `qport`, the number that names this client's channel
// when a router changes its port. A client repeats its last step until it is answered.
//
// CONNECT is the one packet whose text is packed: bytes 4 to 11 are `connect ` as they are, and
// what follows is the quoted info through the adaptive code (q3_adaptive.hpp). A SERVER's reader
// unpacks any packet that starts with `connect`; a client's never does (the `connectResponse` it
// is sent is plain).
//
// READING. The text up to the first newline or end is the packet's LINE, cut into words as a
// console would: blanks part words, quotes hold one together (and are dropped), `//` ends the
// line, `/* */` is skipped. A percent sign reads as a full stop. What follows the newline is the
// packet's REST (a refusal's words, a status answer's body).
//
// AN INFO STRING here is `\key\value\key\value`; a key is read whatever its case, and a key set
// goes to the front (so a connect packet's info starts with its challenge, qport and protocol).
//
// ge:summary Quake III Arena's connectionless packets: written, read into words, the connect
// ge:summary packet's packed info, info string keys
// ge:keywords q3 oob out-of-band connectionless getchallenge challengeresponse connect
// ge:keywords connectresponse print disconnect handshake qport challenge info-string userinfo
// ge:keywords q3_oob_text q3_oob_connect q3_read_oob q3_info_value q3_info_set tokenize q3_words
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_oob_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace shooters_edge::net {

constexpr size_t kQ3InfoChars = 1024;  // an info string's room, its end in
constexpr size_t kQ3OobWords = 1024;   // the most words a line is cut into

// A packet of `text` as it is: the marker and the text's bytes.
std::vector<uint8_t> q3_oob_text(std::string_view text);
// A client's connect packet for `info` (§ CONNECT).
std::vector<uint8_t> q3_oob_connect(std::string_view info);

struct Q3OobPacket {
  std::string line;                // the text up to its first newline
  std::vector<std::string> words;  // the line's words; [0] is the command
  std::string rest;                // what follows the newline
  // The command, or nothing for an empty line.
  std::string_view command() const { return words.empty() ? std::string_view() : words[0]; }
  // Word `i`, or nothing past the last.
  std::string_view word(size_t i) const { return i < words.size() ? words[i] : std::string_view(); }
};

// One connectionless datagram read; false when it does not start with the marker. `by_server`:
// the reader is a server's (§ CONNECT).
bool q3_read_oob(std::span<const uint8_t> datagram, Q3OobPacket& out, bool by_server = true);

// A line cut into words (§ READING), added to `words` up to kQ3OobWords of them: a
// connectionless packet's line, and a command a client or a server sends in band.
void q3_words(std::string_view line, std::vector<std::string>& words);

// True when `a` and `b` are the same letters, case set aside (how a command word is matched).
bool q3_same_word(std::string_view a, std::string_view b);

// `key`'s value in an info string, or nothing.
std::string q3_info_value(std::string_view info, std::string_view key);
// `key` set to `value`: the pair goes to the FRONT, the key's old pair (found by its exact case)
// taken out first; an empty value only takes it out. False, the info unchanged, when the key or
// the value holds `\`, `;` or `"`; false with the old pair gone when the result would pass
// kQ3InfoChars.
bool q3_info_set(std::string& info, std::string_view key, std::string_view value);

// A whole number at the start of `text` as a C library reads one (blanks, a sign, digits; 0 for
// none), held to 32 bits.
int32_t q3_number(std::string_view text);

}  // namespace shooters_edge::net
