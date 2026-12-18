// Quake III Arena's connectionless packets (q3/server/q3_oob.hpp): a packet's bytes; a line cut
// into words with quotes and comments; a refusal's rest; the connect packet packed and read back,
// and the original program's packed bytes read; info keys read whatever their case and set at
// the front; numbers as the handshake reads them.
//
// ge:summary Test: Quake III Arena's connectionless packets, the connect packet and info keys
// ge:keywords test q3 oob connectionless connect challenge words quotes info-string number
// ge:skill net shooter testing
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "gen3/oob.hpp"

namespace {

TEST(a_packet_is_the_marker_and_its_text) {
  const std::vector<uint8_t> packet = ge::gen3::oob_text("getchallenge");
  CHECK(packet.size() == 4 + 12 && packet[0] == 0xFF && packet[3] == 0xFF && packet[4] == 'g');
  ge::gen3::OobPacket read;
  CHECK(ge::gen3::read_oob(packet, read));
  CHECK(read.command() == "getchallenge" && read.words.size() == 1 && read.rest.empty());
  // Not a connectionless packet: a channel's, a runt.
  const uint8_t channel[6] = {1, 0, 0, 0, 0xEF, 0xBE};
  CHECK(!ge::gen3::read_oob(channel, read));
  CHECK(!ge::gen3::read_oob(std::span<const uint8_t>(channel, 3), read));
  CHECK(read.command().empty() && read.word(3).empty());
}

TEST(only_a_servers_reader_unpacks) {
  // The answer to a connect starts with the same letters and is plain: a client reads it as is.
  ge::gen3::OobPacket read;
  CHECK(ge::gen3::read_oob(ge::gen3::oob_text("connectResponse"), read, false));
  CHECK(read.command() == "connectResponse" && read.words.size() == 1);
  const std::vector<uint8_t> packed = ge::gen3::oob_connect("\\name\\Ann");
  CHECK(ge::gen3::read_oob(packed, read) && read.word(1) == "\\name\\Ann");
  CHECK(ge::gen3::read_oob(packed, read, false) && read.word(1) != "\\name\\Ann");
}

TEST(a_line_is_cut_into_words) {
  ge::gen3::OobPacket read;
  CHECK(ge::gen3::read_oob(ge::gen3::oob_text("challengeResponse -1403256822"), read));
  CHECK(ge::gen3::same_word(read.command(), "challengeresponse"));
  CHECK(ge::gen3::packet_number(read.word(1)) == -1403256822);

  CHECK(ge::gen3::read_oob(
      ge::gen3::oob_text("rcon  \"two words\" three/*not this*/four // nor this"), read));
  CHECK(read.words.size() == 4);
  CHECK(read.word(1) == "two words" && read.word(2) == "three" && read.word(3) == "four");

  // A quote ends a word and starts the next; one left open runs to the line's end.
  CHECK(ge::gen3::read_oob(ge::gen3::oob_text("say\"hi there\" \"open"), read));
  CHECK(read.words.size() == 3 && read.word(1) == "hi there" && read.word(2) == "open");

  // A percent sign never reaches a format; a byte above 127 parts words.
  CHECK(ge::gen3::read_oob(ge::gen3::oob_text("echo 100%\xE9"
                                              "done"),
                           read));
  CHECK(read.words.size() == 3 && read.word(1) == "100." && read.word(2) == "done");
}

TEST(a_refusal_carries_its_words_after_the_line) {
  ge::gen3::OobPacket read;
  CHECK(ge::gen3::read_oob(ge::gen3::oob_text("print\nServer is full.\n"), read));
  CHECK(read.command() == "print" && read.rest == "Server is full.\n");
  CHECK(ge::gen3::read_oob(ge::gen3::oob_text("print\n50% \xFF"), read));
  CHECK(read.rest == "50. .");
}

TEST(a_connect_packet_carries_its_info_packed) {
  std::string info = "\\name\\Visor\\rate\\25000\\snaps\\20";
  CHECK(ge::gen3::packet_info_set(info, "protocol", "68"));
  CHECK(ge::gen3::packet_info_set(info, "qport", "48879"));
  CHECK(ge::gen3::packet_info_set(info, "challenge", "-1403256822"));
  CHECK(info ==
        "\\challenge\\-1403256822\\qport\\48879\\protocol\\68\\name\\Visor\\rate\\25000"
        "\\snaps\\20");
  const std::vector<uint8_t> packet = ge::gen3::oob_connect(info);
  // The command is plain; the info is not.
  CHECK(std::string(packet.begin() + 4, packet.begin() + 12) == "connect ");
  CHECK(packet[12] == 0 && packet[13] == info.size() + 2);
  ge::gen3::OobPacket read;
  CHECK(ge::gen3::read_oob(packet, read));
  CHECK(read.command() == "connect" && read.words.size() == 2 && read.word(1) == info);
  CHECK(ge::gen3::packet_number(ge::gen3::packet_info_value(read.word(1), "Protocol")) == 68);
  CHECK(ge::gen3::packet_number(ge::gen3::packet_info_value(read.word(1), "qport")) == 48879);
  CHECK(ge::gen3::packet_info_value(read.word(1), "password").empty());
}

TEST(the_original_programs_connect_packet_reads) {
  // The packed part's first bytes as the original program wrote them for this info; ours are the
  // same (the whole is held by the adaptive packing's own test).
  const std::string_view info =
      "\\challenge\\-1403256822\\qport\\48879\\protocol\\68\\name\\UnnamedPlayer\\rate\\25000"
      "\\snaps\\20\\model\\sarge\\headmodel\\sarge\\team_model\\james\\team_headmodel\\*james"
      "\\color1\\4\\color2\\5\\handicap\\100\\sex\\male\\cl_anonymous\\0\\cg_predictItems\\1"
      "\\teamtask\\0\\cl_guid\\0123456789ABCDEF0123456789ABCDEF";
  const std::vector<uint8_t> packet = ge::gen3::oob_connect(info);
  const std::vector<uint8_t> head = {0x01, 0x17, 0x44, 0x74, 0x30, 0x8e, 0x05, 0x0c,
                                     0xc7, 0x26, 0xc3, 0x14, 0xec, 0x8e, 0xf9, 0x67};
  CHECK(packet.size() == 12 + 222);
  CHECK(std::vector<uint8_t>(packet.begin() + 12, packet.begin() + 28) == head);
  ge::gen3::OobPacket read;
  CHECK(ge::gen3::read_oob(packet, read));
  CHECK(read.word(1) == info);
  CHECK(ge::gen3::packet_info_value(read.word(1), "cl_guid") == "0123456789ABCDEF0123456789ABCDEF");
  // Damage reads as something, never past its room.
  std::vector<uint8_t> cut(packet.begin(), packet.begin() + 30);
  CHECK(ge::gen3::read_oob(cut, read) && read.command() == "connect");
  cut[12] = 0xFF;
  cut[13] = 0xFF;
  CHECK(ge::gen3::read_oob(cut, read) && read.line.size() < 1024);
}

TEST(info_keys_are_set_at_the_front_and_refused_when_unsafe) {
  std::string info = "\\name\\Visor\\rate\\25000";
  CHECK(ge::gen3::packet_info_value(info, "NAME") == "Visor" &&
        ge::gen3::packet_info_value(info, "rate") == "25000");
  CHECK(ge::gen3::packet_info_set(info, "rate", "4000"));
  CHECK(info == "\\rate\\4000\\name\\Visor");
  CHECK(ge::gen3::packet_info_set(info, "name", ""));
  CHECK(info == "\\rate\\4000");
  CHECK(!ge::gen3::packet_info_set(info, "na\\me", "x") &&
        !ge::gen3::packet_info_set(info, "name", "a;b"));
  CHECK(!ge::gen3::packet_info_set(info, "name", "a\"b") && info == "\\rate\\4000");
  CHECK(!ge::gen3::packet_info_set(info, "long", std::string(1100, 'x')));
  // An info with no leading mark reads the same.
  CHECK(ge::gen3::packet_info_value("a\\1\\b\\2", "b") == "2" &&
        ge::gen3::packet_info_value("a\\1\\b", "b").empty());
}

TEST(numbers_read_as_the_handshake_reads_them) {
  CHECK(ge::gen3::packet_number("68") == 68 && ge::gen3::packet_number("  -12abc") == -12 &&
        ge::gen3::packet_number("") == 0);
  CHECK(ge::gen3::packet_number("abc") == 0 && ge::gen3::packet_number("+7") == 7);
  CHECK(ge::gen3::packet_number("2147483647") == 2147483647 &&
        ge::gen3::packet_number("-2147483648") == INT32_MIN);
}

}  // namespace
