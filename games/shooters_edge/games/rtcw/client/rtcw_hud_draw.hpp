// RETURN TO CASTLE WOLFENSTEIN'S HUD DRAWN: the list its rules write (hud/rtcw_hud.hpp) over the
// window, in the packs' own pictures and letters.
//
//   RtcwHudArt art;
//   open_rtcw_hud_art(art, files, cache);            // the HUD's file, its fonts, the texts
//   hud::rtcw_hud_ops(art.file, in, ops);
//   draw_rtcw_hud(dl, art, ops, width, height);
//
// - The field is the kit's 640 x 480 (gen3/screen_field.hpp): on a wide window each thing keeps its
//   shape against the edge it belongs to, and what covers the whole field covers the window.
// - A picture is found the first time it is drawn, classic-enhance's copy in its place when `cache`
//   names one; a missing one is not drawn.
//
// ge:summary Return to Castle Wolfenstein's HUD list drawn: pictures, menu fonts, letters
// ge:keywords rtcw hud-draw rtcwhudart draw_rtcw_hud open_rtcw_hud_art hudchars menu-fonts
// ge:skill ui shooter
// ge:test tests/rtcw_game_screen_test.cpp
#pragma once

#include <filesystem>
#include <span>

#include "gen3/picture_book.hpp"
#include "hud/crosshair.hpp"
#include "shooters_edge/classic/content/materials.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_hud_file.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_words.hpp"
#include "ui/draw.hpp"

namespace shooters_edge::client {

struct RtcwHudArt : ge::gen3::PictureBook {
  hud::RtcwHudFile file, match_file;  // the campaign's, a match's
  hud::RtcwWords words;
  ge::classic::content::MaterialSet scripts;  // what `materials` points at
  // The player's settings while one of the shared styles is drawn in the crosshair's place.
  ge::hud::CrosshairSettings crosshair_style;
};

// `files` must outlive `art`. False when the packs hold no HUD of this game's: `art` still draws
// what does not come from its file.
bool open_rtcw_hud_art(RtcwHudArt& art, const SearchPath& files, std::filesystem::path cache);

// An upright video's small screen: how many times as large as the field's width would make them
// things may be drawn, each against its own edge (what would not fit grows less), and how far down
// what stands at the top begins, px, under the words the video writes there.
struct RtcwHudRoom {
  float grow = 1, top = 0;
};

void draw_rtcw_hud(ge::ui::DrawList& dl, RtcwHudArt& art, std::span<const hud::RtcwHudOp> ops,
                   int width, int height, const RtcwHudRoom& room = {});

}  // namespace shooters_edge::client
