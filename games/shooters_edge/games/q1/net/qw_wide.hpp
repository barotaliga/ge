// THE WIDE MULTIVIEW STREAM READ AS THE CLASSIC ONE. A server whose maps may hold more than 2048
// entities records and broadcasts its matches in a wide form (the x2 family's bit `kX2Wide` in the
// level's server data), and a relay passes that form on as it is. In it the players are entities
// like any other, an entity that did not change is not written at all, and every number has room to
// grow. This turns such a stream into the classic multiview one, a record at a time, before
// anything else of ours reads it, so the watcher, the TV node, its viewers and the recordings know
// one form only.
//
// THE WIDE FORM, where it differs:
//
// - `wide_entities` (svc 86): a float time, then records until a word of 0. A record's word is the
//   number's low 14 bits, 0x4000 for a byte of higher bits after it and 0x8000 for "gone"; the
//   word 0x8000 alone, first in a message, says everyone is gone (a viewer's first list). Entities
//   1 to 32 are the players by slot.
// - An entity's fields: up to four flag bytes (bit 7 of each says the next follows), then the
//   fields in the order `kFields` (qw_wide.cpp) has them. With `reset` they start from its
//   baseline, else from what it was. A player's own block (`motion`) holds his move type, his
//   weapon's frame and where he is heading; with it the angles are 16 bits and the pitch is a
//   third of his view's, turned over.
// - The baselines and statics of `spawnbaseline2` and `spawnstatic2` are such fields, a baseline's
//   after an entity reference (a short; its top bit set, 15 bits and a byte).
// - Lightning names its owner by an entity reference, as a far sound and a muzzle flash do, and
//   there are seven more temporary entities.
//
// WHAT COMES OUT: each wide list becomes the recorder's `playerinfo` of every player in the match
// (what changed of him) and a `deltapacketentities` of what changed of the rest, cut to the
// record's limit. What the classic form has no room for is left out: entities from 2048 up, a
// size, glow, light, tag or second model of an entity, a frame's or a skin's bits past a byte.
//
// ge:summary A wide multiview stream (persistent entities) rewritten as the classic multiview one
// ge:keywords multiview mvd wide replacement-deltas updateentities entity-limit relay broadcast
// ge:keywords persistent-entities entity-reference wide_feed message-86 message-128
// ge:skill net shooter
// ge:test tests/shooters_edge_qw_wide_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "shooters_edge/games/q1/net/qw_delta.hpp"
#include "shooters_edge/games/q1/net/qw_ext.hpp"

namespace shooters_edge::net {

// One entity as the wide form keeps it, as far as the classic one can say it.
struct WideEntity {
  bool here = false;
  EntityState state;    // number, model, place, turn and look
  sh::Vec3f view;       // a player's view angles
  int motion = 0;       // his move type, with its own flags above it
  int weaponframe = 0;  // his weapon's frame
  bool told = false;    // the stream written has him already
  EntityState said;     // as the stream written last told him
  sh::Vec3f said_view;  // and his view
  int said_weaponframe = 0;
};

struct WideStream {
  bool on = false;      // this level came in the wide form
  bool broken = false;  // a message could not be read: the level's records pass as they came
  std::string why;      // what broke it
  int64_t levels = 0;   // levels rewritten
  Ext ext;              // what the rewritten level says it speaks
  std::vector<WideEntity> ents;       // by number
  std::vector<WideEntity> baselines;  // by number (`here`: one was given)
  std::vector<uint8_t> held;          // the start of a record whose rest has not come
  uint8_t sequence = 0;               // the delta lists' from byte
};

// The bytes that came, onto `out` a whole record at a time with a wide level's rewritten; a record
// cut short waits in `held` for its rest. Anything else passes as it came, damage too (its reader
// says what is wrong with it).
void wide_feed(WideStream& s, std::span<const uint8_t> came, std::vector<uint8_t>& out);
// The bytes of a stream that came behind an answer's `used` letters.
std::span<const uint8_t> bytes_after(const std::string& answer, size_t used);
// A whole recording in `bytes` rewritten in place when a level of it is in the wide form.
void wide_recording(std::vector<uint8_t>& bytes);

}  // namespace shooters_edge::net
