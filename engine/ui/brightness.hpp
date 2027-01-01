// THE BRIGHTNESS TEST PICTURE: what a player looks at while setting how bright the game is. Marks
// a little lighter than black on black, marks a little darker than white on white, a scale of
// greys between them and a dim passage with a lit end; one line (`kBrightnessLine`) says what
// should just be seen. It is right when the faintest mark on each side, the one pointed at, is
// barely there: darker and a game's shadows are black, brighter and they are grey.
//
// IT SHOWS WHAT THE GAME WOULD. A menu is drawn after the game's picture is finished, so the
// brightness setting does not reach it by itself. The game hands in a TONE: what its renderer
// makes of one sRGB-encoded colour with the settings as they are now. Every colour of the picture
// goes through it, each frame, so the slider moves the picture as it moves the game. A renderer
// that grades by the post pass's table gives `render::grade_through(table, rgb)` over the table it
// last handed to `render::set_grade`; one with its own way (a palette made brighter, a power on
// the lightmaps) gives that.
//
// ON AN HDR DISPLAY the picture is right with nothing more to do: the 2D pass puts white at the
// display's own SDR white (`UiPass::hdr_white`), where the post pass puts the same colours. The
// picture goes no further than that white, since the brightness of highlights past it is the
// display's.
//
// THE ROW: `brightness_row` makes a menu's slider the one this is for (the line as its hint, the
// picture beside the column while it has the focus), or dims it with a word while the game's look
// holds the brightness. A game that draws its own pages calls `draw_brightness` where it likes.
//
// ge:summary The brightness test picture: near-black and near-white marks through a game's tone
// ge:keywords ui menu brightness gamma test-picture calibration near-black near-white marks
// ge:keywords draw_brightness brightness_row tone hdr sdr-white shadows
// ge:skill ui render
// ge:test tests/ui_brightness_test.cpp
#pragma once

#include <array>
#include <functional>
#include <string>

#include "ui/draw.hpp"

namespace ge::ui {

struct Item;

// One sRGB-encoded colour, in place, as the game's renderer would show it. Empty: unchanged.
using BrightnessTone = std::function<void(float rgb[3])>;

// The marks' levels (sRGB-encoded, before the tone), the faintest first: it is the one that
// should just be seen.
inline constexpr std::array<float, 4> kBlackMarks{0.03f, 0.06f, 0.10f, 0.16f};
inline constexpr std::array<float, 4> kWhiteMarks{0.97f, 0.94f, 0.90f, 0.84f};

// What to do, in one line (a game with a strings table translates it).
inline constexpr char kBrightnessLine[] =
    "The faintest mark on black and on white should just be seen";

// The picture, filling `place` (any shape from square to twice as wide reads well).
void draw_brightness(DrawList& dl, const Rect& place, const BrightnessTone& tone,
                     float opacity = 1);

// Makes `row` (a slider the game has filled with its range and value) show the picture and the
// line while it has the focus. With `held` (a word: CLASSIC), the row is dimmed and says it.
void brightness_row(Item& row, BrightnessTone tone, const std::string& held = {});

}  // namespace ge::ui
