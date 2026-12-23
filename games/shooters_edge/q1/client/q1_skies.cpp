// The skies Quake's maps stand under in the modern look (q1_skies.hpp).
//
// ge:summary The table of the skies Quake's maps stand under
// ge:keywords q1 q1-skies q1_sky_rows sky-row map-sky mood per-map per-sky painted-sky
// ge:skill brush shooter
// ge:test tests/brush_sky_moods_test.cpp
#include "shooters_edge/q1/client/q1_skies.hpp"

namespace shooters_edge::client {

namespace {

using ge::brush::SkyRow;

constexpr SkyRow kRows[] = {
    // The two cloud skies, and the green one of a teleporter's.
    {.map = {}, .mood = "maroon", .sky = "sky1"},
    {.map = {}, .mood = "maroon", .sky = "sky4"},
    {.map = {}, .mood = "moss", .sky = "sky_tele"},
    // The maps whose own sky4 is another picture: pale lavender cloud, not maroon.
    {"e1m1", "lavender"},
    {"e2m1", "lavender"},
    {"e3m1", "lavender"},
    {"e4m1", "lavender"},
    {"dm3", "lavender"},
    {"hip1m1", "lavender"},
    {"hip1m3", "lavender"},
    {"hip1m5", "lavender"},
    {"hip3m1", "lavender"},
    {"hipend", "lavender"},
};

}  // namespace

std::span<const ge::brush::SkyRow> q1_sky_rows() { return kRows; }

}  // namespace shooters_edge::client
