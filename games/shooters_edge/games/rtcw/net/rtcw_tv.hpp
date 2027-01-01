// A RETURN TO CASTLE WOLFENSTEIN MATCH WATCHED: what its server hands the server core so a match
// or a campaign's level is recorded whole (`sv_autorecord`, `--record`), watched on the server's
// own TV port (`sv_tvport`) and passed on by a TV node. The original records one player's view
// only; this holds everyone's, and any player's can be taken from it.
//
// The stream and the way a match is read off its rules are the kit's (gen3/serve_tv.hpp) over the
// release's end game, with nothing of this game's in it but the records and the seats.
// What this file says of the game:
//
// - **The match as it stands** is read through the calls the served match answers the kit with
//   (rtcw_serve.hpp's `rules_*`): the seats taken, what each player is, the entities linked and who
//   the pick rules let see them. The level's texts are the server end's.
// - **A frame** tells one step of the rules. The core passes several times a step to read its
//   port, and a pass with no step in it is one byte.
// - **Nothing is kept** before the first keyframe is asked for: a server nobody watches or records
//   pays nothing.
// - **The commands** the players' hands gave go beside it, with the buttons and the weapons named.
//
// THE CAMPAIGN is told the same way over its own release's records, which a watcher has to know to
// read a byte past the level's texts: those come first and alike in both, and the server's own
// says its protocol (`rtcw_told_release`).
//
// ge:summary A Return to Castle Wolfenstein match or level recorded whole: the server's hooks
// ge:keywords rtcw tv broadcast multi-view server-record watch-hooks keyframe frame player-view
// ge:keywords campaign-recording rtcw_told_release rtcwsptvstate
// ge:keywords rtcw_tv_watch_hooks rtcwservetv rtcwtvstate commands-track button-names weapon-names
// ge:skill net replay gen3
// ge:test tests/rtcw_tv_test.cpp
#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <variant>

#include "gen3/serve_tv.hpp"
#include "server/server.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_net.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_serve.hpp"
#include "shooters_edge/server/watch_place.hpp"

namespace shooters_edge::net {

using RtcwTvState = ge::gen3::TvState<RtcwMpEndGame>;
using RtcwSpTvState = ge::gen3::TvState<RtcwSpEndGame>;

using RtcwServeTv = ge::gen3::ServeTv<RtcwMpEndGame>;
using RtcwSpServeTv = ge::gen3::ServeTv<RtcwSpEndGame>;

// What the core's watcher of a recording points at: the match of the release its keyframe told.
using RtcwWatched = std::variant<RtcwTvState, RtcwSpTvState>;

// The release whose match `keyframe` tells, by the protocol in its server's text; nothing for
// bytes that are no keyframe of this game's.
std::optional<RtcwRelease> rtcw_told_release(std::span<const uint8_t> keyframe);

// The part of the server's table that needs no server: a recording watched again, and the names
// of the buttons and weapons in it.
void rtcw_tv_watch_hooks(ge::server::ServerGame& game);
// Where a player of a watched recording is.
shooters_edge::server::WatchPlaceFn rtcw_watch_place();

}  // namespace shooters_edge::net
