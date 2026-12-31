// QUAKE II'S CLIENT RECORDINGS ON THE REPLAY FILE VERSION 2 (docs/tv.md § Quake II's
// recordings): Quake II's face, which turns one of its client recordings (`.dm2`: blocks of a
// 32-bit length and one server packet's messages, ended by a length of -1) into version 2 chunks
// and back to the same bytes.
//
// Every block is walked message by message and every field goes through the field codec
// (engine/replay/codec.hpp) as the residual from its prediction: an entity's or the player's
// origin from the line through its last two, an angle and a frame from the last, the entity
// number from the one before it in the list, the frame number from the last plus one, a stat from
// its last value, a sound's point from its entity's origin. An entity's flag bytes are coded after
// its number, under that entity's own last flags, so the bytes come out in the file's order but
// are learned per entity. Text, names and the bytes no model covers go through the byte model. A
// block that does not walk whole (an unknown message, a cut string) is written as its bytes, so
// every recording comes back.
//
// Ten blocks (a second of the game's 10 Hz frames) go in one chunk; a keyframe chunk every
// `keyframe_seconds` starts the models and the predictions over, so a reader can begin there.
//
// `q2_fixture` writes a made-up recording of the same layout (a signon, then frames of players
// and entities that move, with sounds and effects), for the tests and the lab where no game pack
// is at hand.
//
// ge:summary Quake II's .dm2 recordings packed into replay file v2 and back byte for byte
// ge:keywords q2 dm2 client-recording replay-v2 face field-codec pack unpack round-trip
// ge:keywords entity-delta playerinfo packetentities configstring temp_entity fixture
// ge:skill replay shooter
// ge:test tests/shooters_edge_q2_demo_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace shooters_edge::client {

// Whether `bytes` is a whole Quake II client recording: blocks of 1..1400 bytes, the first opening
// with the server data, then the -1 end and nothing after it.
bool is_q2_recording(std::span<const uint8_t> bytes);

struct Q2PackReport {
  size_t blocks = 0, walked = 0, kept = 0;  // dm2 blocks; walked whole; kept as their bytes
  size_t chunks = 0, keyframes = 0;
  size_t messages = 0;
};

struct Q2Face;  // the predictions and models, kept between chunks

struct Q2Coder {
  std::unique_ptr<Q2Face> face;
  Q2Coder();
  ~Q2Coder();
  Q2Coder(Q2Coder&&) noexcept;
  Q2Coder& operator=(Q2Coder&&) noexcept;
};

// The blocks `blocks` (each a dm2 block's messages, its length taken off) as one chunk; `keyframe`
// starts the face over first.
void pack_q2_chunk(Q2Coder& c, const std::vector<std::span<const uint8_t>>& blocks, bool keyframe,
                   std::vector<uint8_t>& chunk, Q2PackReport* report);
// A chunk back into dm2 blocks (each with its length) appended to `out`. False with `error` when
// the chunk is damaged.
bool unpack_q2_chunk(Q2Coder& c, std::span<const uint8_t> chunk, bool keyframe,
                     std::vector<uint8_t>& out, std::string& error);
// The recording's blocks, each its messages without the length (the recording checked first with
// `is_q2_recording`).
std::vector<std::span<const uint8_t>> q2_blocks(std::span<const uint8_t> recording);

// A made-up recording of `seconds` of play off `seed`: `players` moving players and `things`
// other entities, with sounds, muzzle flashes and effects, framed as the game's own. With `events`,
// the second player carries entity events too: a footstep each second (on frame 5 of it), a
// teleport on frame 20, a hard landing on frame 30 and an item's return on frame 40; and the third
// player's entry flash comes on frame 10. With `seats`, the settings strings seat the players: the
// most there may be, and each one's name and look.
std::vector<uint8_t> q2_fixture(int seconds, uint32_t seed, int players = 4, int things = 24,
                                bool events = false, bool seats = false);
// The game's sample (`ClientModule::sample_recording`): two seconds of three players.
std::vector<uint8_t> q2_sample_recording();
// A hand-written extended recording (protocol 3436): two frames that move entity 2000 (a model
// past 255 by a short, alpha and scale) and the player past a short's reach by int23 points, a
// sound by a word's index and an explosion that gives no light; the settings past protocol 34's
// lists.
std::vector<uint8_t> q2_extended_fixture();
// A protocol 34 recording written as protocol 26 (the server data's number, and each frame's
// suppress count taken out): an older recording for the tests of what reads one.
std::vector<uint8_t> q2_as_protocol_26(const std::vector<uint8_t>& dm2);

}  // namespace shooters_edge::client
