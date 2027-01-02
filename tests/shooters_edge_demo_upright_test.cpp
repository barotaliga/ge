// An upright demo video's small screens: where they stand, what is drawn on them, lines broken.
//
// ge:summary The upright demo video's HUD over the whole picture, its words where no site covers
// ge:keywords upright phone demo-video status-bar crosshair view_over_bars
// ge:keywords clear-part wrap chat stand_in size-word
// ge:skill shooter replay
#include "capture/phone.hpp"
#include "check.hpp"
#include "shooters_edge/client/demos/demo_upright.hpp"
#include "shooters_edge/client/demos/video_save.hpp"
#include "shooters_edge/client/window/args.hpp"
#include "shooters_edge/hud/layout.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

namespace {

namespace cl = shooters_edge::client;
namespace cap = ge::capture;
namespace ui = ge::ui;
namespace hud = shooters_edge::hud;

TEST(upright_is_a_size_and_goes_to_the_program_that_makes_it) {
  int w = 0, h = 0;
  CHECK(cl::size_named("upright", w, h) && w == 1080 && h == 1920);
  const std::vector<std::string> argv =
      cl::video_args({.demo = "duel.mvd", .upright = true}, {.program = "se", .videos = "v"}, 1);
  CHECK(std::ranges::count(argv, "--size=upright") == 1);
  CHECK(
      std::ranges::any_of(argv, [](const std::string& a) { return a.ends_with("duel-upright"); }));
  CHECK(cl::upload_notes("a.mp4", 60, true).empty());
  CHECK(cl::upload_notes("a.mp4", 200, true).size() == 1);
  const std::vector<std::string> webm = cl::upload_notes("a.webm", 60, true);
  CHECK(webm.size() == 1 && webm[0].find("\"a-phone.mp4\"") != std::string::npos);
}

// A player's number is the same lens in both shapes: what stands in the middle keeps its size on a
// picture turned on its side, and an upright video nobody set shows more than a wide one turned.
TEST(a_video_shows_the_game_as_wide_as_asked_and_an_upright_one_wider_by_itself) {
  const auto half = [](double fov_y) { return std::tan(fov_y / 2); };  // half the picture's height
  for (const double asked : {80.0, 110.0}) {
    const double wide = half(cl::video_fov_y(asked, 1920, 1080));
    CHECK(std::fabs(wide - 0.75 * std::tan(asked * 3.14159265358979 / 360)) < 1e-9);
    CHECK(std::fabs(half(cl::video_fov_y(asked, 1080, 1920)) * 1080 / 1920 - wide) < 1e-9);
  }
  CHECK(cl::video_fov_y(0, 1920, 1080) == cl::video_fov_y(90, 1920, 1080));
  CHECK(cl::video_fov_y(0, 1080, 1920) == cl::video_fov_y(cl::kPhoneFov, 1080, 1920));
  CHECK(cl::video_fov_y(0, 1080, 1920) > cl::video_fov_y(90, 1080, 1920));
  CHECK(cl::video_fov_y(179, 1920, 1080) == cl::video_fov_y(cl::kMostVideoFov, 1920, 1080));
}

TEST(the_words_stay_out_of_what_a_site_covers) {
  for (const int width : {1080, 540}) {
    const int height = width * 16 / 9;
    const cl::PhoneScreen s = cl::phone_screens(width, height).words;
    ui::DrawList small, out;
    small.begin(s.width, s.height);
    const auto w = static_cast<float>(s.width), h = static_cast<float>(s.height);
    small.rect({-50, h - 24, w + 100, 60}, ui::hex(0xffffff));  // past every edge but the top
    small.line({0, 0}, {w * 2, 0}, 4, ui::hex(0xffffff));
    out.begin(width, height);
    cl::stand_in(small, s, out);
    CHECK(out.size() == 2);
    for (const ui::Cmd& c : out.cmds()) {
      CHECK(c.clip.x >= 0.06f * float(width) - 1 && c.clip.right() <= 0.94f * float(width) + 1);
      CHECK(c.clip.y >= 0.14f * float(height) - 1 && c.clip.bottom() <= 0.65f * float(height) + 1);
    }
    CHECK(std::abs(out.cmds()[0].clip.bottom() - 0.65f * float(height)) < 1);
  }
}

// The shared HUD as a demo video draws it: the bar on the picture's foot from side to side, the
// crosshair in the middle of what the bars leave, where the lifted view looks (`view_over_bars`).
TEST(the_status_bar_fills_the_foot_and_the_crosshair_stands_where_the_view_looks) {
  for (const auto& [width, height] : {std::pair{1080, 1920}, {720, 1280}, {540, 960}}) {
    const cl::PhoneScreen s = cl::phone_screens(width, height).hud;
    CHECK(s.width == 320 && s.x == 0);
    hud::Hud h = hud::make_hud();
    h.look = "classic";
    cl::fit_phone(h);
    const hud::HudArt art = hud::free_art();
    hud::Status status;
    status.health = 100;
    hud::fill_hud(h, status, art);
    const ge::hud::Frame f = h.layout.frame(s.width, s.height, hud::hud_style());
    ui::DrawList small;
    small.begin(s.width, s.height);
    h.layout.draw(small, f, hud::hud_style(art));
    const double lift = hud::view_over_bars(h, s.height);
    h.layout.draw(small, f, hud::hud_style(art));
    const ui::Rect bar = h.layout[size_t(h.layout.find("sbar"))].drawn;
    CHECK(h.layout[size_t(h.layout.find("sbar"))].shown && lift > 0.03 && lift < 0.12);
    CHECK(std::abs(s.x + bar.x * s.scale) < 1);
    CHECK(std::abs(s.x + bar.right() * s.scale - float(width)) < 1);
    CHECK(std::abs(s.y + bar.bottom() * s.scale - float(height)) < s.scale + 1);
    const ge::hud::Element& cross = h.layout[size_t(h.layout.find("crosshair"))];
    CHECK(cross.shown);
    // A lens shift of `lift` (NDC) raises the view's middle by half that share of the height.
    const double looks = height * (0.5 - lift / 2);
    CHECK(std::abs(s.x + (cross.drawn.x + cross.drawn.w / 2) * s.scale - float(width) / 2) < 1);
    CHECK(std::abs(s.y + (cross.drawn.y + cross.drawn.h / 2) * s.scale - looks) < 1);
  }
}

TEST(a_tint_over_a_games_whole_screen_covers_the_picture) {
  const cl::PhoneScreen s = cl::phone_screens(1080, 1920).hud;
  ui::DrawList small, out;
  small.begin(s.width, s.height);
  small.rect({0, 0, float(s.width), float(s.height)}, ui::hex(0xff0000, 0.3f));
  out.begin(1080, 1920);
  cl::stand_in(small, s, out);
  CHECK(out.size() == 1 && out.cmds()[0].clip.w == 1080 && out.cmds()[0].box.rect.h == 1920);
}

TEST(the_middle_of_the_huds_screen_is_the_pictures) {
  for (const auto& [width, height] : {std::pair{1080, 1920}, {720, 1280}, {608, 1080}}) {
    const cl::PhoneScreens both = cl::phone_screens(width, height);
    const cl::PhoneScreen& s = both.hud;
    CHECK(std::abs(s.x + float(s.width) / 2 * s.scale - float(width) / 2) < 0.01);
    CHECK(std::abs(s.y + float(s.height) / 2 * s.scale - float(height) / 2) < 0.01);
    CHECK(s.y <= 0.01f && s.y > -s.scale - 0.01f);  // the whole picture, no row of it bare
    const float words = both.words.y + 50 * both.words.scale;
    CHECK(std::abs(s.y + cl::below_words(both, 50) * s.scale - words) < 0.01);
  }
  const cl::PhoneScreens wide = cl::phone_screens(1920, 1080);
  CHECK(wide.hud.width == 1920 && wide.hud.height == 1080 && wide.hud.scale == 1);
  CHECK(cl::below_words(wide, 50) == 50);
}

TEST(a_line_of_chat_is_broken_at_its_spaces_into_three_rows_at_most) {
  using Rows = std::vector<std::string>;
  CHECK(cl::wrap_text("enemy rl coming", 20) == Rows{"enemy rl coming"});
  CHECK(cl::wrap_text("enemy rl coming low", 9) == (Rows{"enemy rl", "coming", "low"}));
  CHECK(cl::wrap_text("abcdefghij", 4) == (Rows{"abcd", "efgh", "ij"}));
  CHECK(cl::wrap_text("one two three four five", 5) == (Rows{"one", "two", "th..."}));
  CHECK(cl::wrap_text("^1red ^7is", 6) == Rows{"^1red ^7is"});  // colour marks take no room
  CHECK(cl::wrap_text("a\nb", 5) == (Rows{"a", "b"}));
  const auto lines = cl::wrap_lines({{"enemy rl coming", true}}, 9);
  CHECK(lines.size() == 2 && lines[1].gold);
}

}  // namespace

TEST(the_corner_keeps_the_newest_lines_whole) {
  const std::vector<ge::classic::CaptionLine> said = {
      {"one", false}, {"two two two", false}, {"three", false}};
  const auto kept = cl::wrap_newest(said, 7, 3);
  CHECK(kept.size() == 3 && kept[0].text == "two two" && kept[2].text == "three");
  CHECK(cl::wrap_newest(said, 7, 2).size() == 1);
  CHECK(cl::wrap_newest({{"two two two", false}}, 7, 1).size() == 2);  // never silent
}
