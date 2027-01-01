// THE QUAKEWORLD PROTOCOL'S MESSAGES, server to client (svc) and client to server (clc), stated
// once: every id, its name, its body as a layout, and whether it is always sent reliably. An
// in-band payload is a run of messages, each a byte id and a body; a reader that meets an unknown
// id cannot resynchronise and the connection is dropped.
//
// THE LAYOUTS (`SvcDef::layout`): one character a field, read and written in order: `b` byte, `c`
// char, `h` short, `l` long, `f` float, `C` coord, `O` an origin coord (a float under the demo
// family's float coords), `A` angle, `s` string. A layout of `*` is a message with its own code:
// sound (6, and 55 under sound-double: flags, then the fields they name), setangle (10: a kind
// byte under the teleport bit, or the player's number in a recording's
// stream (`WireCtx::mvd`), then three angles), serverdata (11: the agreed families' magic
// and bits, then the version, the spawn count, the game directory, the player number, the level's
// name and ten movement floats), spawnstatic2 and spawnbaseline2 (21, 66: an entity record from
// the null state, the entity's number in its own word), temp_entity (23: a kind byte, then the
// kind's own layout), download (41), playerinfo (42, qw_delta.hpp), nails (43: a count byte,
// then 6 bytes a nail), the lists (45, 46, 56, 60: the start index, the names, an empty name, the
// next start's low byte), packetentities (47) and deltapacketentities (48: a from-sequence byte),
// voice (84, under the x2 family's voice bit: the talker's slot, the generation byte (the codec in
// its high nibble, 2 for Opus; the talker's stream generation in its low one), the first frame's
// sequence byte, a short length and the frames, each a short length and its bytes).
//
// THE CLIENT'S VOICE (clc 83): the generation byte, the sequence byte, a short length and the
// frames, as svc 84 without the slot (the server stamps it from the channel).
//
// DOWNLOADS (41): the QuakeWorld transfer is a short block size (-1: refused, then a byte 0), a
// percent byte and the block. Under chunked downloads, a long first: -1 starts a transfer (a long
// total size, -1 not found, -2 refused, -3 cancelled, and the name), a chunk number 0 or more is
// a chunk of kChunkBytes (the last padded with zeros).
//
// `SvcMsg` is a message decoded field by field (the tests' round trips, the scripted client's
// reader, a capture's decode); the server writes its hot messages straight onto the wire with
// the writers beside it.
//
// ge:summary The QuakeWorld messages: svc and clc ids, layouts, temp entities, decode and describe
// ge:keywords svc clc message-ids layout serverdata soundlist modellist download temp-entity
// ge:keywords sound setangle packetentities playerinfo stringcmd move delta tmove upload nails
// ge:keywords read_svc write_svc read_clc write_clc describe_svc describe_clc svc_def
// ge:keywords voice voice-message clc-voice
// ge:skill net shooter
// ge:test tests/shooters_edge_qw_messages_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/games/q1/net/qw_delta.hpp"

namespace shooters_edge::net {

// The move's settings the server data carries to a client as numbers, in its order (its tenth, a
// player's own gravity share, is no setting). One changed during a map is told by its name in the
// server info (`qw_tell_settings`).
inline constexpr std::array<std::string_view, 9> kMoveVars = {
    "sv_gravity",           "sv_stopspeed",  "sv_maxspeed",
    "sv_spectatormaxspeed", "sv_accelerate", "sv_airaccelerate",
    "sv_wateraccelerate",   "sv_friction",   "sv_waterfriction"};

namespace svc {
constexpr uint8_t bad = 0, nop = 1, disconnect = 2, updatestat = 3, sound = 6, print = 8;
constexpr uint8_t stufftext = 9, setangle = 10, serverdata = 11, lightstyle = 12;
constexpr uint8_t updatefrags = 14, stopsound = 16, damage = 19, spawnstatic = 20;
constexpr uint8_t spawnstatic2 = 21, spawnbaseline = 22, temp_entity = 23, setpause = 24;
constexpr uint8_t centerprint = 26, killedmonster = 27, foundsecret = 28;
constexpr uint8_t spawnstaticsound = 29, intermission = 30, finale = 31, cdtrack = 32;
constexpr uint8_t sellscreen = 33, smallkick = 34, bigkick = 35, updateping = 36;
constexpr uint8_t updateentertime = 37, updatestatlong = 38, muzzleflash = 39;
constexpr uint8_t updateuserinfo = 40, download = 41, playerinfo = 42, nails = 43;
constexpr uint8_t chokecount = 44, modellist = 45, soundlist = 46, packetentities = 47;
constexpr uint8_t deltapacketentities = 48, maxspeed = 49, entgravity = 50, setinfo = 51;
constexpr uint8_t serverinfo = 52, updatepl = 53, soundextended = 55, soundlistshort = 56;
constexpr uint8_t modellistshort = 60, spawnbaseline2 = 66, updatestatstring = 78;
constexpr uint8_t updatestatfloat = 79, voice = 84, spawnstaticsound2 = 94;
// Qizmo's own to the client behind it, met in recordings only: a text, a block, a piece of voice.
constexpr uint8_t qizmo_text = 81, qizmo_block = 82, qizmo_voice = 83;
// The game's own (the ge set's named effects; only on a connection that agreed it, `*ge_ext`):
// a named effect at a point (name, origin, way as three chars of 1/127, count) and along a
// trail (name, from, to); the aim help's bend of this player's shot onto an entity (a short); the
// archive the download that follows comes out of (the file's path, the archive's name and game
// folder; its entries, the file's entry, the archive's size, the file's offset and the
// directory's: engine/vfs/partial.hpp's ArchiveOrigin).
// An item taken and coming back (entity, model, skin, origin, yaw, the milliseconds until it
// shows; the ge set's `item-back`).
// The server's settings sheet a part at a time (the part, begin, row or end, and the row's text:
// engine/server/sheet.hpp; the ge set's `settings-sheet`, asked with `ge_sheet`).
constexpr uint8_t ge_point = 120, ge_trail = 121, ge_aim = 122, ge_origin = 123, ge_back = 119;
constexpr uint8_t ge_sheet = 125;
// What this player's blows took this frame, points (a short; the ge set's `hit-reports`): his hit
// marker.
constexpr uint8_t ge_hit = 118;
// The newest of this client's moves the frame has run (a long: the move's sequence), sent to a
// client whose moves come through the node (qw_native_ents.hpp), which predicts from it.
constexpr uint8_t ge_moved = 126;
// The commands of the player this spectator follows (a short length, then a packet of
// replay/watched_wire.hpp; the ge set's `watched-commands`).
constexpr uint8_t ge_watched = 112;
}  // namespace svc

namespace clc {
constexpr uint8_t nop = 1, move = 3, stringcmd = 4, delta = 5, tmove = 6, upload = 7;
constexpr uint8_t voice = 83;
constexpr uint8_t ge_clock = 84;  // the client's clock (kGeClock): qw_pov_record.hpp
}  // namespace clc

// Temporary entity kinds (svc 23).
namespace te {
constexpr uint8_t spike = 0, superspike = 1, gunshot = 2, explosion = 3, tarexplosion = 4;
constexpr uint8_t lightning1 = 5, lightning2 = 6, wizspike = 7, knightspike = 8;
constexpr uint8_t lightning3 = 9, lavasplash = 10, teleport = 11, blood = 12;
constexpr uint8_t lightningblood = 13;
}  // namespace te

constexpr int kChunkBytes = 1024;
constexpr int kStats = 32;

inline constexpr int kQizmoBlockBytes = 162, kQizmoVoiceBytes = 34;

struct SvcDef {
  uint8_t id;
  bool reliable;  // always sent on the reliable stream
  const char* name;
  const char* layout;
};
// The definition of an svc id; nullptr for an id the protocol has not.
const SvcDef* svc_def(uint8_t id);
const SvcDef* svc_defs(int& count);
// A temporary entity kind's layout after its kind byte; nullptr when unknown.
const char* temp_entity_layout(uint8_t kind);

// What the decoder needs to know about the connection.
struct WireCtx {
  Ext ext;
  bool chunked = false;  // downloads use the chunked form (the x family's chunked bit)
  bool mvd = false;      // a recording's stream: setangle names the player it turns first
};

struct SvcMsg {
  uint8_t id = 0;
  std::vector<int32_t> ints;                       // the layout's integer fields, in order
  std::vector<float> floats;                       // its float, coord and angle fields, in order
  std::vector<std::string> strings;                // its strings, in order
  std::vector<uint8_t> data;                       // a download block, nails, voice, commands
  std::vector<std::pair<uint32_t, uint32_t>> ext;  // serverdata's (magic, bits) pairs
  std::vector<EntityRecord> ents;                  // packet entities (read against the null state)
  PlayerState player;
  uint32_t player_flags = 0;
};

// One message (the id and its body). False when the message cannot be written (a bad id).
bool write_svc(gn::Writer& w, const SvcMsg& m, const WireCtx& ctx);
// One message; false (and `error`) on an unknown id or a body past the end.
bool read_svc(gn::Reader& r, SvcMsg& m, const WireCtx& ctx, std::string& error);
// One line of text for a message: its name and fields.
std::string describe_svc(const SvcMsg& m);

// One moment by the client's clock (clc::ge_clock): a packet it took in, or a command it made,
// named by the low 14 bits of its sequence, and the time its own recording gives it; a command
// older than the three its move carries comes with its bytes (`has_cmd`).
struct ClockNote {
  bool packet = false;   // a packet taken in (else a command made)
  bool has_cmd = false;  // a command's bytes follow
  uint16_t seq = 0;      // the sequence's low 14 bits
  float time = 0;        // the client's clock
  sh::MoveCmd cmd;       // with `has_cmd`
};

struct ClcMsg {
  uint8_t id = 0;
  uint8_t checksum = 0, loss = 0;    // a move's
  sh::MoveCmd cmds[3];               // a move's, oldest first
  size_t body_at = 0, body_end = 0;  // a move's checksummed bytes in the reader's buffer
  std::string text;                  // a string command
  int delta = 0;                     // a delta's sequence byte
  sh::Vec3f origin;                  // a tmove's
  std::vector<uint8_t> data;         // an upload's block, a voice message's frames
  int gen = 0, seq = 0;              // a voice message's generation and first sequence
  int size = 0, percent = 0;         // an upload's
  uint16_t clock_first = 0;          // a clock message's first note's number (low 16 bits)
  std::vector<ClockNote> clock;      // its notes, oldest first
};

bool write_clc(gn::Writer& w, const ClcMsg& m);
bool read_clc(gn::Reader& r, ClcMsg& m, std::string& error);
std::string describe_clc(const ClcMsg& m);
const char* clc_name(uint8_t id);

// The move's body (loss byte and three commands), written onto `w` after the checksum byte: the
// helper a client uses so the checksum covers exactly what it sent.
void write_move(gn::Writer& w, const sh::MoveCmd cmds[3], uint8_t loss, uint32_t sequence);

}  // namespace shooters_edge::net
