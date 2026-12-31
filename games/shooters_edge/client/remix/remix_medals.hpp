// CLASSIC REMIX'S MEDALS (`cr_awards q3`): the award a player earns in any game shown as Quake III
// Arena shows it, its medal above the middle of the screen for three seconds, as many as the
// player has of it, or one and the count (games/q3/defs/q3_awards.hpp: the queue, the fade, the
// layout). The pictures are Quake III Arena's own (`menu/medals/medal_<name>`) and the count's
// letters its big sheet (`gfx/2d/bigchars`), read from its install; a picture the install lacks
// draws nothing. `VoiceSpeaker` (remix_voice.hpp) keeps them beside the voice.
//
// ge:summary Classic remix's medals: Quake III Arena's award medals drawn in any game's view
// ge:keywords cr_awards remix-medals medal medals award-shown draw_remix_medal bigchars
// ge:skill shooter ui
// ge:test tests/shooters_edge_remix_voice_test.cpp
#pragma once

#include <array>
#include <cstdint>

#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/games/q3/defs/q3_awards.hpp"
#include "ui/draw.hpp"
#include "ui/image.hpp"

namespace shooters_edge::client {

struct RemixMedals {
  ge::classic::Q3MedalShow show;
  std::array<ge::ui::Image, ge::classic::kQ3Awards> pictures;  // by Q3Award
  ge::ui::Image letters;                                       // 16 by 16 of them
  int32_t time_ms = 0;                                         // the last frame's
};

// The medals' pictures and the letters read from `files` (Quake III Arena's install).
void read_medal_pictures(RemixMedals& m, const SearchPath& files);

// The awards that rose from `before` to `now` queued, the medal on show moved on at `time_ms`.
void remix_medals_frame(RemixMedals& m, const ge::classic::Q3AwardCounts& before,
                        const ge::classic::Q3AwardCounts& now, int32_t time_ms);

// The medal on show drawn over a `w` by `h` screen, the 640 by 480 field stretched over it.
void draw_remix_medal(ge::ui::DrawList& dl, int w, int h, const RemixMedals& m);

}  // namespace shooters_edge::client
