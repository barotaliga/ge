// HOW FAR BEHIND THE MATCH OUR TV PLAYS (docs/tv.md § How the delay counts): 45 s in all, however
// many hops the match takes. The first hop that holds the match back holds it the whole time, so
// a node adds nothing of its own to a source that is held back already, unless it is told to.
//
//   source                                               held   the node's own delay
//   a live server (watched, or its live stream port)     no     45 s
//   our server's TV port (`sv_tvport`), a relay's stream yes    0 s: `sv_tvdelay` is the delay
//
// `--delay` is the node's own whatever the source, so over a held source it still adds. A source's
// delay is not asked for: a node that passes a match on says 0 for itself however late it is, so
// topping up to 45 s would count it twice.
//
// ge:summary How far behind the match our TV plays: 45 s in all, counted once over every hop
// ge:keywords tv delay behind setv relay sv_tvdelay hop held-source default tv_delay
// ge:skill net replay
// ge:test tests/shooters_edge_game_module_test.cpp
#pragma once

namespace shooters_edge::net {

inline constexpr double kTvDelayS = 45;

// The delay a node adds: as `asked` (below 0: not asked), else by whether its source is `held`.
constexpr double tv_delay(double asked, bool held) {
  if (asked >= 0) return asked;
  return held ? 0 : kTvDelayS;
}

}  // namespace shooters_edge::net
