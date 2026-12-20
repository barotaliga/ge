// A THIRD GENERATION MATCH AS EVERYONE SEES IT: the broadcast a server of a game on this
// technology writes for the server core's recordings (engine/server/record.hpp) and what a
// watcher keeps of it, over the game's records (`G::Records`) and its most players
// (`G::kMaxClients`): the whole match (every
// player's state, every entity the server shows anyone, the level's strings, the lines the
// server told its clients), from which any player's view can be taken.
//
// A KEYFRAME is the match whole: the server's time, every string that is set, every player in
// and every entity shown, each as a delta from nothing. A FRAME is what changed since the frame
// before: the strings that moved, the lines told since (each with the client it was for, or
// everyone), each changed player's state against his last, and the entities that changed, came or
// went. A frame with nothing to tell (a server's pass between two steps of the rules) is one byte.
// Both are one bit stream in the game's own coding (bits.hpp, its records' codec), so a field
// costs here what it costs on the game's wire.
//
// WHO AN ENTITY IS FOR: the server shows some entities to one client only, or to all but one (a
// player's own predicted event, sent to the others as an entity). The stream keeps that beside
// the entity, so a view taken for a player holds what that player was sent and no more.
//
// The templates are defined in tv_impl.hpp: a game includes it in ONE file and instantiates them
// for its `G`; every other file includes this one.
//
// ge:summary A match's multi-view broadcast over a game's records: keyframes, frames, a view
// ge:keywords tv multi-view broadcast keyframe frame tvstate tv_write_frame tv_read tv_view
// ge:keywords watcher server-record every-player audience records
// ge:skill gen3 net replay
// ge:test tests/gen3_tv_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "gen3/server_message.hpp"

namespace ge::gen3 {

// Who the server shows an entity to.
enum class TvFor : uint8_t { everyone, only, all_but };

template <class G>
struct TvEntity {
  bool present = false;
  TvFor audience = TvFor::everyone;
  uint8_t client = 0;  // the one client `only` and `all_but` speak of
  typename G::Records::Entity state = {};
};

template <class G>
struct TvPlayer {
  bool present = false;
  typename G::Records::Player state = {};
};

// A line the server told: to `client`, or to everyone for -1.
struct TvLine {
  int32_t client = -1;
  std::string text;
};

// The match as a watcher holds it.
template <class G>
struct TvState {
  int32_t server_time = 0;  // ms
  std::vector<std::string> strings =
      std::vector<std::string>(kConfigStringsOf<typename G::Records>);
  std::array<TvPlayer<G>, G::kMaxClients> players = {};
  std::vector<TvEntity<G>> entities = std::vector<TvEntity<G>>(kMaxEntitiesOf<typename G::Records>);
  std::vector<TvLine> lines;  // told in the newest frame only
  int64_t frames = 0;         // frames read or written since the keyframe
};

// `now` whole, appended to `out`.
template <class G>
void tv_write_keyframe(const TvState<G>& now, std::vector<uint8_t>& out);
// What moved from `last` to `now` (and `now.lines`), appended to `out`.
template <class G>
void tv_write_frame(const TvState<G>& last, const TvState<G>& now, std::vector<uint8_t>& out);
// The frame that tells nothing new: one byte.
void tv_write_same(std::vector<uint8_t>& out);
// A keyframe or a frame read into `state`: a keyframe replaces it, a frame moves it on. False
// with `error` for bytes that are neither, cut short or damaged; `state` is then not to be used.
template <class G>
bool tv_read(TvState<G>& state, std::span<const uint8_t> bytes, std::string& error);

// What `player` is shown of `state`, as bytes two sides can be held to each other by: the time,
// the player's own state whole, and every entity shown to that player, in number order. Empty
// for a player not in.
template <class G>
void tv_view(const TvState<G>& state, int player, std::vector<uint8_t>& out);
// The highest player's number in, plus one.
template <class G>
int tv_players(const TvState<G>& state) {
  int most = 0;
  for (size_t i = 0; i < state.players.size(); i++)
    if (state.players[i].present) most = int(i) + 1;
  return most;
}

}  // namespace ge::gen3
