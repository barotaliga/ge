// A GAME'S SOUND FILES, UNDER ANY ENDING A SOUND MAY HAVE. A classic game, its maps and its servers
// name every sound as a WAV (`sound/weapons/rocket1i.wav`); a player's or a mod's may be a FLAC,
// an OGG or an MP3 of the same name instead. Everything that opens a sound or a track finds it
// here:
//
//   find_sound    the file that plays for a name: of the four the one mounted last, and of two in
//                 one folder or archive the one asked for (engine/vfs/search.hpp `find_any`)
//   served_file   what a server gives a client that asks for a name: that very file where there is
//                 one; where only a compressed one stands for a WAV, the WAV made from it, since
//                 another client plays nothing else
//   music_kept    a track of the search path as a file on disk, which the music player reads as it
//                 plays: the player's own where it lies, one in an archive once in the cache's
//                 `music/` under its bytes' hash (a WAV as a FLAC of the same samples)
//
// ge:summary A game's sound or track found under .wav, .flac, .ogg or .mp3, served and kept
// ge:keywords find_sound served_file music_kept compressed-sound flac ogg mp3 wav stand-in
// ge:keywords sound-endings track-in-pak pack-music download-wav kept cache
// ge:skill classic audio vfs
// ge:test tests/classic_content_sound_files_test.cpp
#pragma once

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/classic/content/files.hpp"

namespace ge::classic::content {

// The bytes of the sound `name` asks for and, in `*found`, the name it was found under; empty when
// there is none. A name that is no sound's is looked up as it stands.
std::span<const uint8_t> find_sound(const SearchPath& path, std::string_view name,
                                    std::vector<uint8_t>& store, std::string* found = nullptr);

// The file a server sends for `name`: see above. Empty when it has none.
std::span<const uint8_t> served_file(const SearchPath& path, std::string_view name,
                                     std::vector<uint8_t>& store);

// The track `name` ("music/sonic1.wav") as a file the music player opens; "" with the reason.
// `cache` empty: the classic cache. `archives_of` names a game folder: only a track out of an
// archive of that folder counts, and any other is "" with no reason.
std::string music_kept(const SearchPath& path, std::string_view name,
                       const std::filesystem::path& cache, std::string* why,
                       std::string_view archives_of = {});

}  // namespace ge::classic::content
