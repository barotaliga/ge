// WHAT THE NETWORK BUILTINS WRITE: the message sink a mod's output lands in until the protocol
// (M18g) sends it. Two kinds of record, both kept in order so a test reads exactly what a mod
// sent and to whom:
//
// - THE BUFFERS the Write builtins (#52..#59) append to, by destination: 0 the unreliable
//   broadcast, 1 one client's reliable stream (the client in `msg_entity`), 2 the reliable
//   broadcast, 3 the signon (only while the map loads), 4 the multicast buffer (sent by multicast,
//   #82, which copies it into a `multicast` event and clears it). Values are encoded here, every
//   number truncated from the float first: byte u8, char i8, short i16, long i32 (little endian),
//   coord an i16 of the value times 8 (the protocol's 1/8 grid), angle a u8 of the value times
//   256 / 360, string its bytes and a NUL, entity an i16 of its number. M18g holds these to the
//   QuakeWorld protocol's own bytes and changes them here if a capture says otherwise.
// - THE EVENTS: every other effect a builtin has on clients, typed (a sound, a stuffed command, a
//   print, a centred print, a light style, a particle burst, an ambient sound, a static entity, a
//   multicast, a pause, a named effect at a point or along a trail), with its recipients as a bit
//   per client slot and whether it is reliable.
//
// Nothing here allocates once the vectors have grown; `clear_frame` empties the per-frame parts.
//
// ge:summary The message sink: the Write buffers by destination and every network effect as events
// ge:keywords qc progs message sink writebyte writecoord writeangle writestring writeentity
// ge:keywords multicast unreliable reliable signon broadcast events recipients sound stuffcmd
// ge:keywords bprint sprint centerprint lightstyle particle ambientsound makestatic encode
// ge:keywords console_told server-console told-everyone joins kills point-effect trail-effect
// ge:keywords pointparticles trailparticles
// ge:skill quakec shooter
// ge:test tests/shooters_edge_qc_messages_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "shooter/vec.hpp"

namespace shooters_edge::server {

namespace sh = ge::shooter;

enum class MsgDest : uint8_t { unreliable = 0, one = 1, all = 2, init = 3, multicast = 4 };

enum class WriteKind : uint8_t { byte_, char_, short_, long_, coord, angle, string, entity };

// One value encoded onto `buf`.
void encode(std::vector<uint8_t>& buf, WriteKind kind, float number, const char* text);

enum class EventKind : uint8_t {
  sound,
  stuffcmd,
  drop,  // a stuffed "disconnect\n": the client is dropped
  print,
  centerprint,
  lightstyle,
  particle,
  ambient,
  static_entity,
  multicast,
  pause,
  point_effect,  // a named effect at a point (pointparticles): `text` the name, values way, count
  trail_effect,  // a named trail (trailparticles): `text`, from `origin` to values 0..2, `ent`
  aim_bend,      // the aim help bent a shot of `to`'s player onto entity `ent` (aim_turn.hpp)
};
const char* event_kind_name(EventKind k);

struct NetEvent {
  EventKind kind = EventKind::print;
  uint32_t to = 0;        // a bit per client slot (bit 0 the slot of entity 1)
  bool everyone = false;  // a print to whoever is there: a server's own console says it too
  bool reliable = false;
  double time = 0;  // the server's time
  int ent = 0;      // the entity it is about (a sound's source, a static's model index, ...)
  int level = 0;    // a print's level; a sound's or a light style's channel or style
  sh::Vec3f origin;
  sh::Vec3f dir;                   // a particle burst's way (the program's, units/s / 15)
  ge::shooter::Vec3f offset;       // a grapple's cable: its start, off `origin`
  float values[4] = {0, 0, 0, 0};  // a sound's volume and attenuation, a particle's numbers
  std::string text;                // the print, the command, the sample, the pattern
  std::vector<uint8_t> bytes;      // a multicast's buffer
};

struct MessageSink {
  std::vector<uint8_t> unreliable, all, init, multicast;
  std::vector<uint8_t> one[32];  // by client slot
  std::vector<NetEvent> events;
  int64_t events_total = 0;
};

// What a player's blows took this frame, told to him alone (`to` his bit, values[0] the points): a
// `point_effect` by this name, for his hit marker.
inline constexpr std::string_view kHitDealt = "te_damage_dealt";

// Empties the unreliable broadcast and the events (the reliable streams and the signon stay).
void clear_frame(MessageSink& m);

// The classic temporary entity a named effect (a mod's pointparticles) stands for, by the
// protocol's kind byte: its classic name in any case, with or without "te_" (`gunshot` 2,
// `te_explosion` 3, `lava` the lava splash 10, ...); another game's shot told by name
// (classic/told_shot.hpp) is Quake's own of what it did. False for any other name: a QuakeWorld
// client is sent nothing for it, and the game's own client draws it from its files alone.
bool qw_temp_entity(std::string_view name, uint8_t& kind);

// WHAT EVERYONE IS TOLD, ON THE SERVER'S OWN CONSOLE. Who joined, who killed whom and what a vote
// came to are prints to every player; the owner of a server nobody plays at reads them on its
// console. A program may send one line as several prints, so the unfinished end waits in `part`.
// Each finished line goes to `out` with `kToldMark` at its end: a window that runs a server of its
// own hears the same words as a player, and leaves the marked ones out.
constexpr char kToldMark = '\x19';
void console_told(std::string& part, std::string_view text, std::vector<std::string>& out);
// The same for an event: its line when it is a print to everyone and not a player's chat.
void console_told(std::string& part, const NetEvent& ev, std::vector<std::string>& out);

// A short text for an event (the lab's tables, a test's message).
std::string event_text(const NetEvent& e);

}  // namespace shooters_edge::server
