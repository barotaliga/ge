// The parts of a server message that hold no record: server commands, config strings, download
// blocks, and a config string's change taken from a command.
//
// ge:summary Server messages' record-free parts: commands, config strings, downloads, cs changes
// ge:keywords server-message server-command config-string download bcs0 bcs1 bcs2
// ge:keywords take_string_command write_server_command
// ge:skill gen3 net
// ge:test tests/gen3_server_message_test.cpp
#include "gen3/server_message.hpp"

#include "gen3/oob.hpp"

namespace ge::gen3 {

namespace server_message_detail {

bool fail(std::string& error, std::string what) {
  error = std::move(what);
  return false;
}

void read_command(int32_t& command_sequence, std::span<std::string, kReliableCommands> commands,
                  BitReader& r, MessageNews& news) {
  const int32_t sequence = r.read_long();
  std::string text = r.read_string();
  if (news.last_sent < news.first_sent) news.first_sent = sequence;
  news.last_sent = sequence;
  if (command_sequence >= sequence) return;  // a repeat
  command_sequence = sequence;
  commands[size_t(sequence & (kReliableCommands - 1))] = std::move(text);
  if (news.last_command < news.first_command) news.first_command = sequence;
  news.last_command = sequence;
}

bool read_config_string(std::vector<std::string>& strings, size_t& chars, BitReader& r,
                        std::string& error) {
  const int index = r.read_short();
  if (index < 0 || index >= kConfigStrings)
    return fail(error, "a game state's config string has index " + std::to_string(index) +
                           ", past the " + std::to_string(kConfigStrings) + " there are");
  std::string text = r.read_big_string();
  chars += text.size() + 1;
  if (chars > kGameStateChars)
    return fail(error, "a game state's config strings pass their room of " +
                           std::to_string(kGameStateChars) + " characters");
  strings[size_t(index)] = std::move(text);
  return true;
}

bool read_download(BitReader& r, MessageNews& news, std::string& error) {
  DownloadBlock d;
  d.block = r.read_short() & 0xFFFF;
  if (d.block == 0) {
    d.file_size = r.read_long();
    if (d.file_size < 0) {
      d.refusal = r.read_string();
      news.downloads.push_back(std::move(d));
      return true;
    }
  }
  const int size = r.read_short();
  if (size < 0 || size_t(size) > kMaxMessage)
    return fail(error, "a download block's length is " + std::to_string(size));
  d.bytes.resize(size_t(size));
  r.read_data(d.bytes);
  news.downloads.push_back(std::move(d));
  return true;
}

}  // namespace server_message_detail

void write_server_command(BitWriter& w, int32_t sequence, std::string_view text) {
  w.write_byte(kSvcServerCommand);
  w.write_long(sequence);
  w.write_string(text);
}

int take_string_command(std::vector<std::string>& strings, std::string& pieces, std::string& text) {
  std::vector<std::string> words;
  line_words(text, words);
  const auto word = [&words](size_t i) { return i < words.size() ? words[i] : std::string(); };
  if (word(0) == "bcs0") {
    pieces = "cs " + word(1) + " \"" + word(2);
    return -1;
  }
  if (word(0) == "bcs1") {
    pieces += word(2);
    return -1;
  }
  if (word(0) == "bcs2") {
    text = pieces + word(2) + "\"";
    pieces.clear();
    words.clear();
    line_words(text, words);
  }
  if (word(0) != "cs") return -1;
  const int index = packet_number(word(1));
  if (index < 0 || index >= kConfigStrings || size_t(index) >= strings.size()) return -1;
  std::string value;
  for (size_t i = 2; i < words.size(); i++) {
    if (i > 2) value += ' ';
    value += words[i];
  }
  strings[size_t(index)] = std::move(value);
  return index;
}

}  // namespace ge::gen3
