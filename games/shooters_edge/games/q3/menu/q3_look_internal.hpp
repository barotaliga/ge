// Quake III Arena's menu look, the parts its files share (q3_look.hpp): the 640 x 480 screen's
// places and sizes, the colours, the sheets' rows, and the small helpers the layout and the drawing
// read. Not part of the public API.
//
// ge:summary Quake III Arena's menu look: the screen's places, colours and helpers q3_look*.cpp
// ge:summary share
// ge:keywords q3-menu look screen-places colours sheet-rows
// ge:skill ui
// ge:test tests/shooters_edge_q3_look_test.cpp
#pragma once

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "assets/tga.hpp"
#include "bsp/jpeg.hpp"
#include "bsp/material.hpp"
#include "core/libm/libm.hpp"
#include "morph/read.hpp"
#include "net/server_list.hpp"
#include "shooters_edge/games/q3/menu/q3_look.hpp"
#include "shooters_edge/games/q3/menu/q3_sheet.hpp"
#include "shooters_edge/menu/controls_page.hpp"
#include "shooters_edge/menu/main_menu.hpp"
#include "shooters_edge/menu/page_letters.hpp"
#include "shooters_edge/menu/page_room.hpp"
#include "shooters_edge/menu/servers_page.hpp"

namespace shooters_edge::menu {
namespace ui = ge::ui;

namespace detail::q3_look {
constexpr float kScreenW = 640, kScreenH = 480;
constexpr float kLetterGap = 3, kSpace = 8;  // between two letters, and a space's own width
constexpr uint8_t kInk = 64;                 // a pixel this opaque belongs to a letter
constexpr int kLeastPiece = 6;               // no letter cut from touching ones is narrower

// The column of capitals: its first row, the rows' pitch, and the same on the arena's page.
constexpr float kColumnTop = 134, kColumnPitch = 34, kColumnFloor = 440, kColumnGap = 12;
// A column too long for the game's pitch is drawn closer, its letters smaller, down to this.
constexpr float kColumnPitchLeast = 28;
constexpr float kArenaTop = 88, kArenaPitch = 28, kArenaSize = 0.75f;
// The rows of small letters: 8 x 16 px a letter.
constexpr float kSmallW = 8, kSmallH = 16;
constexpr float kRowsTop = 96, kRowsEase = 144, kRowPitch = 18, kRowsFloor = 410;
constexpr float kMiddle = 320;
// A set of pages' tabs (main_menu.hpp kTabPrefix): the big words ending at kTabsEnd, a pitch
// apart, the set's middle on the screen's; the page's rows beside them about kTabsMiddle.
constexpr float kTabsEnd = 216, kTabsPitch = 27, kTabsMiddle = 400;
// The controls' tabs end further left, their rows a small letter apart about the screen's middle,
// the whole column centred on the screen's; the focused row's hint over the player's name.
constexpr float kControlsTabsEnd = 152, kControlsHintTop = 374, kControlsNameTop = 440;
constexpr float kTrack = 96, kTravel = 72;  // a slider's track and its knob's way along it
constexpr float kLamp = 16;                 // a switch's lamp, square
constexpr float kBannerTop = 16, kHintTop = 420, kRightsTop = 450;
constexpr ui::Rect kFrameLeft{0, 78, 256, 329}, kFrameRight{376, 76, 256, 334};
constexpr ui::Rect kArenaFrame{87, 74, 466, 332}, kBack{0, 416, 128, 64};
// DIFFICULTY's: FIGHT as the packs' picture across from BACK, the skill's mark under the column.
constexpr ui::Rect kSkillFight{kScreenW - kBack.w, kBack.y, kBack.w, kBack.h};
// A question asked first: the frame cut round it, the question, YES/NO on one line, the warning
// in yellow under the frame.
constexpr ui::Rect kAskFrame{142, 118, 359, 256};
constexpr float kAskQuestionTop = 204, kAskAnswersTop = 264, kAskWarningTop = 356, kAskLine = 27;
constexpr float kAskWarningSize = 0.75f;
// SPECIFY SERVER: the fields' column and their lines.
constexpr float kSpecifyMiddle = 206, kSpecifyTop = 220, kSpecifyPitch = 30;
// LOAD CONFIG: the files in three columns of fourteen small letters (sixteen to a name, three
// apart), the arrows under them, LOAD in the corner. SAVE CONFIG: the cut frame, its line of words
// over the name's black field (twenty letters), SAVE in the corner.
constexpr float kFilesLeft = 118, kFilesTop = 130, kFilesWide = 16, kFilesStep = 19;
constexpr int kFilesColumns = 3, kFilesLines = 14;
constexpr ui::Rect kSkillMark{256, 368, 128, 96}, kSkillFrame{142, 118, 359, 256};
constexpr ui::Rect kFilesArrows{kMiddle - kBack.w / 2, 400, kBack.w, 48}, kSaveFrame = kSkillFrame;
constexpr float kSaveLetters = 20;
constexpr ui::Rect kSaveField{kMiddle - kSaveLetters * kSmallW / 2, 227, kSaveLetters* kSmallW,
                              kSmallH};
constexpr float kSaveWordsY = 192;
constexpr float kSkillTop = 170, kSkillPitch = 28;
// CINEMATICS' ten films stand higher and closer than the other columns, at full size.
constexpr float kFilmsTop = 100, kFilmsPitch = 30;
// GAME SERVER: the rows' middle, and the maps' pictures two by two with a name under each.
constexpr float kMapW = 128, kMapH = 96;
constexpr double kFlamesRate = 30;  // the banner's pictures a second
// How many times the game's own size they are at most, by the threads there are to fill them:
// about 8 ms a picture either way.
constexpr int kFlamesFine = 2, kFlamesFinest = 3;
constexpr size_t kFlamesCrew = 8;
// The player pages' figure: where the game's own stands, about 280 px tall (the figure is fitted
// to the box's height, 64 units).
constexpr ui::Rect kFlames{0, 0, 640, 120}, kFigure{395, 80, 240, 320};
constexpr std::string_view kRights =
    "Quake III Arena(c) 1999-2000, Id Software, Inc.  All Rights Reserved";
constexpr std::string_view kPictures[] = {"frame2_l",
                                          "frame1_r",
                                          "back_0",
                                          "back_1",
                                          "cut_frame",
                                          "addbotframe",
                                          "switch_on",
                                          "switch_off",
                                          "slider2",
                                          "sliderbutt_0",
                                          "sliderbutt_1",
                                          "refresh_0",
                                          "fight_0",
                                          "fight_1",
                                          "arrows_vert_0",
                                          "maps_selected",
                                          "unknownmap",
                                          "accept_0",
                                          "accept_1",
                                          "opponents_select",
                                          "opponents_selected",
                                          "gs_arrows_0",
                                          "gs_arrows_l",
                                          "gs_arrows_r",
                                          "load_0",
                                          "load_1",
                                          "save_0",
                                          "save_1",
                                          "arrows_horz_0",
                                          "narrow_0",
                                          "narrow_1",
                                          "reset_0",
                                          "reset_1",
                                          "skirmish_0",
                                          "skirmish_1",
                                          "maps_select",
                                          "next_0",
                                          "next_1",
                                          "frame1_l",
                                          "player_models_ports",
                                          "model_0",
                                          "model_1",
                                          "fx_base",
                                          "fx_red",
                                          "fx_yel",
                                          "fx_grn",
                                          "fx_teal",
                                          "fx_blue",
                                          "fx_cyan",
                                          "play_0",
                                          "play_1",
                                          "specify_0",
                                          "create_0",
                                          "fx_white",
                                          "3_cursor2"};
// CHOOSE LEVEL's (q3_levels_look.cpp): the mark over an arena won at each skill, and the medals.
constexpr int kSkills = 5;
constexpr std::string_view kMedals[] = {"medal_accuracy", "medal_impressive", "medal_excellent",
                                        "medal_gauntlet", "medal_frags",      "medal_victory"};
// SELECT BOT: four heads a line, four lines, each name under its head; the ring of the focused
// head reaches a quarter of a head round it. The arrows' halves under the grid, ACCEPT across
// from BACK.
constexpr float kBotHead = 64, kBotRing = kBotHead / 4, kBotStep = kBotHead + 6;
constexpr float kBotLine = kBotHead + kSmallH + 6, kBotLeft = 180, kBotTop = 80;
constexpr int kBotColumns = 4;
constexpr ui::Rect kBotArrows{260, 440, 2 * kBotHead, kBotHead / 2};
// A grid of heads: its top left, the step across and down, the arrows under it.
struct HeadGrid {
  float left, top, step, line;
  ui::Rect arrows;
};
constexpr HeadGrid kBotGrid{kBotLeft, kBotTop, kBotStep, kBotLine, kBotArrows};
// PLAYER MODEL's: the heads packed 6 apart in the ports' picture, no names under them, the arrows
// under the grid's middle.
constexpr HeadGrid kModelGrid{50, 59, kBotStep, kBotStep, {125, 340, 2 * kBotHead, kBotHead / 2}};
constexpr ui::Rect kModelPorts{kModelGrid.left, kModelGrid.top, 4 * kBotStep - 6, 4 * kBotStep - 6};
constexpr float kModelNameX = 497, kModelNameY = 54, kSkinNameY = 394, kPlayerNameY = 440;
inline const HeadGrid& grid_of(std::string_view page) {
  return page == "playermodel" ? kModelGrid : kBotGrid;
}
inline ui::Rect prev_of(const HeadGrid& g) {
  return {g.arrows.x, g.arrows.y, kBotHead, g.arrows.h};
}
inline ui::Rect next_of(const HeadGrid& g) {
  return {g.arrows.x + kBotHead - 3, g.arrows.y, kBotHead, g.arrows.h};
}
constexpr ui::Rect kBotAccept{kScreenW - kBack.w, kBack.y, kBack.w, kBack.h};

constexpr ui::Color kRed = ui::hex(0xff0000), kOrange = ui::hex(0xff6e00);
constexpr ui::Color kYellow = ui::hex(0xffff00), kGrey = ui::hex(0x808080);
constexpr ui::Color kWhite = ui::hex(0xffffff), kBlack = ui::hex(0x000000);
constexpr ui::Color kDarkRed = ui::hex(0x800000);
constexpr ui::Color kListBar{1, 0.4f, 0, 0.3f};  // the bar under a list's picked line

constexpr Q3SheetRow kWordRows[] = {
    {4, "ABCDEFGHIJKLM"}, {34, "NOPQRSTUVWXY"}, {64, "Z0123456897"}, {94, "`-=~"},
    {122, "!@#$%^&*()"},  {152, "_+[]\\/{}<>"}, {181, "|;:,.'\"?"},
};
constexpr Q3SheetRow kBannerRows[] = {
    {12, "ABCDEFG"}, {55, "HIJKLMN"}, {97, "OPQRSTU"}, {139, "VWXYZ"}};

inline char capital(char c) { return c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c; }

inline ui::Color shade(ui::Color c, float k, float alpha = 1) {
  return {c.r * k, c.g * k, c.b * k, c.a * alpha};
}

// A row's value in the game's words: a switch reads on or off beside its lamp.
inline std::string value_of(const ui::Item& it) { return ui::item_value(it, "on", "off"); }

inline bool lone(const ui::Item& it) {
  return it.kind == ui::ItemKind::action || it.kind == ui::ItemKind::back ||
         it.kind == ui::ItemKind::label;
}

// A page the game shows as its column of capitals: nothing on it holds a value, a label on it is
// only a gap, and its rows fit.
inline bool column_page(const ui::Page& page, const Q3MenuArt& art) {
  float tall = 0;
  for (const ui::Item& it : page.items) {
    if (it.kind == ui::ItemKind::label && it.text.empty()) {
      tall += kColumnGap;
      continue;
    }
    if (it.kind != ui::ItemKind::action && it.kind != ui::ItemKind::back) return false;
    if (!art.words.spells(it.text)) return false;
    tall += kColumnPitchLeast;
  }
  return tall > 0 && tall <= kColumnFloor - kColumnTop + 2 * kColumnPitch;
}

// `l` in the window for a page whose rows are `needs` screen px taller than the screen's own room
// for them, at the player's size (page_room.hpp).
inline void take_room(const OwnLookFrame& frame, Q3Layout& l, float needs) {
  const auto width = static_cast<float>(frame.width), height = static_cast<float>(frame.height);
  const float full = std::min(width / kScreenW, height / kScreenH);
  l.scale = full * frame.size.clamped();
  const PageRoom room =
      page_room(frame.height, full, l.scale, kScreenW, kScreenH, needs, frame.size);
  l.more_down = room.down;
  l.more_across = room.down > 0 ? room.across : 0;  // a page that fits keeps its frame round it
  l.x = (width - kScreenW * l.scale) / 2;
  l.y = (height - kScreenH * l.scale) / 2 - room.lift * l.scale;
}

// The 640 x 480 screen in a window: as tall as the window or as the player wants it, centred.
inline Q3Layout screen_of(const OwnLookFrame& frame) {
  Q3Layout l;
  take_room(frame, l, 0);
  l.more_across = 0;
  return l;
}

// A box at the screen's foot and side (the way back, the frame's left half) where a page of rows
// has more room: as far down and out as the room goes.
inline ui::Rect q3_foot_box(const Q3Layout& l, ui::Rect r) {
  r.x += (r.x < kMiddle - r.w / 2 ? -1.0f : 1.0f) * l.more_across / 2;
  r.y += l.more_down;
  return r;
}
// Half of the round frame there: taller, and further out by half of what the rows gain.
inline ui::Rect q3_side_frame(const Q3Layout& l, ui::Rect r) {
  r.x += (r.x < kMiddle - r.w / 2 ? -1.0f : 1.0f) * l.more_across / 4;
  r.h += l.more_down;
  return r;
}

inline float small_width(std::string_view text) {
  return static_cast<float>(text.size()) * kSmallW;
}

// A page that asks first: its way back is NO and it does one thing, YES.
inline bool asks_first(const ui::Page& page) {
  int answers = 0;
  bool no = false;
  for (const ui::Item& it : page.items) {
    if (it.kind == ui::ItemKind::back)
      no = it.id == "no";
    else if (it.kind != ui::ItemKind::label)
      ++answers;
  }
  return no && answers == 1;
}

inline std::string ascii_lower(std::string text) {
  for (char& c : text)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return text;
}

inline std::string ascii_upper(std::string text) {
  for (char& c : text)
    if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
  return text;
}

// The rows of small letters a page shows of its `n`: `first` on, as many as fit, the `focus`ed
// one among them.
// `more`: screen px a smaller menu gives them (`Q3Layout::more_down`).
inline std::pair<size_t, size_t> shown_rows(size_t n, size_t focus, float more) {
  const size_t fit = static_cast<size_t>((kRowsFloor - kRowsTop + more) / kRowPitch);
  if (n <= fit) return {0, n};
  const size_t first = std::min(focus > fit / 2 ? focus - fit / 2 : 0, n - fit);
  return {first, first + fit};
}

// A picture by its path; one named as a .tga may be a .jpg in the files, and one named with no
// ending either. A .png is a player's own: no pack of the game's holds one.
inline std::optional<ui::Image> picture(const FindFile& find, std::string_view path) {
  std::string stem(path);
  if (const size_t dot = stem.rfind('.'); dot != std::string::npos && dot > stem.rfind('/'))
    stem.resize(dot);
  for (const std::string_view ending : {".png", ".tga", ".jpg"}) {
    std::vector<uint8_t> store;
    const std::span<const uint8_t> bytes = find(stem + std::string(ending), store);
    if (bytes.empty()) continue;
    std::optional<ge::assets::Image> read = ending == ".jpg"   ? ge::bsp::decode_jpeg(bytes)
                                            : ending == ".png" ? ge::assets::decode_png(bytes)
                                                               : ge::assets::decode_tga(bytes);
    if (!read || read->width <= 0 || read->height <= 0) continue;
    ui::Image out;
    out.width = read->width;
    out.height = read->height;
    out.rgba = std::move(read->rgba);
    return out;
  }
  return std::nullopt;
}

// The banner's model, each of its parts with the stages the packs' script gives its material (a
// material with no script: its picture alone, covering).
inline Q3Banner banner_of(const FindFile& find) {
  std::vector<uint8_t> store;
  std::span<const uint8_t> bytes = find("models/mapobjects/banner/banner5.md3", store);
  ge::morph::Model model;
  std::string why;
  if (bytes.empty() || !ge::morph::read_model(bytes, "banner5.md3", &model, &why)) return {};
  ge::bsp::ScriptFile script{"scripts/models.shader", {}};
  bytes = find(script.name, store);
  script.text.assign(bytes.begin(), bytes.end());
  const ge::bsp::MaterialBook book =
      ge::bsp::read_materials({&script, 1}, {}, {.merge_layers = false});
  return q3_banner_of(
      model, [&](std::string_view name) { return book.find(name); },
      [&](std::string_view path) { return picture(find, path); }, false);
}

inline void draw_own(const void* art, ui::DrawList& list, const ui::Menu& menu,
                     const OwnLookFrame& frame, std::vector<ui::Rect>* hits) {
  const Q3MenuArt& a = *static_cast<const Q3MenuArt*>(art);
  const Q3Layout l = layout_q3(menu, a, frame);
  draw_q3(list, menu, a, l, frame);
  if (hits != nullptr) *hits = l.items;
}

// The player page's figure: right of the rows, between the title and the frames' foot.
inline ui::Rect figure_own(const OwnLookFrame& frame) {
  const Q3Layout l = screen_of(frame);
  return {l.x + kFigure.x * l.scale, l.y + kFigure.y * l.scale, kFigure.w * l.scale,
          kFigure.h * l.scale};
}

inline std::shared_ptr<const void> load_enhanced(const FindFile& find,
                                                 const PictureUpgrade& upgrade) {
  return load_q3_menu_art(find, upgrade);
}

std::string plain(std::string_view said);

}  // namespace detail::q3_look

}  // namespace shooters_edge::menu
