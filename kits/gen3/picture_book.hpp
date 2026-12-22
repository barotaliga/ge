// THE PICTURES A SCREEN IS DRAWN WITH: a name a HUD, a menu or a rules module gives, found once and
// kept, and drawn as the generation draws a 2D picture. The game hands in how a picture file is
// opened (`PictureBook::open`: its packs, an enhanced copy in their place) and its materials.
//
// - **A name finds** the material a script gives it: its first stage's picture, and all of its
//   stages when it lays several, moves or pulses one, or lights one in a way a single box cannot
//   (stages.hpp). With no such material, or one whose picture is missing, the picture file of that
//   name; with none, nothing, asked once.
// - **Its light**: a picture file, and a script that takes the vertices' colour, is lit by the
//   caller's colour. A script's plain white (`rgbGen identity`) takes no colour and no fade and is
//   lit `white_gain` times the screen's own white, since the game's 2D colours are drawn that much
//   darker than its light. A script that says nothing of colour takes the default light: neither
//   the caller's colour nor the gain.
// - **Added light**: a stage that keeps what is below whole and adds its own.
//
// ge:summary Pictures by name for a HUD or menu: a script's material or a file, found once, drawn
// ge:keywords gen3 named-pictures picture-book named_picture draw_named_picture hud-art menu-art
// ge:keywords material-picture rgbgen identity vertex tint white-gain layered adds missing-picture
// ge:skill gen3 ui
// ge:test tests/gen3_picture_book_test.cpp
#pragma once

#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "brush/material.hpp"
#include "gen3/screen_parts.hpp"
#include "gen3/stages.hpp"
#include "ui/draw.hpp"

namespace ge::gen3 {

struct NamedPicture {
  ui::Image image;            // empty: nowhere
  bool own_colour = false;    // white by its script: drawn untinted, `white_gain` times as bright
  bool plain_light = false;   // its script names no colour: drawn untinted at the screen's white
  bool adds = false;          // added onto what is below
  std::vector<Stage> stages;  // drawn one by one in place of `image` when there are any
};

struct PictureBook {
  OpenPicture open;  // a picture file by name, whatever its ending; none: only pictures put in
  const brush::MaterialBook* materials = nullptr;  // none: files only
  float white_gain = 2;
  double seconds = 0;  // the clock a layered picture's slides, turns and pulses read
  std::map<std::string, NamedPicture, std::less<>> pictures;
};

// The picture `name` stands for, or null when it is nowhere.
const NamedPicture* named_picture(PictureBook& art, std::string_view name);

// `pic` over `rect`, its share `s1,t1`-`s2,t2` (0 to 1), lit by `tint` where its script lets it.
void draw_named_picture(ui::DrawList& dl, const PictureBook& art, const NamedPicture& pic,
                        ui::Rect rect, float s1, float t1, float s2, float t2, ui::Color tint);

}  // namespace ge::gen3
