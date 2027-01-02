// What the import's files share (import.cpp, import_open.cpp, import_offers.cpp): the paths' and
// files' small helpers more than one of them calls. Not part of the API: import.hpp is.
//
// ge:summary The classic import's internal helpers shared by its files
// ge:keywords import internal paths files
// ge:skill classic vfs shooter
// ge:test tests/classic_content_import_test.cpp
#pragma once

#include "shooters_edge/classic/content/import.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <set>
#include <span>
#include <string>

#include "assets/sha256.hpp"
#include "shooters_edge/classic/content/put_file.hpp"
#include "vfs/disc.hpp"
#include "vfs/lha.hpp"
#include "vfs/pak.hpp"
#include "vfs/unpack.hpp"
#include "vfs/zip.hpp"

namespace ge::classic::content {

namespace fs = std::filesystem;

namespace detail::content_import {

std::string lower(std::string_view s);

bool read_whole(const fs::path& p, std::vector<uint8_t>* out, std::string* error,
                const BytesTold& told = {});

bool write_whole(const fs::path& p, std::span<const uint8_t> bytes, std::string* error,
                 const BytesTold& told = {});

std::string parent_of(std::string_view p);

std::string last_part(std::string_view p);

std::string ext_of(std::string_view p);

// Whether the folder `l` (lower case, ending in '/') is a base or multiplayer folder of a profile.
bool base_like(std::string_view folder);

// Whether `path` (lower case, under the base folder) is one of the game's loose files.
bool loose_file(const Profile& game, std::string_view path);

// The taken file's line of the loose files this program takes for the game ("" none).
std::string loose_line(const Profile& game);

// The taken file's line of the packs its releases name without a number, which this program takes
// too (`game_pack`; "" none).
std::string named_line(const Profile& game);

inline constexpr const char* kTakenFile = "taken.txt";  // the base game's (import.hpp)

}  // namespace detail::content_import

}  // namespace ge::classic::content
