// A `.ged`'S CLOSING WORDS WITHOUT ITS PICTURES IN THE WAY: one word looked for in the file at
// rest, the values before it stepped over, so a list that wants the description (some hundred
// bytes) never reads the pictures (some ninety kilobytes) that lie before it; and the words changed
// in a whole file's bytes, everything that plays left as it is.
//
// ge:summary A .ged's closing words: one read off the file by name, or changed with all else kept
// ge:keywords closing-words trailer final-meta word seek tail-read closing_word reclose cut-short
// ge:skill replay
// ge:test tests/replay_pictures_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <istream>
#include <string>
#include <string_view>
#include <vector>

#include "replay/stream.hpp"

namespace ge::replay {

// The value of the closing word `key` in the `.ged` open in `in`, `size` bytes long; at most
// `most` bytes of it are believed. False: the file has no closing part, or no such word.
bool closing_word(std::istream& in, int64_t size, std::string_view key, int64_t most,
                  std::string& value);

// The recording's closing words handed to `change` and written back; a recording cut short
// (`was_open`) is closed after its last whole block. `change` returns false, with the reason in
// `error`, to leave the file as it was. False also when `file` is no `.ged`.
using ChangeWords = std::function<bool(Meta& words, bool was_open, std::string& error)>;
bool reclose(std::vector<uint8_t>& file, const ChangeWords& change, std::string& error);

}  // namespace ge::replay
