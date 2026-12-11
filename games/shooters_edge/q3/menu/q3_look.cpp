// Quake III Arena's menu look (q3_look.hpp): the letters cut from the packs' sheets, the page laid
// out on the 640 x 480 screen and drawn.
//
// ge:summary Quake III Arena's menu look: cutting the sheets' letters, the layout, the drawing
// ge:keywords q3-menu quake-iii-arena menu look letters cut sheet layout draw column rows banner
// ge:keywords glow pulse slider hint
// ge:skill ui
// ge:test tests/shooters_edge_q3_look_test.cpp
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iterator>
#include <optional>
#include <string>
#include <utility>

#include "assets/tga.hpp"
#include "brush/jpeg.hpp"
#include "brush/material.hpp"
#include "core/libm/libm.hpp"
#include "morph/read.hpp"
#include "net/server_list.hpp"
#include "shooters_edge/menu/controls_page.hpp"
#include "shooters_edge/menu/main_menu.hpp"
#include "shooters_edge/menu/servers_page.hpp"
#include "shooters_edge/q3/menu/q3_look.hpp"

namespace shooters_edge::menu {

namespace ui = ge::ui;

namespace {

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
constexpr ui::Rect kCutFrame{87, 74, 466, 332}, kBack{0, 416, 128, 64};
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
                                          "fx_white"};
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
const HeadGrid& grid_of(std::string_view page) {
  return page == "playermodel" ? kModelGrid : kBotGrid;
}
ui::Rect prev_of(const HeadGrid& g) { return {g.arrows.x, g.arrows.y, kBotHead, g.arrows.h}; }
ui::Rect next_of(const HeadGrid& g) {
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

char capital(char c) { return c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c; }

ui::Color shade(ui::Color c, float k, float alpha = 1) {
  return {c.r * k, c.g * k, c.b * k, c.a * alpha};
}

// A row's value in the game's words: a switch reads on or off beside its lamp.
std::string value_of(const ui::Item& it) { return ui::item_value(it, "on", "off"); }

bool lone(const ui::Item& it) {
  return it.kind == ui::ItemKind::action || it.kind == ui::ItemKind::back ||
         it.kind == ui::ItemKind::label;
}

// A page the game shows as its column of capitals: nothing on it holds a value, a label on it is
// only a gap, and its rows fit.
bool column_page(const ui::Page& page, const Q3MenuArt& art) {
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

// The 640 x 480 screen in a window: as tall as the window, centred.
Q3Layout screen_of(const OwnLookFrame& frame) {
  Q3Layout l;
  const auto width = static_cast<float>(frame.width), height = static_cast<float>(frame.height);
  l.scale = std::min(width / kScreenW, height / kScreenH);
  l.x = (width - kScreenW * l.scale) / 2;
  l.y = (height - kScreenH * l.scale) / 2;
  return l;
}

float small_width(std::string_view text) { return static_cast<float>(text.size()) * kSmallW; }

// A page that asks first: its way back is NO and it does one thing, YES.
bool asks_first(const ui::Page& page) {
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

std::string ascii_lower(std::string text) {
  for (char& c : text)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return text;
}

std::string ascii_upper(std::string text) {
  for (char& c : text)
    if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
  return text;
}

// The rows of small letters a page shows of its `n`: `first` on, as many as fit, the `focus`ed
// one among them.
std::pair<size_t, size_t> shown_rows(size_t n, size_t focus) {
  const size_t fit = static_cast<size_t>((kRowsFloor - kRowsTop) / kRowPitch);
  if (n <= fit) return {0, n};
  const size_t first = std::min(focus > fit / 2 ? focus - fit / 2 : 0, n - fit);
  return {first, first + fit};
}

// A picture by its path; one named as a .tga may be a .jpg in the files, and one named with no
// ending either.
std::optional<ui::Image> picture(const FindFile& find, std::string_view path) {
  std::string stem(path);
  if (const size_t dot = stem.rfind('.'); dot != std::string::npos && dot > stem.rfind('/'))
    stem.resize(dot);
  for (const std::string_view ending : {".tga", ".jpg"}) {
    std::vector<uint8_t> store;
    const std::span<const uint8_t> bytes = find(stem + std::string(ending), store);
    if (bytes.empty()) continue;
    std::optional<ge::assets::Image> read =
        ending == ".jpg" ? ge::brush::decode_jpeg(bytes) : ge::assets::decode_tga(bytes);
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
Q3Banner banner_of(const FindFile& find) {
  std::vector<uint8_t> store;
  std::span<const uint8_t> bytes = find("models/mapobjects/banner/banner5.md3", store);
  ge::morph::Model model;
  std::string why;
  if (bytes.empty() || !ge::morph::read_model(bytes, "banner5.md3", &model, &why)) return {};
  ge::brush::ScriptFile script{"scripts/models.shader", {}};
  bytes = find(script.name, store);
  script.text.assign(bytes.begin(), bytes.end());
  const ge::brush::MaterialBook book =
      ge::brush::read_materials({&script, 1}, {}, {.merge_layers = false});
  return q3_banner_of(
      model, [&](std::string_view name) { return book.find(name); },
      [&](std::string_view path) { return picture(find, path); }, false);
}

void draw_own(const void* art, ui::DrawList& list, const ui::Menu& menu, const OwnLookFrame& frame,
              std::vector<ui::Rect>* hits) {
  const Q3MenuArt& a = *static_cast<const Q3MenuArt*>(art);
  const Q3Layout l = layout_q3(menu, a, frame);
  draw_q3(list, menu, a, l, frame);
  if (hits != nullptr) *hits = l.items;
}

// The player page's figure: right of the rows, between the title and the frames' foot.
ui::Rect figure_own(const OwnLookFrame& frame) {
  const Q3Layout l = screen_of(frame);
  return {l.x + kFigure.x * l.scale, l.y + kFigure.y * l.scale, kFigure.w * l.scale,
          kFigure.h * l.scale};
}

std::shared_ptr<const void> load_own(const FindFile& find) { return load_q3_menu_art(find); }

}  // namespace

Q3Layout q3_screen(const OwnLookFrame& frame) { return screen_of(frame); }

std::optional<ui::Image> q3_picture(const FindFile& find, std::string_view path) {
  return picture(find, path);
}

ui::Rect Q3Pen::at(float x, float y, float w, float h) const {
  return {l.x + x * l.scale, l.y + y * l.scale, w * l.scale, h * l.scale};
}

void Q3Pen::cut(const ui::Image& img, const ui::Rect& from, const ui::Rect& to, ui::Color c) const {
  ui::Box b;
  b.rect = to;
  b.fill = ui::solid(c);
  b.image = &img;
  b.uv = from;
  b.feather = 0;
  dl.box(b);
}

void Q3Pen::words(const Q3Letters& f, std::string_view text, float x, float y, float size,
                  ui::Color c) const {
  for (const char ch : text) {
    const Q3Letters::Cell* cell = f.cell(ch);
    if (cell != nullptr)
      cut(f.sheet, {cell->x, cell->y, cell->w, f.height}, at(x, y, cell->w * size, f.height * size),
          c);
    x += ((cell != nullptr ? cell->w : kSpace) + kLetterGap) * size;
  }
}

void Q3Pen::picture(const ui::Image* img, const ui::Rect& to, ui::Color c) const {
  if (img == nullptr) return;
  cut(*img, {0, 0, static_cast<float>(img->width), static_cast<float>(img->height)},
      at(to.x, to.y, to.w, to.h), c);
}

void Q3Pen::sign(const ui::Image& small, int code, float x, float y, ui::Color c) const {
  if (code <= ' ' && code != 13) return;
  const float cell = static_cast<float>(small.width) / 16.0f;
  cut(small,
      {static_cast<float>(code % 16) * cell, static_cast<float>(code >> 4) * cell, cell, cell},
      at(x, y, kSmallW, kSmallH), c);
}

void Q3Pen::small(const ui::Image& img, std::string_view text, float x, float y,
                  ui::Color c) const {
  for (const char ch : text) {
    sign(img, static_cast<unsigned char>(ch), x, y, c);
    x += kSmallW;
  }
}

const Q3Letters::Cell* Q3Letters::cell(char c) const {
  const auto code = static_cast<unsigned char>(capital(c));
  return code < cells.size() && cells[code].w > 0 ? &cells[code] : nullptr;
}

bool Q3Letters::spells(std::string_view text) const {
  return std::all_of(text.begin(), text.end(),
                     [this](char c) { return c == ' ' || cell(c) != nullptr; });
}

float Q3Letters::width(std::string_view text) const {
  float w = 0;
  for (const char c : text) {
    const Cell* at = cell(c);
    w += (at != nullptr ? at->w : kSpace) + kLetterGap;
  }
  return text.empty() ? 0 : w - kLetterGap;
}

Q3Letters cut_letters(ui::Image sheet, std::span<const Q3SheetRow> rows, int height) {
  Q3Letters out;
  const int w = sheet.width, h = sheet.height;
  if (sheet.empty() || height <= 0) return out;
  std::vector<int> ink(static_cast<size_t>(w));
  std::vector<std::pair<int, int>> runs;
  for (const Q3SheetRow& row : rows) {
    // The band's ink a column, and the runs of columns holding a letter's pixels.
    std::fill(ink.begin(), ink.end(), 0);
    runs.clear();
    const int floor = std::min(h, row.top + height);
    int open = -1;
    for (int x = 0; x <= w; ++x) {
      bool letter = false;
      for (int y = std::max(row.top, 0); x < w && y < floor; ++y) {
        const uint8_t a = sheet.rgba[(static_cast<size_t>(y) * w + x) * 4 + 3];
        ink[static_cast<size_t>(x)] += a;
        letter = letter || a > kInk;
      }
      if (letter && open < 0) open = x;
      if (!letter && open >= 0) runs.emplace_back(std::exchange(open, -1), x);
    }
    const size_t want = row.letters.size();
    // A letter in pieces: the two runs nearest each other are one.
    while (runs.size() > want && runs.size() > 1) {
      size_t near = 0;
      for (size_t i = 1; i + 1 < runs.size(); ++i)
        if (runs[i + 1].first - runs[i].second < runs[near + 1].first - runs[near].second) near = i;
      runs[near].second = runs[near + 1].second;
      runs.erase(runs.begin() + static_cast<std::ptrdiff_t>(near) + 1);
    }
    // Letters that touch: the widest run parts where its ink is thinnest.
    while (runs.size() < want) {
      const auto widest = std::max_element(
          runs.begin(), runs.end(),
          [](const auto& p, const auto& q) { return p.second - p.first < q.second - q.first; });
      if (widest == runs.end() || widest->second - widest->first <= 2 * kLeastPiece) return {};
      int part = widest->first + kLeastPiece;
      for (int x = part; x < widest->second - kLeastPiece; ++x)
        if (ink[static_cast<size_t>(x)] < ink[static_cast<size_t>(part)]) part = x;
      const int end = std::exchange(widest->second, part);
      runs.insert(widest + 1, {part, end});
    }
    for (size_t i = 0; i < want; ++i) {
      const auto code = static_cast<unsigned char>(row.letters[i]);
      if (code < out.cells.size())
        out.cells[code] = {static_cast<float>(runs[i].first), static_cast<float>(row.top),
                           static_cast<float>(runs[i].second - runs[i].first)};
    }
  }
  out.height = static_cast<float>(height);
  out.sheet = std::move(sheet);
  return out;
}

std::span<const Q3SheetRow> q3_word_rows() { return kWordRows; }
std::span<const Q3SheetRow> q3_banner_rows() { return kBannerRows; }

namespace {

// The list pages' glyph sheet from the small letters: the upper half as it is but for the cell
// before the arrow (the cursor blinks between the two), the lower half the same letters in red.
ClassicArt list_sheet(const ui::Image& small) {
  ClassicArt out;
  if (small.width != small.height || small.width < 128 || small.width % 128 != 0) return out;
  const auto side = static_cast<size_t>(small.width), cell = side / 16;
  out.glyphs = ui::make_image(small.width, small.height, ui::Color{0, 0, 0, 0});
  out.density = static_cast<float>(small.width) / 128.0f;
  out.glyph_width = 4;  // the small letters are half as wide as tall
  for (size_t y = 0; y < side / 2; ++y)
    for (size_t x = 0; x < side; ++x) {
      if (y < cell && x / cell == 12) continue;
      const uint8_t* from = &small.rgba[(y * side + x) * 4];
      uint8_t* plain = &out.glyphs.rgba[(y * side + x) * 4];
      uint8_t* red = &out.glyphs.rgba[((y + side / 2) * side + x) * 4];
      std::copy(from, from + 4, plain);
      red[0] = from[0], red[3] = from[3];
    }
  return out;
}

}  // namespace

namespace {

// `text` set in `letters` as one picture, the letters' own pixels; empty when a letter is missing.
ui::Image word_picture(const Q3Letters& letters, std::string_view text) {
  if (!letters.ready() || !letters.spells(text)) return {};
  const int width = static_cast<int>(letters.width(text)),
            height = static_cast<int>(letters.height);
  ui::Image out = ui::make_image(width, height, ui::Color{0, 0, 0, 0});
  int x = 0;
  for (const char ch : text) {
    const Q3Letters::Cell* cell = letters.cell(ch);
    const int w = cell != nullptr ? static_cast<int>(cell->w) : static_cast<int>(kSpace);
    for (int row = 0; cell != nullptr && row < height; ++row) {
      const int from_y = static_cast<int>(cell->y) + row;
      if (from_y >= letters.sheet.height) break;
      for (int col = 0; col < w && x + col < width; ++col) {
        const int from_x = static_cast<int>(cell->x) + col;
        if (from_x >= letters.sheet.width) break;
        const size_t from =
            (static_cast<size_t>(from_y) * static_cast<size_t>(letters.sheet.width) +
             static_cast<size_t>(from_x)) *
            4;
        const size_t to =
            (static_cast<size_t>(row) * static_cast<size_t>(width) + static_cast<size_t>(x + col)) *
            4;
        std::copy_n(&letters.sheet.rgba[from], 4, &out.rgba[to]);
      }
    }
    x += w + static_cast<int>(kLetterGap);
  }
  return out;
}

// The list pages' titles in the banner capitals, by the name the pages ask for.
constexpr std::pair<std::string_view, std::string_view> kListTitles[] = {
    {"list_servers", "ARENA SERVERS"}, {"list_demos", "DEMOS"}, {"list_games", "SELECT GAME"}};

}  // namespace

Q3HostMapsShown& q3_host_maps_shown() {
  static Q3HostMapsShown shown;
  return shown;
}

Q3LevelsShown& q3_levels_shown() {
  static Q3LevelsShown shown;
  return shown;
}

Q3BotsShown& q3_bots_shown() {
  static Q3BotsShown shown;
  return shown;
}

Q3BotsShown& q3_models_shown() {
  static Q3BotsShown shown;
  return shown;
}

std::string q3_medal_count(int n) {
  if (n >= 1000000) return std::to_string(n / 1000000) + "m";
  if (n >= 1000) return std::to_string(n / 1000) + "k";
  return n == 1 ? std::string() : std::to_string(n);
}

const ui::Image* Q3MenuArt::shot(std::string_view map) const {
  auto at = shots.find(map);
  if (at == shots.end()) {
    std::optional<ui::Image> read;
    if (files) read = picture(files, "levelshots/" + std::string(map) + ".tga");
    at = shots.emplace(std::string(map), read ? std::move(*read) : ui::Image{}).first;
  }
  return at->second.empty() ? nullptr : &at->second;
}

const ui::Image* Q3MenuArt::loose(std::string_view path) const {
  if (path.empty()) return nullptr;
  auto at = loose_pictures.find(path);
  if (at == loose_pictures.end()) {
    std::optional<ui::Image> read;
    if (files) read = picture(files, path);
    at = loose_pictures.emplace(std::string(path), read ? std::move(*read) : ui::Image{}).first;
  }
  return at->second.empty() ? nullptr : &at->second;
}

std::shared_ptr<const Q3MenuArt> load_q3_menu_art(const FindFile& find) {
  auto art = std::make_shared<Q3MenuArt>();
  std::optional<ui::Image> words = picture(find, "menu/art/font1_prop.tga");
  std::optional<ui::Image> small = picture(find, "gfx/2d/bigchars.tga");
  if (!words || !small) return nullptr;
  art->words = cut_letters(std::move(*words), kWordRows, kQ3WordHeight);
  art->small = std::move(*small);
  if (!art->ready()) return nullptr;
  art->lists = list_sheet(art->small);
  if (std::optional<ui::Image> glow = picture(find, "menu/art/font1_prop_glo.tga");
      glow && glow->width == art->words.sheet.width && glow->height == art->words.sheet.height) {
    art->glow.cells = art->words.cells;
    art->glow.height = art->words.height;
    art->glow.sheet = std::move(*glow);
  }
  if (std::optional<ui::Image> banner = picture(find, "menu/art/font2_prop.tga"))
    art->banner = cut_letters(std::move(*banner), kBannerRows, kQ3BannerHeight);
  if (std::optional<ui::Image> logo = picture(find, "textures/sfx/logo512.jpg"))
    art->logo = std::move(*logo);
  for (const std::string_view name : kPictures)
    if (std::optional<ui::Image> img = picture(find, "menu/art/" + std::string(name) + ".tga"))
      art->pictures.emplace(name, std::move(*img));
  for (const char* name : {"narrow_0", "narrow_1"})  // CHOOSE LEVEL's right arrow, turned round
    if (const ui::Image* left = art->find(name)) {
      ui::Image right = *left;
      right.serial = ui::next_ui_serial();
      const int w = right.width;
      for (int y = 0; y < right.height; ++y)
        for (int x = 0; x < w / 2; ++x)
          for (int c = 0; c < 4; ++c)
            std::swap(right.rgba[((size_t(y) * size_t(w) + size_t(x)) * 4) + size_t(c)],
                      right.rgba[((size_t(y) * size_t(w) + size_t(w - 1 - x)) * 4) + size_t(c)]);
      art->pictures.emplace(std::string(name) + "_r", std::move(right));
    }
  for (int k = 1; k <= kSkills; ++k) {
    const std::string name = "level_complete" + std::to_string(k);
    if (std::optional<ui::Image> img = picture(find, "menu/art/" + name + ".tga"))
      art->pictures.emplace(name, std::move(*img));
  }
  for (const std::string_view name : kMedals)
    if (std::optional<ui::Image> img = picture(find, "menu/medals/" + std::string(name) + ".tga"))
      art->pictures.emplace(name, std::move(*img));
  art->flames = banner_of(find);
  art->files = find;
  if (!art->lists.glyphs.empty()) {
    for (const auto& [name, said] : kListTitles)
      if (ui::Image title = word_picture(art->banner, said); !title.empty())
        art->lists.pictures.emplace(name, std::move(title));
    // The recordings' page stands between the two frames, as the game's own does: each frame at
    // its place on the 640 x 480 screen, in the list pages' 320 x 200 one (20 px lower).
    const float density = art->lists.density;
    for (const auto& [name, at] : {std::pair{"frame2_l", kFrameLeft}, {"frame1_r", kFrameRight}})
      if (const ui::Image* frame = art->find(name)) {
        art->lists.pictures.emplace(name, *frame);
        art->lists.decor.push_back({"demos", name, at.x / density, at.y / density - 20});
      }
  }
  return art;
}

Q3Layout layout_q3(const ui::Menu& menu, const Q3MenuArt& art, const OwnLookFrame& frame) {
  Q3Layout l = screen_of(frame);
  const ui::Page& page = menu.top();
  const bool column = column_page(page, art);
  l.kind = !column              ? Q3Layout::Kind::rows
           : frame.level_page   ? Q3Layout::Kind::arena
           : page.title.empty() ? Q3Layout::Kind::root
                                : Q3Layout::Kind::doors;
  l.items.assign(page.items.size(), {});
  const auto at = [&l](float x, float y, float w, float h) {
    return ui::Rect{l.x + x * l.scale, l.y + y * l.scale, w * l.scale, h * l.scale};
  };
  // The way back is the corner's picture on a page that covers the screen, when the packs have it.
  if (l.kind != Q3Layout::Kind::arena && l.kind != Q3Layout::Kind::root &&
      art.find("back_0") != nullptr)
    for (size_t i = 0; i < page.items.size(); ++i)
      if (page.items[i].kind == ui::ItemKind::back) l.back = static_cast<int>(i);
  if (page.id == "loadconfig") {  // LOAD CONFIG: the game's list of files, a page of them
    l.kind = Q3Layout::Kind::rows;
    l.configs = true;
    std::vector<size_t> rows;
    size_t focus = 0;
    for (size_t i = 0; i < page.items.size(); ++i) {
      if (static_cast<int>(i) == l.back) {
        l.items[i] = at(kBack.x, kBack.y, kBack.w, kBack.h);
        continue;
      }
      if (static_cast<int>(i) == page.focus) focus = rows.size();
      rows.push_back(i);
    }
    constexpr size_t kShown = size_t(kFilesColumns) * size_t(kFilesLines);
    const size_t first = focus / kShown * kShown;
    for (size_t r = first; r < std::min(rows.size(), first + kShown); ++r) {
      const size_t k = r - first, across = k / size_t(kFilesLines), line = k % size_t(kFilesLines);
      l.items[rows[r]] =
          at(kFilesLeft + kFilesStep * kSmallW * static_cast<float>(across),
             kFilesTop + kSmallH * static_cast<float>(line), kFilesWide * kSmallW, kSmallH);
    }
    return l;
  }
  if (page.id == "saveconfig") {  // SAVE CONFIG: the name's field in the cut frame, SAVE
    l.kind = Q3Layout::Kind::rows;
    l.save_config = true;
    for (size_t i = 0; i < page.items.size(); ++i) {
      const std::string& id = page.items[i].id;
      if (static_cast<int>(i) == l.back)
        l.items[i] = at(kBack.x, kBack.y, kBack.w, kBack.h);
      else if (id == "file")
        l.items[i] = at(kSaveField.x, kSaveField.y, kSaveField.w, kSaveField.h);
      else if (id == "save")
        l.items[i] = at(kSkillFight.x, kSkillFight.y, kSkillFight.w, kSkillFight.h);
    }
    return l;
  }
  if (page.id == "setup") {  // PLAYER SETTINGS: the big labels down the middle
    layout_q3_player(page, art, l);
    return l;
  }
  if (asks_first(page)) {  // YES/NO on one line in the cut frame, the slash between them
    l.kind = Q3Layout::Kind::doors;
    l.confirm = true;
    l.back = -1;
    const float yes = art.words.width("YES"), slash = art.words.width("/");
    const float x = kMiddle - art.words.width("YES/NO") / 2;
    for (size_t i = 0; i < page.items.size(); ++i) {
      const ui::Item& it = page.items[i];
      if (it.kind == ui::ItemKind::back)
        l.items[i] = at(x + yes + slash, kAskAnswersTop, art.words.width(it.text), kAskLine);
      else if (it.kind != ui::ItemKind::label)
        l.items[i] = at(x, kAskAnswersTop, yes, kAskLine);
    }
    return l;
  }
  if (page.id == "specify") {  // SPECIFY SERVER: the two fields from x 206, FIGHT a picture
    l.kind = Q3Layout::Kind::rows;
    l.middle = kSpecifyMiddle;
    float y = kSpecifyTop;
    for (size_t i = 0; i < page.items.size(); ++i) {
      const ui::Item& it = page.items[i];
      if (static_cast<int>(i) == l.back) {
        l.items[i] = at(kBack.x, kBack.y, kBack.w, kBack.h);
      } else if (it.id == "fight") {
        l.fight = static_cast<int>(i);
        l.items[i] = at(kSkillFight.x, kSkillFight.y, kSkillFight.w, kSkillFight.h);
      } else if (it.kind != ui::ItemKind::label) {
        // The field's whole width is the bar, as long as the game lets the words run.
        const float label = small_width(it.text), fit = it.id == "address" ? 38 : 6;
        const float left = kSpecifyMiddle - kSmallW - label;
        l.items[i] = at(left, y, kSpecifyMiddle + kSmallW + fit * kSmallW - left, kSmallH);
        y += kSpecifyPitch;
      }
    }
    return l;
  }
  if (column) {
    const bool arena = l.kind == Q3Layout::Kind::arena;
    l.size = arena ? kArenaSize : 1.0f;
    const bool skill = page.id == "skill";  // DIFFICULTY's words closer, inside the cut frame
    const bool films = page.id == "cinematics";
    float pitch = arena ? kArenaPitch : skill ? kSkillPitch : films ? kFilmsPitch : kColumnPitch;
    float tall = 0, gaps = 0, doors = 0;
    const auto apart = [&page](size_t i) {  // DIFFICULTY's FIGHT stands apart from the column
      return page.id == "skill" && page.items[i].id == "fight";
    };
    for (size_t i = 0; i < page.items.size(); ++i)
      if (static_cast<int>(i) != l.back && !apart(i))
        (page.items[i].kind == ui::ItemKind::label ? gaps : doors) += 1;
    tall = gaps * kColumnGap + doors * pitch;
    // More doors than the screen holds at the game's pitch (our SETUP): drawn closer and smaller.
    if (!arena && !skill && !films && doors > 0 && tall > kColumnFloor - kColumnTop) {
      pitch = std::max(kColumnPitchLeast, (kColumnFloor - kColumnTop - gaps * kColumnGap) / doors);
      l.size = pitch / kColumnPitch;
      tall = gaps * kColumnGap + doors * pitch;
    }
    float y = films ? kFilmsTop
                    : std::min(arena   ? kArenaTop
                               : skill ? kSkillTop
                                       : kColumnTop,
                               kColumnFloor - tall);
    for (size_t i = 0; i < page.items.size(); ++i) {
      const ui::Item& it = page.items[i];
      if (static_cast<int>(i) == l.back) {
        l.items[i] = at(kBack.x, kBack.y, kBack.w, kBack.h);
      } else if (apart(i)) {
        l.fight = static_cast<int>(i);
        l.items[i] = at(kSkillFight.x, kSkillFight.y, kSkillFight.w, kSkillFight.h);
      } else if (it.kind == ui::ItemKind::label) {
        y += kColumnGap;
      } else {
        const float w = art.words.width(it.text) * l.size;
        l.items[i] = at(kMiddle - w / 2, y, w, art.words.height * l.size);
        y += pitch;
      }
    }
    return l;
  }
  if (page.id == "single") {  // CHOOSE LEVEL: the game's own layout
    layout_q3_levels(page, l);
    return l;
  }
  if (page.id == "hostmap") {  // GAME SERVER's first step: the game's own layout
    layout_q3_host_maps(page, l);
    return l;
  }
  if (page.id == "host") {  // and its rules step
    layout_q3_host_rules(page, l);
    return l;
  }
  // SELECT BOT and PLAYER MODEL: the heads in a grid, the arrows, ACCEPT.
  if (page.id == "selectbot" || page.id == "playermodel") {
    l.bots = true;
    const HeadGrid& g = grid_of(page.id);
    const ui::Rect prev = prev_of(g), next = next_of(g);
    const float tall = page.id == "playermodel" ? kBotHead : kBotHead + kSmallH;
    for (size_t i = 0; i < page.items.size(); ++i) {
      const std::string& id = page.items[i].id;
      if (static_cast<int>(i) == l.back) {
        l.items[i] = at(kBack.x, kBack.y, kBack.w, kBack.h);
      } else if (id == "prev") {
        l.items[i] = at(prev.x, prev.y, prev.w, prev.h);
      } else if (id == "next") {
        l.items[i] = at(next.x, next.y, next.w, next.h);
      } else if (id == "accept") {
        l.items[i] = at(kBotAccept.x, kBotAccept.y, kBotAccept.w, kBotAccept.h);
      } else if (id.starts_with("pick") && !page.items[i].text.empty()) {
        const int k = std::atoi(id.c_str() + 4) - 1;
        const int across = k % kBotColumns, down = k / kBotColumns;
        l.items[i] = at(g.left + g.step * static_cast<float>(across),
                        g.top + g.line * static_cast<float>(down), kBotHead, tall);
      }
    }
    return l;
  }
  std::vector<size_t> rows;
  size_t focus = 0;
  std::vector<size_t> tabs;
  for (size_t i = 0; i < page.items.size(); ++i)
    if (page.items[i].id.starts_with(kTabPrefix)) tabs.push_back(i);
  const bool controls = is_controls_page(page.id) && !tabs.empty();
  l.controls = controls;
  for (size_t k = 0; k < tabs.size(); ++k) {
    const ui::Item& it = page.items[tabs[k]];
    const float w = art.words.width(it.text);
    const float y =
        kScreenH / 2 + (static_cast<float>(k) - static_cast<float>(tabs.size()) / 2) * kTabsPitch;
    l.items[tabs[k]] = at(controls ? kControlsTabsEnd - w : kTabsEnd - w, y, w, art.words.height);
  }
  for (size_t i = 0; i < page.items.size(); ++i) {
    if (page.items[i].id.starts_with(kTabPrefix)) continue;
    if (static_cast<int>(i) == l.back) {
      l.items[i] = at(kBack.x, kBack.y, kBack.w, kBack.h);
      continue;
    }
    if (static_cast<int>(i) == page.focus) focus = rows.size();
    rows.push_back(i);
  }
  const auto [first, end] = shown_rows(rows.size(), focus);
  const float pitch = controls ? kSmallH : kRowPitch;
  const float top =
      controls
          ? (kScreenH - static_cast<float>(end - first) * pitch) / 2
          : std::max(kRowsTop,
                     std::min(kRowsEase, kRowsFloor - static_cast<float>(end - first) * kRowPitch));
  l.middle = controls ? kMiddle : !tabs.empty() ? kTabsMiddle : kMiddle;
  const float label_end = l.middle - kSmallW, value_start = l.middle + kSmallW;
  for (size_t r = first; r < end; ++r) {
    const size_t i = rows[r];
    const ui::Item& it = page.items[i];
    const float y = top + static_cast<float>(r - first) * pitch;
    const float label = small_width(it.text);
    const std::string value = value_of(it);
    if (lone(it) && value.empty()) {
      l.items[i] = at(l.middle - label / 2, y, label, kSmallH);
      continue;
    }
    float right = value_start + small_width(value);
    if (it.kind == ui::ItemKind::slider) right += kTrack + kSmallW;
    if (it.kind == ui::ItemKind::toggle) right += kLamp;
    l.items[i] = at(label_end - label, y, right - (label_end - label), kSmallH);
  }
  return l;
}

namespace {

// One of SELECT BOT's rows: a bot's head with its name under it (red when it already has a
// place), the ring of the focused head and the mark of the picked one; the arrows' halves; ACCEPT.
void draw_bot_row(const Q3Pen& pen, const Q3MenuArt& art, const Q3BotsShown& shown,
                  const HeadGrid& g, const ui::Item& it, bool focus, float pulse) {
  const ui::Color lit = shade(kWhite, 1, pulse);
  if (it.id == "prev" || it.id == "next") {
    const bool prev = it.id == "prev";
    if (prev) pen.picture(art.find("gs_arrows_0"), g.arrows, it.disabled ? kGrey : kWhite);
    if (focus && !it.disabled)
      pen.picture(art.find(prev ? "gs_arrows_l" : "gs_arrows_r"), g.arrows, lit);
    return;
  }
  if (it.id == "accept") {
    pen.picture(art.find("accept_0"), kBotAccept, it.disabled ? kGrey : kWhite);
    if (focus && !it.disabled) pen.picture(art.find("accept_1"), kBotAccept, lit);
    return;
  }
  const size_t k = static_cast<size_t>(std::max(0, std::atoi(it.id.c_str() + 4) - 1));
  const size_t column = k % kBotColumns, line = k / kBotColumns;
  const float x = g.left + g.step * static_cast<float>(column);
  const float y = g.top + g.line * static_cast<float>(line);
  const ui::Rect head{x, y, kBotHead, kBotHead};
  const std::string& name = it.text;
  if (const ui::Image* pic = k < shown.heads.size() ? art.loose(shown.heads[k].first) : nullptr) {
    pen.picture(pic, head);
  } else {
    pen.dl.rect(pen.at(x, y, kBotHead, kBotHead), kBlack);
    pen.small(art.small, "?", x + (kBotHead - kSmallW) / 2, y + (kBotHead - kSmallH) / 2, kOrange);
  }
  if (name == shown.picked) pen.picture(art.find("opponents_selected"), head);
  if (focus)
    pen.picture(art.find("opponents_select"),
                {x - kBotRing, y - kBotRing, kBotHead + 2 * kBotRing, kBotHead + 2 * kBotRing},
                lit);
  if (!shown.names) return;
  const bool seated =
      std::find(shown.seated.begin(), shown.seated.end(), name) != shown.seated.end();
  const std::string_view words = std::string_view(name).substr(0, 15);
  pen.small(art.small, words, x + (kBotHead - small_width(words)) / 2, y + kBotHead,
            seated ? kRed : kOrange);
}

}  // namespace

void draw_q3(ui::DrawList& list, const ui::Menu& menu, const Q3MenuArt& art, const Q3Layout& layout,
             const OwnLookFrame& frame) {
  using Kind = Q3Layout::Kind;
  const Q3Pen pen{list, layout};
  const ui::Page& page = menu.top();
  const float pulse =
      0.5f + 0.5f * static_cast<float>(ge::core::libm::sin(frame.t * 1000.0 / 75.0));
  const bool blink = static_cast<int>(frame.t * 1000.0 / 200.0) % 2 == 0;

  // What lies behind: the arena itself under its own page, else black, the emblem on the root.
  if (layout.kind != Kind::arena)
    list.rect({0, 0, static_cast<float>(frame.width), static_cast<float>(frame.height)}, kBlack);
  if (layout.kind == Kind::root && !art.logo.empty())
    pen.picture(&art.logo, {0, 0, kScreenW, kScreenH});
  if (layout.kind == Kind::arena) pen.picture(art.find("cut_frame"), kCutFrame);
  if (layout.confirm) {  // the question in the cut frame, the slash, the warning under it
    pen.picture(art.find("cut_frame"), kAskFrame);
    const float x = kMiddle - art.words.width("YES/NO") / 2 + art.words.width("YES");
    pen.words(art.words, page.title, kMiddle - art.words.width(page.title) / 2, kAskQuestionTop, 1,
              kRed);
    pen.words(art.words, "/", x, kAskAnswersTop, 1, shade(kRed, 0.7f));
    float y = kAskWarningTop;
    for (const ui::Item& it : page.items) {
      if (it.kind != ui::ItemKind::label) continue;
      const float w = art.words.width(it.text) * kAskWarningSize;
      pen.words(art.words, it.text, kMiddle - w / 2, y, kAskWarningSize, kYellow);
      y += kAskLine;
    }
  } else if (page.id == "skill") {  // DIFFICULTY's words stand in the cut frame
    pen.picture(art.find("cut_frame"), kSkillFrame);
  } else if (layout.save_config) {
    pen.picture(art.find("cut_frame"), kSaveFrame);
    const float size = 0.75f;  // the game's small proportional letters
    const std::string_view said = "Enter filename:";
    pen.words(art.words, said, kMiddle - art.words.width(said) * size / 2, kSaveWordsY, size,
              kOrange);
  } else if (page.id == "playermodel") {  // the ports' picture behind the heads
    pen.picture(art.find("frame1_l"), kFrameLeft);
    pen.picture(art.find("frame1_r"), kFrameRight);
    pen.picture(art.find("player_models_ports"), kModelPorts);
  } else if (layout.kind == Kind::doors ||
             (layout.kind == Kind::rows && !layout.host_rules && !layout.levels)) {
    pen.picture(art.find("frame2_l"), kFrameLeft);
    pen.picture(art.find("frame1_r"), kFrameRight);
  }
  if (layout.configs) {
    pen.picture(art.find("arrows_horz_0"), kFilesArrows);
    pen.picture(art.find("load_0"), kSkillFight);
  }

  // The top: the flaming banner on the root, the page's title on the others.
  if (layout.kind == Kind::root && art.flames.ready()) {
    const ui::Rect to = pen.at(kFlames.x, kFlames.y, kFlames.w, kFlames.h);
    // Drawn at the game's own size at most and thirty times a second: the CPU fills it (about
    // 8 ms a picture), and the flames move no faster than that shows.
    const int w = std::clamp(static_cast<int>(to.w), 320, static_cast<int>(kFlames.w));
    const int h = static_cast<int>(static_cast<float>(w) * kFlames.h / kFlames.w);
    const double moment = std::floor(frame.t * kFlamesRate) / kFlamesRate;
    if (art.flames_t != moment || art.flames_shot.width != w) {
      ui::Image shot = draw_q3_banner(art.flames, w, h, moment);
      art.flames_shot.width = shot.width;
      art.flames_shot.height = shot.height;
      art.flames_shot.rgba = std::move(shot.rgba);
      ++art.flames_shot.revision;
      art.flames_t = moment;
    }
    pen.cut(art.flames_shot, {0, 0, static_cast<float>(w), static_cast<float>(h)}, to, kWhite);
  } else if (layout.kind != Kind::arena && !layout.confirm) {
    const std::string_view title =
        page.title.empty() ? std::string_view("QUAKE III ARENA") : std::string_view(page.title);
    const bool plate = art.banner.ready() && art.banner.spells(title);
    const Q3Letters& head = plate ? art.banner : art.words;
    const float size = std::min(1.0f, (kScreenW - 40) / std::max(1.0f, head.width(title)));
    pen.words(head, title, kMiddle - head.width(title) * size / 2, kBannerTop, size,
              plate ? kWhite : kRed);
  }

  if (layout.levels) {  // CHOOSE LEVEL draws all its own
    draw_q3_levels(pen, page, art, pulse);
    return;
  }
  if (layout.host_maps) {  // and GAME SERVER's two steps their own
    draw_q3_host_maps(pen, page, art, pulse);
    return;
  }
  if (layout.host_rules) {
    draw_q3_host_rules(pen, page, art, pulse, blink);
    return;
  }
  if (layout.player_settings) {
    draw_q3_player(pen, page, art, pulse, blink);
    if (layout.back >= 0) {
      const bool focus = page.focus == layout.back;
      pen.picture(art.find("back_0"), kBack);
      if (focus) pen.picture(art.find("back_1"), kBack, shade(kWhite, 1, pulse));
    }
    return;
  }

  const auto screen_x = [&layout](const ui::Rect& r) { return (r.x - layout.x) / layout.scale; };
  const auto screen_y = [&layout](const ui::Rect& r) { return (r.y - layout.y) / layout.scale; };
  for (size_t i = 0; i < page.items.size(); ++i) {
    const ui::Rect& box = layout.items[i];
    if (box.w <= 0) continue;
    const ui::Item& it = page.items[i];
    const bool focus = static_cast<int>(i) == page.focus && it.stop();
    const float x = screen_x(box), y = screen_y(box);
    if (static_cast<int>(i) == layout.back) {
      pen.picture(art.find("back_0"), kBack);
      if (focus) pen.picture(art.find("back_1"), kBack, shade(kWhite, 1, pulse));
      continue;
    }
    if (static_cast<int>(i) == layout.fight) {  // DIFFICULTY: FIGHT as the packs' picture
      pen.picture(art.find("fight_0"), kSkillFight, it.disabled ? kGrey : kWhite);
      if (focus && !it.disabled)
        pen.picture(art.find("fight_1"), kSkillFight, shade(kWhite, 1, pulse));
      continue;
    }
    if (layout.bots) {  // SELECT BOT
      draw_bot_row(pen, art, page.id == "playermodel" ? q3_models_shown() : q3_bots_shown(),
                   grid_of(page.id), it, focus, pulse);
      continue;
    }
    if (layout.configs) {  // LOAD CONFIG: a file's name as the game lists it, in capitals
      std::string name = it.text;
      if (it.kind != ui::ItemKind::label && name.size() > 4 &&
          ascii_upper(name.substr(name.size() - 4)) == ".CFG")
        name.resize(name.size() - 4);
      name = ascii_upper(name).substr(0, size_t(kFilesWide));
      if (focus) list.rect(pen.at(x - 2, y, kFilesWide * kSmallW, kSmallH + 2), kListBar);
      pen.small(art.small, name, x, y, focus ? shade(kYellow, 0.8f + 0.2f * pulse) : kOrange);
      continue;
    }
    if (layout.save_config) {  // SAVE CONFIG: the name typed on black, SAVE as its picture
      if (it.id == "file") {
        list.rect(box, kBlack);
        const std::string_view typed =
            std::string_view(it.entry).substr(0, size_t(kSaveField.w / kSmallW) - 1);
        const ui::Color ink = focus ? shade(kYellow, 0.8f + 0.2f * pulse) : kOrange;
        pen.small(art.small, typed, x, y, ink);
        if (focus && blink) pen.small(art.small, "_", x + small_width(typed), y, ink);
      } else if (it.id == "save") {
        pen.picture(art.find("save_0"), kSkillFight);
        if (focus) pen.picture(art.find("save_1"), kSkillFight, shade(kWhite, 1, pulse));
      }
      continue;
    }
    if (layout.kind != Kind::rows || it.id.starts_with(kTabPrefix)) {
      const float size = layout.kind == Kind::rows ? 1.0f : layout.size;
      pen.words(art.words, it.text, x + 2, y + 2, size, kBlack);
      if (it.disabled) {
        pen.words(art.words, it.text, x, y, size, kGrey);
      } else if (it.on) {  // DIFFICULTY's skill picked
        pen.words(art.words, it.text, x, y, size, kWhite);
        if (focus && art.glow.ready())
          pen.words(art.glow, it.text, x, y, size, shade(kRed, 1, pulse));
      } else if (focus) {
        pen.words(art.words, it.text, x, y, size, kRed);
        if (art.glow.ready()) pen.words(art.glow, it.text, x, y, size, shade(kRed, 1, pulse));
      } else {
        pen.words(art.words, it.text, x, y, size, shade(kRed, 0.7f));
      }
      continue;
    }
    const ui::Color ink = it.kind == ui::ItemKind::label ? kWhite
                          : it.disabled                  ? kGrey
                          : focus                        ? kYellow
                                                         : kOrange;
    if (focus) list.rect(box, shade(kOrange, 1, 0.3f));
    const std::string value = value_of(it);
    if (lone(it) && value.empty()) {
      pen.small(art.small, it.text, x, y, ink);
      if (focus && blink) pen.sign(art.small, 13, x - 2 * kSmallW, y, ink);
      continue;
    }
    pen.small(art.small, it.text, x, y, ink);
    if (focus && blink) pen.sign(art.small, 13, layout.middle - kSmallW / 2, y, ink);
    float vx = layout.middle + kSmallW;
    if (it.kind == ui::ItemKind::slider) {
      const double span = it.max - it.min;
      const float share =
          span > 0 ? static_cast<float>(std::clamp((it.value - it.min) / span, 0.0, 1.0)) : 0;
      const ui::Image* track = art.find("slider2");
      const ui::Image* knob = art.find(focus ? "sliderbutt_1" : "sliderbutt_0");
      if (track != nullptr && knob != nullptr) {
        // The track's picture is wider than what it shows, the knob's taller.
        pen.cut(*track, {0, 0, kTrack, kSmallH}, pen.at(vx, y, kTrack, kSmallH), ink);
        pen.cut(*knob, {0, 0, 12, 20}, pen.at(vx + kSmallW + kTravel * share - 2, y - 2, 12, 20),
                kWhite);
      } else {
        list.rect(pen.at(vx, y + 6, kTrack, 4), shade(ink, 0.45f));
        list.rect(pen.at(vx + share * (kTrack - 6), y + 1, 6, 14), ink);
      }
      vx += kTrack + kSmallW;
    }
    if (it.kind == ui::ItemKind::toggle) {
      if (const ui::Image* lamp = art.find(it.on ? "switch_on" : "switch_off")) {
        pen.picture(lamp, {vx, y + 2, kLamp, kLamp});
        vx += kLamp;
      }
    }
    pen.small(art.small, value, vx, y, ink);
    if (it.kind == ui::ItemKind::text && focus && blink)
      pen.sign(art.small, '_', vx + small_width(value), y, ink);
  }

  // DIFFICULTY: the mark of the skill picked under the column.
  if (page.id == "skill")
    for (int k = 1; k <= kSkills; ++k)
      if (const ui::Item* it = page.find("skill" + std::to_string(k)); it != nullptr && it->on)
        pen.picture(art.find("level_complete" + std::to_string(k)), kSkillMark);
  // PLAYER MODEL: the worn figure stands right of the grid (the menu draws it, or its head
  // picture when it cannot be built); its name over it, its skin under it, the player's name
  // along the bottom, all in the orange capitals.
  if (page.id == "playermodel") {
    const Q3BotsShown& shown = q3_models_shown();
    const size_t slash = shown.picked.find('/');
    const std::string figure = ascii_upper(shown.picked.substr(0, slash));
    const std::string skin =
        ascii_upper(slash == std::string::npos ? "default" : shown.picked.substr(slash + 1));
    const auto centred = [&](const std::string& text, float x, float y) {
      if (art.words.spells(text))
        pen.words(art.words, text, x - art.words.width(text) / 2, y, 1, kOrange);
      else
        pen.small(art.small, text, x - small_width(text) / 2, y, kOrange);
    };
    centred(figure, kModelNameX, kModelNameY);
    centred(skin, kModelNameX, kSkinNameY);
    centred(ascii_upper(shown.player), kMiddle, kPlayerNameY);
  }
  // The controls: the player's name under the rows in the orange capitals, as on PLAYER MODEL.
  if (layout.controls) {
    const std::string name = ascii_upper(q3_models_shown().player);
    if (art.words.spells(name))
      pen.words(art.words, name, kMiddle - art.words.width(name) / 2, kControlsNameTop, 1, kOrange);
  }
  if (layout.kind == Kind::root) {
    pen.small(art.small, kRights, kMiddle - small_width(kRights) / 2, kRightsTop, kDarkRed);
    return;
  }
  // The focused row's hint, centred between the way back and the screen's right edge, on two
  // lines when one does not hold it.
  if (layout.kind == Kind::rows && !layout.bots && !layout.configs && !layout.save_config &&
      page.focus >= 0 && static_cast<size_t>(page.focus) < page.items.size()) {
    std::string_view hint = page.items[static_cast<size_t>(page.focus)].hint;
    const size_t fit = static_cast<size_t>((kScreenW - 2 * kBack.w) / kSmallW);
    float y = layout.controls ? kControlsHintTop : kHintTop;
    for (int line = 0; line < 2 && !hint.empty(); ++line, y += kSmallH) {
      size_t take = hint.size();
      if (take > fit) {
        take = hint.rfind(' ', fit);
        if (take == std::string_view::npos || line == 1) take = fit;
      }
      const std::string_view words = hint.substr(0, take);
      pen.small(art.small, words, kMiddle - small_width(words) / 2, y, kWhite);
      hint.remove_prefix(std::min(hint.size(), take + (take < hint.size() && hint[take] == ' ')));
    }
  }
}

namespace {

// The server browser's places on the screen.
constexpr float kAskTop = 80, kAskLabelEnd = 312, kAskValue = 328;  // what is asked, a row each
constexpr float kPingLabelEnd = 512, kPingValue = 528;              // the ping's bound, beside
constexpr float kServersTop = kAskTop + 7 * kSmallH, kServersLeft = 40;  // under the map picture
constexpr int kServersFit = 10;
constexpr size_t kNameFit = 28, kMapFit = 12, kPlayersFit = 5, kModeFit = 10, kPingFit = 4;
constexpr size_t kServerFit = kNameFit + kMapFit + kPlayersFit + kModeFit + kPingFit + 4;
constexpr ui::Rect kArrows{551, 191, 64, 128};
constexpr float kStateTop = 352, kFactsTop = 368, kKeysTop = 392;
constexpr ui::Rect kSpecifyButton{128, 416, 128, 64}, kRefresh{256, 416, 128, 64},
    kCreate{384, 416, 128, 64}, kFight{512, 416, 128, 64};

// A server's words as the small letters write them: colour marks and control bytes dropped.
std::string plain(std::string_view said) {
  std::string out;
  for (size_t i = 0; i < said.size(); ++i) {
    const auto c = static_cast<unsigned char>(said[i] & 0x7f);
    if (c == '^' && i + 1 < said.size() && said[i + 1] != '^') {
      ++i;
      continue;
    }
    if (c >= 0x20 && c != 0x7f) out += static_cast<char>(c);
  }
  return out;
}

// `text` in a column `n` letters wide: cut to it, padded on the right, or on the left to end it.
std::string column(std::string text, size_t n, bool ends = false) {
  if (text.size() > n) text.resize(n);
  const std::string pad(n - text.size(), ' ');
  return ends ? pad + text : text + pad;
}

}  // namespace

// The game column's words: the mod a server names, else its game type's short name; mods
// that once ran as their own game type numbers are told apart by number.
std::string q3_server_game(const ge::net::ServerInfo& info) {
  if (!info.game.empty()) return info.game;
  static constexpr std::string_view kShort[] = {"DM",       "1v1",          "SP",
                                                "Team DM",  "CTF",          "One Flag CTF",
                                                "OverLoad", "Harvester",    "Rocket Arena 3",
                                                "Q3F",      "Urban Terror", "OSP"};
  for (const auto& [key, value] : info.keys) {
    if (key != "g_gametype") continue;
    int type = 0;
    for (const char c : value) {
      if (c < '0' || c > '9') break;
      type = std::min(type * 10 + (c - '0'), 100);
    }
    return type < static_cast<int>(std::size(kShort)) ? std::string(kShort[type]) : "???";
  }
  return std::string(info.mode);
}

void draw_q3_servers(ui::DrawList& list, ServersPage& page, const Q3MenuArt& art,
                     const OwnLookFrame& frame) {
  namespace gn = ge::net;
  const Q3Layout l = screen_of(frame);
  const Q3Pen pen{list, l};
  std::vector<ui::Rect> rows;
  std::vector<ServersButton> buttons;
  list.rect({0, 0, static_cast<float>(frame.width), static_cast<float>(frame.height)},
            frame.in_level ? shade(kBlack, 1, 0.6f) : kBlack);
  constexpr std::string_view kTitle = "ARENA SERVERS";
  const bool plate = art.banner.ready() && art.banner.spells(kTitle);
  const Q3Letters& head = plate ? art.banner : art.words;
  pen.words(head, kTitle, kMiddle - head.width(kTitle) / 2, kBannerTop, 1, plate ? kWhite : kRed);

  // What is asked and shown: a row each, pressed to change it.
  struct Ask {
    std::string_view label;
    std::string value;
    int lamp;  // 1 lit, 0 dark, -1 none
    ServersPress press;
  };
  const std::string source = !page.asks_masters() ? "Local"
                             : page.asks_lan()    ? "Local and Internet"
                                                  : "Internet";
  const Ask asks[] = {
      {"Servers:", source, -1, ServersPress::refresh},
      {"Game Type:", page.mode().empty() ? "All" : plain(page.mode()), -1, ServersPress::mode},
      {"Sort By:", page.sort_words(), -1, ServersPress::sort},
      {"Show Full:", page.hides_full() ? "off" : "on", page.hides_full() ? 0 : 1,
       ServersPress::full},
      {"Show Empty:", page.hides_empty() ? "off" : "on", page.hides_empty() ? 0 : 1,
       ServersPress::empty},
  };
  float y = kAskTop;
  for (const Ask& a : asks) {
    pen.small(art.small, a.label, kAskLabelEnd - small_width(a.label), y, kOrange);
    float x = kAskValue;
    if (a.lamp >= 0)
      if (const ui::Image* lamp = art.find(a.lamp != 0 ? "switch_on" : "switch_off")) {
        pen.picture(lamp, {x, y + 2, kLamp, kLamp});
        x += kLamp;
      }
    pen.small(art.small, a.value, x, y, kOrange);
    buttons.push_back({pen.at(kAskLabelEnd - 12 * kSmallW, y, 30 * kSmallW, kSmallH), a.press});
    y += kSmallH;
  }
  constexpr std::string_view kPing = "Max Ping:";
  const std::string bound = page.max_ping() > 0 ? std::to_string(page.max_ping()) : "Any";
  const float ping_y = kAskTop + 4 * kSmallH;
  pen.small(art.small, kPing, kPingLabelEnd - small_width(kPing), ping_y, kOrange);
  pen.small(art.small, bound, kPingValue, ping_y, kOrange);
  buttons.push_back({pen.at(kPingLabelEnd - small_width(kPing), ping_y, 20 * kSmallW, kSmallH),
                     ServersPress::ping});

  // The servers: name, map, players over places, the game and the ping.
  const gn::ServerList& found = page.list();
  const std::vector<int>& shown = page.rows();
  const int n = static_cast<int>(shown.size());
  const int first = page.first_row(kServersFit);
  const bool blink = static_cast<int>(frame.t * 1000.0 / 200.0) % 2 == 0;
  const float bar = small_width("x") * static_cast<float>(kServerFit + 2);
  for (int r = first; r < n && r < first + kServersFit; ++r) {
    const gn::ServerEntry& e = found.entries[static_cast<size_t>(shown[static_cast<size_t>(r)])];
    const float row_y = kServersTop + kSmallH * static_cast<float>(r - first);
    const ui::Rect box = pen.at(kServersLeft - kSmallW, row_y, bar, kSmallH);
    rows.push_back(box);
    const bool selected = r == page.selected();
    if (selected) {
      list.rect(box, shade(kOrange, 1, 0.3f));
      if (blink) pen.sign(art.small, 13, kServersLeft - 2 * kSmallW, row_y, kYellow);
    }
    const std::string line =
        column(plain(e.info.name), kNameFit) + ' ' + column(plain(e.info.map), kMapFit) + ' ' +
        column(std::to_string(e.info.players) + "/" + std::to_string(e.info.max_players),
               kPlayersFit, true) +
        ' ' + column(plain(q3_server_game(e.info)), kModeFit) + ' ' +
        column(e.ping_ms < 0 ? "-" : std::to_string(std::min(e.ping_ms, 999)), kPingFit, true);
    pen.small(art.small, line, kServersLeft, row_y,
              selected     ? kYellow
              : e.answered ? kOrange
                           : kGrey);
  }
  // The selected server's map, in the corner left of what is asked.
  if (page.selected() < n) {
    const gn::ServerEntry& e =
        found.entries[static_cast<size_t>(shown[static_cast<size_t>(page.selected())])];
    const ui::Image* shot = art.shot(ascii_lower(plain(e.info.map)));
    pen.picture(shot != nullptr ? shot : art.find("unknownmap"),
                {kServersLeft + 32, kAskTop, kMapW, kMapH});
  }
  if (const ui::Image* arrows = art.find("arrows_vert_0")) {
    pen.picture(arrows, kArrows);
    buttons.push_back({pen.at(kArrows.x, kArrows.y, kArrows.w, kArrows.h / 2), ServersPress::up});
    buttons.push_back({pen.at(kArrows.x, kArrows.y + kArrows.h / 2, kArrows.w, kArrows.h / 2),
                       ServersPress::down});
  }

  // How the refresh stands, then what went wrong or the selected server's address and players.
  const bool going = page.refreshing();
  const int answered = gn::server_list_answered(found);
  std::string state = n > 0 || answered > 0
                          ? std::to_string(answered) + (answered == 1 ? " server" : " servers")
                      : going ? "Looking for servers..."
                              : "No servers found";
  if (page.hidden() > 0) state += ", " + std::to_string(page.hidden()) + " hidden";
  if (going && answered > 0) state += ", refreshing";
  const auto centred = [&](std::string text, float at, ui::Color ink) {
    if (text.size() > 76) text.resize(76);
    pen.small(art.small, text, kMiddle - small_width(text) / 2, at, ink);
  };
  centred(state, kStateTop, kWhite);
  if (!page.note().empty()) {
    centred(plain(page.note()), kFactsTop, kOrange);
  } else if (page.selected() < n) {
    const gn::ServerEntry& e =
        found.entries[static_cast<size_t>(shown[static_cast<size_t>(page.selected())])];
    std::string facts = gn::to_string(e.address);
    for (const gn::ServerPlayer& p : e.info.roster)
      if (!p.spectator) facts += "  " + plain(p.name) + " " + std::to_string(p.frags);
    centred(facts, kFactsTop, kOrange);
  }
  centred("ENTER joins  R refreshes  F E M P filter  LEFT RIGHT sort", kKeysTop, kGrey);

  // The round buttons: the way back, an address typed, the list asked again, a server hosted,
  // the selected server joined.
  const struct {
    std::string_view picture, words;
    ui::Rect at;
    ServersPress press;
  } round[] = {{"back_0", "BACK", kBack, ServersPress::leave},
               {"specify_0", "SPECIFY", kSpecifyButton, ServersPress::specify},
               {"refresh_0", "REFRESH", kRefresh, ServersPress::refresh},
               {"create_0", "CREATE", kCreate, ServersPress::create},
               {"fight_0", "FIGHT", kFight, ServersPress::join}};
  for (const auto& b : round) {
    if (const ui::Image* img = art.find(b.picture)) {
      pen.picture(img, b.at);
    } else {
      constexpr float kSize = 0.6f;
      pen.words(art.words, b.words, b.at.x + (b.at.w - art.words.width(b.words) * kSize) / 2,
                b.at.y + (b.at.h - art.words.height * kSize) / 2, kSize, kRed);
    }
    buttons.push_back({pen.at(b.at.x, b.at.y, b.at.w, b.at.h), b.press});
  }
  page.set_boxes(std::move(rows), std::move(buttons));
}

std::map<std::string, std::vector<uint8_t>, std::less<>> q3_look_fixture() {
  const auto sheet = [](std::span<const Q3SheetRow> rows, int height, int least) {
    ge::assets::Image img;
    img.width = img.height = 256;
    img.rgba.assign(size_t{256} * 256 * 4, 0);
    for (const Q3SheetRow& row : rows) {
      int x = 2;
      for (size_t i = 0; i < row.letters.size(); ++i) {
        const int w = least + static_cast<int>(i % 4) * 2;
        for (int y = row.top + 1; y < row.top + height - 1; ++y)
          for (int k = x; k < x + w; ++k)
            for (int c = 0; c < 4; ++c)
              img.rgba[(static_cast<size_t>(y) * 256 + static_cast<size_t>(k)) * 4 +
                       static_cast<size_t>(c)] = 255;
        x += w + 4;
      }
    }
    return ge::assets::encode_tga(img);
  };
  std::map<std::string, std::vector<uint8_t>, std::less<>> out;
  out["menu/art/font1_prop.tga"] = sheet(kWordRows, kQ3WordHeight, 10);
  out["menu/art/font1_prop_glo.tga"] = out["menu/art/font1_prop.tga"];
  out["menu/art/font2_prop.tga"] = sheet(kBannerRows, kQ3BannerHeight, 22);
  ge::assets::Image small;
  small.width = small.height = 256;
  small.rgba.assign(size_t{256} * 256 * 4, 0);
  for (int code = 33; code < 128; ++code)
    for (int y = 3; y < 13; ++y)
      for (int x = 4; x < 12; ++x)
        for (int c = 0; c < 4; ++c)
          small.rgba[(static_cast<size_t>(code / 16 * 16 + y) * 256 +
                      static_cast<size_t>(code % 16 * 16 + x)) *
                         4 +
                     static_cast<size_t>(c)] = 255;
  out["gfx/2d/bigchars.tga"] = ge::assets::encode_tga(small);
  return out;
}

namespace {

const ClassicArt* lists_own(const void* art) {
  const ClassicArt& lists = static_cast<const Q3MenuArt*>(art)->lists;
  return lists.glyphs.empty() ? nullptr : &lists;
}

void servers_own(const void* art, ui::DrawList& list, ServersPage& page,
                 const OwnLookFrame& frame) {
  draw_q3_servers(list, page, *static_cast<const Q3MenuArt*>(art), frame);
}

void games_own(const void* art, ui::DrawList& list, GamesPage& page, const OwnLookFrame& frame) {
  draw_q3_games(list, page, *static_cast<const Q3MenuArt*>(art), frame);
}

void demos_own(const void* art, ui::DrawList& list, DemosPage& page, const OwnLookFrame& frame) {
  draw_q3_demos(list, page, *static_cast<const Q3MenuArt*>(art), frame);
}

}  // namespace

const OwnLook& q3_look() {
  static const OwnLook look{load_own,    draw_own,  figure_own, lists_own,
                            servers_own, games_own, demos_own};
  return look;
}

}  // namespace shooters_edge::menu
