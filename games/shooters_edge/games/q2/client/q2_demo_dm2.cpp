// Quake II's client recording read frame by frame (demo.hpp § QUAKE II): its blocks walked, its
// messages read into the same `DemoState` the other formats fill, so the playback, the seek, the
// highlights, the lerp and the video export play it unchanged.
//
// What is kept: the precache lists and the map off the settings strings, the players' names off
// their skins' strings, every entity's origin, angles, model, frame, skin and effects (players by
// slot, as the other multiplayer formats keep them), the recording player's eye, view angles,
// view model and the stats the status bar shows (health, ammunition, armour into the shared
// table), the sounds started, the prints and centre messages, and the temporary entities the
// window draws (hits, blood, explosions, trails). The rest of each message is read past.
//
// Protocols 26 to 34, and the extended recordings 3434 to 3436 a server with the extended limits
// writes: longer settings lists, entity numbers to 8191, models and sounds by a word, alpha and
// scale, int23 points and 64 stats (3435 on), fog (3436), blocks to 32 KB. The messages are read
// in q2_demo_dm2_frames.cpp and q2_demo_dm2_temp.cpp; this file walks them.
//
// ge:summary Quake II's .dm2 client recording read frame by frame into the demo state
// ge:keywords q2 dm2 demo playback print centerprint next_q2 is_q2_demo delta ring
// ge:keywords extended-limits protocol-3436 fog alpha scale
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_q2_test.cpp
#include "shooters_edge/classic/recorded_start.hpp"
#include "shooters_edge/games/q2/client/q2_demo_dm2_internal.hpp"
#include "shooters_edge/games/q2/client/q2_demo_hidden.hpp"

namespace shooters_edge::client {

using namespace detail::q2_demo_dm2;

int q2_music_track(const std::string& text, int last) {
  if (text.empty()) return 0;
  char* end = nullptr;
  const long n = std::strtol(text.c_str(), &end, 10);
  return *end == '\0' && n >= 0 && n < 100 ? static_cast<int>(n) : last;
}

namespace detail::q2_demo_dm2 {

bool read_message(Demo& d, DemoMsg& m, bool& framed, std::string& error) {
  DemoState& s = d.state;
  {
    const size_t at = m.at;
    m.int23 = ext_of(s.protocol) >= 2;  // set again after a server data
    const int id = m.u8();
    d.q2_read[id]++;
    switch (id) {
      case kMuzzleFlash: {  // a player entering (9), leaving (10) or respawned (11): its burst
        const int n = m.i16(), value = m.u8(), flash = value & 127;
        if (flash >= 9 && flash <= 11) {
          const bool leaving = flash == 10;
          arrival(s, n, flash == 9 ? "sq_login" : leaving ? "sq_logout" : "sq_respawn", leaving);
          if (seen(s, n) || leaving) flash_sound(s, n, entity_at(s, n));  // else when placed
        } else {  // a gun's: its sounds and the look's flash (q2_flash_fx.hpp)
          gun_flash(s, n, value, false);
        }
        break;
      }
      case kMuzzleFlash2: {  // a monster's gun
        const int n = m.i16(), value = m.u8();
        gun_flash(s, n, value, true);
        break;
      }
      case kTempEntity:
        if (!temp_entity(s, m, error)) return false;
        break;
      case kLayout:  // the screen the server put up (a scoreboard, the help computer)
        s.layout = m.str();
        break;
      case kStuffText: {  // a place name the recording kept read; the rest kept for the caller
        std::string text = m.str();
        if (std::vector<uint8_t> own; q2_hidden_bytes(text, own)) {  // our own, in a recording
          std::vector<DemoSpan>* const spans = std::exchange(d.spans, nullptr);
          bool ok = true;
          for (DemoMsg in{own}; ok && !in.done() && q2_own_message(own[in.at]);)
            ok = read_message(d, in, framed, error);
          d.spans = spans;
          if (!ok) return false;
          break;
        }
        if (ge::classic::read_recorded_start(text, s.recorded_start)) break;
        if (ge::classic::read_recorded_loc(text, s.places)) break;
        if (read_stuffed_info(text, s.serverinfo)) break;
        if (const auto mate = ge::shooter::parse_team_info(text)) {  // a teammate's figures
          s.team.take(*mate, s.time);
          break;
        }
        if (d.stuffed.size() < kQ2StuffedKept) d.stuffed.push_back(std::move(text));
        break;
      }
      case kInventory:  // the counts by item number
        s.inventory.resize(256);
        for (int16_t& n : s.inventory) n = static_cast<int16_t>(m.i16());
        break;
      case kNop:
        break;
      case kReconnect:
        d.reconnect = true;
        break;
      case kDisconnect:
        d.ended = true;
        return true;
      case kSound:
        sound(s, m);
        break;
      case kPrint: {
        DemoPrint p;
        p.level = m.u8();
        p.text = m.str();
        if (ext_of(s.protocol) > 0 && p.level >= 4) {  // the extended levels 4 and 5: centred
          s.centre = std::move(p.text);
          break;
        }
        s.prints.push_back(std::move(p));
        break;
      }
      case kCenterPrint:
        s.centre = m.str();
        break;
      case kServerData:
        s.serverinfo = d.q2_info_base;  // a new level: its own server info follows
        server_data(d, m);
        break;
      case kConfigString: {
        const int index = m.i16();
        std::string text = m.str();
        const int most = layout_of(s.protocol).max;
        if (index < 0 || index >= most) {
          error = "a settings string numbered " + std::to_string(index) + at_byte(m) +
                  ", past the game's " + std::to_string(most - 1) + ": the recording is damaged";
          return false;
        }
        set_string(d, index, std::move(text));
        break;
      }
      case kSpawnBaseline: {
        int n = 0;
        const int ext = ext_of(s.protocol);
        const uint64_t bits = entity_bits(m, n, ext);
        const int most = most_entities(s.protocol);
        if (bad_number(n, most, m, "baseline", error)) return false;
        if (d.baselines.size() < static_cast<size_t>(most))
          d.baselines.resize(static_cast<size_t>(most));
        DemoEntity& e = d.baselines[static_cast<size_t>(n)];
        e = DemoEntity{};
        entity_delta(m, bits, e, ext);
        break;
      }
      case kDownload: {
        Demo::DownloadPiece p;
        p.size = m.i16();
        p.percent = m.u8();
        if (p.size > 0 && m.at + static_cast<size_t>(p.size) <= m.b.size()) {
          p.bytes.assign(m.b.begin() + static_cast<std::ptrdiff_t>(m.at),
                         m.b.begin() + static_cast<std::ptrdiff_t>(m.at) + p.size);
        }
        if (p.size > 0) m.skip(static_cast<size_t>(p.size));
        if (d.download_pieces.size() < 64) d.download_pieces.push_back(std::move(p));
        break;
      }
      case kGeOrigin: {  // the game's own: the archive the download that follows comes out of
        std::string path;
        ge::vfs::ArchiveOrigin o;
        if (!ge::vfs::read_origin(m.b, &m.at, &path, &o)) {
          m.bad = true;
          break;
        }
        if (d.download_origins.size() < 64) d.download_origins.emplace_back(path, std::move(o));
        break;
      }
      case kGeMoves: {  // the game's own: the other players' moves after the frame
        d.other_moves.clear();
        const int n = m.u8();
        for (int k = 0; k < n && !m.bad; k++) {
          Demo::OtherMove o;
          o.slot = m.u8();
          o.msec = m.u8();
          o.state.type = static_cast<ge::classic::Q2Type>(std::min(m.u8(), 4));
          for (int32_t& v : o.state.origin) v = m.i16();
          for (int32_t& v : o.state.velocity) v = m.i16();
          o.state.flags = static_cast<uint8_t>(m.u8());
          o.state.time = static_cast<uint8_t>(m.u8());
          o.state.gravity = static_cast<int16_t>(m.i16());
          for (int16_t& v : o.state.delta_angles) v = static_cast<int16_t>(m.i16());
          o.cmd.buttons = static_cast<uint8_t>(m.u8());
          for (int16_t& v : o.cmd.angles) v = static_cast<int16_t>(m.i16());
          o.cmd.forward = static_cast<int16_t>(m.i16());
          o.cmd.side = static_cast<int16_t>(m.i16());
          o.cmd.up = static_cast<int16_t>(m.i16());
          if (o.slot < 256) d.other_moves.push_back(o);
        }
        d.other_moves_read++;
        break;
      }
      case kGeBack: {  // an item taken: where it will lie, as what, and when it comes back
        DemoItemBack b;
        b.entity = m.i16();
        b.model = m.i16();
        b.skin = m.u8();
        const float x = static_cast<float>(static_cast<int16_t>(m.i16())) * 0.125f;
        const float y = static_cast<float>(static_cast<int16_t>(m.i16())) * 0.125f;
        const float z = static_cast<float>(static_cast<int16_t>(m.i16())) * 0.125f;
        b.origin = {x, y, z};
        b.yaw = static_cast<float>(static_cast<int16_t>(m.i16())) * (360.0f / 65536);
        b.at = s.time + static_cast<double>(static_cast<uint32_t>(m.i32())) * 0.001;
        if (!m.bad) take_item_back(s, b);
        break;
      }
      case kGeWatched: {
        const auto n = static_cast<size_t>(m.i16() & 0xffff);
        std::vector<uint8_t> packet;
        packet.reserve(n);
        for (size_t k = 0; k < n && !m.bad; k++) packet.push_back(static_cast<uint8_t>(m.u8()));
        if (!m.bad) s.watched.take(std::move(packet));
        break;
      }
      case kGeMoved:  // the newest of the player's moves through the node run
        d.moved = static_cast<uint32_t>(m.i32());
        d.moved_told = true;
        break;
      case kGeArsenal: {  // the weapons held (a mask by row), then each ammunition's count
        uint64_t held = static_cast<uint32_t>(m.i32());
        const int count = m.u8();
        const int kinds = count & 0x7f;  // its top bit: the rows past 32 follow the ammunition
        int16_t ammo[Demo::kArsenalAmmo] = {};
        for (int k = 1; k < kinds; k++) {
          const auto n = static_cast<int16_t>(m.i16());
          if (k < Demo::kArsenalAmmo) ammo[k] = n;
        }
        if ((count & 0x80) != 0) held |= uint64_t{static_cast<uint32_t>(m.i32())} << 32;
        if (m.bad) break;
        d.arsenal_told = true;
        d.arsenal_weapons[0] = static_cast<uint32_t>(held);
        d.arsenal_weapons[1] = static_cast<uint32_t>(held >> 32);
        std::copy(std::begin(ammo), std::end(ammo), std::begin(d.arsenal_ammo));
        break;
      }
      case kGeAccountKey:  // the logins' key tag
        d.account_tag = m.str();
        break;
      case kGeFeel: {  // the move's feel: the floats this client knows, the rest passed over
        const int count = m.u8();
        float got[6] = {300, 6, 0, 0.5f, 1, 350};
        for (int i = 0; i < count; i++) {
          uint32_t u = static_cast<uint32_t>(m.u8());
          for (int k = 1; k < 4; k++) u |= static_cast<uint32_t>(m.u8()) << (8 * k);
          float v = 0;
          std::memcpy(&v, &u, 4);
          if (i < 6) got[i] = v;
        }
        const int flags = m.u8();
        ge::classic::Q2Feel& f = d.feel;
        f.max_speed = got[0];
        f.friction = got[1];
        f.air_accelerate = got[2];
        f.swim_scale = got[3];
        f.water_friction = got[4];
        f.water_jump = got[5];
        f.land_pause = (flags & 1) != 0;
        f.air_step = (flags & 2) != 0;
        f.surface_lift = (flags & 4) == 0;  // a server that never sends the bit keeps the lift
        f.collision = static_cast<uint8_t>((flags >> 3) & 3);  // and one that names no set, its own
        f.body = static_cast<uint8_t>((flags >> 5) & 7);       // the same for the boxes
        d.feel_told = true;
        break;
      }
      case kGeVoice: {  // a voice relayed, or the empty one that says voice is taken here
        DemoVoice v;
        if (!read_voice(m, v)) break;
        if (v.sender == 255)
          d.voice_taken = true;
        else if (!v.data.empty())
          d.state.voice.push_back(std::move(v));
        break;
      }
      case kGeSheet: {  // a part of the settings sheet: offered, or sent as asked
        const int part = m.u8();
        const std::string text = m.str();
        d.sheet_offered = true;
        ge::server::sheet_take(d.sheet, part, text);
        break;
      }
      case kGeMatch:  // the match's phase, in QuakeWorld's `status` words
      case kGeMatchKept:
        d.match_status = m.str();
        d.match_told = true;
        break;
      case kGeShare: {  // the easy jump's share, thousandths
        const int lo = m.u8(), hi = m.u8();
        d.speedjump_share = static_cast<float>(std::min(1000, lo | hi << 8)) * 0.001f;
        break;
      }
      case kGeScores: {  // every player's frags
        const int n = m.u8();
        for (int k = 0; k < n && !m.bad; k++) {
          const int slot = m.u8(), frags = m.i16();
          if (slot < 32) s.frags[static_cast<size_t>(slot)] = frags;
        }
        s.scores_told = true;
        break;
      }
      case kGeRoster: {  // every player's frags and ping, asked of the server beside its stream
        const int n = m.u8();
        for (int k = 0; k < n && !m.bad; k++) {
          const int slot = m.u8(), frags = m.i16(), ping = m.i16();
          if (slot >= 32) continue;
          s.frags[static_cast<size_t>(slot)] = frags;
          s.ping[static_cast<size_t>(slot)] = ping;
        }
        s.scores_told = true;
        break;
      }
      case kGeStats: {  // every player's state, in the multiplayer recordings' stat layout
        s.scores_told = true;
        if (d.player_stats.size() < 32) d.player_stats.resize(32);
        const int n = m.u8();
        for (int k = 0; k < n && !m.bad; k++) {
          const int slot = m.u8(), type = m.u8();
          const int health = m.i16(), armour = m.i16(), frags = m.i16(), bit = m.i16();
          const int rockets = m.i16();
          if (slot >= 32) continue;
          auto& st = d.player_stats[static_cast<size_t>(slot)];
          st[kStatHealth] = health;
          st[kStatArmour] = armour;
          st[kStatActiveWeapon] = bit;
          st[kStatItems] = bit;  // he holds at least the weapon in hand
          st[kStatRockets] = rockets;
          s.frags[static_cast<size_t>(slot)] = frags;
          if (static_cast<size_t>(slot) < s.players.size()) {
            s.players[static_cast<size_t>(slot)].dead = type >= 2;
            s.players[static_cast<size_t>(slot)].gib = type == 3;
          }
        }
        break;
      }
      case kFrame:
        if (!frame(d, m, error)) return false;
        framed = true;
        break;
      default:
        error = "a message " + std::to_string(id) + " at byte " + std::to_string(at) +
                (id == kBad || id > kFrame ? " that this game's recordings do not have"
                 : id == kDeltaPacketEntities || id == kPlayerInfo || id == kPacketEntities
                     ? " outside a frame"
                     : "") +
                ": the recording is damaged";
        return false;
    }
    if (m.bad) {
      error = "the message " + std::to_string(id) + " at byte " + std::to_string(at) +
              " runs past its block's end: the recording is cut or damaged";
      return false;
    }
    if (d.spans != nullptr)
      d.spans->push_back(
          {static_cast<uint8_t>(id), static_cast<uint32_t>(at), static_cast<uint32_t>(m.at)});
  }
  return true;
}

// One block's messages into the state.
bool read_block(Demo& d, DemoMsg& m, bool& framed, std::string& error) {
  if (d.spans != nullptr) d.spans->clear();
  while (!m.done()) {
    if (!read_message(d, m, framed, error)) return false;
    if (d.ended) return true;
  }
  return true;
}

int32_t i32_at(std::span<const uint8_t> b, size_t at) {
  uint32_t v = 0;
  std::memcpy(&v, b.data() + at, 4);  // little-endian on every platform the game runs on
  return static_cast<int32_t>(v);
}

}  // namespace detail::q2_demo_dm2

const ClientModule* q2_stream_module = nullptr;

void q2_stream_begin(Demo& d) {
  d.state.module = q2_stream_module;
  d.state.format = DemoFormat::q2;
  d.state.protocol = 34;
  d.ring.resize(16);
  d.baselines.resize(kMostEntitiesExt);
}

bool q2_message_end(Demo& scratch, std::span<const uint8_t> b, size_t at, size_t& end,
                    std::string& error) {
  DemoMsg m{b};
  m.at = at;
  bool framed = false;
  scratch.spans = nullptr;
  scratch.ended = false;
  const bool ok = read_message(scratch, m, framed, error);
  end = m.at;
  return ok;
}

void q2_scratch_clear(Demo& d) {
  DemoState& s = d.state;
  s.effects.clear();
  s.prints.clear();
  s.started.clear();
  s.stopped.clear();
  s.voice.clear();
  s.centre.clear();
  d.stuffed.clear();
  d.download_pieces.clear();
  d.download_origins.clear();
  d.ended = false;
  d.reconnect = false;
}

size_t q2_server_data_at(std::span<const uint8_t> block) {
  for (size_t at = 0; at < block.size();) {
    const uint8_t id = block[at++];
    if (id == kServerData) return at - 1;
    if (id == kNop) continue;
    if (id != kStuffText && id != kPrint) break;
    if (id == kPrint) at++;  // its level
    while (at < block.size() && block[at] != 0) at++;
    at++;
  }
  return kNoServerData;
}

bool is_q2_demo(std::span<const uint8_t> bytes) {
  // The server data opens the recording, or follows a few short blocks a recording tool put
  // first (a stuffed command such as "hand 3"); each block before it is a whole one. A server may
  // also write commands before it in its own block (q2_server_data_at).
  size_t at = 0;
  for (int skipped = 0; skipped < 4; skipped++) {
    if (at + 13 > bytes.size()) return false;
    const int32_t len = i32_at(bytes, at);
    if (len <= 0 || len > kMostBlockExt || at + 4 + size_t(len) > bytes.size()) return false;
    const size_t data = q2_server_data_at(bytes.subspan(at + 4, size_t(len)));
    if (data != kNoServerData) {
      if (data + 10 > size_t(len)) return false;
      const int32_t protocol = i32_at(bytes, at + 5 + data);
      const bool extended = ext_of(protocol) > 0;
      if (len > (extended ? kMostBlockExt : kMostBlock)) return false;
      return (extended || (protocol >= 26 && protocol <= 34)) && bytes[at + 13 + data] <= 2;
    }
    if (len > kMostBlock) return false;
    at += 4 + size_t(len);
  }
  return false;
}

bool q2_opens_extended(std::span<const uint8_t> b) {
  const size_t at = q2_server_data_at(b);
  return at != kNoServerData && at + 5 <= b.size() && ext_of(i32_at(b, at + 1)) > 0;
}

DemoRead next_q2(Demo& d, std::string& error) {
  const std::span<const uint8_t> b(d.bytes);
  for (;;) {
    if (d.pos + 4 > b.size()) return DemoRead::end;
    const size_t block = d.pos;
    const int32_t len = i32_at(b, block);
    if (len == -1) {
      d.ended = true;
      return DemoRead::end;
    }
    // An extended recording's blocks run to 32768 bytes (its first, the server data, says so).
    const bool extended =
        d.wide_blocks || ext_of(d.state.protocol) > 0 || q2_opens_extended(b.subspan(block + 4));
    const int32_t most = extended ? kMostBlockExt : kMostBlock;
    if (len <= 0 || len > most) {
      error = "the block length " + std::to_string(len) + " at byte " + std::to_string(block) +
              " is not a block's (1 to " + std::to_string(most) + "): the recording is damaged";
      return DemoRead::error;
    }
    if (block + 4 + static_cast<size_t>(len) > b.size()) return DemoRead::end;  // cut short
    d.pos = block + 4 + static_cast<size_t>(len);
    DemoMsg m{b.subspan(block + 4, static_cast<size_t>(len))};
    bool framed = false;
    if (!read_block(d, m, framed, error)) {
      error += " (in the block at byte " + std::to_string(block) + ")";
      return DemoRead::error;
    }
    if (framed) {
      d.state.frames++;
      return d.ended ? DemoRead::end : DemoRead::frame;
    }
    if (d.ended) return DemoRead::end;
  }
}

}  // namespace shooters_edge::client
