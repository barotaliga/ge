// The files under an archive's content folder, read and written (content.hpp, finer.hpp): whole, a
// written one put in place only once it is all there. For the two that keep files there; nothing
// else includes this.
//
// ge:summary Files under the hub's content folder read and written whole
// ge:keywords hub content read_file write_file is_hex64 atomic-rename
// ge:skill net
// ge:test tests/hub_content_test.cpp
#pragma once

#include <cstdint>
#include <filesystem>
#include <span>
#include <string_view>
#include <vector>

namespace ge::hub {

// A SHA-256 as the hub's paths write it: 64 lower-case hex digits.
bool is_hex64(std::string_view s);
bool read_file(const std::filesystem::path& p, std::vector<uint8_t>& out);
// Written beside its place and moved there; false on a full disk, with nothing changed.
bool write_file(const std::filesystem::path& p, std::span<const uint8_t> bytes);

}  // namespace ge::hub
