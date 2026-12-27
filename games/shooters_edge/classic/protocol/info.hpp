// THE INFO STRINGS of the classic protocol family, Quake's and Quake II's alike:
// `\key\value\key\value...`, a client's user info and the server info. No key or value holds `\` or
// `"`; keys are case-sensitive and at most 64 bytes; a user info is at most 1024 bytes and 128
// keys, the server info 512 bytes. Star keys (`*name`) are the server's alone: a client's `setinfo`
// on one is refused. A key set to the empty string is removed.
//
// NAMES (`sanitize_name`): any of `\`, CR, LF, `$`, `#`, `"`, `;` gives the default name; leading
// and trailing spaces are trimmed; "console" (any case) and an empty name give the default too.
// A name another client holds becomes `(N)name` cut to 10 characters, N the lowest free.
//
// ge:summary Info strings: get, set, remove and check; star keys; client names cleaned and unique
// ge:keywords info-string userinfo serverinfo star-keys setinfo info_get info_set info_remove
// ge:keywords info_valid sanitize_name unique_name default-name msg msg-level msg_level_of
// ge:keywords print_reaches print-level
// ge:skill classic shooter net
// ge:test tests/classic_protocol_test.cpp
#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ge::classic::protocol {

constexpr size_t kUserInfoBytes = 1024;
constexpr size_t kServerInfoBytes = 512;
constexpr size_t kInfoKeyBytes = 64;
// The user info key a program that plays by itself says so with ("1", the standalone bots' own),
// so a server tells it from a person in its status record.
inline constexpr const char* kInfoBotKey = "*bot";
constexpr int kInfoMaxKeys = 128;

std::string info_get(const std::string& info, const std::string& key);
// Sets (or removes, for an empty value) a key; false, the info unchanged, when the key or the
// value holds `\` or `"`, the key is too long, or the result would pass `limit` bytes.
bool info_set(std::string& info, const std::string& key, const std::string& value,
              size_t limit = kUserInfoBytes);
// `text` as a value may carry it: a quote read as an apostrophe, a backslash as a slash, a line
// break or another control byte as a space, cut to `most` bytes.
std::string info_words(std::string_view text, size_t most = 127);
void info_remove(std::string& info, const std::string& key);
// The pairs in order; false when the string is malformed (an odd count, an empty key, a quote).
bool info_pairs(const std::string& info, std::vector<std::pair<std::string, std::string>>& out);
// True when the string is a well-formed info string within `limit` and kInfoMaxKeys.
bool info_valid(const std::string& info, size_t limit = kUserInfoBytes);
// THE STRICT RULE a modern server holds a user info to (its `Malformed userinfo string.`): an
// optional `\` first, then keys and values by turns; a key may be empty, a value may not; every
// byte printable (32 to 126) but `"` and `;`; a key and a value under 64 bytes, the whole under
// 512. A high bit anywhere (a coloured name) fails it.
bool info_strict(const std::string& info);
// The info without the keys a starting `_` marks private (what other clients are sent).
std::string info_public(const std::string& info);

std::string sanitize_name(const std::string& name, const std::string& fallback = "player");
// `name`, or `(N)name` cut to 10 characters when `taken` already holds it.
std::string unique_name(const std::string& name, const std::vector<std::string>& taken);

// THE MESSAGE LEVEL. A client's user info key `msg` is the lowest print level it is sent (0 item
// pickups and up, 1 obituaries and up, 2 the server's high prints and up, 3 chat only). Read as a
// number held to 0..256, 0 when the key is missing. A print of `level` reaches a client at `msg`
// when the level is not below it; with `chat_always` (Quake's servers) chat, level 3, always does.
int msg_level_of(const std::string& value);
inline bool print_reaches(int level, int msg, bool chat_always) {
  return level >= msg || (chat_always && level >= 3);
}

}  // namespace ge::classic::protocol
