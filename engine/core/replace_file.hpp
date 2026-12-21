// A small file written whole or not at all: the bytes go to a file beside it, are checked to have
// reached it, and only then does it take the old one's place. A full disk or a crash midway
// leaves the old file as it was, so a player's settings or a server's accounts are never cut short.
//
//   std::string why;
//   if (!core::replace_file(path, text, &why)) say(why);
//
// A symbolic link is followed (the file it names is replaced, not the link); the old file's
// permissions are kept, or `kOwnerOnly` gives a file with a secret in it to its owner alone before
// a byte is written. The folder must exist.
//
// ge:summary A file replaced whole or left as it was: written beside, checked, renamed over
// ge:keywords replace-file atomic-write rename temp-file disk-full config-write crash-safe owner-only
// ge:skill write-code
// ge:test tests/core_replace_file_test.cpp
#pragma once

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>

namespace ge::core {

enum class FileGuard : uint8_t { kKeep, kOwnerOnly };

// False with `why` (what failed and what to check) and the old file untouched.
bool replace_file(const std::filesystem::path& path, std::span<const uint8_t> bytes,
                  std::string* why = nullptr, FileGuard guard = FileGuard::kKeep);
bool replace_file(const std::filesystem::path& path, std::string_view text,
                  std::string* why = nullptr, FileGuard guard = FileGuard::kKeep);

}  // namespace ge::core
