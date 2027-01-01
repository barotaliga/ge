// ge:summary Return to Castle Wolfenstein's HUD list drawn over the window
// ge:keywords rtcw hud-draw picture letters console-letters colour-mark shadow screen-field
// ge:skill ui shooter
// ge:test tests/rtcw_game_screen_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_hud_draw.hpp"

#include <numbers>
#include <string>
#include <utility>
#include <vector>

#include "gen3/menu_show.hpp"
#include "gen3/screen_field.hpp"
#include "shooters_edge/classic/picture_opener.hpp"
#include "shooters_edge/hud/crosshair.hpp"
#include "shooters_edge/hud/mute_sign.hpp"

namespace shooters_edge::client {

namespace {

namespace g3 = ge::gen3;
using Op = hud::RtcwHudOp;

constexpr std::string_view kLetterSheet = "gfx/2d/hudchars";
constexpr int kSheetSide = 16;  // letters along each side of the sheet

ge::ui::Color colour_of(const hud::RtcwTint& t) { return {t.r, t.g, t.b, t.a}; }

g3::FieldSide side_of(Op::Side s) {
  if (s == Op::Side::left) return g3::FieldSide::left;
  return s == Op::Side::right ? g3::FieldSide::right : g3::FieldSide::middle;
}

void draw_picture(ge::ui::DrawList& dl, g3::PictureBook& art, const g3::ScreenField& field,
                  const Op& op) {
  const g3::NamedPicture* pic = g3::named_picture(art, op.name);
  if (pic == nullptr) return;
  const ge::ui::Rect r{op.at.x, op.at.y, op.at.w, op.at.h};
  const g3::FieldFit fit = field.fit(r, side_of(op.side), !op.square);
  if (op.turn != 0) {
    ge::ui::Box b;
    b.rect = op.square ? field.square(fit, r) : fit(r);
    b.fill = ge::ui::solid(colour_of(op.tint));
    b.image = &pic->image;
    b.uv = {0, 0, float(pic->image.width), float(pic->image.height)};
    b.rotation = op.turn * std::numbers::pi_v<float> / 180;
    b.feather = 0;
    dl.box(b);
    return;
  }
  const float s = op.flip_x ? 1.0f : 0.0f, t = op.flip_y ? 1.0f : 0.0f;
  g3::draw_named_picture(dl, art, *pic, op.square ? field.square(fit, r) : fit(r), s, t, 1 - s,
                         1 - t, colour_of(op.tint));
}

void draw_line(ge::ui::DrawList& dl, RtcwHudArt& art, const g3::FieldFit& fit, const Op& op) {
  g3::MenuTextRun run;
  run.text = op.text;
  run.x = op.at.x;
  run.y = op.at.y;
  run.scale = op.scale;
  run.font = op.font;
  if (op.shadow > 0) run.style = op.shadow > 1 ? g3::kMenuShadowMore : g3::kMenuShadow;
  run.colour = {op.tint.r, op.tint.g, op.tint.b, op.tint.a};
  g3::draw_menu_text(dl, art, art.file.fonts, run, fit);
}

// One pass over a line of the console's letters: its black copy, or the letters in their colours.
void draw_letters(ge::ui::DrawList& dl, const ge::ui::Image& sheet, const g3::FieldFit& fit,
                  const Op& op, float down, bool black) {
  const float cell = float(sheet.width) / kSheetSide, tall = float(sheet.height) / kSheetSide;
  ge::ui::Color colour = black ? ge::ui::Color{0, 0, 0, op.tint.a} : colour_of(op.tint);
  float x = op.at.x + down;
  for (size_t i = 0; i < op.text.size(); ++i) {
    if (op.text[i] == '^' && i + 1 < op.text.size() && op.text[i + 1] != '^') {
      const int bits = op.text[++i] - '0';  // red, green and blue in turn
      if (!black) colour = {float(bits & 1), float(bits >> 1 & 1), float(bits >> 2 & 1), op.tint.a};
      continue;
    }
    const auto letter = static_cast<unsigned char>(op.text[i]);
    if (letter != ' ') {
      ge::ui::Box b;
      b.rect = fit({x, op.at.y + down, op.at.w, op.at.h});
      b.fill = ge::ui::solid(colour);
      b.image = &sheet;
      const int row = letter / kSheetSide;
      b.uv = {float(letter % kSheetSide) * cell, float(row) * tall, cell, tall};
      b.feather = 0;
      dl.box(b);
    }
    x += op.at.w;
  }
}

}  // namespace

bool open_rtcw_hud_art(RtcwHudArt& art, const SearchPath& files, std::filesystem::path cache) {
  const auto text = [&files](const std::string& name, std::string& out) {
    std::vector<uint8_t> store;
    const std::span<const uint8_t> bytes = find_file(files, name, store);
    out.assign(bytes.begin(), bytes.end());
    return !bytes.empty();
  };
  art.pictures.clear();
  const auto rules =
      files.multiplayer ? ge::bsp::MaterialRules::rtcw_multi : ge::bsp::MaterialRules::rtcw_single;
  art.scripts = ge::classic::content::open_materials(files, {.rules = rules});
  art.materials = &art.scripts.book;
  art.open = ge::classic::picture_opener(files, std::move(cache));
  std::string lines, items;
  text(hud::kRtcwWordsFile, lines);
  text(hud::kRtcwItemWordsFile, items);
  art.words = hud::read_rtcw_words(lines, items);
  art.file = {};
  art.match_file = {};
  hud::read_rtcw_hud(text, art.match_file, nullptr, hud::kRtcwMatchHudList);
  return hud::read_rtcw_hud(text, art.file, nullptr);
}

void draw_rtcw_hud(ge::ui::DrawList& dl, RtcwHudArt& art, std::span<const Op> ops, int width,
                   int height) {
  g3::ScreenField field;
  field.wide = float(width);
  field.high = float(height);
  for (const Op& op : ops) {
    const ge::ui::Rect r{op.at.x, op.at.y, op.at.w, op.at.h};
    const g3::FieldSide side = side_of(op.side);
    switch (op.kind) {
      case Op::Kind::picture:
        if (op.name == hud::kRtcwStyledMark) {
          const ge::hud::CrosshairSettings& s = art.crosshair_style;
          hud::RtcwTint tint = op.tint;
          tint.a = 1;  // the style's own drawing makes it as solid as set
          hud::draw_placed_crosshair(
              dl, s, s.colour.empty() ? colour_of(tint) : ge::hud::crosshair_colour(s.colour, {}),
              field.square(field.fit(r, side), r), width, height);
          break;
        }
        draw_picture(dl, art, field, op);
        break;
      case Op::Kind::fill:
        dl.rect(field.place(r, side, true), colour_of(op.tint));
        break;
      case Op::Kind::muted:
        hud::draw_mute_sign(dl, field.fit(r, side)(r), op.tint.a);
        break;
      case Op::Kind::line:
        draw_line(dl, art, field.fit(r, side), op);
        break;
      case Op::Kind::letters:
        if (const g3::NamedPicture* sheet = g3::named_picture(
                art, op.name.empty() ? kLetterSheet : std::string_view(op.name))) {
          const g3::FieldFit fit = field.fit(r, side);
          if (op.shadow > 0) draw_letters(dl, sheet->image, fit, op, op.shadow, true);
          draw_letters(dl, sheet->image, fit, op, 0, false);
        }
        break;
    }
  }
}

}  // namespace shooters_edge::client
