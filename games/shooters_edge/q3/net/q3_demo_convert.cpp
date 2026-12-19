// Quake III Arena's recordings converted (q3_demo_convert.hpp).
//
// ge:summary Quake III Arena's client recording to and from the server's replay file: the bodies
// ge:keywords q3 demo-convert dm_68 ged replay-file pov game-state snapshot-delta live-eye
// ge:skill net replay
#include "shooters_edge/q3/net/q3_demo_convert.hpp"

#include <algorithm>
#include <cstdlib>
#include <deque>
#include <string>
#include <utility>

#include "gen3/oob.hpp"
#include "replay/stream.hpp"
#include "server/record.hpp"
#include "shooters_edge/client/client_module.hpp"
#include "shooters_edge/q3/client/q3_demo_dm68.hpp"
#include "shooters_edge/q3/defs/q3_defs.hpp"
#include "shooters_edge/q3/net/q3_dedicated.hpp"
#include "shooters_edge/q3/net/q3_tv.hpp"
#include "shooters_edge/q3/server/q3_game.hpp"

namespace shooters_edge::net {

namespace {

namespace gc = ge::classic;
namespace rp = ge::replay;
namespace gs = ge::server;
constexpr int kSnapshotEntities = 256;  // the most one snapshot of the game's carries
constexpr int kKeyframeBlocks = 5;
constexpr size_t kLongestCommand = 1000;  // a server command's text, with room to spare

// A line that only carries a config string: the strings themselves carry it.
bool string_line(std::string_view line) {
  for (const std::string_view word : {"cs ", "bcs0 ", "bcs1 ", "bcs2 "})
    if (line.substr(0, word.size()) == word) return true;
  return false;
}

std::string server_id(const Q3TvState& s) {
  return ge::gen3::packet_info_value(s.strings[kQ3CsSystemInfo], "sv_serverid");
}

// THE CLIENT RECORDING BEING WRITTEN: messages of our own making, numbered from 1.
struct Out {
  std::vector<uint8_t>* file = nullptr;
  int32_t message = 0;
  int32_t command = 0;  // the newest server command written
  std::vector<std::string> strings = std::vector<std::string>(ge::gen3::kConfigStrings);
  std::string level;  // the server id the game state was written for
  bool have_level = false;
  // Every player's slot and score as the eye was last told them (`scores_line`).
  std::vector<std::pair<int32_t, int32_t>> scores_told;
  // The snapshot before, which the next is a delta from.
  bool have_last = false;
  int32_t last_time = 0;
  Q3PlayerState last_player = {};
  std::vector<Q3EntityState> last_entities;
};

void put(Out& o, const ge::gen3::BitWriter& w, std::span<const uint8_t> buffer) {
  client::q3_demo_append(*o.file, ++o.message, buffer.first(w.size()));
}

bool write_level(Out& o, const Q3TvState& s, int player, std::string& error) {
  Q3GameState game;
  game.command_sequence = o.command;
  game.strings = s.strings;
  game.client = player;
  std::vector<uint8_t> buffer(ge::gen3::kMaxMessage);
  ge::gen3::BitWriter w{buffer};
  w.write_long(0);
  q3_write_game_state(w, game);
  w.write_byte(ge::gen3::kSvcEnd);
  if (w.overflowed) {
    error = "the level's strings do not fit one message of the game's";
    return false;
  }
  put(o, w, buffer);
  o.strings = s.strings;
  o.level = server_id(s);
  o.have_level = true;
  o.have_last = false;
  return true;
}

// THE SCOREBOARD FOR AN EYE. A server tells a player the scores when he asks or dies, so one
// player's lines seldom hold them; the file holds every player's state, so the eye is told
// them whenever a score moves: best first, each row a slot, its score and its awards, in the
// form the game's scores line has. Empty while nothing moved, or with one player in the match
// (a client recording brought in has only its own).
std::string scores_line(Out& o, const Q3TvState& s) {
  std::vector<std::pair<int32_t, int32_t>> now;  // score, slot
  for (size_t p = 0; p < s.players.size(); p++)
    if (s.players[p].present)
      now.emplace_back(s.players[p].state.persistant[gc::kQ3PersScore], int32_t(p));
  std::sort(now.begin(), now.end(), [](const auto& a, const auto& b) {
    return a.first != b.first ? a.first > b.first : a.second < b.second;
  });
  if (now.size() < 2 || now == o.scores_told) return {};
  o.scores_told = now;
  const auto number = [&](int index) { return std::atoi(s.strings[size_t(index)].c_str()); };
  std::string line = "scores " + std::to_string(now.size()) + " " + std::to_string(number(6)) +
                     " " + std::to_string(number(7));
  for (const auto& [score, slot] : now) {
    const int32_t* const kept = s.players[size_t(slot)].state.persistant;
    const int32_t row[] = {slot,
                           score,
                           0,
                           0,
                           0,
                           0,
                           0,
                           kept[gc::kQ3PersImpressive],
                           kept[gc::kQ3PersExcellent],
                           kept[gc::kQ3PersGauntletFrag],
                           kept[gc::kQ3PersDefend],
                           kept[gc::kQ3PersAssist],
                           0,
                           kept[gc::kQ3PersCaptures]};
    for (const int32_t v : row) line += " " + std::to_string(v);
  }
  return line.size() <= kLongestCommand ? line : std::string();
}

// One frame of the match as the player's next message: the lines for him, the strings that
// moved, his snapshot.
bool write_frame(Out& o, const Q3TvState& s, int player, Q3ConvertNotes& notes,
                 std::string& error) {
  bool long_string = false;
  for (size_t i = 0; i < s.strings.size(); i++)
    long_string =
        long_string || (s.strings[i] != o.strings[i] && s.strings[i].size() > kLongestCommand);
  // A new level, or a string too long for a command: the game state again.
  if (!o.have_level || server_id(s) != o.level || long_string) {
    if (!write_level(o, s, player, error)) return false;
    notes.levels++;
  }
  std::vector<uint8_t> buffer(ge::gen3::kMaxMessage);
  ge::gen3::BitWriter w{buffer};
  w.write_long(0);
  const int32_t commands_before = o.command;
  for (size_t i = 0; i < s.strings.size(); i++) {
    if (s.strings[i] == o.strings[i]) continue;
    q3_write_server_command(w, ++o.command,
                            "cs " + std::to_string(i) + " \"" + s.strings[i] + "\"");
    o.strings[i] = s.strings[i];
  }
  for (const Q3TvLine& line : s.lines) {
    if (string_line(line.text) || (line.client >= 0 && line.client != player)) continue;
    q3_write_server_command(w, ++o.command, line.text);
    notes.lines++;
  }
  if (const std::string scores = scores_line(o, s); !scores.empty())
    q3_write_server_command(w, ++o.command, scores);
  const Q3PlayerState& state = s.players[size_t(player)].state;
  std::vector<Q3EntityState> entities;
  for (int n = 0; n < kQ3MaxEntities - 1 && int(entities.size()) < kSnapshotEntities; n++) {
    const Q3TvEntity& e = s.entities[size_t(n)];
    if (!e.present) continue;
    if (e.audience == Q3TvFor::only && e.client != player) continue;
    if (e.audience == Q3TvFor::all_but && e.client == player) continue;
    entities.push_back(e.state);
    entities.back().number = n;
  }
  const bool moved = !o.have_last || s.server_time != o.last_time;
  if (moved) {
    Q3SnapshotOut to, from;
    to.server_time = s.server_time;
    to.player = &state;
    to.entities = entities;
    from.server_time = o.last_time;
    from.player = &o.last_player;
    from.entities = o.last_entities;
    const std::vector<Q3EntityState> none(kQ3MaxEntities);
    q3_write_snapshot(w, to, o.have_last ? &from : nullptr, 1, none);
  }
  w.write_byte(ge::gen3::kSvcEnd);
  if (w.overflowed) {
    error = "the match at " + std::to_string(s.server_time) +
            " ms does not fit one message of the game's";
    return false;
  }
  // A frame that told this player nothing is no message.
  if (!moved && o.command == commands_before) return true;
  put(o, w, buffer);
  if (!moved) return true;
  o.have_last = true;
  o.last_time = s.server_time;
  o.last_player = state;
  o.last_entities = std::move(entities);
  notes.snapshots++;
  return true;
}

// Every chunk of a replay file of this game in order: `each(keyframe, bytes)`; false stops.
template <typename Each>
bool walk(std::span<const uint8_t> replay, std::string& error, Each each) {
  rp::StreamReader reader;
  if (!rp::is_stream(replay) || !rp::read_stream_header(replay, reader, error)) {
    error = "it is not a replay file" + (error.empty() ? std::string() : " (" + error + ")");
    return false;
  }
  rp::Block block;
  while (rp::next_block(reader, block, error))
    for (const bool keyframe : {true, false})
      for (const rp::Chunk& c : block.chunks)
        if (c.track == (keyframe ? gs::kRecordKeyframeTrack : gs::kRecordFramesTrack))
          if (!each(keyframe, c.bytes)) return false;
  return error.empty();
}

std::string not_ours(const std::string& why) {
  return "it is not a Quake III Arena match recorded by one of our servers (" + why + ")";
}

}  // namespace

void q3_tv_from_eye(const Q3ServerStream& stream, const Q3Snapshot& snap, int player,
                    Q3TvState& out) {
  out.server_time = snap.server_time;
  out.strings = stream.game.strings;
  out.players = {};
  out.players[size_t(player)].present = true;
  out.players[size_t(player)].state = snap.player;
  for (Q3TvEntity& e : out.entities) e.present = false;
  for (int i = 0; i < snap.entity_count; i++) {
    const Q3EntityState& state = stream.entity(snap, i);
    if (state.number < 0 || state.number >= kQ3MaxEntities - 1) continue;
    Q3TvEntity& e = out.entities[size_t(state.number)];
    e.present = true;
    e.audience = Q3TvFor::only;
    e.client = uint8_t(player);
    e.state = state;
  }
}

bool q3_demo_to_replay(std::span<const uint8_t> recording, std::vector<uint8_t>& out,
                       Q3ConvertNotes& notes, std::string& error) {
  notes = {};
  if (!client::is_q3_demo(recording)) {
    error = "it is not a Quake III Arena recording";
    return false;
  }
  client::Q3DemoReader d;
  d.file = recording;
  out.clear();
  rp::StreamWriter writer;
  bool begun = false;
  Q3TvState last, now;
  std::string pieces;
  std::vector<Q3TvLine> lines;
  bool fresh_level = true;     // the next snapshot is a level's first
  int64_t base_ms = 0;         // the stream's time at the level's first snapshot
  int32_t level_first_ms = 0;  // that snapshot's server time
  int64_t block_start_ms = 0, last_ms = 0;
  int64_t blocks_since_key = 0;
  bool block_keyframe = false, block_open = false;
  int player = 0;
  for (;;) {
    const client::Q3DemoRead read = client::q3_demo_next(d, error);
    if (read == client::Q3DemoRead::error) return false;
    if (read == client::Q3DemoRead::end) break;
    if (d.news.game_state) {
      fresh_level = true;
      pieces.clear();
      lines.clear();
      notes.levels++;
    }
    for (int32_t c = d.news.first_command; c <= d.news.last_command; c++) {
      std::string text = d.stream.command(c);
      const bool piece = text.starts_with("bcs0 ") || text.starts_with("bcs1 ");
      if (q3_take_string_command(d.stream.game, pieces, text) >= 0 || piece) continue;
      lines.push_back({-1, std::move(text)});
    }
    if (!d.news.snapshot_valid) continue;
    const Q3Snapshot& snap = d.stream.newest;
    player = std::clamp(d.stream.game.client, 0, int(now.players.size()) - 1);
    notes.player = player;
    q3_tv_from_eye(d.stream, snap, player, now);
    for (const uint8_t b : std::span<const uint8_t>(snap.areas, snap.area_bytes))
      if (b != 0) {
        notes.areas_dropped++;
        break;
      }
    if (!begun) {
      rp::StreamHeader h;
      const gs::ServerGame& game = q3_dedicated_game();
      h.game = game.binary;
      h.game_version = int32_t(game.version);
      h.meta = {
          {"map", ge::gen3::packet_info_value(now.strings[kQ3CsServerInfo], "mapname")},
          {"server", ge::gen3::packet_info_value(now.strings[kQ3CsServerInfo], "sv_hostname")},
          {"frame_us", "50000"},
          {"start_frame", "0"},
          {"view", std::to_string(player)}};
      h.tracks = {
          {gs::kRecordKeyframeTrack, rp::TrackKind::keyframe, rp::TrackCodec::zstd, "state"},
          {gs::kRecordFramesTrack, rp::TrackKind::state, rp::TrackCodec::zstd, "frames"}};
      rp::stream_begin(writer, h, out);
      begun = true;
    }
    // The stream's clock never goes back: a level starts where the last one stopped.
    if (fresh_level) {
      base_ms = last_ms;
      level_first_ms = snap.server_time;
    }
    const int64_t at_ms =
        std::max(last_ms, base_ms + int64_t(snap.server_time) - int64_t(level_first_ms));
    if (block_open && (fresh_level || at_ms - block_start_ms >= 1000)) {
      rp::stream_end_block(writer, block_keyframe);
      block_open = false;
      blocks_since_key++;
    }
    std::vector<uint8_t> bytes;
    if (!block_open) {
      block_keyframe = fresh_level || blocks_since_key >= kKeyframeBlocks || writer.blocks == 0;
      block_start_ms = at_ms;
      block_open = true;
      if (block_keyframe) {
        // The match before this frame: a level's first frame then tells only its lines.
        if (fresh_level) {
          last = now;
          last.lines.clear();
        }
        q3_tv_write_keyframe(last, bytes);
        rp::stream_add(writer, gs::kRecordKeyframeTrack, at_ms, bytes);
        bytes.clear();
        blocks_since_key = 0;
      }
    }
    now.lines = std::move(lines);
    lines.clear();
    notes.lines += int64_t(now.lines.size());
    q3_tv_write_frame(last, now, bytes);
    rp::stream_add(writer, gs::kRecordFramesTrack, at_ms, bytes);
    now.lines.clear();
    last = now;
    last_ms = at_ms;
    fresh_level = false;
    notes.snapshots++;
  }
  if (!begun) {
    error = "the recording holds no snapshot";
    return false;
  }
  if (block_open) rp::stream_end_block(writer, block_keyframe);
  rp::stream_finish(writer, {{"frames", std::to_string(notes.snapshots)}});
  return true;
}

bool q3_replay_players(std::span<const uint8_t> replay, std::vector<int>& out, std::string& error) {
  out.clear();
  Q3TvState state;
  std::vector<bool> seen(state.players.size(), false);
  const bool whole = walk(replay, error, [&](bool, const std::vector<uint8_t>& bytes) {
    std::string why;
    if (!q3_tv_read(state, bytes, why)) {
      error = not_ours(why);
      return false;
    }
    for (size_t p = 0; p < seen.size(); p++) seen[p] = seen[p] || state.players[p].present;
    return true;
  });
  if (!whole) return false;
  for (size_t p = 0; p < seen.size(); p++)
    if (seen[p]) out.push_back(int(p));
  return true;
}

namespace {

// A piece's file name: the map, the slot and the player's name in letters a file takes.
std::string piece_name(const Q3TvState& s, int player) {
  std::string who;
  for (const char c :
       ge::gen3::packet_info_value(s.strings[size_t(server::kQ3CsPlayers) + size_t(player)], "n")) {
    const bool plain = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
    if (c == '^') continue;  // a colour's mark
    who += plain ? c : '_';
  }
  return ge::gen3::packet_info_value(s.strings[kQ3CsServerInfo], "mapname") + "_p" +
         std::to_string(player) + (who.empty() ? std::string() : "_" + who) + ".dm_68";
}

struct Piece {
  Q3Exported made;
  Out out;
};

}  // namespace

bool q3_replay_export(std::span<const uint8_t> replay, int player, std::vector<Q3Exported>& out,
                      std::string& error) {
  out.clear();
  Q3TvState state;
  std::deque<Piece> pieces;  // a deque: a piece's writer points at its bytes
  std::vector<Piece*> eyes;  // this level's piece by slot
  int level = -1;
  std::string level_id;
  const bool whole = walk(replay, error, [&](bool keyframe, const std::vector<uint8_t>& bytes) {
    std::string why;
    if (!q3_tv_read(state, bytes, why)) {
      error = not_ours(why);
      return false;
    }
    if (keyframe) return true;
    if (level < 0 || server_id(state) != level_id) {
      level_id = server_id(state);
      level++;
      eyes.assign(state.players.size(), nullptr);
    }
    for (size_t p = 0; p < state.players.size(); p++) {
      if (!state.players[p].present || (player != kQ3EveryPlayer && player != int(p))) continue;
      if (eyes[p] == nullptr) {
        Piece& fresh = pieces.emplace_back();
        fresh.made.level = level;
        fresh.made.player = int(p);
        fresh.made.map = ge::gen3::packet_info_value(state.strings[kQ3CsServerInfo], "mapname");
        fresh.made.name = piece_name(state, int(p));
        const std::string said =
            ge::gen3::packet_info_value(state.strings[size_t(server::kQ3CsPlayers) + p], "n");
        for (size_t k = 0; k < said.size(); k++) {
          if (said[k] == '^' && k + 1 < said.size())
            k++;  // a colour's mark and its digit
          else
            fresh.made.player_name += said[k];
        }
        fresh.out.file = &fresh.made.bytes;
        eyes[p] = &fresh;
      }
      if (!write_frame(eyes[p]->out, state, int(p), eyes[p]->made.notes, error)) return false;
    }
    return true;
  });
  if (!whole) return false;
  for (Piece& piece : pieces) {
    if (piece.made.notes.snapshots == 0) continue;
    piece.made.notes.player = piece.made.player;
    client::q3_demo_end(piece.made.bytes);
    if (level > 0) {
      const std::string number = std::to_string(piece.made.level + 1);
      piece.made.name = (number.size() < 2 ? "0" : "") + number + "_" + piece.made.name;
    }
    out.push_back(std::move(piece.made));
  }
  if (out.empty()) {
    error = player == kQ3EveryPlayer
                ? "nobody is in the match it holds"
                : "player " + std::to_string(player) + " is never in the match it holds";
    return false;
  }
  return true;
}

bool q3_replay_to_demo(std::span<const uint8_t> replay, int player, std::vector<uint8_t>& out,
                       Q3ConvertNotes& notes, std::string& error) {
  notes = {};
  out.clear();
  Q3TvState state;
  Out o;
  o.file = &out;
  const bool whole = walk(replay, error, [&](bool keyframe, const std::vector<uint8_t>& bytes) {
    std::string why;
    if (!q3_tv_read(state, bytes, why)) {
      error = not_ours(why);
      return false;
    }
    // A keyframe is the match where a frame left it: only the frames are a player's messages.
    if (keyframe) return true;
    if (player < 0) {
      for (size_t p = 0; p < state.players.size() && player < 0; p++)
        if (state.players[p].present) player = int(p);
      if (player < 0) return true;
    }
    if (player >= int(state.players.size()) || !state.players[size_t(player)].present) return true;
    return write_frame(o, state, player, notes, error);
  });
  if (!whole) return false;
  if (notes.snapshots == 0) {
    error = player < 0 ? "nobody is in the match it holds"
                       : "player " + std::to_string(player) + " is never in the match it holds";
    return false;
  }
  notes.player = player;
  client::q3_demo_end(out);
  return true;
}

namespace {

// A broadcast read as it grows, one eye written (q3_live_eye).
class Q3LiveEye final : public client::LiveEye {
 public:
  bool more(std::span<const uint8_t> stream, std::vector<uint8_t>& out,
            std::string& error) override {
    error.clear();
    if (!opened_) {
      if (!rp::read_stream_header(stream, reader_, error)) return false;
      opened_ = true;
    }
    reader_.bytes = stream;
    o_.file = &out;
    for (;;) {
      rp::BlockPeek peek;
      const int whole = rp::peek_block(stream, reader_.at, peek, error);
      if (whole == 0) return true;  // the next block is still coming
      if (whole < 0) return false;
      rp::Block block;
      if (!rp::next_block(reader_, block, error)) return false;
      blocks_++;
      if (!keyed_ && !block.keyframe) continue;  // joined late: from a keyframe on
      // A block's keyframe is the match at its start: before its frames.
      for (const bool keyframe : {true, false})
        for (const rp::Chunk& c : block.chunks) {
          if (c.track != (keyframe ? gs::kRecordKeyframeTrack : gs::kRecordFramesTrack)) continue;
          std::string why;
          if (!q3_tv_read(state_, c.bytes, why)) {
            error = not_ours(why);
            return false;
          }
          if (keyframe) {
            keyed_ = true;
            continue;
          }
          // The match gone back in time (a recording played round again): a new level.
          if (o_.have_last && state_.server_time < o_.last_time) o_.have_level = false;
          if (!take(error)) return false;
        }
    }
  }
  int64_t blocks() const override { return blocks_; }
  void follow(int slot) override { wanted_ = slot; }
  int following() const override { return player_; }

 private:
  bool in(int slot) const {
    return slot >= 0 && size_t(slot) < state_.players.size() &&
           state_.players[size_t(slot)].present;
  }
  // One frame as the eye's next message: the player asked for when he is in, else the one
  // ridden, else the lowest in.
  bool take(std::string& error) {
    if (in(wanted_)) player_ = wanted_;
    if (!in(player_)) {
      player_ = -1;
      for (size_t p = 0; p < state_.players.size() && player_ < 0; p++)
        if (state_.players[p].present) player_ = int(p);
    }
    if (player_ < 0) return true;
    return write_frame(o_, state_, player_, notes_, error);
  }

  rp::StreamReader reader_;
  bool opened_ = false, keyed_ = false;
  int64_t blocks_ = 0;
  Q3TvState state_;
  Out o_;
  Q3ConvertNotes notes_;
  int player_ = -1, wanted_ = -1;
};

}  // namespace

std::unique_ptr<client::LiveEye> q3_live_eye(std::span<const uint8_t> stream) {
  rp::StreamReader reader;
  std::string error;
  if (!rp::read_stream_header(stream, reader, error)) return nullptr;
  for (const auto& [key, value] : reader.header.meta)
    if (key == "variant" && value == "q3") return std::make_unique<Q3LiveEye>();
  return nullptr;
}

}  // namespace shooters_edge::net
