// A RECORDED GAME READ BACK, frame by frame: the two recording formats the window plays (the
// `timedemo` command, timedemo.hpp), parsed far enough to know the map, the view and the
// player's status at every frame, and checked so a damaged file is refused with the place it
// broke rather than misread.
//
// THE FOUR FORMATS (`DemoFormat`), told apart by their first bytes, never by the file's name (a
// packed or archived file is unpacked first, so it opens as the one inside: demo_pack.hpp):
//
// - SINGLE (`.dem`): the single-player protocol (version 15) as a client received it. The file
//   opens with the music track as text and a newline (`-1\n`, `2\n`), then blocks: i32 length,
//   three f32 view angles (degrees), the message bytes. One block is one frame. The messages are
//   the single-player protocol's (q1_demo_single.cpp): `serverinfo` names the map (the first model,
//   `maps/<name>.bsp`), `setview` the entity the eye rides, the entity updates move it from its
//   baseline, `clientdata` carries the view height and the status.
// - CLIENT (the multiplayer client's recording): records of f32 time, a type byte and its body:
//   0 a command (the usercmd struct, 24 bytes, or 28 from a client that pads it; detected once,
//   then three f32 view angles), 1 a packet as received (i32 length, the 8-byte channel header,
//   the multiplayer protocol's messages, version 28: q1_demo_client.cpp), 2 the sequences (two
//   i32). A frame ends at each packet. The eye is the recording player's own `playerinfo` origin.
//   A spectator's recording that tracked a player rides him (`Demo::recorder` says how).
// - MULTIVIEW (the server's recording of every player, `.mvd`): records of a milliseconds byte, a
//   type byte (the low 3 bits the kind, the high 5 a player) and a body; the messages are the
//   multiplayer protocol's as a client that sees everything would get them, the players as the
//   recorder's own `playerinfo` form (q1_demo_multiview.cpp). A frame ends where the next record's
//   milliseconds are not 0. The view rides one player (`Demo::track`, the lowest one playing by
//   default): his origin and his view's angles, his stats, the messages sent to him alone.
// - QUAKE II (Quake II's client recording, `.dm2`): blocks of an i32 length and one server
//   packet's messages, ended by -1; a block with a `frame` is one of the game's 10 Hz frames,
//   deltas off a ring of 16 (q2_demo_dm2.cpp).
// - QUAKE II MULTIVIEW (Quake II's server recording of every player, `.mvd2`, the magic `MVD2`):
//   opened as the view of one player written as Quake II's recording (q2_demo_mvd2.hpp), which is
//   what plays; `Demo::multiview_source` keeps the recording so `mvd2_follow` can follow another.
//
// THE AXES are the map's: units, z up, angles in degrees with the pitch down positive and the
// yaw counter-clockwise from +x (view.hpp converts to the engine's).
//
// WHAT IS KEPT: the game folder the server ran (timedemo.hpp's `demo_game_dir`), the precache
// lists, every entity's last origin, angles, model and frame (so a renderer of entities can draw
// them), the static entities and the static (looping) sounds of the level, the stats, each player's
// frags, name and colours (client and multiview), the demo's clock; and, for the frame just read
// only (`DemoState::started`, `stopped`, `voice`: emptied at the next frame), the sounds it started
// and stopped and the voice it carried. Prints and effects are read and skipped.
//
// THE VOICE FORMATS (`.qwdv`, `.mvdv`): a client or multiview recording with the players' voice in
// it is a format of its own, so a player that knows only the plain formats never meets a message
// it cannot read: an 8-byte header (`kVoiceMagic` "GEVR", the version 1, the base format 1 client
// or 2 multiview, the codec `kVoiceOpus`), then the base format's records unchanged with the voice
// messages among their messages. Without the header and the voice messages it is a plain
// recording (games/q1/net/qw_record.hpp writes either). `DemoState::voice_format` says which was
// read.
//
// ge:summary Recorded games read frame by frame: the single-player demo and the client recording
// ge:keywords demo recording dem playback timedemo benchmark single-player multiplayer client
// ge:keywords serverinfo serverdata playerinfo packet-entities clientdata view-entity open_demo
// ge:keywords next_frame demo-format demo-state stats intermission multiview mvd gzip track dzip
// ge:keywords demo-archive
// ge:keywords voice-format qwdv mvdv voice-header sound-events static-sounds read_voice
// ge:keywords updatefrags frags updateuserinfo player-names dead gib topcolor setinfo gamedir
// ge:keywords print centerprint obituary chat demo-print q2 dm2 q2-demo configstring mvd2
// ge:keywords demo-series geds series-entry demo_series_next q3 dm_68 demo-module-state
// ge:skill shooter
// ge:test tests/shooters_edge_demo_test.cpp
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "server/sheet.hpp"
#include "shooter/match_scan.hpp"
#include "shooter/team_overlay.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/classic/locs.hpp"
#include "shooters_edge/classic/told_shot.hpp"
#include "shooters_edge/classic/weapon_predict.hpp"
#include "shooters_edge/client/demos/lerp_spans.hpp"
#include "shooters_edge/client/figures/told_death.hpp"
#include "shooters_edge/client/figures/told_face.hpp"
#include "shooters_edge/client/view/head_knocks.hpp"
#include "shooters_edge/net/voice_out.hpp"
#if SE_BUILT_Q2
#include "shooters_edge/games/q2/defs/q2_move.hpp"
#endif
#include "vfs/partial.hpp"
#include "vfs/unpack.hpp"

namespace ge::replay {
struct InputTrack;  // keys_trail.hpp
}

namespace shooters_edge::client {

namespace sh = ge::shooter;

// `q3` is Quake III Arena's client recording (`.dm_68`): blocks of a sequence, a length and one
// server message, ended by -1; a frame is a snapshot the reader could use
// (games/q3/client/q3_demo_play.cpp, which keeps its stream in `Demo::module_state`). `gen3` is the
// client recording of another game of that generation, in blocks of the same shape: whose it is and
// how a frame reads is its module's to say (`DemoState::module`).
enum class DemoFormat : uint8_t { single, client, multiview, q2, q2_multiview, q3, gen3 };
// Whether `f` is a recording of the third engine generation: Quake III Arena's or another's.
constexpr bool third_generation(DemoFormat f) {
  return f == DemoFormat::q3 || f == DemoFormat::gen3;
}

// Whether a client recording's packet record of `len` bytes, its body starting at `body` in `b`,
// is a packet: a sequenced one's 8 bytes of sequences and its messages, up to `most`, or an
// out-of-band one (its first 4 bytes -1) of 4 bytes or more: some clients record the server's
// short replies before the connection, 5 bytes. A body past the bytes held is judged by its length
// alone (a file cut short or still arriving).
inline bool client_packet_ok(std::span<const uint8_t> b, size_t body, uint32_t len, uint32_t most) {
  if (len > most || len < 4) return false;
  if (len >= 8) return true;
  return body + 4 > b.size() ||
         (b[body] == 0xFF && b[body + 1] == 0xFF && b[body + 2] == 0xFF && b[body + 3] == 0xFF);
}

// The voice formats' header (see above).
inline constexpr uint8_t kVoiceMagic[4] = {'G', 'E', 'V', 'R'};
inline constexpr size_t kVoiceHeader = 8;
inline constexpr int kVoiceOpus = net::kVoiceOpus;  // the voice message's codec (voice_out.hpp)

// The header a voice format of `base` (client or multiview) opens with.
std::vector<uint8_t> voice_header(DemoFormat base);
// The voice format's extension for `base`: `.qwdv` (client) or `.mvdv` (multiview).
std::string voice_extension(DemoFormat base);
// Whether `path` names a voice format by its extension (any case).
bool voice_name(const std::string& path);

// The stats a frame carries (the single-player `clientdata`, the multiplayer `updatestat`): the
// classic stat numbers, so the HUD reads one table for both.
enum DemoStat : uint8_t {
  kStatHealth = 0,
  kStatWeapon = 2,  // the view model's index (0: nothing in hand)
  kStatAmmo = 3,
  kStatArmour = 4,
  kStatShells = 6,
  kStatNails = 7,
  kStatRockets = 8,
  kStatCells = 9,
  kStatActiveWeapon = 10,
  kStatTotalSecrets = 11,   // the level's secrets
  kStatTotalMonsters = 12,  // the level's monsters
  kStatSecrets = 13,        // found so far
  kStatMonsters = 14,       // killed so far
  kStatItems = 15,
  kStatCount = 32,
};

struct DemoEntity {
  sh::Vec3f origin, angles;  // units, degrees
  int model = 0, frame = 0, skin = 0, effects = 0;
  int render_fx = 0;   // Quake II's render bits (q2_look.hpp); 0 elsewhere
  sh::Vec3f beam_end;  // the far end of one with the beam bit (a laser), sent as its old origin
  // Quake II's other models (its second, third and fourth), drawn at its place on its frame; the
  // second 255 on a player (model 255): the weapon he carries, his skin's high byte its place
  // among the model list's carried names ("#...", from 1).
  int more[3] = {0, 0, 0};
  int weapon_frame = 0;  // a player's held weapon's frame (client, multiview; single: DemoState's)
  float alpha = 1;       // how much of it shows (the transparency byte; 1 solid)
  float scale = 1;       // its size (the scale byte)
  float colormod[3] = {1, 1, 1};  // its light's tint (the colour-mod bytes)
  // Quake II's loop the entity carries: the sound list's index (0 none), and the extended
  // protocol's loop volume and attenuation bytes when sent (-1: the stock loop's).
  int loop = 0, loop_volume = -1, loop_attenuation = -1;
  // Quake II's packed box a move collides with: its half width, depth and height over 32, in
  // eighths of a unit's 8 (5, 5 and 6 bits); 31 a brush model; 0 not solid.
  int solid = 0;
  bool present = false;  // updated this frame (single) or in the last entity list (client)
  bool dead = false, gib = false;  // a multiview player's state this frame (its dead and gib bits)
  // Drawn by the game's own scene (a Quake III item, bobbing and turning there): the shared models
  // leave it, though its model still names it to whoever reads the frame (the live map).
  bool own_drawn = false;
  // What it is in flight, where the game's reader knows it with no model to tell it by (a Quake III
  // Arena missile): the match scan follows it (demo_scan.hpp).
  ge::shooter::Launch shot = ge::shooter::Launch::none;
  // Client: a player's visible weapon, an index into DemoState::vweps (0 none): his command's
  // impulse while the server offers the visible weapons (`*z_ext`), 0 for a gibbed one.
  int vwep = 0;
  ToldDeath death;  // a film's own figure: how it died (told_death.hpp)
  ToldFace face;    // its mouth and where its head looks (told_face.hpp)
  // A film's guest: the module id of the game it is from, by which its bits are read. Empty: the
  // frame's own.
  std::string_view guest{};
};

// A sound the frame started: the protocol's sound message, or one the client plays itself for an
// entity's event (a footstep, a landing: `name`, a file under the sounds folder or a player's own
// `*` sound, in place of an index on the list).
struct DemoSound {
  int entity = 0, channel = 0;
  int sound = 0;               // the sound list's index (DemoState::sounds)
  const char* name = nullptr;  // the client's own sound by name (static text), when not 0
  float volume = 1;            // 0..1
  float attenuation = 1;       // the protocol's factor: 0 heard everywhere, 1 a normal sound
  sh::Vec3f origin;            // units
  float delay = 0;             // s after the frame it starts in (a shotgun's pump after its shot)
  bool step = false;  // a footstep: Quake II's heard by the surface under it (classic/q2_footsteps)
  // Quake II: the player muzzle flash value it is a sound of, its silenced bit kept (-1 none), so
  // the weapon prediction knows the server's copies of the shots it plays
  // (games/q2/net/q2_weapon.hpp).
  int16_t flash = -1;
};

// Whether a sound by this name is a player's footstep, in any game's files.
inline bool is_footstep(std::string_view name) {
  return name.starts_with("player/step") || name.starts_with("player/footsteps/");
}

// The extended protocol's look bytes. An entity's transparency: 254 and 255 (unset) solid, else
// b / 254 (0 gone). A player's: b / 255 (255 solid). An entity's scale b / 16 (0 whole), a
// player's b / 50. A colour-mod byte b / 32 (32 32 32: no tint).
inline float byte_alpha(int b) { return b >= 254 ? 1.0f : static_cast<float>(b) / 254.0f; }
inline float player_byte_alpha(int b) { return static_cast<float>(b) / 255.0f; }
inline float byte_scale(int b) { return b <= 0 ? 1.0f : static_cast<float>(b) / 16.0f; }
inline float player_byte_scale(int b) { return b <= 0 ? 1.0f : static_cast<float>(b) / 50.0f; }
inline float byte_colormod(int b) { return static_cast<float>(b) / 32.0f; }

// The protocol's volume byte (255 full) and attenuation byte (64 a normal sound) as factors.

inline float byte_volume(int b) { return static_cast<float>(b) / 255.0f; }
// The items taken a stuffed text tells of: its lines that are `bf` alone (the gold flash).
inline int64_t bonus_lines(std::string_view text) {
  int64_t n = 0;
  for (size_t at = 0; at < text.size();) {
    size_t end = text.find('\n', at);
    if (end == std::string_view::npos) end = text.size();
    if (text.substr(at, end - at) == "bf") ++n;
    at = end + 1;
  }
  return n;
}
inline float byte_attenuation(int b) { return static_cast<float>(b) / 64.0f; }

// A looping sound the level placed (spawnstaticsound).
struct DemoStaticSound {
  sh::Vec3f origin;
  int sound = 0;
  float volume = 1, attenuation = 1;
};

// A line the server printed to the player (the protocol's print): deaths, chat, pickups. `say` and
// `say_team` both arrive as level 3 to whoever may read them (a single-player recording's chat
// is known by its leading byte). Bytes from 128 are the font's second (gold) half.
struct DemoPrint {
  int level = 2;     // the multiplayer protocol's level: 0 a pickup, 1 a death, 2 high, 3 chat
  std::string text;  // as sent: may hold several lines and the charset's coloured letters
  // For the console alone: the game's own screen shows it already, so it is told on no feed or
  // notify line over the picture.
  bool quiet = false;
};

// One voice message, a talker's run of 20 ms frames: the protocol's voice message (svc 84, under
// the x2 family's voice bit): the talker's slot, a generation byte (the codec in its high nibble,
// `kVoiceOpus`; the talker's stream generation in its low one), the first frame's sequence byte, a
// u16 length and the payload: 20 ms Opus frames of 48 kHz mono, each a u16 length and its bytes. A
// client recording with voice carries the voices its player was sent (the server routes a team's
// talk to the team alone) and the recorder's own, written in as he spoke; a multiview recording
// with voice carries every player's. A plain recording from another program may carry the message
// too and is read the same. demo_voice.hpp decodes them into each talker's sound.
struct DemoVoice {
  int sender = 0;             // the talker's slot
  int gen = 0;                // the codec (high nibble) and the talker's stream generation (low)
  int seq = 0;                // the first frame's sequence, mod 256
  std::vector<uint8_t> data;  // the frames: each a u16 length and its bytes
  // What the recording's maker said himself, kept beside what he heard (net/gen3_voice.hpp).
  bool own = false;
};

// A temporary entity the frame sent: a hit, a spike, an explosion, a beam, a splash, blood.
// `named` and `named_trail`: the game's own named effects (svc 120, 121; `Demo::named_effects`).
enum class DemoEffectKind : uint8_t {
  spike,
  gunshot,
  explosion,
  beam,
  lava,
  teleport,
  blood,
  named,
  named_trail,
  burst  // a program's burst in a colour other than blood's (`colour`, `count` specks, `way`)
};
// A blow the player took (the protocol's damage message, to him alone): the armour and the blood it
// cost, and where it came from (units). What tips the classic view (demo_eyes.hpp).
struct DemoBlow {
  int armor = 0, blood = 0;
  sh::Vec3f from;
};

inline constexpr size_t kKeptBlows = 8;

// A death the game itself told everyone of (a format whose game sends one for each: Quake III
// Arena's): who died and where, at whose hands, and by what in the hot spot file's words
// (kits/shooterbots/hotspots.hpp: a weapon's, `telefrag`, or lava slime water self world).
struct DemoNotice {
  int victim = 0;
  int killer = -1;  // a player's slot; -1 no player's, the victim's own for his own doing
  const char* what = "";
  sh::Vec3f at;  // where the victim died, units
};

inline constexpr size_t kKeptNotices = 32;
// The light styles a level keeps (the renderer's, kits/bsp/app/draw_data.hpp's kLightStyles).
inline constexpr size_t kDemoLightStyles = 64;

// An item taken and coming back, as a live stream of our server tells it (the ge set's `item-back`,
// svc 119): where it will lie, as what, and the demo's clock it shows at.
struct DemoItemBack {
  int entity = 0, model = 0, skin = 0;
  sh::Vec3f origin;
  float yaw = 0;
  double at = 0;
};

// A game's own clock on its items taken, for a recording or a server that tells none
// (`DemoItemBack`'s other source): the items seen lying, by entity, and the pickups heard and not
// yet matched to one gone. Kept in the state so a seek's copy carries it; emptied each level.
struct DemoItemWatch {
  struct Lying {
    int model = 0, skin = 0;  // 0: no item of the game's coming back seen here
    sh::Vec3f origin;
    float yaw = 0;
    double back_at = 0;  // the demo's clock it is due back at; 0 lying (or not known gone)
  };
  struct Picked {
    sh::Vec3f at;     // where the taker stood, units
    int kind = 0;     // the game's item kind the sound names
    double time = 0;  // the demo's clock it was heard at
  };
  std::vector<Lying> lying;    // by entity
  std::vector<Picked> picked;  // heard, waiting for the item gone from the frame
  int level = -1;              // `DemoState::levels` it was filled in
};

// A command the recording player sent, as a client recording keeps it (its command records): what
// his hands did, at his own frame rate. `time` is the record's clock, s.
struct DemoCmd {
  double time = 0;
  int msec = 0;                       // the command's length, ms
  sh::Vec3f angles;                   // the view it was sent with, degrees
  int forward = 0, side = 0, up = 0;  // the movement axes, units/s
  int buttons = 0, impulse = 0;       // the move's button bits (1 attack, 2 jump); the impulse
  // The outgoing packet it rode, counted from the recording's sequences record (-1: none came
  // yet). A frame shows the commands up to the one its packet acknowledges (`DemoState::acked`).
  int64_t sequence = -1;
};

struct DemoEffect {
  DemoEffectKind kind = DemoEffectKind::gunshot;
  int code = 0;       // the message's kind byte
  int count = 1;      // a gunshot's pellets, blood's drops (the multiplayer protocol's); else 1
  int entity = 0;     // a beam's owner
  sh::Vec3f at, end;  // units; a beam's start and end (`end` is `at` for the rest); a trail's
  sh::Vec3f way;      // a named effect's way
  std::string name;   // a named effect's
  int colour = 0;     // a splash's or a laser's sparks' palette index; a burst's; explosion2's
                      // first colour (`count` its run's length); a Quake II puff's run's first
  int q2_specks = 0;  // Quake II: a hit's puff of this many specks off `way` (q2_temp_fx.hpp)
  // Quake II: the gun's flash value a named flash is of (-1 none), and whether a monster's.
  int flash = -1;
  bool flash_monster = false;
  // Another game's shot that this effect stands in for, `way` off the face it struck.
  ge::classic::ToldShot told;
};

inline constexpr double kNeverFlashed = -1e9;
template <size_t N = 32>
std::array<double, N> never_flashed() {
  std::array<double, N> a;
  a.fill(kNeverFlashed);
  return a;
}
// No slot's machine ever thought silent (DemoState::heard_s): nothing says when it spoke.
inline std::array<double, 32> always_heard() {
  std::array<double, 32> a;
  a.fill(std::numeric_limits<double>::infinity());
  return a;
}

// The troubles of a Quake II frame (`DemoState::q2_trouble`): sent whole, its base not held, its
// base older than the frames kept, packets the server held back for the rate.
inline constexpr uint8_t kQ2FrameNoDelta = 1, kQ2FrameBad = 2, kQ2FrameOld = 4,
                         kQ2FrameSuppressed = 8;

struct ClientModule;

// What a format's module shows of the frame last read that the shared state has no field for (a
// game's whole player state for its own HUD): made anew at each frame and never changed after,
// so the copies of a state share it.
struct DemoModuleView {
  DemoModuleView() = default;
  DemoModuleView(const DemoModuleView&) = default;
  DemoModuleView& operator=(const DemoModuleView&) = default;
  virtual ~DemoModuleView() = default;
};

// The module views round the two a picture is drawn between (demo_lerp.hpp): the frame before
// `from`'s and the one after `to`'s, either null when it is not to be drawn through.
struct DemoViewAround {
  const DemoModuleView* before = nullptr;
  const DemoModuleView* next = nullptr;
  LerpSpans spans;
};

// What our server told a spectator of the commands of the player he follows
// (replay/watched_wire.hpp): the newest packets, unread, and how many there ever were.
// client/demos/watched_moments.hpp reads them.
struct DemoWatched {
  uint64_t count = 0;
  std::array<std::vector<uint8_t>, 8> packets;  // packet n in place n % 8
  std::optional<ge::shooter::Vec3f> at;         // where he was told to be (drawn, he is run ahead)
  void take(std::vector<uint8_t> packet) { packets[count++ % packets.size()] = std::move(packet); }
};

struct DemoState {
  // The game module whose format the recording is (client_module.hpp); null until one begins it.
  const ClientModule* module = nullptr;
  std::shared_ptr<const DemoModuleView> module_view;  // that module's own of this frame; null none
  DemoFormat format = DemoFormat::single;
  // The program that made it, of a game whose single player and multiplayer programs read
  // different packs (its reader's to say, by the recording's kind): its level loads from that
  // program's packs. Unset: from the window's.
  std::optional<bool> multiplayer;
  bool voice_format = false;   // a `.qwdv` or `.mvdv` (the voice header)
  int protocol = 0;            // 15 single, 28 client and multiview, 34 Quake II
  std::string map;             // "e1m1" off `maps/e1m1.bsp`; "" before the first level
  std::string title;           // the level's title its server data names ("" none)
  std::vector<uint8_t> areas;  // Quake II: the last frame's areas shown (a bit each); empty, all
  int levels = 0;              // level starts read so far (a new level: load its map)
  // The level's light styles as the server set them (Quake's light-style message, Quake II's
  // settings strings from 800): letters 'a' dark .. 'm' as baked .. 'z', ten a second; "" steady.
  std::array<std::string, kDemoLightStyles> light_styles;
  // The level's place names as the recording kept them (`//loc` lines,
  // games/shooters_edge/classic/locs.hpp); empty when it kept none.
  ge::classic::Locs places;
  // When the recording began, as it says itself (classic/recorded_start.hpp); "": it does not.
  std::string recorded_start;
  double time = 0;   // the demo's clock, s
  sh::Vec3f eye;     // the view's eye, units
  sh::Vec3f angles;  // the view's angles, degrees
  sh::Vec3f kick;    // the game's own motion on the view (Quake II: its server's; Quake III Arena:
                     // its client's), degrees
  // Quake II: the server's sway on the held weapon, degrees (pitch down, yaw left, roll right side
  // down), and its place off the hand, units along the world's axes.
  sh::Vec3f gun_angles, gun_offset;
  float fov = 0;    // Quake II: the field of view the server sends, degrees (0: none sent)
  int rdflags = 0;  // Quake II: the view's bits (kQ2RdIrGoggles: infra-red goggles on)
  // Quake II: the tint over the view the server sends (0..255 each: r g b a), and the damage
  // flash where the stream keeps it apart (an extended recording's), else all 0.
  uint8_t q2_blend[4] = {}, q2_damage[4] = {};
  // Quake II: the music track the server names (its configstring 1; 0 none, -1 never named).
  int cdtrack = -1;
  // Quake II's music named by text (a file under `music/`), "" when the server sends a number.
  std::string cdname;
  // The blows the view's player took (single, client, multiview): the last `kKeptBlows` of them
  // and how many in all since the demo was opened, so a look after several frames misses none.
  std::vector<DemoBlow> blows;
  int64_t blows_taken = 0;
  // What else struck the view's player, for v_jolt (head_knocks.hpp): Quake II's and Quake III
  // Arena's blows and landings (Quake's blows are `blows`, its landings read off the move).
  HeadKnocks knocks;
  // The deaths the game told of (DemoNotice): the last `kKeptNotices` and how many in all.
  std::vector<DemoNotice> notices;
  int64_t notices_taken = 0;
  // The blows the player dealt, as the stream tells them (ours on Quake's and Quake II's servers,
  // Quake III Arena's own count on every one), counted since the demo was opened: the hit marker's
  // (client/hud/hit_mark.hpp).
  int64_t hits = 0;
  // Quake II's frames that told the player was hurt (its bar's flash stat, health's bit), since the
  // demo was opened: a health counted down after a mega health tells none.
  int64_t hurts = 0;
  // The server's kicks on the view (client, multiview: its small and big kick messages to the
  // player): how many since the demo was opened and the last one's size (2 small, 4 big).
  int64_t kicks_taken = 0;
  int last_kick = 0;
  // The places whose chat and voice the player muted, a bit each: set by the window on a server
  // joined (client/chat/voices_heard.hpp), marked on the scoreboard.
  uint32_t muted = 0;
  // The items the view's player took (the server's stuffed `bf`; single: its bonus flash too),
  // since the demo was opened: each flashes the view gold.
  int64_t bonuses = 0;
  // Multiview: the match server's start markers read (its stuffed `//ktx matchstart`).
  int64_t match_starts = 0;
  sh::Vec3f velocity;  // client and single: the recording's player's, units/s (`velocity_read`)
  // Client: every player's velocity as his last player state carried it, units/s, by slot, and
  // the slots that have carried one (bit k: slot k). A demo drawn between its frames reads each
  // player's own clock from it (demo_lerp.hpp).
  std::array<sh::Vec3f, 32> player_velocity{};
  uint32_t player_velocity_read = 0;
  // Client, under weapon prediction: the player's weapon state from his last player state
  // (`known` false when the server sent none); the client runs it forward (net/remote_weapon.hpp).
  ge::classic::WeaponState own_weapon;
  // Client: the shots the weapon prediction fired for the player so far, and the weapon frame the
  // last one started on (the axe's swing); the window's hand fires on each (client/held/held.cpp).
  int own_shots = 0, own_shot_frame = 0;
  // Quake II: the player's move as the last frame sent it: its velocity, units/s, and its flags
  // (games/shooters_edge/games/q2/defs/q2_move.hpp's kSqDucked, kSqOnGround).
  sh::Vec3f q2_velocity;
  int q2_move_flags = 0;
  // Client: the player's velocity came in his last player state; single: in the clientdata.
  bool velocity_read = false;
  // Quake II: what went wrong with the last frame read (kQ2Frame* bits; `scr_showturtle` writes
  // them on the screen, games/q2/client/q2_bar.hpp's `add_q2_turtle`).
  uint8_t q2_trouble = 0;
  uint8_t q2_held_back = 0;   // the packets its server held back for the rate before it
  int view_entity = 1;        // single: the entity the eye rides
  int max_clients = 1;        // single: the players, entities 1 to this
  int player = 0;             // the recording (client) or tracked (multiview) slot
  float view_height = 22;     // over the origin, units
  int weapon_frame = 0;       // single: the held weapon's frame (client data)
  bool intermission = false;  // the level ended: the eye is the intermission's
  // The format's reader takes what the drawn effects sounded into `started` itself
  // (drawn_sounds.hpp's `take_once`), so the playback leaves those to it.
  bool takes_drawn_once = false;
  // The level started and no frame has placed the eye yet (its view entity or player not sent):
  // the eye still stands at the map's origin, outside the level, so the world is not drawn.
  // Set by the readers that know when the eye is placed; a format that never sets it never waits.
  bool eye_unset = false;
  // Where the recording player stands, in a game that sends him no entity of his own (Quake III
  // Arena): his place as sent, none of the view's dips and strides in it.
  std::optional<sh::Vec3f> own_at;
  // Quake II: `frags` holds every player's (our server's message 115, or a multiview recording's
  // 125); else only the player's own frags stat is known.
  bool scores_told = false;
  bool following = false;  // a game joined as a spectator: he follows a player, the view is his
  int chased =
      -1;  // Quake II: the slot of the player a watcher's view rides, `player` his own seat
  int32_t stats[kStatCount] = {};           // health, ammo, items ... (DemoStat)
  std::vector<std::string> models, sounds;  // precache lists, index 1 first ([0] is "")
  // Client: the visible weapons' list the server stuffed (`//vwep`,
  // shooters_edge/classic/vweps.hpp), entry 0 the body; emptied with each level's server data. A
  // multiview recording names none: it is drawn with the fixed list (`demo_vweps`).
  std::vector<std::string> vweps;
  std::vector<std::string> images;  // Quake II: the pictures it names (`pics/<name>.pcx`)
  std::string sky;                  // Quake II: the sky's name (its sides `env/<sky><side>`)
  // Quake II: what its own status bar runs (games/q2/client/q2_bar.hpp): the bar's program, the
  // item names by number, the player state's 32 stats as sent, the last screen the server put up (a
  // scoreboard's or the help computer's program) and the last inventory's counts by item number.
  std::string status_bar;
  std::string status_bar_slots;  // the bar's slots as written, a NUL after each write
  std::vector<std::string> item_names;
  std::vector<std::string> bar_texts;  // the general strings its bar names (a mod's own words)
  std::array<int16_t, 32> q2_stats{};
  std::string layout;
  std::vector<int16_t> inventory;
  std::array<std::string, 32> looks;  // Quake II: each slot's model and skin ("male/grunt")
  std::string map_checksum;           // Quake II: the level's map checksum as stated ("" none)
  float air_accelerate = 0;           // Quake II: the air acceleration the server states (0: none)
  std::vector<DemoEntity> entities;   // by number
  std::vector<DemoEntity> players;    // client, multiview: by slot (32)
  // Client: the player's own nails, rockets and grenades the prediction threw ahead of the server
  // (own_missiles.hpp), drawn as entities, and each one's number (kept while it flies, for its
  // trail); empty when none fly.
  std::vector<DemoEntity> own_missiles;
  std::vector<int> own_missile_ids;
  std::array<int32_t, 32> frags{};  // client, multiview: each slot's frags (updatefrags)
  // Client, multiview: each slot's ping in ms (updateping), packet loss in percent (updatepl) and
  // when it entered the game on the stream's clock (updateentertime), for the scores key's board.
  std::array<int, 32> ping{}, loss{};
  std::array<double, 32> entered{};
  std::array<std::string, 32> names;    // client, multiview: each slot's name (its userinfo)
  std::array<int32_t, 32> user{};       // client, multiview: the server's number for who is in it
  std::array<std::string, 32> teams;    // client, multiview: each slot's team ("": none)
  std::array<bool, 32> spectator{};     // client, multiview: the slot watches (`*spectator`)
  std::array<int, 32> top{}, bottom{};  // each slot's colours (0..13)
  std::array<std::string, 32> skins;    // client, multiview: each slot's `skin` ("": none)
  std::array<std::string, 32> figures;  // client, multiview: each slot's `model` ("": none)
  // Quake III: each slot's whole figure as one line (its body, head, side and team; the content
  // layer's q3_figure_key), "": none.
  std::array<std::string, 32> figure_keys;
  // The team lines the server stuffed (`//tinfo`, genres/shooter/team_overlay.hpp): the last one
  // of every slot and when it came on the demo's clock; emptied with each level's server data.
  ge::shooter::TeamBook team;
  // Client, multiview: when each slot's gun last flashed (the protocol's muzzle-flash message, the
  // demo's clock; kNeverFlashed: not yet), so its light lasts past the frame that sent it.
  std::array<double, 32> flashed = never_flashed();
  // Client, multiview, Quake II: what a sign over a player's head tells (client/hud/signs.hpp), on
  // the demo's clock: when he last said a line, whether a chat line or a menu has his keys (his
  // user info's `chat`), and when his machine was last heard from (client: the age his moves are
  // sent with; elsewhere never known, so far ahead).
  std::array<double, 32> called_s = never_flashed();
  std::array<bool, 32> typing{};
  std::array<double, 32> heard_s = always_heard();
  std::array<double, 32> state_sent_s = never_flashed();  // client: his last player state
  // Quake III Arena: when each slot last fired (the game's fire event, the demo's clock;
  // kNeverFlashed: not yet), as many as a match of any game seats. The hand's own fire is read from
  // it, and who shot.
  std::array<double, 64> fired = never_flashed<64>();
  std::string game;  // client, multiview: the game folder the server ran ("fortress"; "" unnamed)
  // Client, multiview: the server's info keys in the order first seen (the signon's
  // `fullserverinfo`, then each `serverinfo` change): `hostname`, `teamplay`, `maxclients` ...
  std::vector<std::pair<std::string, std::string>> serverinfo;
  std::vector<DemoEntity> statics;             // the level's static entities, in order
  std::vector<DemoStaticSound> static_sounds;  // the level's looping sounds, in order
  // This frame's alone (emptied when the next one is read):
  std::vector<DemoSound> started;            // sounds started, in order
  std::vector<std::pair<int, int>> stopped;  // (entity, channel) stopped
  std::vector<DemoVoice> voice;              // voice messages, in order
  std::vector<DemoPrint> prints;             // lines printed (a multiview: the tracked one's)
  // Single: each slot's frags as the server set them this frame (slot, count), in order.
  std::vector<std::pair<int, int>> frags_set;
  // Single: each slot's name as the server set it this frame ("": he left), in order.
  std::vector<std::pair<int, std::string>> names_set;
  std::vector<DemoEffect> effects;  // temporary entities, in order
  // Client: the commands the recording player sent since the frame before, in order.
  std::vector<DemoCmd> commands;
  // Client: the last of the player's packets the server had when it sent this frame (the packet
  // header's acknowledgement; -1 unknown): the frame shows the commands up to that sequence.
  int64_t acked = -1;
  DemoWatched watched;  // watching on our server, or a recording made so
  std::string centre;   // a centre message or the finale's text (the last); empty when none
  // A single-player program's level end as a joiner or a recording sees it: the clock when the
  // intermission came (-1: none this level), and the finale's text and when it came.
  double ended_at = -1;
  // The third family's: seconds left of the player's own invisibility (below 0: he wears none).
  double cloak_left_s = -1;
  bool paused = false;  // the server paused the game (its setpause message)
  // Quake II: the view's teleport toggle as last read (the view bit 16 in a recording of the
  // extended protocol, else the movement flag 128): a flip since the frame before is a teleport,
  // the view drawn at the new frame with nothing between (demo_lerp.hpp).
  bool teleport_bit = false;
  // A server told items coming back (`take_item_back`): the game's own clock (`item_watch`)
  // stands aside.
  bool items_told = false;
  std::string finale;
  double finale_at = -1;
  uint32_t set_angles = 0;  // client, multiview: a bit a slot whose view the server set (setangle)
  int aim_bend = -1;        // a live stream's: the entity the aim help bent the player's shot onto
  // Single: the server data's game type (0 alone or cooperative, 1 deathmatch); -1 not read.
  int game_type = -1;
  // A live stream's items taken and coming back (`take_item_back`), one an entity, kept a second
  // past their time, emptied with the map.
  std::vector<DemoItemBack> items_back;
  // The game's own clock on items taken, for a recording or a server that tells none.
  DemoItemWatch item_watch;
  int64_t frames = 0;  // frames read
};

// Whether a model index names one of the level's own brush models ("*1", "*2", ...): a door, a
// lift, a train, never a player, a missile or an item.
inline bool brush_model(const DemoState& st, int model) {
  return model > 0 && static_cast<size_t>(model) < st.models.size() &&
         st.models[static_cast<size_t>(model)].size() > 1 &&
         st.models[static_cast<size_t>(model)][0] == '*';
}

// An item coming back told (svc 119): kept in place of what was told of the same entity; those a
// second past their time let go.
void take_item_back(DemoState& s, const DemoItemBack& b);

// `b` taken: kept among the last `kKeptBlows`, counted.
void take_blow(DemoState& s, const DemoBlow& b);

// `n` taken: kept among the last `kKeptNotices`, counted.
void take_notice(DemoState& s, const DemoNotice& n);

// Quake II format's player state, as its frames carry it (whole 1/8 units, 1/4 units, angle16).
struct Q2View {
  int32_t frame = -1;  // the server frame it is of (-1: none kept in this slot)
  int32_t origin[3] = {}, velocity[3] = {};  // in 1/8 unit (wider than a short on 3435 on)
  int16_t delta[3] = {}, angles[3] = {};
  int8_t offset[3] = {}, kick[3] = {}, gun_offset[3] = {}, gun_angles[3] = {};
  uint8_t blend[4] = {}, damage_blend[4] = {};  // the damage flash: an extended stream's alone
  int pm_type = 0, pm_time = 0, pm_flags = 0, gravity = 0;
  int gun_model = 0, gun_frame = 0, fov = 0, rdflags = 0;
  int16_t stats[64] = {};  // 32 before protocol 3435
};

// One message of a block as the reader walked it: its id and where it lies in the block
// (`at` its id byte, `end` one past its last byte). A frame's span holds its player state and
// entities after it.
struct DemoSpan {
  uint8_t id = 0;
  uint32_t at = 0, end = 0;
};

// One block of the data a multiview recording holds that no client sees: what it is, and its bytes.
struct HiddenBlock {
  uint16_t kind = 0;
  std::vector<uint8_t> bytes;
};

// A demo series (`.geds`, engine/replay/series.hpp) being played: its recordings in play order,
// each a replay file, shared by every copy of the demo (a seek's snapshots) and never changed.
struct DemoSeries {
  std::string title;               // the series' title ("": none)
  std::vector<std::string> names;  // each entry's name
  std::vector<std::vector<uint8_t>> entries;
  std::string cut;  // "": whole; else where its last entry was cut or damaged
  // The entries are several players' views of one match (a merge's): which of the match's levels
  // each one shows. Empty for recordings that follow one another.
  std::vector<int> level_of;
  bool views() const { return !level_of.empty(); }
};

// A GAME MODULE'S OWN READER STATE on a demo (what its `demo_next` keeps between frames and the
// shared reader has no field for), copied whole with the demo: a seek's snapshots are copies, and
// each plays on alone.
struct DemoModuleState {
  DemoModuleState() = default;
  DemoModuleState(const DemoModuleState&) = default;
  DemoModuleState& operator=(const DemoModuleState&) = default;
  virtual ~DemoModuleState() = default;
  virtual std::unique_ptr<DemoModuleState> clone() const = 0;
  // `s` was copied beside this reader from another (a seek back to a snapshot): what of its view
  // points into the reader it came from, which may be gone, points into this one from now on.
  virtual void take_view(DemoState& s) const { (void)s; }
};
struct DemoModuleBox {
  std::unique_ptr<DemoModuleState> state;
  DemoModuleBox() = default;
  DemoModuleBox(const DemoModuleBox& o) : state(o.state ? o.state->clone() : nullptr) {}
  DemoModuleBox(DemoModuleBox&&) noexcept = default;
  DemoModuleBox& operator=(const DemoModuleBox& o) {
    if (this != &o) state = o.state ? o.state->clone() : nullptr;
    return *this;
  }
  DemoModuleBox& operator=(DemoModuleBox&&) noexcept = default;
  ~DemoModuleBox() = default;
};

struct Demo {
  std::vector<uint8_t> bytes;
  DemoModuleBox module_state;  // the format's module's own (null: it keeps none)
  // The module whose demo_next_last reads it (client_module.hpp; null: a demo_begin one's).
  const ClientModule* last_reader = nullptr;
  const char* archive = nullptr;  // the game's archive or packing it was in ("dzip", "mvdz")
  // Opened from a demo series: the series and the entry these bytes are (null: a lone recording).
  std::shared_ptr<const DemoSeries> series;
  size_t series_at = 0;
  std::vector<ge::vfs::Wrapping> layers;  // what open_demo peeled, outermost first
  std::string inner_name;                 // the recording's name inside an archive ("": none)
  bool truncated = false;                 // a packed recording cut short: plays to its last flush
  // Quake II blocks of up to 32768 bytes (a joined later protocol's stream: one message longer
  // than a block, q2_proto_in.hpp); a recording's are 1400 unless its server data says extended.
  bool wide_blocks = false;
  // A later protocol's server data said its landing takes no pause (its strafe-jump hack; a
  // joined client sets it, games/q2/net/q2_proto_in.hpp): what the prediction runs when no feel is
  // told.
  bool strafe_hack = false;
  bool replay_v2 = false;  // it came out of a replay file version 2 (.ged)
  // The multiview format: every record sent to some player is read, whoever it was for, so every
  // player's own updates are seen (a player's place goes only to those who could see him); for a
  // pass over every player (mvd_keys.hpp), never for a view.
  bool every_player = false;
  // The players' input its replay file's commands track holds (null: none), read
  // when it was opened, for the keys over the demo (`demo_keys`).
  std::shared_ptr<const ge::replay::InputTrack> keys;
  size_t pos = 0;
  // Where the record that began the newest level starts, when the format's reader tells (a
  // multiview recording's, whose frames end a record into the next level); else 0.
  size_t level_from = 0;
  int64_t outgoing = -1;  // client: the next command's packet sequence (-1: not told yet)
  DemoState state;
  std::vector<DemoEntity> baselines;  // by entity number
  // The client format's packet-entity frames by the low 6 bits of their packet's sequence.
  std::vector<std::vector<std::pair<int, DemoEntity>>> ring;
  uint32_t incoming = 0;              // the last packet's sequence
  uint32_t ext_fte = 0, ext_mvd = 0;  // the client format's protocol extensions
  int cmd_size = 0;                   // the client format's usercmd struct: 24 or 28 (0: unknown)
  uint32_t single_flags = 0;          // a single-player demo of protocol 999: its encoding flags
  int player_model = 0;  // the client format's `progs/player.mdl` index: a playerinfo's default
  bool ended = false;
  // A live broadcast's (tv_live.hpp): its bytes still come, so a reader that runs out has not
  // ended; only the recording's own end mark ends it.
  bool growing = false;
  // A server joined by a window: a snapshot made before the player entered the level is a frame
  // too, so the window loads the level before he does (Remote::enters_loaded).
  bool before_entry = false;
  // The stream is a live connection's that agreed the game's own set (the ge set): its ids 120
  // and 121 are read as named effects, 122 as the aim help's bend. Off (every file), they are ids
  // this reader does not know.
  bool named_effects = false;
  // The multiview format: the player the view rides (-1: the lowest slot playing), each player's
  // own stats (the stats records write them; the tracked one's are copied to `state.stats`).
  int track = -1;
  std::vector<std::array<int32_t, kStatCount>> player_stats;
  // The client format: the recording's own slot, whether it was a spectator's, and since when no
  // player has matched its view (-1: one matches). A SPECTATOR'S recording that tracked a player
  // (its server data's slot with bit 7) rides that player: the file does not name him, so each
  // frame the view goes to the player who is not a spectator, whose command's pitch and yaw are
  // both within 2 degrees of the recorded view and, when the recorder's own record came, whose
  // origin is within 200 units of it on every axis (the one already ridden first, then the lowest
  // slot); with no such player for 0.3 s of the demo's clock the view is the recorder's own again.
  // Ridden, he is the view's player (`DemoState::player`): his origin, his model left out, his
  // weapon; the stats are his already, as the server sent them.
  int recorder = -1;
  float recorder_yaw = 0;  // the way he last faced on his feet, degrees: his body lies so
  double unmatched_since = -1;
  int64_t hidden = 0;  // records no client sees (the recorder's own data), skipped
  std::vector<HiddenBlock>* hidden_blocks = nullptr;  // where their blocks go (null: nowhere)
  int64_t records = 0;                                // records read
  int pending = 0;  // records read into the frame not yet finished
  // Quake II format: each kept frame's player state (by frame number mod 16, `ring` beside it
  // holding the entity list), the players the server takes, and the first frame read.
  std::array<Q2View, 16> views;
  std::shared_ptr<void> q2_own_kick;  // its hit kick told apart (games/q2/client/q2_own_kick.hpp)
  int max_clients = 0;
  bool recorder_watches = false;  // the recorder is a spectator
  bool framed = false;
  // Quake II format read off a live connection (games/q2/net/q2_client.hpp): the lines the server
  // stuffed (each with its newline; the reader appends, its owner takes them), the server's
  // reconnect message seen, the server data's count, and the newest frame read whole (-1: none,
  // or the last one deltaed from a frame this reader did not hold).
  // A Quake II stream's server info at each level's start: the replay file's (`kQ2InfoMeta`), else
  // none; each level's stuffed info lines (games/q2/server/q2_wire.hpp's `kStuffedInfo`) set over
  // it. Quake III Arena's stream puts its single-player report (`postgame ...`) in `stuffed` too.
  std::vector<std::pair<std::string, std::string>> q2_info_base;
  std::vector<std::string> stuffed;
  // Off a live connection too: each download piece the server sent (size -1: refused; percent 100
  // ends the file) and each download's archive (the game's svc 123, before the file's first piece:
  // the path, then engine/vfs/partial.hpp's ArchiveOrigin), in order; the owner takes them.
  struct DownloadPiece {
    int size = 0, percent = 0;
    std::vector<uint8_t> bytes;
  };
  std::vector<DownloadPiece> download_pieces;
  std::vector<std::pair<std::string, ge::vfs::ArchiveOrigin>> download_origins;
  // Off a live connection to our server that agreed it (the game's svc 124, after a frame): each
  // other player's state as Quake II's move holds it, the milliseconds since the server last ran
  // his move, and that move (games/q2/net/q2_net_server.hpp); each message replaces the list and
  // counts.
#if SE_BUILT_Q2
  struct OtherMove {
    int slot = 0, msec = 0;
    ge::classic::Q2State state;
    ge::classic::Q2Cmd cmd;
  };
  std::vector<OtherMove> other_moves;
#endif
  int64_t other_moves_read = 0;
  // The newest of the player's moves through the node our server of Quake II has run, as its last
  // frame said (svc 117): the classic packet's sequence it rode. `moved_told` once one came.
  uint32_t moved = 0;
  bool moved_told = false;
  // The match's phase our server of Quake II last told (svc 114; QuakeWorld's `status` words:
  // Standby, Countdown, In progress, End; "" no lobby), `match_told` once one came.
  std::string match_status;
  bool match_told = false;
  // The easy jump's share our server of Quake II last told (svc 126), 0..1; -1 none told.
  float speedjump_share = -1;
  // The tag of our server's logins' key (svc 127; "" none told).
  std::string account_tag;
  // The settings sheet our server of Quake II sends (svc 120, games/q2/net/q2_votes.hpp), and
  // whether it offered one (any part came): the server settings page asks it only then.
  ge::server::SettingsSheet sheet;
  bool sheet_offered = false;
  // The feel our server of Quake II runs every move on (svc 122), when it told one; the
  // stock move's (with the server's stated air acceleration) until then.
  bool feel_told = false;
#if SE_BUILT_Q2
  ge::classic::Q2Feel feel;
#endif
  // The weapons the player holds (a bit by Quake II's weapon row, in two words) and his ammunition
  // of each kind (shells, bullets, grenades, rockets, cells, slugs from 1, then the mission packs'
  // kinds) our server of Quake II last told (svc 118), when it told them: the weapon prediction's
  // knowledge of a change. Kinds past `kArsenalAmmo` are read and passed over.
  static constexpr int kArsenalAmmo = 16;
  uint32_t arsenal_weapons[2] = {};  // rows 0..31, then 32..63
  int16_t arsenal_ammo[kArsenalAmmo] = {};
  bool arsenal_told = false;
  // Our server of Quake II takes this client's voice (svc 121's empty message as it entered);
  // the voices it relays go into `DemoState::voice` as Quake's do.
  bool voice_taken = false;
  bool reconnect = false;
  int32_t server_count = 0;
  int32_t last_frame = -1;
  // When set, Quake II reader lists each block's messages here (cleared at each block): what a
  // relay that passes the blocks on reads them by (games/q2/net/q2_tv_face.hpp). The multiplayer
  // readers append each message they read (never cleared: the caller clears; offsets within the
  // packet or record read): what a converter passes on (q1_convert_multiview.cpp).
  std::vector<DemoSpan>* spans = nullptr;
  // Every message the Quake II reader began, counted by its id (a frame's player state and entity
  // list too): what a test of a joined client or a recording reads to know each kind arrived.
  int64_t q2_read[256] = {};
  // A Quake II multiview recording (.mvd2): its bytes; what plays (`bytes`) is one player's view
  // of it (`track`), written as Quake II's recording (q2_demo_mvd2.hpp). Empty for any other.
  std::vector<uint8_t> multiview_source;
  // A file that holds every player's eye of a match, of a game whose reader plays one eye at a
  // time (a module's `demo_unwrap` set it): what plays (`bytes`) is the eye of `track`, and the
  // module's `demo_follow` makes another from this. Shared, so a copy of the demo costs nothing.
  std::shared_ptr<const std::vector<uint8_t>> eyes_source;
  // Set when opening failed because the recording is another game's (`open_own_demo`), or one of
  // ours holding a game this build does not play: nothing is wrong with the file.
  bool other_game = false;
};

// `bytes` as a demo of any format (detected), unpacked first when packed or archived
// (demo_pack.hpp: `layers`, `inner_name` and `truncated` say what was peeled), positioned at its
// first frame. False with the reason and the next step when it is none.
// A demo series (`.geds`) opens as its first recording, the rest kept in `Demo::series`.
// `loaded`: the module of the game that is loaded, asked before the others whether the recording is
// its own (two games of one generation record in the same shape); null: every module in turn.
bool open_demo(std::vector<uint8_t> bytes, Demo& out, std::string& error,
               const ClientModule* loaded = nullptr);
// The same of `game`'s recordings alone: another game's is refused with where to watch it, and
// `out.other_game` set (what keeps it out of the game's DEMOS).
bool open_own_demo(const ClientModule& game, std::vector<uint8_t> bytes, Demo& out,
                   std::string& error);
// A series' next recording opened in place of the one that ended, the player tracked kept: 1 when
// one opened, 0 when there is none (a lone recording or the series' last), -1 with `error` when it
// does not open or is another game's.
int demo_series_next(Demo& d, std::string& error);
// A Quake II protocol number of the extended recordings and servers (3434 to 3436), whose extra
// bits (custom skins, the view's teleport bit) are read.
inline bool q2_extended(int protocol) { return protocol >= 3434 && protocol <= 3436; }

enum class DemoRead : uint8_t { frame, end, error };

// The next frame into `d.state`. `end` once the file (or a disconnect) ends it; `error` with the
// byte offset, the message and the next step in `error` when a message does not read.
DemoRead next_frame(Demo& d, std::string& error);

// --- shared by the formats' readers (games/q1/client/q1_demo.hpp, games/q2/client/q2_demo_dm2.cpp)
// ---

// A message's bytes, read little-endian. Reading past the end sets `bad` and returns zeros.
struct DemoMsg {
  std::span<const uint8_t> b;
  size_t at = 0;
  bool bad = false;
  // When set, read_single_messages pushes each message's offset in `b` (where its id is), so a
  // caller can cut a block at its messages (games/q1/net/q1_tv_netgame.hpp).
  std::vector<uint32_t>* marks = nullptr;
  // A Quake II stream of protocol 3435 on: its points are int23 (q2_demo_dm2.cpp).
  bool int23 = false;
  // A single-player stream of protocol 999: its coordinate and angle encodings
  // (q1_demo_single.cpp).
  uint32_t single_flags = 0;
  int u8();
  int i8();
  int i16();
  int u16();
  int32_t i32();
  float f32();
  std::string str();
  void skip(size_t n);
  bool done() const { return at >= b.size(); }
};

// A multiview record (demo_stream.cpp): its milliseconds, its kind (the low 3 bits of its type) and
// player (the high 5), a multiple record's player mask, its body's place and size, the next
// record's place. The readers of the format are Quake's (games/q1/client/q1_demo.hpp).
struct MvdRecord {
  static constexpr int kCommand = 0, kRead = 1, kSet = 2, kMultiple = 3, kSingle = 4, kStats = 5,
                       kAll = 6;
  int ms = 0, kind = 0, target = 0;
  uint32_t mask = 0;
  size_t body = 0, size = 0, next = 0;
};
// The record at `at` into `r`; false when the file ends inside it or a length is not one.
bool mvd_record_at(std::span<const uint8_t> b, size_t at, MvdRecord& r);
// Whether `bytes` opens as a multiview recording: a read or all record reaching the server data.
bool is_multiview(std::span<const uint8_t> bytes);
// What reading into a scratch stream left that would otherwise pile up (effects, prints, sounds).
void q2_scratch_clear(Demo& d);
inline constexpr size_t kQ2StuffedKept = 256;

// The voice message's body (after the id byte) into `out`; false when it runs past the end.
bool read_voice(DemoMsg& m, DemoVoice& out);
// A voice message's frames: each frame's bytes in order. False when the lengths overrun.
bool voice_frames(const DemoVoice& v, std::vector<std::span<const uint8_t>>& out);

// `maps/<name>.bsp` -> `<name>`; anything else -> "".
std::string map_of_model(const std::string& model);

// The visible weapons' list `s` is drawn with: a multiview recording's the fixed one (each
// player's weapon from his weapon stat, demo_video.cpp), else the one the server stuffed.
std::span<const std::string> demo_vweps(const DemoState& s);

// Quake II's music configstring read: "" or "0" stops (0), a number 1 to 99 is that track, a
// name of a file is not played (the track `last` stays).
int q2_music_track(const std::string& text, int last);

// Whether the moment suits making the world again for the figures a match shows now, read with
// `read_with` (each client's "figure/skin", "": none). A world made again on a thread while the
// last stays drawn (`behind`: a joined match, a played demo) costs no pause, so it is made at once,
// as the game's own client loads a newcomer's figure at once when it plays on the same machine: no
// player is drawn in a stand-in's look for longer than the read. One that stops the picture (a
// timedemo) is made at once only when read before anyone was named (a server just joined: the
// level is read before its first frame); one read with names waits until the viewer is down or the
// level has ended, when a pause in the picture costs nothing.
inline bool figures_moment(std::span<const std::string> read_with, const DemoState& s,
                           bool behind = false) {
  if (behind || s.intermission || s.stats[kStatHealth] <= 0) return true;
  for (const std::string& name : read_with) {
    if (!name.empty()) return false;
  }
  return true;
}

}  // namespace shooters_edge::client
