// THE DESCRIPTION INSIDE A GAME'S OWN DEMO (docs/demo-metadata § 10): what each game's
// `metadata_embed` shares, and the way back.
//
// A demo holds its description in a metadata block (engine/replay/metadata_block.hpp) after its own
// ending. The ending has to be there, or the game that made it takes the block for more of the
// demo: a game's `CloseDemo` walks the messages to the file's last byte and writes the ending when
// a recorder left it out. A demo that breaks off inside a message is left alone.
//
// Only a person's own word puts one in (`replay metadata --embed`): the file's size and checksum
// change, by which others may know it. Everything here that opens a demo reads it without the block
// (`demo_own_bytes`), so what is converted, cut or packed never carries an old one along.
//
// ge:summary The metadata block put into a game's own demo after its ending, and left out again
// ge:keywords demo-metadata embed embed_bare demo_own_bytes close_demo metadata-block ending native
// ge:skill replay shooter
// ge:test tests/shooters_edge_demo_embed_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "replay/metadata.hpp"

namespace shooters_edge::client {

// A one-player network recording's record before its data: the time (4 bytes), the kind, the size.
inline constexpr size_t kBlockRecordHead = 9;

// The demo without the metadata block at its end, bare or in a record of its own.
std::span<const uint8_t> demo_own_bytes(std::span<const uint8_t> file);

// Sees that `demo` is whole messages to its last byte and has its format's ending, written when it
// is missing. False with a line, `demo` as it was, when it breaks off or is not of the format.
using CloseDemo = bool (*)(std::vector<uint8_t>& demo, std::string& error);

// `demo`'s description put bare at the end of `file`, in place of the one it had. False with a
// line and `file` as it was.
bool embed_bare(std::vector<uint8_t>& file, const ge::replay::metadata::Demo& demo, CloseDemo close,
                std::string& error);
// The own bytes of `file` closed, for a format that takes the block its own way. False with a
// line: it is packed, has a block of a later version, or `close` refused it.
bool close_own_bytes(const std::vector<uint8_t>& file, CloseDemo close, std::vector<uint8_t>& own,
                     std::string& error);

// A little-endian 32-bit number of a demo's, at `at` (inside it), and one more at its end.
uint32_t demo_u32(std::span<const uint8_t> b, size_t at);
void put_demo_u32(std::vector<uint8_t>& out, uint32_t v);

}  // namespace shooters_edge::client
