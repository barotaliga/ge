// Quake III Arena's menu look (games/shooters_edge/games/q3/menu/q3_look.hpp): the sheets' letters
// cut by their rows (touching letters parted, a letter in two pieces joined, a sheet that does not
// hold its letters refused), the look loaded through the menu's hooks, each kind of page laid out
// where the game puts it (the root's column, a page of doors with the way back in its corner, the
// page over an arena, rows of settings round the middle), and the flaming banner's light drawn
// where the model hangs, a part that covers hiding the light behind it; a model's light-only parts
// read and drawn where a pose puts them.
//
// ge:summary Tests Quake III Arena's menu look: letters cut, pages laid out, the banner's light
// ge:keywords test q3-menu own-look cut-letters layout root doors arena rows banner fixture
// ge:skill ui testing
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "morph/model.hpp"
#include "net/sim_network.hpp"
#include "net/transport.hpp"
#include "replay/recordings_page.hpp"
#include "shooters_edge/games/q3/menu/q3_banner.hpp"
#include "shooters_edge/games/q3/menu/q3_figures.hpp"
#include "shooters_edge/games/q3/menu/q3_look.hpp"
#include "shooters_edge/games/q3/menu/q3_pages.hpp"
#include "shooters_edge/menu/games_page.hpp"
#include "shooters_edge/menu/main_menu.hpp"
#include "shooters_edge/menu/own_look.hpp"
#include "shooters_edge/menu/servers_page.hpp"
#include "ui/draw.hpp"
#include "ui/raster.hpp"

namespace sm = shooters_edge::menu;
using namespace ge::ui;

namespace {

const std::map<std::string, std::vector<uint8_t>, std::less<>>& files() {
  static const auto f = sm::q3_look_fixture();
  return f;
}

std::span<const uint8_t> find(std::string_view path, std::vector<uint8_t>&) {
  const auto at = files().find(path);
  return at != files().end() ? std::span<const uint8_t>(at->second) : std::span<const uint8_t>();
}

std::span<const uint8_t> find_nothing(std::string_view, std::vector<uint8_t>&) { return {}; }

// A 64 x 16 sheet with one row at the top; `ink(x)` says whether column x is inked, and how tall.
Image strip(int (*ink)(int)) {
  Image img = make_image(64, 16, Color{0, 0, 0, 0});
  for (int x = 0; x < 64; ++x)
    for (int y = 0; y < ink(x); ++y) img.rgba[(static_cast<size_t>(y) * 64 + x) * 4 + 3] = 255;
  return img;
}

// A server on the simulated network: asked with one byte, it answers with its name.
size_t toy_status(uint8_t* out, size_t cap) {
  if (cap < 1) return 0;
  out[0] = '?';
  return 1;
}
bool toy_reply(const uint8_t* data, size_t size, ge::net::ServerInfo& out) {
  if (size < 2 || data[0] != '!') return false;
  out = {};
  out.name = std::string(reinterpret_cast<const char*>(data) + 1, size - 1);
  out.map = "q3dm1";
  out.players = 1;
  out.max_players = 8;
  return true;
}

float screen_y(const sm::Q3Layout& l, const Rect& r) { return (r.y - l.y) / l.scale; }
float screen_x(const sm::Q3Layout& l, const Rect& r) { return (r.x - l.x) / l.scale; }

}  // namespace

TEST(letters_are_the_inked_runs_of_their_row) {
  const sm::Q3SheetRow rows[] = {{0, "AB"}};
  const sm::Q3Letters got = sm::cut_letters(
      strip([](int x) { return (x >= 2 && x < 12) || (x >= 20 && x < 26) ? 12 : 0; }), rows, 12);
  CHECK(got.ready());
  CHECK(got.cell('A')->x == 2 && got.cell('A')->w == 10);
  CHECK(got.cell('b')->x == 20 && got.cell('b')->w == 6);  // a small letter is its capital
  CHECK(got.cell('C') == nullptr && !got.spells("ABC") && got.spells("A B"));
  CHECK(got.width("AB") == 10 + 3 + 6);
}

TEST(touching_letters_part_at_the_thinnest_ink_and_pieces_join) {
  // Two letters joined by a bridge two rows tall at columns 14 and 15.
  const sm::Q3SheetRow two[] = {{0, "AB"}};
  const sm::Q3Letters parted = sm::cut_letters(
      strip([](int x) { return x >= 2 && x < 28 ? (x == 14 || x == 15 ? 2 : 12) : 0; }), two, 12);
  CHECK(parted.ready());
  CHECK(parted.cell('A')->x == 2 && parted.cell('A')->w == 12);
  CHECK(parted.cell('B')->x == 14 && parted.cell('B')->w == 14);
  // One letter in two pieces a column apart, then another well clear of it.
  const sm::Q3Letters joined = sm::cut_letters(
      strip([](int x) {
        return (x >= 2 && x < 5) || (x >= 6 && x < 9) || (x >= 20 && x < 30) ? 12 : 0;
      }),
      two, 12);
  CHECK(joined.cell('A')->x == 2 && joined.cell('A')->w == 7);
  CHECK(joined.cell('B')->x == 20);
  // A row that cannot hold its letters cuts to nothing.
  const sm::Q3SheetRow five[] = {{0, "ABCDE"}};
  CHECK(!sm::cut_letters(strip([](int x) { return x >= 2 && x < 12 ? 12 : 0; }), five, 12).ready());
}

TEST(the_look_loads_through_the_menus_hooks_or_not_at_all) {
  CHECK(sm::q3_menu().look == &sm::q3_look());
  CHECK(sm::q3_look().load(find) != nullptr);
  CHECK(sm::q3_look().load(find_nothing) == nullptr);
  const auto art = sm::load_q3_menu_art(find);
  CHECK(art != nullptr && art->words.spells("SINGLE PLAYER") && art->glow.ready());
  CHECK(art->banner.spells("GAME OPTIONS") && !art->flames.ready() && art->logo.empty());
}

TEST(larger_copies_of_the_letters_stand_where_the_packs_own_do) {
  // Every picture has a copy four times as large, of another colour, with no letter in it: the
  // letters are cut from the pack's own.
  const sm::PictureUpgrade copies = [](std::string_view, int w, int h, Image* out) {
    *out = ge::ui::make_image(w * 4, h * 4, ge::ui::Color{0, 0, 1, 1});
    return uint32_t{4};
  };
  const auto own = sm::load_q3_menu_art(find), large = sm::load_q3_menu_art(find, copies);
  CHECK(own != nullptr && large != nullptr);
  if (own == nullptr || large == nullptr) return;
  CHECK(own->words.density == 1 && large->words.density == 4 && large->banner.density == 4);
  CHECK(large->words.sheet.width == own->words.sheet.width * 4);
  CHECK(large->words.width("SINGLE PLAYER") == own->words.width("SINGLE PLAYER"));
  CHECK(large->words.cell('S')->x == own->words.cell('S')->x);
  // The list pages' titles and letters are of one density, so they keep their size too.
  CHECK(large->lists.density == own->lists.density * 4);
  const Image *title = own->lists.find("list_servers"), *copy = large->lists.find("list_servers");
  CHECK(title != nullptr && copy != nullptr);
  if (title != nullptr && copy != nullptr) CHECK(copy->width == title->width * 4);
}

// The look worn by another game's menu (`cr_menu q3`): the pages keep their rows and their focus
// under one id the look knows nothing of, so none is laid out as a page of its own game's; the
// root stays the root; a question in the lines of a box is asked in one.
TEST(another_games_pages_are_laid_out_as_plain_ones) {
  Menu m;
  m.add_page("main").items = {{.id = "a", .text = "PLAY"}, {.id = "b", .text = "QUIT"}};
  Page& quit = m.add_page("quit", "QUIT");
  quit.items = {{.id = "ask", .text = "ARE YOU\n  SURE?", .kind = ItemKind::label},
                {.id = "yes", .text = "YES"},
                {.id = "no", .text = "NO"}};
  Page& ask = m.add_page("new", "NEW GAME");
  ask.items = {{.id = "ask", .text = "START\nAGAIN?", .kind = ItemKind::label},
               {.id = "yes", .text = "YES"},
               {.id = "no", .text = "NO"}};
  CHECK(sm::worn_page(m).at_root() && sm::worn_page(m).top().id == "main");
  m.open("new");
  m.top().focus = 2;
  const Menu worn = sm::worn_page(m);
  CHECK(!worn.at_root() && worn.top().id == sm::kWornPage && worn.top().title == "NEW GAME");
  CHECK(worn.top().items.size() == 3 && worn.top().focus == 2);
  CHECK(worn.top().items[0].text == "START AGAIN?");
  m.close();
  m.open("quit");
  CHECK(sm::worn_page(m).top().items[0].text == sm::kQuitQuestion);
}

TEST(the_root_is_a_centred_column_from_its_row) {
  const auto art = sm::load_q3_menu_art(find);
  Menu menu = sm::build_menu(sm::q3_menu());
  const sm::Q3Layout l = sm::layout_q3(menu, *art, {1280, 960, 0, false, false});
  CHECK(l.kind == sm::Q3Layout::Kind::root && l.scale == 2 && l.back < 0);
  const Page& page = menu.top();
  CHECK(l.items.size() == page.items.size());
  if (l.items.size() != page.items.size()) return;
  for (size_t i = 0; i < page.items.size(); ++i) {
    CHECK(screen_y(l, l.items[i]) == 134 + 34 * static_cast<float>(i));
    const float w = art->words.width(page.items[i].text);
    CHECK(screen_x(l, l.items[i]) == 320 - w / 2 && l.items[i].w == w * 2);
  }
  // A wide window keeps the screen's shape in its middle.
  const sm::Q3Layout wide = sm::layout_q3(menu, *art, {1920, 960, 0, false, false});
  CHECK(wide.scale == 2 && wide.x == 320 && wide.y == 0);
}

TEST(a_smaller_menu_gives_a_page_of_rows_the_room_it_frees) {
  const auto art = sm::load_q3_menu_art(find);
  Menu menu = sm::build_menu(sm::q3_menu());
  CHECK(menu.open("controls") || menu.open("system") || menu.open("options"));
  const sm::Q3Layout whole = sm::layout_q3(menu, *art, {1280, 960, 0, false, false});
  sm::OwnLookFrame half{1280, 960, 0, false, false};
  half.size.scale = 0.5f;
  const sm::Q3Layout spread = sm::layout_q3(menu, *art, half);
  half.size.fill = false;
  const sm::Q3Layout alone = sm::layout_q3(menu, *art, half);
  CHECK(whole.scale == 2 && spread.scale == 1 && alone.scale == 1);
  CHECK(whole.more_down == 0 && alone.more_down == 0);
  CHECK(alone.x == 320 && alone.y == 240);  // a smaller copy in the middle
  const auto shown = [](const sm::Q3Layout& l) {
    return std::ranges::count_if(l.items, [](const Rect& r) { return r.w > 0; });
  };
  CHECK(shown(alone) == shown(whole) && shown(spread) >= shown(whole));
  for (const Rect& r : spread.items) CHECK(r.y >= 0 && r.bottom() <= 960);
  half.size.top = true;  // the copy at the top, 5 % of the window under its edge
  CHECK(sm::layout_q3(menu, *art, half).y == 48);
  half.size.padding = 0;
  CHECK(sm::layout_q3(menu, *art, half).y == 0);
}

TEST(a_page_of_doors_keeps_the_column_and_puts_the_way_back_in_the_corner) {
  const auto with_back = [] {
    auto f = sm::q3_look_fixture();
    f["menu/art/back_0.tga"] = f["gfx/2d/bigchars.tga"];
    return f;
  }();
  const sm::FindFile finder = [&](std::string_view path, std::vector<uint8_t>&) {
    const auto at = with_back.find(path);
    return at != with_back.end() ? std::span<const uint8_t>(at->second)
                                 : std::span<const uint8_t>();
  };
  const auto art = sm::load_q3_menu_art(finder);
  Menu menu = sm::build_menu(sm::q3_menu());
  CHECK(menu.open("options"));
  const Page& page = menu.top();
  const sm::Q3Layout l = sm::layout_q3(menu, *art, {640, 480, 0, false, false});
  CHECK(l.kind == sm::Q3Layout::Kind::doors);
  int back = -1;
  for (size_t i = 0; i < page.items.size(); ++i)
    if (page.items[i].kind == ItemKind::back) back = static_cast<int>(i);
  if (back >= 0) {
    CHECK(l.back == back);
    const Rect& r = l.items[static_cast<size_t>(back)];
    CHECK(r.x == 0 && r.y == 416 && r.w == 128 && r.h == 64);
  }
  // Without the picture the way back stays a row of the column.
  const auto plain = sm::load_q3_menu_art(find);
  CHECK(sm::layout_q3(menu, *plain, {640, 480, 0, false, false}).back == -1);
  // The first door stands no lower than the root's first row.
  CHECK(screen_y(l, l.items[0]) <= 134);
}

TEST(the_page_over_an_arena_is_the_column_at_three_quarters) {
  const auto art = sm::load_q3_menu_art(find);
  Menu menu = sm::build_menu(sm::q3_menu());
  CHECK(menu.open("game"));
  const sm::Q3Layout l = sm::layout_q3(menu, *art, {640, 480, 0, true, true});
  CHECK(l.kind == sm::Q3Layout::Kind::arena && l.size == 0.75f);
  CHECK(screen_y(l, l.items[0]) == 88 && screen_y(l, l.items[1]) == 88 + 28);
  // With no arena behind it the screen is covered, as on any other page.
  CHECK(sm::layout_q3(menu, *art, {640, 480, 0, false, false}).kind != sm::Q3Layout::Kind::arena);
}

TEST(cinematics_films_stand_from_100_thirty_apart_at_full_size) {
  const auto art = sm::load_q3_menu_art(find);
  Menu menu = sm::build_menu(sm::q3_menu());
  CHECK(menu.open("cinematics"));
  const sm::Q3Layout l = sm::layout_q3(menu, *art, {640, 480, 0, false, false});
  CHECK(l.kind == sm::Q3Layout::Kind::doors && l.size == 1.0f);
  // ID LOGO at 100, END ninth after it, each centred on the screen's middle.
  CHECK(screen_y(l, l.items[0]) == 100 && screen_y(l, l.items[1]) == 130);
  CHECK(screen_y(l, l.items[9]) == 100 + 9 * 30);
  CHECK(screen_x(l, l.items[0]) * 2 + l.items[0].w / l.scale == 640);
}

TEST(settings_are_rows_round_the_middle) {
  const auto art = sm::load_q3_menu_art(find);
  Menu menu = sm::build_menu(sm::q3_menu());
  CHECK(menu.open("options") && menu.open("prefs"));
  const Page& page = menu.top();
  const sm::Q3Layout l = sm::layout_q3(menu, *art, {640, 480, 0, false, false});
  CHECK(l.kind == sm::Q3Layout::Kind::rows);
  float last = 0;
  int shown = 0;
  for (size_t i = 0; i < page.items.size(); ++i) {
    const Rect& r = l.items[i];
    if (r.w <= 0) continue;
    ++shown;
    CHECK(r.y > last && r.y + r.h <= 430);
    last = r.y;
    if (page.items[i].kind == ItemKind::toggle) {
      CHECK(r.x == 312 - 8 * static_cast<float>(page.items[i].text.size()));
      CHECK(r.right() > 328);
    }
  }
  CHECK(shown >= 10);
  // The page draws: something lands on the picture, the focused row's bar among it.
  Image target = make_image(640, 480, Color{0, 0, 0, 1});
  DrawList dl;
  dl.begin(640, 480);
  sm::draw_q3(dl, menu, *art, l, {640, 480, 0, false, false});
  render(dl, target);
  size_t lit = 0;
  for (size_t i = 0; i < target.rgba.size(); i += 4) lit += target.rgba[i] > 100 ? 1 : 0;
  CHECK(lit > 2000);
}

TEST(the_banner_is_light_where_the_model_hangs) {
  sm::Q3Banner banner;
  // A wall 200 wide and 40 tall facing the eye, its middle 32 above the model's origin, so it
  // stands in the middle of the view.
  banner.pos = {0, -100, 12, 0, 100, 12, 0, 100, 52, 0, -100, 52};
  banner.st = {0, 1, 1, 1, 1, 0, 0, 0};
  banner.idx = {0, 1, 2, 0, 2, 3};
  CHECK(!banner.ready() && sm::draw_q3_banner(banner, 64, 12, 0).empty());
  // Three stages of light, as the game's own banner has: the first two swell and fade together.
  ge::bsp::Wave swell{ge::bsp::Cycle::sine, 0.5f, 0.5f, 0, 0.2f};
  ge::bsp::CoordMove slide;
  slide.kind = ge::bsp::MoveKind::scroll;
  slide.scroll[0] = 0.33f;
  const Image flame = make_image(4, 4, Color{0.2f, 0.1f, 0, 1});
  banner.parts.push_back({0,
                          6,
                          {{flame, true, false, {slide}, swell},
                           {flame, true, false, {}, swell},
                           {flame, true, false, {}, {}}}});
  const Image shot = sm::draw_q3_banner(banner, 640, 120, 1.25);
  CHECK(shot.width == 640 && shot.height == 120);
  if (shot.width != 640 || shot.height != 120) return;
  const auto alpha = [&shot](int x, int y) {
    return shot.rgba[(static_cast<size_t>(y) * 640 + static_cast<size_t>(x)) * 4 + 3];
  };
  CHECK(alpha(320, 60) > 100);                     // three layers of the flame's light, summed
  CHECK(alpha(4, 60) == 0 && alpha(320, 2) == 0);  // none beside the wall or above it
  // The first two layers swell and fade: a quarter round later the middle is dimmer.
  const Image later = sm::draw_q3_banner(banner, 640, 120, 3.75);
  CHECK(later.rgba[(60 * 640 + 320) * 4 + 3] < alpha(320, 60));
  // A part that covers, nearer the eye, is solid and hides the light behind it.
  sm::Q3Banner wall = banner;
  wall.pos.insert(wall.pos.end(), {10, -50, 22, 10, 50, 22, 10, 50, 42, 10, -50, 42});
  wall.st.insert(wall.st.end(), {0, 1, 1, 1, 1, 0, 0, 0});
  wall.idx.insert(wall.idx.end(), {4, 5, 6, 4, 6, 7});
  wall.parts.push_back({6, 6, {{make_image(2, 2, Color{0, 0, 1, 1}), false, false, {}, {}}}});
  const Image both = sm::draw_q3_banner(wall, 640, 120, 3.75);
  const uint8_t* mid = &both.rgba[(size_t{60} * 640 + 320) * 4];
  CHECK(mid[3] == 255 && mid[2] == 255 && mid[0] == 0);  // the wall, the light behind it hidden
  CHECK(both.rgba[(60 * 640 + 180) * 4 + 3] == later.rgba[(60 * 640 + 180) * 4 + 3]);
}

TEST(a_models_light_only_parts_are_read_and_drawn_where_a_pose_puts_them) {
  // Two walls side by side facing along -x: the left one's material only adds light, the right
  // one has no script and covers.
  ge::morph::Model model;
  ge::morph::Frame frame;
  frame.positions = {0, 0,    -20, 0, 100, -20, 0, 100, 20, 0, 0,    20,
                     0, -100, -20, 0, 0,   -20, 0, 0,   20, 0, -100, 20};
  model.frames.push_back(frame);
  model.st = {0, 1, 1, 1, 1, 0, 0, 0, 0, 1, 1, 1, 1, 0, 0, 0};
  model.indices = {0, 1, 2, 0, 2, 3, 4, 5, 6, 4, 6, 7};
  model.surfaces.push_back({"glow", {"models/test/glow.tga"}, 0, 4, 0, 6});
  model.surfaces.push_back({"wall", {"models/test/wall"}, 4, 4, 6, 6});
  ge::bsp::Material glow;
  glow.name = "models/test/glow";
  glow.scripted = true;
  ge::bsp::Stage stage;
  stage.layers[0].frames.push_back({ge::bsp::PictureKind::file, "models/test/flame.tga"});
  stage.src = ge::bsp::Factor::one, stage.dst = ge::bsp::Factor::one;
  glow.stages.push_back(stage);
  const sm::Q3BannerMaterial material = [&](std::string_view name) {
    return name == glow.name ? &glow : nullptr;
  };
  const sm::Q3BannerPicture picture = [](std::string_view path) -> std::optional<Image> {
    if (path == "models/test/flame.tga") return make_image(2, 2, Color{0.5f, 0.25f, 0, 1});
    if (path == "models/test/wall.tga") return make_image(2, 2, Color{0, 0, 1, 1});
    return std::nullopt;
  };
  const sm::Q3Banner all = sm::q3_banner_of(model, material, picture, false);
  const sm::Q3Banner light = sm::q3_banner_of(model, material, picture, true);
  CHECK(all.parts.size() == 2 && light.parts.size() == 1);
  if (light.parts.size() != 1) return;
  CHECK(light.parts[0].layers.size() == 1 && light.parts[0].layers[0].adds);
  // 200 ahead, turned to face the eye (its x toward the eye), a view 90 degrees each way.
  sm::Q3BannerPose pose;
  pose.origin[0] = 200;
  pose.axis[0][0] = -1, pose.axis[1][1] = -1;
  const Image shot = sm::draw_q3_banner(light, pose, 200, 100, 0);
  CHECK(shot.width == 200 && shot.height == 100);
  if (shot.width != 200) return;
  const auto alpha = [&shot](int x, int y) {
    return shot.rgba[(static_cast<size_t>(y) * 200 + static_cast<size_t>(x)) * 4 + 3];
  };
  // Turned to face the eye its y points right: the light falls right of the middle.
  CHECK(alpha(130, 50) > 100 && alpha(70, 50) == 0 && alpha(130, 5) == 0);
  // Behind the eye, nothing.
  pose.origin[0] = -200;
  const Image behind = sm::draw_q3_banner(light, pose, 200, 100, 0);
  CHECK(std::all_of(behind.rgba.begin(), behind.rgba.end(), [](uint8_t v) { return v == 0; }));
}

TEST(the_list_pages_are_written_in_the_looks_small_letters) {
  const auto fixture = sm::q3_look_fixture();
  const sm::FindFile find = [&](std::string_view path, std::vector<uint8_t>& store) {
    store.clear();
    const auto at = fixture.find(path);
    return at != fixture.end() ? std::span<const uint8_t>(at->second) : std::span<const uint8_t>();
  };
  const sm::OwnLook& look = sm::q3_look();
  const std::shared_ptr<const void> art = look.load(find);
  CHECK(art != nullptr && look.lists != nullptr);
  if (art == nullptr || look.lists == nullptr) return;
  const sm::ClassicArt* lists = look.lists(art.get());
  CHECK(lists != nullptr);
  if (lists == nullptr) return;
  CHECK(lists->glyphs.width == 256 && lists->density == 2);
  // The small letters are half as wide as tall: the list pages write them so.
  CHECK(lists->glyph_width == 4);
  // Each list page's title set in the banner capitals, as tall as they are.
  const ge::ui::Image* title = lists->find("list_servers");
  CHECK(title != nullptr && lists->find("list_demos") != nullptr);
  if (title != nullptr) CHECK(title->height == sm::kQ3BannerHeight && title->width > 100);
  // The fixture carries no frames, so no page is dressed; with them the recordings' page is.
  CHECK(lists->decor.empty());
  // 'A' (65) in white where the sheet has it, in red 128 codes on; the cell before the arrow empty.
  const auto px = [&](int code, int x, int y) {
    return &lists->glyphs.rgba[(static_cast<size_t>(code / 16 * 16 + y) * 256 +
                                static_cast<size_t>(code % 16 * 16 + x)) *
                               4];
  };
  CHECK(px(65, 8, 8)[0] == 255 && px(65, 8, 8)[1] == 255 && px(65, 8, 8)[3] == 255);
  CHECK(px(65 + 128, 8, 8)[0] == 255 && px(65 + 128, 8, 8)[1] == 0 && px(65 + 128, 8, 8)[3] == 255);
  CHECK(px(12, 8, 8)[3] == 0);
  sm::GamesPage games;
  games.set_games({{.id = "q3", .install = "quake3", .playing = true}});
  ge::ui::DrawList list;
  list.begin(640, 480);
  games.draw_classic(list, *lists, 640, 480, 0.1);
  CHECK(games.problems().empty());
}

// The server browser the look draws itself: the rows under what is asked, and every box it
// draws pressed like the key that does the same.
TEST(the_server_browser_is_the_looks_own_and_its_boxes_are_pressed) {
  namespace gn = ge::net;
  const auto art = sm::load_q3_menu_art(find);
  CHECK(art != nullptr && sm::q3_look().servers != nullptr);
  if (art == nullptr) return;
  gn::SimNetwork net = gn::make_sim_network(1, gn::LinkConditions{});
  gn::Transport hosts[2], browser;
  gn::open_sim_transport(hosts[0], net, gn::sim_address(5, 27960));
  gn::open_sim_transport(hosts[1], net, gn::sim_address(6, 27960));
  gn::open_sim_transport(browser, net, gn::sim_address(1, 27001));
  sm::ServersPage page;
  page.game.query = {toy_status, toy_reply, nullptr, nullptr};
  page.game.list_net = &browser;
  page.game.lan_first = 27960;
  page.game.lan_last = 27960;
  CHECK(page.open());
  int64_t now = 0;
  for (int step = 0; step < 90; ++step) {
    now += 16000;
    gn::sim_advance(net, now);
    for (gn::Transport& host : hosts) {
      uint8_t ask[64];
      gn::Address from;
      while (gn::transport_receive(host, ask, sizeof ask, from, now) >= 0) {
        const uint8_t reply[] = {'!', '^', '1', 'r', 'e', 'd'};
        gn::transport_send(host, from, reply, sizeof reply, now);
      }
    }
    page.frame(0.016);
  }
  CHECK(page.rows().size() == 2);
  // On the game's own screen: the window twice its size puts every box at twice its place.
  const sm::OwnLookFrame frame{1280, 960, 0.0, false, false};
  DrawList list;
  list.begin(frame.width, frame.height);
  sm::draw_q3_servers(list, page, *art, frame);
  CHECK(page.problems().empty());
  const auto click = [&](float x, float y) {
    MenuInput in;
    in.click = true;
    in.pointer_x = 2 * x;
    in.pointer_y = 2 * y;
    return page.input(in);
  };
  // The second row of servers (rows 16 apart under the heads) is selected and joined by a click.
  CHECK(page.selected() == 0);
  CHECK(click(100, 148 + 16 + 8) == ge::serverlist::BrowserResult::join);
  CHECK(page.selected() == 1 && !page.address().empty());
  // The words searched for stand under the title; then what is shown, a word each: the first is the
  // full servers' switch.
  CHECK(click(60, 64) == ge::serverlist::BrowserResult::none && page.wants_text());
  MenuInput back;
  back.back = true;
  CHECK(page.input(back) == ge::serverlist::BrowserResult::none && !page.wants_text());
  CHECK(!page.hide_full());
  CHECK(click(60, 88) == ge::serverlist::BrowserResult::none);
  CHECK(page.hide_full());
  sm::draw_q3_servers(list, page, *art, frame);
  // The round buttons along the bottom: fight on the right, the way back on the left, and the
  // doors to the address typed and to a server hosted between them.
  CHECK(click(576, 448) == ge::serverlist::BrowserResult::join);
  CHECK(click(64, 448) == ge::serverlist::BrowserResult::leave);
  CHECK(click(192, 448) == ge::serverlist::BrowserResult::door && page.door() == "specify");
  sm::draw_q3_servers(list, page, *art, frame);
  CHECK(click(448, 448) == ge::serverlist::BrowserResult::door && page.door() == "host");
  // A click on nothing does nothing.
  CHECK(click(320, 300) == ge::serverlist::BrowserResult::none);
  // The columns' heads open their arranging, and ESC there closes it and not the page.
  CHECK(click(60, 136) == ge::serverlist::BrowserResult::none && page.columns().up());
  CHECK(page.input(back) == ge::serverlist::BrowserResult::none && !page.columns().up());
}

// SELECT GAME the look draws itself: a box a row, the last ADD GAME, each picked by a click.
TEST(select_game_is_the_looks_own_and_its_rows_are_pressed) {
  const auto art = sm::load_q3_menu_art(find);
  CHECK(art != nullptr && sm::q3_look().games != nullptr);
  if (art == nullptr) return;
  sm::GamesPage games;
  games.set_games({{.id = "q1", .install = "quake", .edition = "Shareware"},
                   {.id = "q2", .install = "quake2"},
                   {.id = "q3", .install = "quake3", .playing = true}});
  games.open();
  CHECK(games.selected() == 2);
  const sm::OwnLookFrame frame{1280, 960, 0.0, false, false};
  DrawList list;
  list.begin(frame.width, frame.height);
  sm::draw_q3_games(list, games, *art, frame);
  CHECK(games.problems().empty());
  const auto click = [&](float x, float y) {
    MenuInput in;
    in.click = true;
    in.pointer_moved = true;
    in.pointer_x = 2 * x;
    in.pointer_y = 2 * y;
    return games.input(in);
  };
  // The four rows stand centred between the frames, 20 apart from y 204: a click on the first
  // opens its game's own list, whose one row is the original game.
  CHECK(click(320, 214) == sm::GamesAction::into && games.game() == "q1");
  sm::draw_q3_games(list, games, *art, frame);
  CHECK(click(320, 244) == sm::GamesAction::open && games.chosen().id == "q1");
  games.open();
  sm::draw_q3_games(list, games, *art, frame);
  CHECK(click(320, 274) == sm::GamesAction::browse);
  CHECK(click(40, 240) == sm::GamesAction::none);
  // Twenty packs scroll: sixteen rows at most, none under the frames' foot.
  std::vector<sm::GameRow> many = {{.id = "q1", .install = "quake", .playing = true}};
  for (int i = 0; i < 20; ++i)
    many.push_back({.id = "q1", .install = "quake", .pack = "p", .pack_name = "Pack"});
  games.set_games(std::move(many));
  games.open_playing();
  sm::draw_q3_games(list, games, *art, frame);
  CHECK(games.lines().size() == 21 && games.range_words(0, 16) == "1-16 of 21");
}

// ARENA SERVERS' game column: the mod a server runs, else the game type's short name, and the
// game type numbers that once meant a mod told apart by number.
TEST(the_server_browsers_game_column_names_the_mod_or_the_game_type) {
  ge::net::ServerInfo info;
  info.mode = "ffa";
  CHECK(sm::q3_server_game(info) == "ffa");
  info.keys = {{"sv_hostname", "x"}, {"g_gametype", "3"}};
  CHECK(sm::q3_server_game(info) == "Team DM");
  info.keys[1].second = "1";
  CHECK(sm::q3_server_game(info) == "1v1");
  info.keys[1].second = "8";
  CHECK(sm::q3_server_game(info) == "Rocket Arena 3");
  info.keys[1].second = "40";
  CHECK(sm::q3_server_game(info) == "???");
  info.game = "osp";
  CHECK(sm::q3_server_game(info) == "osp");
}

// GAME SERVER's rules step: the places down the left, the rules under the map's picture.
TEST(the_hosting_pages_places_stand_left_and_its_rules_under_the_map) {
  const auto art = sm::load_q3_menu_art(find);
  if (art == nullptr) return;
  Menu menu = sm::build_menu(sm::q3_menu());
  CHECK(menu.open("multi") && menu.open("host"));
  Page* host = menu.page("host");
  Item* map = host != nullptr ? host->find("map") : nullptr;
  CHECK(map != nullptr);
  if (map == nullptr) return;
  map->choices = {"q3dm1", "q3dm2", "q3dm3"};
  const sm::OwnLookFrame frame{640, 480, 0.0, false, false};
  const sm::Q3Layout l = sm::layout_q3(menu, *art, frame);
  // The rules' rows stand under the map's picture (its frame from 40 to 360 across), the places
  // down the left.
  CHECK(l.host_rules);
  for (size_t i = 0; i < host->items.size(); ++i) {
    const Rect& box = l.items[i];
    if (box.w <= 0 || box.y >= 416) continue;
    if (host->items[i].id.starts_with("slot") || host->items[i].id == "botskill")
      CHECK(box.x + box.w <= 300);
    else
      CHECK(box.y >= 240);
  }
  // No picture of q3dm1 in the fixture: the look draws without it.
  CHECK(art->shot("q3dm1") == nullptr);
  DrawList list;
  list.begin(640, 480);
  sm::draw_q3(list, menu, *art, l, frame);
  // Another page keeps the middle of the screen.
  menu.close();
  CHECK(!sm::layout_q3(menu, *art, frame).host_rules);
}

// PLAYER MODEL as the game lays it out: the heads packed in the ports' picture from the left,
// the arrows under them, the way back in the corner, the figure as tall as the game's own.
TEST(player_model_packs_the_heads_left_and_the_figure_stands_tall) {
  const auto art = sm::load_q3_menu_art(find);
  if (art == nullptr) return;
  Menu menu = sm::build_menu(sm::q3_menu());
  CHECK(menu.open("setup") && menu.open("playermodel"));
  Page* page = menu.page("playermodel");
  CHECK(page != nullptr);
  if (page == nullptr) return;
  for (int k = 1; k <= 16; ++k) page->find("pick" + std::to_string(k))->text = "sarge";
  const sm::OwnLookFrame frame{640, 480, 0.0, false, false};
  const sm::Q3Layout l = sm::layout_q3(menu, *art, frame);
  const auto box = [&](std::string_view id) {
    for (size_t i = 0; i < page->items.size(); ++i)
      if (page->items[i].id == id) return l.items[i];
    return Rect{};
  };
  CHECK(box("pick1").x == 50 && box("pick1").y == 59 && box("pick1").h == 64);
  CHECK(box("pick16").x == 50 + 3 * 70 && box("pick16").y == 59 + 3 * 70);
  CHECK(box("prev").x == 125 && box("prev").y == 340 && box("next").x == 125 + 61);
  // The way back is the corner's picture where the packs carry it (the fixture does not).
  if (art->find("back_0") != nullptr) CHECK(box("back").x == 0 && box("back").y == 416);
  const Rect figure = sm::q3_look().figure(frame);
  CHECK(figure.h >= 300 && figure.x > 324);
}

// DEMOS in the game's letters: each in its own cell, so a click picks a row and a second one plays
// it, and nothing is over anything else in any window.
TEST(demos_stand_in_the_games_letters_and_their_boxes_are_pressed) {
  const auto art = sm::load_q3_menu_art(find);
  CHECK(art != nullptr && sm::q3_look().letters != nullptr);
  if (art == nullptr) return;
  ge::replay::RecordingsPage page;
  ge::replay::RecordingsSetup with;
  for (int k = 1; k <= 20; ++k) {
    ge::replay::RecordingFacts f;
    f.path = "demos/d" + std::to_string(k) + ".dm_68";
    f.name = "d" + std::to_string(k) + ".dm_68";
    f.start_s = 1704110400 + 86400 * k;
    f.map = "arena";
    f.players = {{.name = "ada", .team = {}, .score = 20},
                 {.name = "eli", .team = {}, .score = 11}};
    f.read = ge::replay::ReadState::ok;
    with.packed.push_back(std::move(f));
  }
  page.open(std::move(with));
  DrawList list;
  const auto draw = [&](int w, int h) {
    list.begin(w, h);
    page.draw(list, sm::q3_look().letters(art.get(), list, {w, h, 0.0, false, false}));
    for (const std::string& p : page.problems()) CHECK_MSG(false, p);
  };
  draw(390, 844);
  draw(1280, 720);
  sm::LentCorners corners{.plays = true, .back = {}, .play = {}};
  list.begin(1280, 720);
  page.draw(list, sm::q3_look().letters(art.get(), list, {1280, 720, 0.0, false, false, &corners}));
  CHECK(corners.back.x == 0 && corners.play.right() == 1280 && corners.play.bottom() == 720);
  for (const std::string& p : page.problems()) CHECK_MSG(false, p);
  draw(640, 480);
  const auto click = [&](float x, float y) {
    ge::replay::RecordingsInput in;
    in.click = in.pointer_moved = true;
    in.pointer = {x, y};
    return page.input(in);
  };
  float y = 124;  // under the heads, down the window to the third row
  while (y < 480 && page.selected() < 2) click(200, y += 8);
  CHECK(page.selected() == 2 && page.selection() != nullptr);
  if (page.selection() == nullptr) return;
  const std::string third = page.selection()->path;
  draw(640, 480);
  CHECK(click(200, y) == ge::replay::RecordingsResult::play);
  CHECK(page.chosen().path == third);
}

// PLAYER SETTINGS as the game lays it out: NAME, HANDICAP and EFFECTS three big lines apart from
// x 192, the figure's own rows small under them, MODEL (to the heads) in the right corner.
TEST(player_settings_stand_in_big_letters_and_model_opens_the_heads) {
  const auto art = sm::load_q3_menu_art(find);
  if (art == nullptr) return;
  Menu menu = sm::build_menu(sm::q3_menu());
  CHECK(menu.open("setup"));
  const Page& page = menu.top();
  const sm::OwnLookFrame frame{640, 480, 0.0, false, false};
  const sm::Q3Layout l = sm::layout_q3(menu, *art, frame);
  CHECK(l.player_settings && l.kind == sm::Q3Layout::Kind::rows);
  const auto box = [&](std::string_view id) {
    for (size_t i = 0; i < page.items.size(); ++i)
      if (page.items[i].id == id) return l.items[i];
    return Rect{};
  };
  CHECK(box("name").x == 192 && box("name").y == 144);
  CHECK(box("handicap").x == 192 && box("handicap").y == 144 + 81);
  CHECK(box("color1").y == 144 + 162 && box("color1").right() >= 192 + 64 + 128);
  CHECK(box("model").w > 0 && box("model").y > box("color1").bottom());
  CHECK(box("playermodel").x == 640 - 128 && box("playermodel").y == 416);
  // The settings keep left of the figure.
  const Rect figure = sm::q3_look().figure(frame);
  for (const Rect& r : l.items) CHECK(r.w <= 0 || r.y >= 416 || r.right() <= figure.x);
  DrawList list;
  list.begin(640, 480);
  sm::draw_q3(list, menu, *art, l, frame);
}

// SPECIFY SERVER as the game lays it out: the fields from x 206 thirty apart, the address's bar
// as wide as its words may run, FIGHT the corner's picture.
TEST(specify_server_fields_stand_left_and_fight_is_the_corners_picture) {
  const auto art = sm::load_q3_menu_art(find);
  if (art == nullptr) return;
  Menu menu = sm::build_menu(sm::q3_menu());
  CHECK(menu.open("multi") && menu.open("specify"));
  const Page& page = menu.top();
  const sm::Q3Layout l = sm::layout_q3(menu, *art, {640, 480, 0.0, false, false});
  CHECK(l.kind == sm::Q3Layout::Kind::rows && l.middle == 206);
  const auto box = [&](std::string_view id) {
    for (size_t i = 0; i < page.items.size(); ++i)
      if (page.items[i].id == id) return l.items[i];
    return Rect{};
  };
  CHECK(box("address").y == 220 && box("address").right() == 206 + 8 + 38 * 8);
  CHECK(box("port").y == 250 && box("port").right() == 206 + 8 + 6 * 8);
  CHECK(l.fight >= 0 && box("fight").x == 640 - 128 && box("fight").y == 416);
}

// A question asked first as the game asks it: YES/NO on one line in the cut frame, YES left of
// the slash and NO right of it, no way-back picture.
TEST(a_question_asked_first_is_yes_slash_no_in_the_cut_frame) {
  const auto art = sm::load_q3_menu_art(find);
  if (art == nullptr) return;
  for (const char* id : {"defaults", "spreset"}) {
    Menu menu = sm::build_menu(sm::q3_menu());
    CHECK(menu.open(id));
    const Page& page = menu.top();
    const sm::Q3Layout l = sm::layout_q3(menu, *art, {640, 480, 0.0, false, false});
    CHECK(l.confirm && l.back == -1);
    Rect yes{}, no{};
    for (size_t i = 0; i < page.items.size(); ++i) {
      if (page.items[i].kind == ItemKind::label) CHECK(l.items[i].w <= 0);
      if (page.items[i].kind == ItemKind::back)
        no = l.items[i];
      else if (page.items[i].kind != ItemKind::label)
        yes = l.items[i];
    }
    CHECK(yes.y == 264 && no.y == 264 && yes.right() < no.x);
    CHECK(yes.x > 142 && no.right() < 142 + 359);
  }
  Menu other = sm::build_menu(sm::q3_menu());
  CHECK(other.open("options"));
  CHECK(!sm::layout_q3(other, *art, {640, 480, 0.0, false, false}).confirm);
}

TEST(a_set_of_pages_tabs_stand_left_and_its_rows_move_right) {
  const auto art = sm::load_q3_menu_art(find);
  Menu menu = sm::build_menu(sm::q3_menu());
  CHECK(menu.open("options") && menu.open("display"));
  const Page& page = menu.top();
  const sm::Q3Layout l = sm::layout_q3(menu, *art, {640, 480, 0, false, false});
  CHECK(l.kind == sm::Q3Layout::Kind::rows && l.middle == 400);
  float last = 0;
  int tabs = 0;
  for (size_t i = 0; i < page.items.size(); ++i) {
    const Rect& r = l.items[i];
    if (!page.items[i].id.starts_with("tab:")) {
      if (page.items[i].kind == ItemKind::slider) CHECK(r.x > 216);
      continue;
    }
    ++tabs;
    CHECK(r.w > 0 && std::fabs(r.right() - 216) < 0.01f && r.y > last);
    last = r.y;
  }
  CHECK(tabs == 4);
}

// CONTROLS as the game's own: its tabs end further left, the rows a small letter apart about the
// screen's middle and centred top to bottom, the page titled CONTROLS, the worn figure beside.
TEST(the_controls_rows_stand_about_the_middle_under_the_games_title) {
  const auto art = sm::load_q3_menu_art(find);
  Menu menu = sm::build_menu(sm::q3_menu());
  CHECK(menu.open("options") && menu.open("input") && menu.open("controls"));
  const Page& page = menu.top();
  CHECK(page.title == "CONTROLS");
  const sm::Q3Layout l = sm::layout_q3(menu, *art, {640, 480, 0, false, false});
  CHECK(l.controls && l.middle == 320);
  float top = 480, bottom = 0, last = -1;
  for (size_t i = 0; i < page.items.size(); ++i) {
    const Rect& r = l.items[i];
    if (page.items[i].id.starts_with("tab:")) {
      CHECK(std::fabs(r.right() - 152) < 0.01f);
      continue;
    }
    if (r.w <= 0) continue;  // (BACK is a row here: the fixture has no corner picture)
    if (last >= 0) CHECK(r.y - last == 16);
    last = r.y;
    top = std::min(top, r.y);
    bottom = std::max(bottom, r.bottom());
  }
  CHECK(std::fabs((top + bottom) / 2 - 240) < 0.01f);
  CHECK(sm::q3_figure_book().stands != nullptr && sm::q3_figure_book().stands("controls_move") &&
        sm::q3_figure_book().stands("playermodel") && !sm::q3_figure_book().stands("input"));
}

TEST(the_games_own_pointer_is_drawn_centred_on_the_mouse_at_32_screen_px) {
  auto with_cursor = sm::q3_look_fixture();
  with_cursor["menu/art/3_cursor2.tga"] = with_cursor["gfx/2d/bigchars.tga"];
  const sm::FindFile finder = [&](std::string_view path, std::vector<uint8_t>&) {
    const auto at = with_cursor.find(path);
    return at != with_cursor.end() ? std::span<const uint8_t>(at->second)
                                   : std::span<const uint8_t>();
  };
  const sm::OwnLook& look = sm::q3_look();
  CHECK(look.pointer != nullptr);
  const std::shared_ptr<const void> art = look.load(finder);
  CHECK(art != nullptr);
  if (art == nullptr || look.pointer == nullptr) return;
  // A 1280 x 960 window: the 640 x 480 screen twice over, the pointer 64 window px square.
  DrawList list;
  list.begin(1280, 960);
  look.pointer(art.get(), list, 600, 400, {1280, 960, 0, false, false});
  CHECK(list.cmds().size() == 1);
  if (list.cmds().size() != 1) return;
  const Box& b = list.cmds()[0].box;
  CHECK(b.image != nullptr);
  CHECK(std::fabs(b.rect.x - 568) < 0.01f && std::fabs(b.rect.y - 368) < 0.01f);
  CHECK(std::fabs(b.rect.w - 64) < 0.01f && std::fabs(b.rect.h - 64) < 0.01f);
  // Packs without the picture draw nothing (the window keeps the system's pointer hidden only
  // while the look draws, so this is the menu's own call, not a lost pointer).
  DrawList none;
  none.begin(1280, 960);
  look.pointer(look.load(find).get(), none, 600, 400, {1280, 960, 0, false, false});
  CHECK(none.cmds().empty());
}
