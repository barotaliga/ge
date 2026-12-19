// CLASSIC REMIX'S BLOOD ON THE VIEW AND HIT BEEP (`cr_hurt q3`, `cr_hitsound q3`): two things
// Quake III Arena does that Quake and Quake II do not, done in them as it does them.
//
// - **The blood on the view** (`remix_hurt_frame`, `draw_remix_hurt`): a blow the player takes
//   splashes Quake III Arena's blood picture (`gfx/damage/blood_screen`) on the view, toward where
//   it came from, as large as it was hard (q3/defs/q3_view.hpp's `q3_blow_kick`: the damage
//   weighed by the health left), fading out over half a second. It hangs eight units before the
//   eye, so it is drawn on the screen as large as that is in a 90 degree view. A blow whose way is
//   told (Quake's damage message: where it came from) is placed by it; a health lost with no blow
//   told (Quake II's) splashes in the middle, as Quake III Arena's own does for a blow with no way.
// - **The hit beep** (`remix_hit_frame`): Quake III Arena's `feedback/hit.wav`, once in a frame the
//   player's shots hurt someone. The hits are the ones a server reports (Quake II's damage dealt,
//   counted in `VoiceStanding::hits`) where it reports them; else the blood the player's own shots
//   raised (world_fx's `own_hits`: a blood message on his aim, off his own body).
//
// `VoiceSpeaker` (remix_voice.hpp) holds them beside the voice and the medals, from Quake III
// Arena's install; built only with Quake III Arena.
//
// ge:summary Classic remix's blood on the view and hit beep, by Quake III Arena's rules
// ge:keywords cr_hurt cr_hitsound remix-hurt hurt blood-on-screen damage-blob view-blood hit-beep
// ge:keywords hitsound hit-sound remix_hurt_frame draw_remix_hurt remix_hit_frame blood_screen
// ge:skill shooter ui audio
// ge:test tests/shooters_edge_remix_voice_test.cpp
#pragma once

#include <cstdint>

#include "shooters_edge/client/files.hpp"
#include "shooters_edge/client/remix_voice.hpp"
#include "ui/draw.hpp"
#include "ui/image.hpp"

namespace shooters_edge::client {

inline constexpr int32_t kHurtShownMs = 500;      // the splash fades out over this long
inline constexpr int32_t kHurtToldAfterMs = 200;  // health lost this soon after a told blow: its

// The splash on show and what it was judged from.
struct RemixHurt {
  int32_t since_ms = 0;    // when the last blow came (0: none on show)
  float side = 0, up = 0;  // where on the view, -1 .. 1 (left, down .. right, up)
  float kick = 0;          // how hard, 5 to 10
  int32_t time_ms = 0;     // the last frame's
  bool heard = false;      // `before` holds a frame of this level
  VoiceStanding before;
  int32_t told_ms = -100000;  // when the last told blow came
  ge::ui::Image picture;      // Quake III Arena's blood picture
};

// The blows `now` holds since the frame before judged: the newest one's splash put on show. A new
// level, a frame with no player seen or the first one heard starts afresh.
void remix_hurt_frame(RemixHurt& h, const VoiceStanding& now);

// The splash on show drawn over a `w` by `h` screen (nothing once it has faded).
void draw_remix_hurt(ge::ui::DrawList& dl, int w, int h, const RemixHurt& hurt);

// Quake III Arena's blood picture read from `files` (its install).
void read_hurt_picture(RemixHurt& h, const SearchPath& files);

// The hits as last heard.
struct RemixHits {
  int64_t reported = 0, blood = 0;  // the counts the frame before
  bool told = false;                // the server reports hits: its count alone
  int level = -1;
};

// Whether the beep sounds this frame: `reported` (the server's count of the player's hits) or,
// where the server never reported one, `blood` (the blood his shots raised) rose since the frame
// before. A new level starts afresh, silent.
bool remix_hit_frame(RemixHits& h, int level, int64_t reported, int64_t blood);

}  // namespace shooters_edge::client
