// QUAKE'S MENU PICTURES (q1_menu_art.hpp): read off the player's packs in Quake's formats (the
// palette, `gfx.wad`'s glyph sheet and big figures, the `gfx/*.lmp` pictures), each coloured by the
// palette and upgraded when classic enhance has a copy; and the stand-in set painted in code in the
// same formats for the labs and the tests.
//
// ge:summary Reads Quake's menu pictures off the search path; paints the fixture set
// ge:keywords q1-menu quake menu pictures lmp wad conchars palette decode fixture paint quantize
// ge:keywords load_q1_menu_art q1_menu_fixture_files q1_menu_picture_names
// ge:skill ui vfs
// ge:test tests/shooters_edge_menu_test.cpp
#include "shooters_edge/games/q1/menu/q1_menu_art.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <utility>

#include "shooters_edge/games/q1/menu/q1_carved_letters.hpp"
#include "shooters_edge/games/q1/menu/q1_plaque.hpp"
#include "ui/draw.hpp"
#include "ui/font.hpp"
#include "ui/raster.hpp"
#include "vfs/wad.hpp"

namespace shooters_edge::menu {

namespace {

namespace ui = ge::ui;
namespace vfs = ge::vfs;

constexpr std::string_view kNames[] = {
    "qplaque",  "ttl_main", "mainmenu", "menudot1", "menudot2", "menudot3", "menudot4", "menudot5",
    "menudot6", "ttl_sgl",  "sp_menu",  "p_multi",  "mp_menu",  "p_option", "help0",    "help1",
    "help2",    "help3",    "help4",    "help5",    "box_tl",   "box_tm",   "box_tr",   "box_ml",
    "box_mm",   "box_mr",   "box_bl",   "box_bm",   "box_br",   "complete", "inter",    "ranking",
    "conback",  "finale",   "pause",    "loading",  "bigbox",   "p_load",   "p_save",   "ttl_cstm"};

// The big figures the level's end is drawn in, pictures of the glyph sheet's wad.
constexpr std::string_view kWadNames[] = {"num_0",     "num_1",     "num_2",    "num_3", "num_4",
                                          "num_5",     "num_6",     "num_7",    "num_8", "num_9",
                                          "num_minus", "num_colon", "num_slash"};
// The wad's other pictures: the status bar's strip the scores key shows (320 x 24).
constexpr std::string_view kWadStrips[] = {"scorebar"};

// --- the fixture: a warm ramp palette, pictures painted with the UI's font and quantized ---

constexpr int kClear = 255;

std::vector<uint8_t> fixture_palette() {
  std::vector<uint8_t> p(768);
  for (int i = 0; i < 256; i++) {
    const double v = std::min(1.0, i / 223.0);
    p[static_cast<size_t>(i) * 3] = static_cast<uint8_t>(std::lround(255 * v));
    p[static_cast<size_t>(i) * 3 + 1] = static_cast<uint8_t>(std::lround(255 * v * v * 0.86));
    p[static_cast<size_t>(i) * 3 + 2] = static_cast<uint8_t>(std::lround(255 * v * v * v * 0.55));
  }
  return p;
}

// A drawn picture as palette indices: see-through below half cover, else the ramp's step for its
// brightness.
vfs::IndexedPicture quantize(const ui::Image& img, int clear) {
  vfs::IndexedPicture p{img.width, img.height, {}};
  p.indices.resize(static_cast<size_t>(img.width) * static_cast<size_t>(img.height));
  for (size_t i = 0; i < p.indices.size(); i++) {
    const uint8_t* px = &img.rgba[i * 4];
    if (px[3] < 128) {
      p.indices[i] = static_cast<uint8_t>(clear);
      continue;
    }
    const int k = 1 + (px[0] * 222) / 255;  // the red channel carries the ramp
    p.indices[i] = static_cast<uint8_t>(std::clamp(k, 1, 223));
  }
  return p;
}

ui::Image canvas(int w, int h, const std::function<void(ui::DrawList&)>& paint) {
  ui::DrawList dl;
  dl.begin(w, h);
  paint(dl);
  ui::Image img = ui::make_image(w, h, {0, 0, 0, 0});
  ui::render(dl, img);
  return img;
}

const ui::Color kGold{0.92f, 0.78f, 0.5f, 1};
const ui::Color kBronze{0.45f, 0.33f, 0.2f, 1};
const ui::Color kDark{0.16f, 0.12f, 0.08f, 1};

// A plate with bevelled edges and words centred on it.
ui::Image plate(int w, int h, std::string_view words, float size) {
  return canvas(w, h, [&](ui::DrawList& dl) {
    dl.rect({0, 0, float(w), float(h)}, kBronze, 2);
    dl.rect({2, 2, float(w) - 4, float(h) - 4}, kDark, 1);
    const ui::Font& f = ui::ui_font(ui::Weight::semibold);
    dl.text(f, size, float(w) / 2, float(h) / 2 + size * 0.36f, words, kGold, ui::Align::center, 1);
  });
}

// A strip of rows 20 px high, each its words in the pack's carved style.
ui::Image strip(std::span<const std::string_view> rows) {
  const int h = 20 * static_cast<int>(rows.size());
  return canvas(240, h, [&](ui::DrawList& dl) {
    const ui::Font& f = ui::ui_font(ui::Weight::semibold);
    for (size_t i = 0; i < rows.size(); i++) {
      const float y = 20.0f * static_cast<float>(i);
      dl.text(f, 17, 1, y + 17, rows[i], kDark, ui::Align::left, 1.5f);
      dl.text(f, 17, 0, y + 16, rows[i], kGold, ui::Align::left, 1.5f);
    }
  });
}

// The cursor: a disc with a notch, turned a sixth further each frame.
ui::Image dot(int frame) {
  return canvas(16, 20, [&](ui::DrawList& dl) {
    const float a = static_cast<float>(frame) * 1.0471976f;
    dl.arc({8, 10}, 4.5f, 5, a + 0.6f, a + 5.7f, ui::solid(kGold), false, 1);
    dl.arc({8, 10}, 4.5f, 5, a - 0.6f, a + 0.6f, ui::solid(kBronze), false, 1);
  });
}

ui::Image help_page(int n) {
  return canvas(320, 200, [&](ui::DrawList& dl) {
    dl.rect({0, 0, 320, 200}, kDark);
    dl.rect({6, 6, 308, 188}, {0.24f, 0.18f, 0.12f, 1}, 4);
    const ui::Font& f = ui::ui_font(ui::Weight::semibold);
    dl.text(f, 22, 160, 44, "HELP", kGold, ui::Align::center, 2);
    dl.text(f, 13, 160, 110, "PAGE " + std::to_string(n + 1) + " OF 6", kGold, ui::Align::center);
    dl.text(f, 10, 160, 180, "THE PACK'S OWN PAGE IS DRAWN HERE", kBronze, ui::Align::center);
  });
}

// The 128 x 128 glyph sheet: printable ASCII in its cells, the same again from 128 in the darker
// set, the slider's pieces at 128 to 131, and the blinking cursor at 12 and 13.
vfs::IndexedPicture glyph_sheet() {
  ui::Image img = canvas(128, 128, [](ui::DrawList& dl) {
    const ui::Font& f = ui::ui_font(ui::Weight::semibold);
    for (int set = 0; set < 2; set++) {
      for (int c = 33; c < 127; c++) {
        const int k = c + set * 128;
        const float x = static_cast<float>((k & 15) * 8), y = static_cast<float>((k >> 4) * 8);
        const char s[2] = {static_cast<char>(c), 0};
        dl.text(f, 8, x + 4, y + 7, s, set == 0 ? ui::Color{1, 1, 1, 1} : kGold, ui::Align::center);
      }
    }
    const auto cell = [](int k) {
      return ui::Rect{static_cast<float>((k & 15) * 8), static_cast<float>((k >> 4) * 8), 8, 8};
    };
    for (int k : {128, 129, 130}) {
      const ui::Rect r = cell(k);
      dl.rect({r.x, r.y + 3, 8, 2}, kBronze);
    }
    // 16 and 17 the gold brackets round the player's own frags, 29 30 31 a rule's left end,
    // middle and right end (the scoreboard's header underline).
    const ui::Rect lb = cell(16), rb = cell(17);
    dl.rect({lb.x + 1, lb.y, 2, 8}, kGold);
    dl.rect({lb.x + 1, lb.y, 5, 2}, kGold);
    dl.rect({lb.x + 1, lb.y + 6, 5, 2}, kGold);
    dl.rect({rb.x + 5, rb.y, 2, 8}, kGold);
    dl.rect({rb.x + 2, rb.y, 5, 2}, kGold);
    dl.rect({rb.x + 2, rb.y + 6, 5, 2}, kGold);
    for (int k : {29, 30, 31}) {
      const ui::Rect r = cell(k);
      dl.rect({r.x + (k == 29 ? 1.0f : 0.0f), r.y + 3, k == 30 ? 8.0f : 7.0f, 2}, kGold);
    }
    const ui::Rect h = cell(131);
    dl.rect({h.x + 2, h.y + 1, 4, 6}, kGold, 1);
    // 12 is the cursor's blank half, 13 its arrow.
    const ui::Rect r = cell(13);
    const ui::Vec2 pts[3] = {{r.x + 1, r.y + 1}, {r.x + 7, r.y + 4}, {r.x + 1, r.y + 7}};
    dl.polygon(pts, ui::solid(kGold));
  });
  return quantize(img, 0);  // index 0 is the sheet's see-through
}

// How many pixels a texel the plaque and the wall are drawn at: about what a 2560 px wide window
// shows of each.
constexpr int kPlaqueFine = 12, kWallFine = 6;
// What a player's own picture's file may end in (classic/content/own_pictures.hpp).
constexpr std::string_view kOwnEndings[] = {".png", ".tga", ".jpg"};

// Whether the player has a picture of their own beside the pack's `path`.
bool replaced(const FindFile& find, std::string_view path) {
  const std::string stem(path.substr(0, path.rfind('.')));
  std::vector<uint8_t> store;
  return std::any_of(std::begin(kOwnEndings), std::end(kOwnEndings), [&](std::string_view end) {
    return !find(stem + std::string(end), store).empty();
  });
}

std::vector<uint8_t> lmp(const ui::Image& img) { return vfs::write_picture(quantize(img, kClear)); }

}  // namespace

std::span<const std::string_view> q1_menu_picture_names() { return kNames; }

namespace {

// The set read at `least` picture pixels a classic pixel or more; `most` the largest copy met.
bool load_at(const FindFile& find, ClassicArt* out, std::string* error,
             const PictureUpgrade& upgrade, uint32_t least, uint32_t* most) {
  *out = {};
  std::vector<uint8_t> pal_store, wad_store, store;
  const std::span<const uint8_t> palette = find("gfx/palette.lmp", pal_store);
  if (palette.size() != 768) {
    *error = "the packs have no gfx/palette.lmp of 768 bytes";
    return false;
  }
  const std::span<const uint8_t> wad_bytes = find("gfx.wad", wad_store);
  vfs::Wad wad;
  std::string why;
  if (wad_bytes.empty() || !vfs::read_wad(wad_bytes, &wad, &why)) {
    *error = "the packs have no readable gfx.wad" + (why.empty() ? "" : ": " + why);
    return false;
  }
  const vfs::WadEntry* sheet = vfs::wad_find(wad, "conchars");
  vfs::IndexedPicture glyphs;
  if (sheet == nullptr ||
      !vfs::read_raw_picture(vfs::wad_lump(wad_bytes, *sheet), 128, 128, &glyphs, &why)) {
    *error = "gfx.wad has no 128 x 128 glyph sheet \"conchars\"";
    return false;
  }
  // The glyph sheet at its own scale, which tells itself (`cell_of`): its enhanced copy is finer
  // than the pictures'.
  out->glyphs = palette_picture(glyphs, palette, 0);
  ui::Image fine;
  const uint32_t sheet_k = upgrade ? upgrade("conchars", 128, 128, &fine) : 0;
  if (sheet_k > 0) out->glyphs = std::move(fine);
  // Each picture as the pack has it, or its enhanced copy, all at one density.
  uint32_t density = std::max(least, ClassicArt::density_beside(sheet_k));
  const auto picture = [&](std::string_view cache_name, const vfs::IndexedPicture& p, int clear) {
    ui::Image img = palette_picture(p, palette, clear);
    ui::Image big;
    const uint32_t k = upgrade ? upgrade(cache_name, p.width, p.height, &big) : 0;
    if (density == 0) density = k == 0 ? 1 : k;
    *most = std::max(*most, k);
    if (k > 0 && density % k == 0)  // a copy at the set's density, or a whole step under it
      return ui::scaled_nearest(big, static_cast<int>(density / k));
    return ui::scaled_nearest(img, static_cast<int>(density));
  };
  std::copy(palette.begin(), palette.end(), out->palette.begin());
  uint64_t print = 0xcbf29ce484222325ULL;
  int printed = 0;
  ClassicArt strips;  // the letters' as the pack has them
  for (std::string_view name : kNames) {
    const std::string path = "gfx/" + std::string(name) + ".lmp";
    const std::span<const uint8_t> bytes = find(path, store);
    vfs::IndexedPicture p;
    if (bytes.empty() || !vfs::read_picture(bytes, &p, &why)) continue;
    if (name == "mainmenu" && out->player_indices.empty()) {  // the setup page's figure, once
      std::vector<uint8_t> fig_store;
      vfs::IndexedPicture fig;
      const std::span<const uint8_t> fig_bytes = find("gfx/menuplyr.lmp", fig_store);
      if (!fig_bytes.empty() && vfs::read_picture(fig_bytes, &fig, &why)) {
        out->player_indices = fig.indices;
        out->player_width = fig.width;
        out->player_height = fig.height;
      }
    }
    if (name == "mainmenu" || name == "sp_menu") {  // kNames has mainmenu before sp_menu
      for (const uint8_t k : p.indices) print = (print ^ k) * 0x100000001b3ULL;
      printed++;
    }
    if (name.ends_with("_menu") || name == "mainmenu")
      strips.pictures.emplace(std::string(name), palette_picture(p, palette, kClear));
    ui::Image pic = picture("gfx/" + std::string(name), p, kClear);
    // The plaque and the wall behind are drawn large from what they show, unless the player has a
    // picture of their own in their place.
    if (density > 1 && (name == "qplaque" || name == "conback") && !replaced(find, path)) {
      const ui::Image small = palette_picture(p, palette, kClear);
      ui::Image large =
          name == "qplaque" ? large_plaque(small, kPlaqueFine) : large_wall(small, pic, kWallFine);
      if (!large.empty()) pic = std::move(large);
    }
    out->pictures.emplace(std::string(name), std::move(pic));
  }
  for (const auto names : {std::span<const std::string_view>(kWadNames),
                           std::span<const std::string_view>(kWadStrips)}) {
    for (std::string_view name : names) {
      const vfs::WadEntry* e = vfs::wad_find(wad, name);
      vfs::IndexedPicture p;
      if (e == nullptr || !vfs::read_picture(vfs::wad_lump(wad_bytes, *e), &p, &why)) continue;
      out->pictures.emplace(std::string(name), picture(name, p, kClear));
    }
  }
  out->density = static_cast<float>(std::max(1u, density));
  if (printed == 2) out->strip_print = print;
  cut_letters(out, strips);
  if (out->find("mainmenu") == nullptr) {
    *error = "the packs have no gfx/mainmenu.lmp";
    *out = {};
    return false;
  }
  out->game = "q1";
  out->lobby = true;  // the lobby and the scoreboard in the strips' pictures too
  return true;
}

}  // namespace

bool load_q1_menu_art(const FindFile& find, ClassicArt* out, std::string* error,
                      const PictureUpgrade& upgrade) {
  uint32_t most = 0;
  if (!load_at(find, out, error, upgrade, 0, &most)) return false;
  // A copy finer than the set was read at (a player's own picture beside the pack's): all of it
  // again at that one's.
  return static_cast<float>(most) <= out->density ||
         load_at(find, out, error, upgrade, most, &most);
}

std::map<std::string, std::vector<uint8_t>, std::less<>> q1_menu_fixture_files() {
  std::map<std::string, std::vector<uint8_t>, std::less<>> files;
  files["gfx/palette.lmp"] = fixture_palette();
  std::vector<uint8_t> wad;
  std::string error;
  std::vector<vfs::WadLump> lumps = {{"conchars", vfs::kRawLump, glyph_sheet().indices}};
  // The big figures: 24 px tall, the colon and the slash 16 px wide.
  for (std::string_view name : kWadNames) {
    const std::string_view what = name.substr(4);
    const bool narrow = what == "colon" || what == "slash";
    const std::string word = what == "minus"   ? "-"
                             : what == "colon" ? ":"
                             : what == "slash" ? "/"
                                               : std::string(what);
    lumps.push_back({std::string(name), vfs::kPictureLump,
                     lmp(canvas(narrow ? 16 : 24, 24, [&](ui::DrawList& dl) {
                       const ui::Font& f = ui::ui_font(ui::Weight::semibold);
                       dl.text(f, 22, narrow ? 8.0f : 12.0f, 21, word, kGold, ui::Align::center);
                     }))});
  }
  lumps.push_back({"scorebar", vfs::kPictureLump, lmp(canvas(320, 24, [](ui::DrawList& dl) {
                     dl.rect({0, 0, 320, 24}, kDark);
                     dl.rect({0, 0, 320, 1}, kBronze);
                     dl.rect({0, 23, 320, 1}, kBronze);
                   }))});
  vfs::write_wad(lumps, &wad, &error);
  files["gfx.wad"] = std::move(wad);
  const auto put = [&](std::string_view name, const ui::Image& img) {
    files["gfx/" + std::string(name) + ".lmp"] = lmp(img);
  };
  put("qplaque", canvas(32, 144, [](ui::DrawList& dl) {
        dl.rect({0, 0, 32, 144}, kBronze, 3);
        dl.rect({3, 3, 26, 138}, kDark, 2);
        for (int i = 0; i < 4; i++)
          dl.rect({9, 18.0f + 30 * static_cast<float>(i), 14, 18}, kGold, 3);
      }));
  put("ttl_main", plate(96, 24, "MAIN MENU", 13));
  put("complete", plate(192, 24, "COMPLETE", 15));
  put("inter", canvas(160, 144, [](ui::DrawList& dl) {
        const ui::Font& f = ui::ui_font(ui::Weight::semibold);
        constexpr std::string_view kRows[] = {"TIME", "SECRETS", "KILLS"};
        for (int i = 0; i < 3; i++)
          dl.text(f, 18, 4, 30.0f + 40 * static_cast<float>(i), kRows[i], kGold, ui::Align::left,
                  1);
      }));
  put("ranking", plate(144, 24, "RANKINGS", 15));
  put("finale", plate(288, 24, "THE END", 15));  // an episode's end's title
  put("pause", plate(128, 24, "PAUSED", 15));
  put("loading", plate(144, 24, "LOADING", 15));
  // The console's background: a dark field, a rule and a mark in its bottom right.
  put("conback", canvas(320, 200, [](ui::DrawList& dl) {
        dl.rect({0, 0, 320, 200}, {0.1f, 0.07f, 0.05f, 1});
        dl.rect({8, 8, 304, 184}, {0.2f, 0.15f, 0.1f, 1}, 6);
        dl.rect({0, 196, 320, 4}, kBronze);
        const ui::Font& f = ui::ui_font(ui::Weight::semibold);
        dl.text(f, 10, 312, 190, "CONSOLE", kGold, ui::Align::right, 1);
      }));
  put("ttl_sgl", plate(128, 24, "SINGLE PLAYER", 13));
  put("p_multi", plate(120, 24, "MULTIPLAYER", 13));
  put("p_option", plate(96, 24, "OPTIONS", 13));
  put("p_load", plate(96, 24, "LOAD", 13));
  put("p_save", plate(96, 24, "SAVE", 13));
  put("ttl_cstm", plate(160, 24, "CONTROLS", 13));
  constexpr std::string_view kMain[] = {"SINGLE PLAYER", "MULTIPLAYER", "OPTIONS", "HELP", "QUIT"};
  constexpr std::string_view kSingle[] = {"NEW GAME", "LOAD", "SAVE"};
  constexpr std::string_view kMulti[] = {"JOIN A GAME", "NEW GAME", "SETUP"};
  put("mainmenu", strip(kMain));
  put("sp_menu", strip(kSingle));
  put("mp_menu", strip(kMulti));
  for (int i = 0; i < 6; i++) put("menudot" + std::to_string(i + 1), dot(i));
  for (int i = 0; i < 6; i++) put("help" + std::to_string(i), help_page(i));
  const auto piece = [](int w, bool top, bool bottom, bool left, bool right) {
    return canvas(w, 8, [=](ui::DrawList& dl) {
      dl.rect({0, 0, float(w), 8}, kDark);
      if (top) dl.rect({0, 0, float(w), 2}, kBronze);
      if (bottom) dl.rect({0, 6, float(w), 2}, kBronze);
      if (left) dl.rect({0, 0, 2, 8}, kBronze);
      if (right) dl.rect({float(w) - 2, 0, 2, 8}, kBronze);
    });
  };
  put("box_tl", piece(8, true, false, true, false));
  put("box_tm", piece(16, true, false, false, false));
  put("box_tr", piece(8, true, false, false, true));
  put("box_ml", piece(8, false, false, true, false));
  put("box_mm", piece(16, false, false, false, false));
  put("box_mr", piece(8, false, false, false, true));
  put("box_bl", piece(8, false, true, true, false));
  put("box_bm", piece(16, false, true, false, false));
  put("box_br", piece(8, false, true, false, true));
  put("bigbox", canvas(72, 72, [](ui::DrawList& dl) {
        dl.rect({0, 0, 72, 72}, kBronze, 3);
        dl.rect({3, 3, 66, 66}, kDark, 2);
      }));
  // The setup page's figure: a see-through ground, the shirt's range over its top half and the
  // pants' over its bottom, each a column per shade.
  vfs::IndexedPicture fig;
  fig.width = 48;
  fig.height = 56;
  fig.indices.assign(size_t{48} * 56, 255);
  for (int y = 4; y < 52; y++)
    for (int x = 8; x < 40; x++)
      fig.indices[(static_cast<size_t>(y) * 48) + static_cast<size_t>(x)] =
          static_cast<uint8_t>((y < 28 ? 16 : 96) + (x - 8) / 2);
  files["gfx/menuplyr.lmp"] = vfs::write_picture(fig);
  return files;
}

}  // namespace shooters_edge::menu
