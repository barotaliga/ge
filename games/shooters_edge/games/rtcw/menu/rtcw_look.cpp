// Return to Castle Wolfenstein's menu look, read and drawn (rtcw_look.hpp).
//
// ge:summary Return to Castle Wolfenstein's menu look: its letters and pictures read, pages drawn
// ge:keywords rtcw menu load_rtcw_look ownlook hooks fontimage pointer list-letters
// ge:skill ui gen3
// ge:test tests/rtcw_look_test.cpp
#include "shooters_edge/games/rtcw/menu/rtcw_look.hpp"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "assets/tga.hpp"
#include "bsp/jpeg.hpp"
#include "gen3/menu_show.hpp"
#include "gen3/screen_field.hpp"

namespace shooters_edge::menu {

namespace {

namespace ui = ge::ui;
namespace gn = ge::gen3;

constexpr std::string_view kMaterialFile = "scripts/ui_wolf.shader";
constexpr std::string_view kListLetters = "gfx/2d/bigchars";
constexpr std::string_view kPointer = "ui/assets/3_cursor3";
const std::string kMapPictures = "levelshots/", kNoMapPicture = "unknownmap";
constexpr float kPointerSize = 32;
constexpr int32_t kNormalPoints = 16, kSmallPoints = 12, kBigPoints = 24;
// Where the player page's figure stands: right of the rows, inside the window.
constexpr ui::Rect kFigure{440, 170, 100, 240};

std::string stem_of(std::string_view path) {
  std::string stem(path);
  if (const size_t dot = stem.rfind('.');
      dot != std::string::npos && stem.find('/', dot) == stem.npos)
    stem.resize(dot);
  return stem;
}

std::optional<ui::Image> open_picture(const FindFile& find, std::string_view path) {
  const std::string stem = stem_of(path);
  for (const bool jpeg : {false, true}) {
    std::vector<uint8_t> store;
    const std::span<const uint8_t> bytes = find(stem + (jpeg ? ".jpg" : ".tga"), store);
    if (bytes.empty()) continue;
    // The game reads every .tga from the bottom row up (the content row's `tga_from_bottom`).
    auto read = jpeg ? ge::bsp::decode_jpeg(bytes)
                     : ge::assets::decode_tga(bytes, nullptr, ge::assets::TgaRows::from_bottom);
    if (!read || read->width <= 0 || read->height <= 0) continue;
    ui::Image out;
    out.width = read->width;
    out.height = read->height;
    out.rgba = std::move(read->rgba);
    return out;
  }
  return std::nullopt;
}

bool open_font(const FindFile& find, int32_t points, gn::MenuFontSheet& out) {
  std::vector<uint8_t> store;
  return gn::read_menu_font(find(gn::menu_font_path(points), store), out);
}

// The list pages' letters: the packs' sheet of 16 by 16, plain in its upper half and the same
// letters gold in its lower one. A letter is half as wide as tall.
ClassicArt list_letters(const ui::Image& sheet) {
  constexpr int kCells = 16, kClassicSide = 128;
  ClassicArt out;
  if (sheet.width != sheet.height || sheet.width % kClassicSide != 0) return out;
  const auto side = static_cast<size_t>(sheet.width), half = side * side * 4 / 2;
  out.glyphs = ui::make_image(sheet.width, sheet.height, ui::Color{0, 0, 0, 0});
  std::copy_n(sheet.rgba.begin(), half, out.glyphs.rgba.begin());
  for (size_t at = 0; at < half; at += 4) {
    uint8_t* gold = &out.glyphs.rgba[half + at];
    const uint8_t* from = &sheet.rgba[at];
    gold[0] = from[0];
    gold[1] = static_cast<uint8_t>(from[1] * 3 / 4);
    gold[3] = from[3];
  }
  out.density = static_cast<float>(sheet.width) / kClassicSide;
  out.glyph_width = static_cast<float>(kClassicSide) / kCells / 2;
  return out;
}

gn::ScreenField field_of(const OwnLookFrame& frame) {
  gn::ScreenField f;
  f.wide = static_cast<float>(frame.width);
  f.high = static_cast<float>(frame.height);
  f.split_tall = false;
  return f;
}

std::shared_ptr<const void> load(const FindFile& find) { return load_rtcw_look(find); }
std::shared_ptr<const void> load_enhanced(const FindFile& find, const PictureUpgrade& upgrade) {
  return load_rtcw_look(find, upgrade);
}

// The pack's picture `path`, or its enhanced copy where `upgrade` has one: copies are named in
// small letters, whatever the pack's materials write.
std::optional<ui::Image> open_worn(const FindFile& find, const PictureUpgrade& upgrade,
                                   std::string_view path) {
  std::optional<ui::Image> pic = open_picture(find, path);
  if (!pic || !upgrade) return pic;
  std::string name = stem_of(path);
  std::ranges::transform(name, name.begin(),
                         [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  upgrade(name, pic->width, pic->height, &*pic);
  return pic;
}

void draw(const void* art, ui::DrawList& list, const ui::Menu& menu, const OwnLookFrame& frame,
          std::vector<ui::Rect>* hits) {
  const auto& look = *static_cast<const RtcwLookArt*>(art);
  const RtcwLookPage page = rtcw_look_page(menu, look.fonts, frame);
  const gn::ScreenField field = field_of(frame);
  look.book.seconds = frame.t;
  gn::draw_menu_pieces(list, look.book, look.fonts, page.pieces, field);
  if (page.shot != nullptr) {
    ui::Box b;
    b.rect = field.place(page.shot_at);
    b.fill = ui::solid({1, 1, 1, 1});
    b.image = page.shot;
    b.uv = {0, 0, static_cast<float>(page.shot->width), static_cast<float>(page.shot->height)};
    b.feather = 0;
    list.box(b);
  }
  if (hits == nullptr) return;
  hits->clear();
  for (const ui::Rect& r : page.items) hits->push_back(r.w > 0 ? field.place(r) : ui::Rect{});
}

// Puts pieces laid out in the whole window's units into `list`.
RtcwPut sheet_put(const RtcwLookArt& look, ui::DrawList& list, const OwnLookFrame& frame) {
  const float scale = rtcw_sheet_scale(frame);
  gn::ScreenField sheet;  // the field's own shape, so that nothing on it is moved or clipped
  sheet.wide = gn::kFieldWide * scale, sheet.high = gn::kFieldHigh * scale;
  return [&look, &list, sheet](const gn::MenuPiece& p) {
    gn::draw_menu_pieces(list, look.book, look.fonts, {&p, 1}, sheet);
  };
}

void servers(const void* art, ui::DrawList& list, ServersPage& page, const OwnLookFrame& frame) {
  const auto& look = *static_cast<const RtcwLookArt*>(art);
  look.book.seconds = frame.t;
  rtcw_look_servers(list, page, look.fonts, frame, sheet_put(look, list, frame),
                    [&](const std::string& map, const ui::Rect& box) {
                      const gn::NamedPicture* shot =
                          map.empty() ? nullptr : gn::named_picture(look.book, kMapPictures + map);
                      if (shot == nullptr)
                        shot = gn::named_picture(look.book, kMapPictures + kNoMapPicture);
                      if (shot == nullptr) return false;
                      gn::draw_named_picture(list, look.book, *shot, box, 0, 0, 1, 1, {1, 1, 1, 1});
                      return true;
                    });
}

// The pages the engine lays out (DEMOS): the menu's wall, then these letters, with BACK and PLAY in
// the foot's corners where the page has room for them.
ui::PageLetters letters(const void* art, ui::DrawList& list, const OwnLookFrame& frame) {
  const auto& look = *static_cast<const RtcwLookArt*>(art);
  look.book.seconds = frame.t;
  const RtcwPut put = sheet_put(look, list, frame);
  rtcw_backdrop(put, frame);
  ui::PageLetters lent = rtcw_page_letters(look.fonts, frame, put);
  if (LentCorners* corners = frame.corners; corners != nullptr) {
    corners->back = rtcw_foot_word(look.fonts, frame, put, "BACK", RtcwFoot::left, true);
    if (corners->plays)
      corners->play = rtcw_foot_word(look.fonts, frame, put, "PLAY", RtcwFoot::right, true);
    lent.corner_left = lent.corner_right = corners->back.w;
    lent.corner_high = static_cast<float>(frame.height) - corners->back.y;
  }
  return lent;
}

void server_preview(const void* art, ui::DrawList& list, ServersPage& page,
                    const OwnLookFrame& frame) {
  const auto& look = *static_cast<const RtcwLookArt*>(art);
  look.book.seconds = frame.t;
  rtcw_look_server(list, page, look.fonts, frame, sheet_put(look, list, frame));
}

ui::Rect figure(const OwnLookFrame& frame) {
  return field_of(frame).place(rtcw_window_box(kFigure, frame.size));
}

const ClassicArt* lists(const void* art) {
  const ClassicArt& letters = static_cast<const RtcwLookArt*>(art)->lists;
  return letters.glyphs.empty() ? nullptr : &letters;
}

void pointer(const void* art, ui::DrawList& list, float x, float y, const OwnLookFrame& frame) {
  gn::PictureBook& book = static_cast<const RtcwLookArt*>(art)->book;
  const gn::NamedPicture* pic = gn::named_picture(book, kPointer);
  if (pic == nullptr) return;
  const gn::ScreenField field = field_of(frame);
  const float side = field.place({0, 0, kPointerSize, kPointerSize}).h;
  gn::draw_named_picture(list, book, *pic, {x - side / 2, y - side / 2, side, side}, 0, 0, 1, 1,
                         {1, 1, 1, 1});
}

}  // namespace

std::shared_ptr<const RtcwLookArt> load_rtcw_look(const FindFile& find,
                                                  const PictureUpgrade& upgrade) {
  auto art = std::make_shared<RtcwLookArt>();
  if (!open_font(find, kNormalPoints, art->fonts.normal) ||
      !open_font(find, kSmallPoints, art->fonts.small))
    return nullptr;
  open_font(find, kBigPoints, art->fonts.big);
  std::vector<uint8_t> store;
  if (const std::span<const uint8_t> text = find(kMaterialFile, store); !text.empty()) {
    const ge::bsp::ScriptFile script{std::string(kMaterialFile),
                                     std::string(text.begin(), text.end())};
    art->materials = ge::bsp::read_materials({&script, 1});
  }
  art->book.materials = &art->materials;
  art->book.open = [find, upgrade](const std::string& path) {
    return open_worn(find, upgrade, path);
  };
  if (const std::optional<ui::Image> sheet = open_worn(find, upgrade, kListLetters))
    art->lists = list_letters(*sheet);
  return art;
}

const OwnLook& rtcw_look() {
  static const OwnLook look{.load = load,
                            .draw = draw,
                            .figure = figure,
                            .lists = lists,
                            .servers = servers,
                            .server_preview = server_preview,
                            .letters = letters,
                            .pointer = pointer,
                            .pointers = rtcw_pointers(),
                            .load_enhanced = load_enhanced};
  return look;
}

}  // namespace shooters_edge::menu
