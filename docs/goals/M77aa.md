Status: done
Milestone: **The first place on a route that someone can see**: for a character that cannot reach what it is looking into, the first point along the route from that place toward the character that the character's area sees by the route cache's area sight, as a kit call every game on the bot library can use
Exit: `ge::gen3::bot_first_seen(lib, cache, start, viewer, allowed, at)` in `kits/gen3/bot_seen_route.hpp` with its test
Labs: none new (behaviour held by `tests/gen3_bot_seen_route_test.cpp`)

**Built (2026-12-21).** Each point's area by the bot library's point search (`bot_way_area`); the
start itself when both share an area or the start's area sees the viewer's (`aas_cache_sees`); no
answer when the viewer's area has no sight row; else the route from the start's area toward the
viewer's walked way by way (at most 200, `aas_route` from the current area and point), stopped
when the time stops shrinking, answering the point a way into the viewer's area was taken from,
or the end of the first way into an area that sees the viewer's. The game loads the route cache
beside its bot map (`aas_cache_read`, `aas_cache_fits`, `aas_cache_seed`) and keeps it for the
sight rows.

Next: Return to Castle Wolfenstein's characters face this point when they cannot reach what they
inspect (the campaign's side).
