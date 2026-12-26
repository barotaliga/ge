// A file written whole or not at all: the bytes go to a temporary file beside it, whose name no
// other writer shares, and that is moved over the file. Two programs of the series started at once
// (two windows, a window and a server) may take the same game in, each through its own temporary
// file; the last one to finish leaves its copy.
//
// ge:summary Writes a file through a temporary one of its own and moves it into place
// ge:keywords put-file write-file atomic rename temporary part two-windows
// ge:skill classic vfs
// ge:test tests/classic_content_import_test.cpp
#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <span>
#include <string_view>
#include <system_error>

namespace ge::classic::content {

// Told how many of a file's bytes are through, every kToldEvery of them while
// there are more to come, for a progress bar.
using BytesTold = std::function<void(uint64_t)>;
inline constexpr uint64_t kToldEvery = uint64_t(4) << 20;

// Write `bytes` to `to`, making its folder. No error when the file holds them afterwards; else what
// went wrong, with the temporary file removed and the old file as it was.
std::error_code put_file(const std::filesystem::path& to, std::span<const uint8_t> bytes,
                         const BytesTold& told = {});
std::error_code put_file(const std::filesystem::path& to, std::string_view text);

}  // namespace ge::classic::content
