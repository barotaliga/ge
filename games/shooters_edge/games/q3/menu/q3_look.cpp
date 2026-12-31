// Quake III Arena's menu look (q3_look.hpp): the letters cut from the packs' sheets, the art
// loaded, and the page laid out on the 640 x 480 screen.
//
// ge:summary Quake III Arena's menu look: cutting the sheets' letters, the art, the layout
// ge:keywords q3-menu quake-iii-arena menu look letters cut sheet layout column rows banner
// ge:skill ui
// ge:test tests/shooters_edge_q3_look_test.cpp
#include "shooters_edge/games/q3/menu/q3_look.hpp"

#include "shooters_edge/games/q3/menu/q3_look_internal.hpp"

namespace shooters_edge::menu {

using namespace detail::q3_look;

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
      cut(f.sheet,
          {cell->x * f.density, cell->y * f.density, cell->w * f.density, f.height * f.density},
          at(x, y, cell->w * size, f.height * size), c);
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

namespace detail::q3_look {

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

}  // namespace detail::q3_look

namespace detail::q3_look {

// `text` set in `letters` as one picture, the letters' own pixels; empty when a letter is missing.
ui::Image word_picture(const Q3Letters& letters, std::string_view text) {
  if (!letters.ready() || !letters.spells(text)) return {};
  const auto k = static_cast<int>(letters.density);
  const int width = static_cast<int>(letters.width(text)) * k,
            height = static_cast<int>(letters.height) * k;
  ui::Image out = ui::make_image(width, height, ui::Color{0, 0, 0, 0});
  int x = 0;
  for (const char ch : text) {
    const Q3Letters::Cell* cell = letters.cell(ch);
    const int w = (cell != nullptr ? static_cast<int>(cell->w) : static_cast<int>(kSpace)) * k;
    for (int row = 0; cell != nullptr && row < height; ++row) {
      const int from_y = static_cast<int>(cell->y) * k + row;
      if (from_y >= letters.sheet.height) break;
      for (int col = 0; col < w && x + col < width; ++col) {
        const int from_x = static_cast<int>(cell->x) * k + col;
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
    x += w + static_cast<int>(kLetterGap) * k;
  }
  return out;
}

// The list pages' titles in the banner capitals, by the name the pages ask for.
constexpr std::pair<std::string_view, std::string_view> kListTitles[] = {
    {"list_servers", "ARENA SERVERS"}, {"list_demos", "DEMOS"}, {"list_games", "SELECT GAME"}};

// The copy `upgrade` has of the picture `name`, put in `img`'s place; how many times larger it is,
// 1 when it has none.
int upgraded(const PictureUpgrade& upgrade, std::string_view name, ui::Image& img) {
  if (!upgrade || img.empty()) return 1;
  ui::Image big;
  const uint32_t scale = upgrade(name, img.width, img.height, &big);
  if (scale == 0) return 1;
  img = std::move(big);
  return static_cast<int>(scale);
}

// The list pages' set (Q3MenuArt::lists) from the look's own pictures, all `scale` times the
// pack's.
ClassicArt lists_of(const Q3MenuArt& art, int scale) {
  ClassicArt lists = list_sheet(art.small);
  if (lists.glyphs.empty()) return lists;
  for (const auto& [name, said] : kListTitles)
    if (ui::Image title = word_picture(art.banner, said); !title.empty())
      lists.pictures.emplace(name, std::move(title));
  // The recordings' page stands between the two frames, as the game's own does: each frame at
  // its place on the 640 x 480 screen, in the list pages' 320 x 200 one (20 px lower).
  const float density = lists.density / static_cast<float>(scale);
  for (const auto& [name, at] : {std::pair{"frame2_l", kFrameLeft}, {"frame1_r", kFrameRight}})
    if (const ui::Image* frame = art.find(name)) {
      lists.pictures.emplace(name, *frame);
      lists.decor.push_back({"demos", name, at.x / density, at.y / density - 20});
    }
  return lists;
}

// Classic-enhance's copies put in the place of the pack's pictures: the letter sheets, already cut,
// and the menu's pictures, but for the slider's, which the pages draw a part of by its pixels.
void wear_copies(const PictureUpgrade& upgrade, Q3MenuArt& art) {
  const auto letters = [&](std::string_view name, Q3Letters& f) {
    f.density = static_cast<float>(upgraded(upgrade, name, f.sheet));
  };
  letters("menu/art/font1_prop", art.words);
  letters("menu/art/font1_prop_glo", art.glow);
  letters("menu/art/font2_prop", art.banner);
  const int scale = upgraded(upgrade, "gfx/2d/bigchars", art.small);
  // The list pages measure all their pictures by one density: they wear the copies when every one
  // of theirs has one of the same scale.
  bool alike = static_cast<int>(art.banner.density) == scale;
  for (auto& [name, img] : art.pictures) {
    if (name.starts_with("slider")) continue;
    const bool medal = std::ranges::find(kMedals, name) != std::end(kMedals);
    const int k = upgraded(upgrade, (medal ? "menu/medals/" : "menu/art/") + name, img);
    if (name == "frame2_l" || name == "frame1_r") alike = alike && k == scale;
  }
  if (alike && scale > 1) art.lists = lists_of(art, scale);
}

}  // namespace detail::q3_look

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

std::shared_ptr<const Q3MenuArt> load_q3_menu_art(const FindFile& find,
                                                  const PictureUpgrade& upgrade) {
  auto art = std::make_shared<Q3MenuArt>();
  std::optional<ui::Image> words = picture(find, "menu/art/font1_prop.tga");
  std::optional<ui::Image> small = picture(find, "gfx/2d/bigchars.tga");
  if (!words || !small) return nullptr;
  art->words = cut_letters(std::move(*words), kWordRows, kQ3WordHeight);
  art->small = std::move(*small);
  if (!art->ready()) return nullptr;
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
  art->lists = lists_of(*art, 1);
  if (upgrade) wear_copies(upgrade, *art);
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
        const float label = small_width(it.text), fit = it.id == "address" ? 38.0f : 6.0f;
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
  size_t lines = 0;  // the rows but the way back's picture
  for (size_t i = 0; i < page.items.size(); ++i)
    if (!page.items[i].id.starts_with(kTabPrefix) && menu.shown(page, i) &&
        static_cast<int>(i) != l.back)
      ++lines;
  take_room(frame, l, static_cast<float>(lines) * kRowPitch - (kRowsFloor - kRowsTop));
  const float tall = kScreenH + l.more_down;
  for (size_t i = 0; i < page.items.size(); ++i)
    if (page.items[i].id.starts_with(kTabPrefix)) tabs.push_back(i);
  const bool controls = is_controls_page(page.id) && !tabs.empty();
  l.controls = controls;
  for (size_t k = 0; k < tabs.size(); ++k) {
    const ui::Item& it = page.items[tabs[k]];
    const float w = art.words.width(it.text);
    const float y =
        tall / 2 + (static_cast<float>(k) - static_cast<float>(tabs.size()) / 2) * kTabsPitch;
    l.items[tabs[k]] = at(controls ? kControlsTabsEnd - w : kTabsEnd - w, y, w, art.words.height);
  }
  for (size_t i = 0; i < page.items.size(); ++i) {
    if (page.items[i].id.starts_with(kTabPrefix) || !menu.shown(page, i)) continue;
    if (static_cast<int>(i) == l.back) {
      const ui::Rect back = q3_foot_box(l, kBack);
      l.items[i] = at(back.x, back.y, back.w, back.h);
      continue;
    }
    if (static_cast<int>(i) == page.focus) focus = rows.size();
    rows.push_back(i);
  }
  const auto [first, end] = shown_rows(rows.size(), focus, l.more_down);
  const float pitch = controls ? kSmallH : kRowPitch;
  const float top =
      controls ? (tall - static_cast<float>(end - first) * pitch) / 2
               : std::max(kRowsTop, std::min(kRowsEase + l.more_down / 4,
                                             kRowsFloor + l.more_down -
                                                 static_cast<float>(end - first) * kRowPitch));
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
    if (it.kind == ui::ItemKind::slider && it.why.empty()) right += kTrack + kSmallW;
    if (it.kind == ui::ItemKind::toggle) right += kLamp;
    l.items[i] = at(label_end - label, y, right - (label_end - label), kSmallH);
  }
  return l;
}

namespace detail::q3_look {

const ClassicArt* lists_own(const void* art) {
  const ClassicArt& lists = static_cast<const Q3MenuArt*>(art)->lists;
  return lists.glyphs.empty() ? nullptr : &lists;
}

void server_preview_own(const void* art, ui::DrawList& list, ServersPage& page,
                        const OwnLookFrame& frame) {
  draw_q3_server_preview(list, page, *static_cast<const Q3MenuArt*>(art), frame);
}
void servers_own(const void* art, ui::DrawList& list, ServersPage& page,
                 const OwnLookFrame& frame) {
  draw_q3_servers(list, page, *static_cast<const Q3MenuArt*>(art), frame);
}

void games_own(const void* art, ui::DrawList& list, GamesPage& page, const OwnLookFrame& frame) {
  draw_q3_games(list, page, *static_cast<const Q3MenuArt*>(art), frame);
}

ui::PageLetters letters_own(const void* art, ui::DrawList& list, const OwnLookFrame& frame) {
  const auto sheet =
      std::make_shared<const Q3Sheet>(list, *static_cast<const Q3MenuArt*>(art), frame);
  ui::PageLetters letters = lend_letters(sheet->letters(), sheet);
  if (LentCorners* corners = frame.corners; corners != nullptr) {
    corners->back = sheet->round_button("back", "BACK", 0, false);
    if (corners->plays) corners->play = sheet->round_button("play", "PLAY", 1, true);
    letters.corner_left = letters.corner_right = kQ3RoundW * sheet->scale();
    letters.corner_high = kQ3RoundH * sheet->scale();
  }
  return letters;
}

// The game's pointer: 32 screen px square, centred on the mouse, over every page.
void pointer_own(const void* art, ui::DrawList& list, float x, float y, const OwnLookFrame& frame) {
  const Q3Layout l = screen_of(frame);
  const Q3Pen pen{list, l};
  pen.picture(static_cast<const Q3MenuArt*>(art)->find("3_cursor2"),
              {(x - l.x) / l.scale - 16, (y - l.y) / l.scale - 16, 32, 32}, ui::hex(0xffffff, 1));
}

}  // namespace detail::q3_look

const OwnLook& q3_look() {
  static const OwnLook look{.load = [](const FindFile& find) { return load_enhanced(find, {}); },
                            .draw = draw_own,
                            .figure = figure_own,
                            .lists = lists_own,
                            .servers = servers_own,
                            .server_preview = server_preview_own,
                            .games = games_own,
                            .letters = letters_own,
                            .pointer = pointer_own,
                            .pointers = q3_pointers(),
                            .load_enhanced = load_enhanced};
  return look;
}

}  // namespace shooters_edge::menu
