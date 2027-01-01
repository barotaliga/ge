// A broadcast to and from a client's recording (tv_demo.hpp): the templates' bodies. A game
// includes this in the one file that instantiates them for its traits.
//
// ge:summary A broadcast written as a client's recording and read from one: the bodies
// ge:keywords gen3 tv-demo demo-convert replay-file pov game-state snapshot-delta live-eye
// ge:keywords template-bodies
// ge:skill gen3 net replay
// ge:test tests/shooters_edge_q3_demo_convert_test.cpp
#pragma once

#include <algorithm>
#include <cstddef>
#include <deque>
#include <string>
#include <string_view>
#include <utility>

#include "gen3/demo_file.hpp"
#include "gen3/oob.hpp"
#include "gen3/tv_demo.hpp"
#include "server/record.hpp"

namespace ge::gen3 {

namespace tv_demo_detail {

inline constexpr int kKeyframeBlocks = 5;
inline constexpr size_t kLongestCommand = 1000;  // a server command's text, with room to spare

// A line that only carries a config string: the strings themselves carry it.
inline bool string_line(std::string_view line) {
  for (const std::string_view word : {"cs ", "bcs0 ", "bcs1 ", "bcs2 "})
    if (line.substr(0, word.size()) == word) return true;
  return false;
}

template <class C>
std::string server_id(const TvState<typename C::Tv>& s) {
  return packet_info_value(s.strings[kCsSystemInfo], "sv_serverid");
}

template <class C>
void put(TvDemoOut<C>& o, const BitWriter& w, std::span<const uint8_t> buffer) {
  demo_append(*o.file, ++o.message, buffer.first(w.size()));
}

template <class C>
bool write_level(TvDemoOut<C>& o, const TvState<typename C::Tv>& s, int player,
                 std::string& error) {
  GameState<typename C::Tv::Records> game;
  game.command_sequence = o.command;
  game.strings = s.strings;
  game.client = player;
  std::vector<uint8_t> buffer(limits_of<typename C::Tv::Records>().message_bytes);
  BitWriter w{buffer};
  w.write_long(0);
  write_game_state(w, game);
  w.write_byte(kSvcEnd);
  if (w.overflowed) {
    error = "the level's strings do not fit one message of the game's";
    return false;
  }
  put(o, w, buffer);
  o.strings = s.strings;
  o.level = server_id<C>(s);
  o.have_level = true;
  o.scores_told = {};  // a game state clears the reader's scoreboard
  o.have_last = false;
  return true;
}

// One frame of the match as the player's next message: the lines for him, the strings that
// moved, his snapshot.
template <class C>
bool write_frame(TvDemoOut<C>& o, const TvState<typename C::Tv>& s, int player, TvDemoNotes& notes,
                 std::string& error) {
  bool long_string = false;
  for (size_t i = 0; i < s.strings.size(); i++)
    long_string =
        long_string || (s.strings[i] != o.strings[i] && s.strings[i].size() > kLongestCommand);
  // A new level, or a string too long for a command: the game state again.
  if (!o.have_level || server_id<C>(s) != o.level || long_string) {
    if (!write_level(o, s, player, error)) return false;
    notes.levels++;
  }
  std::vector<uint8_t> buffer(limits_of<typename C::Tv::Records>().message_bytes);
  BitWriter w{buffer};
  w.write_long(0);
  const int32_t commands_before = o.command;
  for (size_t i = 0; i < s.strings.size(); i++) {
    if (s.strings[i] == o.strings[i]) continue;
    write_server_command(w, ++o.command, "cs " + std::to_string(i) + " \"" + s.strings[i] + "\"");
    o.strings[i] = s.strings[i];
  }
  for (const TvLine& line : s.lines) {
    if (string_line(line.text) || (line.client >= 0 && line.client != player)) continue;
    write_server_command(w, ++o.command, line.text);
    notes.lines++;
  }
  if (const std::string scores = C::scores_line(o.scores_told, s); !scores.empty())
    write_server_command(w, ++o.command, scores);
  using Records = typename C::Tv::Records;
  const typename Records::Player& state = s.players[size_t(player)].state;
  std::vector<typename Records::Entity> entities;
  for (int n = 0; n < kMaxEntitiesOf<Records> - 1 && int(entities.size()) < kTvDemoEntities; n++) {
    const TvEntity<typename C::Tv>& e = s.entities[size_t(n)];
    // The player seen through has no entity of his own: his state is he (a spectator's names whom
    // he rides). With one, his body is drawn round his own eyes.
    if (!e.present || n == state.client) continue;
    if (e.audience == TvFor::only && e.client != player) continue;
    if (e.audience == TvFor::all_but && e.client == player) continue;
    entities.push_back(e.state);
    entities.back().number = n;
  }
  const bool moved = !o.have_last || s.server_time != o.last_time;
  if (moved) {
    SnapshotOut<Records> to, from;
    to.server_time = s.server_time;
    to.player = &state;
    to.entities = entities;
    from.server_time = o.last_time;
    from.player = &o.last_player;
    from.entities = o.last_entities;
    const std::vector<typename Records::Entity> none(kMaxEntitiesOf<Records>);
    write_snapshot<Records>(w, to, o.have_last ? &from : nullptr, 1, none);
  }
  w.write_byte(kSvcEnd);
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
  ge::replay::StreamReader reader;
  if (!ge::replay::is_stream(replay) || !ge::replay::read_stream_header(replay, reader, error)) {
    error = "it is not a replay file" + (error.empty() ? std::string() : " (" + error + ")");
    return false;
  }
  ge::replay::Block block;
  while (ge::replay::next_block(reader, block, error))
    for (const bool keyframe : {true, false})
      for (const ge::replay::Chunk& c : block.chunks)
        if (c.track ==
            (keyframe ? ge::server::kRecordKeyframeTrack : ge::server::kRecordFramesTrack))
          if (!each(keyframe, c)) return false;
  return error.empty();
}

template <class C>
std::string not_ours(const std::string& why) {
  return "it is not a " + std::string(C::kTitle) + " match recorded by one of our servers (" + why +
         ")";
}

// A piece's file name: the map, the slot and the player's name in letters a file takes.
template <class C>
std::string piece_name(const TvState<typename C::Tv>& s, int player) {
  std::string who;
  for (const char c :
       packet_info_value(s.strings[size_t(C::kPlayerStrings) + size_t(player)], C::kNameKey)) {
    const bool plain = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
    if (c == '^') continue;  // a colour's mark
    who += plain ? c : '_';
  }
  return packet_info_value(s.strings[kCsServerInfo], "mapname") + "_p" + std::to_string(player) +
         (who.empty() ? std::string() : "_" + who) + std::string(C::kEnding);
}

template <class C>
struct Piece {
  TvDemoPiece made;
  TvDemoOut<C> out;
};

}  // namespace tv_demo_detail

template <class C>
void tv_from_eye(const ServerStream<typename C::Tv::Records>& stream,
                 const Snapshot<typename C::Tv::Records>& snap, int player,
                 TvState<typename C::Tv>& out) {
  out.server_time = snap.server_time;
  out.strings = stream.game.strings;
  out.players = {};
  out.players[size_t(player)].present = true;
  out.players[size_t(player)].state = snap.player;
  for (TvEntity<typename C::Tv>& e : out.entities) e.present = false;
  for (int i = 0; i < snap.entity_count; i++) {
    const typename C::Tv::Records::Entity& state = stream.entity(snap, i);
    if (state.number < 0 || state.number >= kMaxEntitiesOf<typename C::Tv::Records> - 1) continue;
    TvEntity<typename C::Tv>& e = out.entities[size_t(state.number)];
    e.present = true;
    e.audience = TvFor::only;
    e.client = uint8_t(player);
    e.state = state;
  }
}

template <class C>
bool tv_from_demo(std::span<const uint8_t> recording, std::vector<uint8_t>& out, TvDemoNotes& notes,
                  std::string& error) {
  using Records = typename C::Tv::Records;
  notes = {};
  if (!is_demo(recording)) {
    error = "it is not a " + std::string(C::kTitle) + " recording";
    return false;
  }
  DemoReader<Records> d;
  d.file = recording;
  out.clear();
  ge::replay::StreamWriter writer;
  bool begun = false;
  TvState<typename C::Tv> last, now;
  std::string pieces;
  std::vector<TvLine> lines;
  bool fresh_level = true;     // the next snapshot is a level's first
  int64_t base_ms = 0;         // the stream's time at the level's first snapshot
  int32_t level_first_ms = 0;  // that snapshot's server time
  int64_t block_start_ms = 0, last_ms = 0;
  int64_t blocks_since_key = 0;
  bool block_keyframe = false, block_open = false;
  int player = 0;
  for (;;) {
    const DemoRead read = demo_next(d, error);
    if (read == DemoRead::error) return false;
    if (read == DemoRead::end) break;
    if (d.news.game_state) {
      fresh_level = true;
      pieces.clear();
      lines.clear();
      notes.levels++;
    }
    for (int32_t c = d.news.first_command; c <= d.news.last_command; c++) {
      std::string text = d.stream.command(c);
      const bool piece = text.starts_with("bcs0 ") || text.starts_with("bcs1 ");
      if (take_string_command(d.stream.game.strings, pieces, text) >= 0 || piece) continue;
      lines.push_back({-1, std::move(text)});
    }
    if (!d.news.snapshot_valid) continue;
    const Snapshot<Records>& snap = d.stream.newest;
    player = std::clamp(d.stream.game.client, 0, int(now.players.size()) - 1);
    notes.player = player;
    tv_from_eye<C>(d.stream, snap, player, now);
    for (const uint8_t b : std::span<const uint8_t>(snap.areas, snap.area_bytes))
      if (b != 0) {
        notes.areas_dropped++;
        break;
      }
    if (!begun) {
      ge::replay::StreamHeader h;
      const ge::server::ServerGame& game = C::program();
      // No match stands behind it: a game of this kit answers without one.
      h.game = game.recorded_game != nullptr ? game.recorded_game(nullptr) : game.binary;
      h.game_version = int32_t(game.version);
      h.meta = {{"map", packet_info_value(now.strings[kCsServerInfo], "mapname")},
                {"server", packet_info_value(now.strings[kCsServerInfo], "sv_hostname")},
                {"frame_us", "50000"},
                {"start_frame", "0"},
                {"view", std::to_string(player)}};
      h.tracks = {{ge::server::kRecordKeyframeTrack, ge::replay::TrackKind::keyframe,
                   ge::replay::TrackCodec::zstd, "state"},
                  {ge::server::kRecordFramesTrack, ge::replay::TrackKind::state,
                   ge::replay::TrackCodec::zstd, "frames"}};
      ge::replay::stream_begin(writer, h, out);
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
      ge::replay::stream_end_block(writer, block_keyframe);
      block_open = false;
      blocks_since_key++;
    }
    std::vector<uint8_t> bytes;
    if (!block_open) {
      block_keyframe =
          fresh_level || blocks_since_key >= tv_demo_detail::kKeyframeBlocks || writer.blocks == 0;
      block_start_ms = at_ms;
      block_open = true;
      if (block_keyframe) {
        // The match before this frame: a level's first frame then tells only its lines.
        if (fresh_level) {
          last = now;
          last.lines.clear();
        }
        tv_write_keyframe(last, bytes);
        ge::replay::stream_add(writer, ge::server::kRecordKeyframeTrack, at_ms, bytes);
        bytes.clear();
        blocks_since_key = 0;
      }
    }
    now.lines = std::move(lines);
    lines.clear();
    notes.lines += int64_t(now.lines.size());
    tv_write_frame(last, now, bytes);
    ge::replay::stream_add(writer, ge::server::kRecordFramesTrack, at_ms, bytes);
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
  if (block_open) ge::replay::stream_end_block(writer, block_keyframe);
  ge::replay::stream_finish(writer, {{"frames", std::to_string(notes.snapshots)}});
  return true;
}

template <class C>
bool tv_demo_players(std::span<const uint8_t> replay, std::vector<int>& out, std::string& error) {
  out.clear();
  TvState<typename C::Tv> state;
  std::vector<bool> seen(state.players.size(), false);
  const bool whole = tv_demo_detail::walk(replay, error, [&](bool, const ge::replay::Chunk& c) {
    std::string why;
    if (!tv_read(state, c.bytes, why)) {
      error = tv_demo_detail::not_ours<C>(why);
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

template <class C>
bool tv_demo_export(std::span<const uint8_t> replay, int player, std::vector<TvDemoPiece>& out,
                    std::string& error) {
  out.clear();
  TvState<typename C::Tv> state;
  std::deque<tv_demo_detail::Piece<C>> pieces;  // a deque: a piece's writer points at its bytes
  std::vector<tv_demo_detail::Piece<C>*> eyes;  // this level's piece by slot
  int level = -1;
  std::string level_id;
  const bool whole =
      tv_demo_detail::walk(replay, error, [&](bool keyframe, const ge::replay::Chunk& c) {
        std::string why;
        if (!tv_read(state, c.bytes, why)) {
          error = tv_demo_detail::not_ours<C>(why);
          return false;
        }
        if (keyframe) return true;
        if (level < 0 || tv_demo_detail::server_id<C>(state) != level_id) {
          level_id = tv_demo_detail::server_id<C>(state);
          level++;
          eyes.assign(state.players.size(), nullptr);
        }
        for (size_t p = 0; p < state.players.size(); p++) {
          if (!state.players[p].present || (player != kEveryPlayer && player != int(p))) continue;
          if (eyes[p] == nullptr) {
            tv_demo_detail::Piece<C>& fresh = pieces.emplace_back();
            fresh.made.level = level;
            fresh.made.player = int(p);
            fresh.made.map = packet_info_value(state.strings[kCsServerInfo], "mapname");
            fresh.made.name = tv_demo_detail::piece_name<C>(state, int(p));
            const std::string said =
                packet_info_value(state.strings[size_t(C::kPlayerStrings) + p], C::kNameKey);
            for (size_t k = 0; k < said.size(); k++) {
              if (said[k] == '^' && k + 1 < said.size())
                k++;  // a colour's mark and its digit
              else
                fresh.made.player_name += said[k];
            }
            fresh.out.file = &fresh.made.bytes;
            eyes[p] = &fresh;
          }
          if (!tv_demo_detail::write_frame<C>(eyes[p]->out, state, int(p), eyes[p]->made.notes,
                                              error))
            return false;
        }
        return true;
      });
  if (!whole) return false;
  for (tv_demo_detail::Piece<C>& piece : pieces) {
    if (piece.made.notes.snapshots == 0) continue;
    piece.made.notes.player = piece.made.player;
    demo_end(piece.made.bytes);
    if (level > 0) {
      const std::string number = std::to_string(piece.made.level + 1);
      piece.made.name = (number.size() < 2 ? "0" : "") + number + "_" + piece.made.name;
    }
    out.push_back(std::move(piece.made));
  }
  if (out.empty()) {
    error = player == kEveryPlayer
                ? "nobody is in the match it holds"
                : "player " + std::to_string(player) + " is never in the match it holds";
    return false;
  }
  return true;
}

template <class C>
bool tv_to_demo(std::span<const uint8_t> replay, int player, std::vector<uint8_t>& out,
                TvDemoNotes& notes, std::string& error) {
  const bool nobody = player == kNobody;
  if (nobody) player = 0;
  notes = {};
  out.clear();
  TvState<typename C::Tv> state;
  TvDemoOut<C> o;
  o.file = &out;
  const bool whole =
      tv_demo_detail::walk(replay, error, [&](bool keyframe, const ge::replay::Chunk& c) {
        std::string why;
        if (!tv_read(state, c.bytes, why)) {
          error = tv_demo_detail::not_ours<C>(why);
          return false;
        }
        // A keyframe is the match where a frame left it: only the frames are a player's messages.
        if (keyframe) return true;
        tv_clock_step(notes.clock, c.time_ms, state.server_time);
        if (player < 0) {
          for (size_t p = 0; p < state.players.size() && player < 0; p++)
            if (state.players[p].present) player = int(p);
          if (player < 0) return true;
        }
        if (player >= int(state.players.size()) ||
            (!nobody && !state.players[size_t(player)].present))
          return true;
        return tv_demo_detail::write_frame<C>(o, state, player, notes, error);
      });
  if (!whole) return false;
  if (notes.snapshots == 0) {
    error = player < 0 ? "nobody is in the match it holds"
                       : "player " + std::to_string(player) + " is never in the match it holds";
    return false;
  }
  notes.player = player;
  demo_end(out);
  return true;
}

template <class C>
bool TvEye<C>::more(std::span<const uint8_t> stream, std::vector<uint8_t>& out,
                    std::string& error) {
  error.clear();
  if (!opened_) {
    if (!ge::replay::read_stream_header(stream, reader_, error)) return false;
    opened_ = true;
  }
  reader_.bytes = stream;
  o_.file = &out;
  for (;;) {
    ge::replay::BlockPeek peek;
    const int whole = ge::replay::peek_block(stream, reader_.at, peek, error);
    if (whole == 0) return true;  // the next block is still coming
    if (whole < 0) return false;
    ge::replay::Block block;
    if (!ge::replay::next_block(reader_, block, error)) return false;
    blocks_++;
    if (!keyed_ && !block.keyframe) continue;  // joined late: from a keyframe on
    // A block's keyframe is the match at its start: before its frames.
    for (const bool keyframe : {true, false})
      for (const ge::replay::Chunk& c : block.chunks) {
        if (c.track !=
            (keyframe ? ge::server::kRecordKeyframeTrack : ge::server::kRecordFramesTrack))
          continue;
        std::string why;
        if (!tv_read(state_, c.bytes, why)) {
          error = tv_demo_detail::not_ours<C>(why);
          return false;
        }
        if (keyframe) {
          keyed_ = true;
          continue;
        }
        tv_clock_step(notes_.clock, c.time_ms, state_.server_time);
        // The match gone back in time (a recording played round again): a new level.
        if (o_.have_last && state_.server_time < o_.last_time) o_.have_level = false;
        if (!take(error)) return false;
      }
  }
}

template <class C>
bool TvEye<C>::take(std::string& error) {
  if (in(wanted_)) player_ = wanted_;
  if (!in(player_)) {
    player_ = -1;
    for (size_t p = 0; p < state_.players.size() && player_ < 0; p++)
      if (state_.players[p].present) player_ = int(p);
  }
  if (player_ < 0) return true;
  return tv_demo_detail::write_frame<C>(o_, state_, player_, notes_, error);
}

}  // namespace ge::gen3
