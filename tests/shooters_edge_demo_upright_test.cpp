// An upright demo video's small screens: where they stand, what is drawn on them, lines broken.
//
// ge:summary The upright demo video's HUD and words kept in the part no site covers
// ge:keywords upright phone demo-video clear-part wrap chat stand_in size-word
// ge:skill shooter replay
#include "capture/phone.hpp"
#include "check.hpp"
#include "shooters_edge/client/demos/demo_upright.hpp"
#include "shooters_edge/client/demos/video_save.hpp"
#include "shooters_edge/client/window/args.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace {

namespace cl = shooters_edge::client;
namespace cap = ge::capture;
namespace ui = ge::ui;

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

TEST(nothing_on_the_small_screens_reaches_what_a_site_covers) {
  for (const int width : {1080, 540}) {
    const int height = width * 16 / 9;
    const cl::PhoneScreens both = cl::phone_screens(width, height);
    for (const cl::PhoneScreen* s : {&both.hud, &both.words}) {
      ui::DrawList small, out;
      small.begin(s->width, s->height);
      const auto w = static_cast<float>(s->width), h = static_cast<float>(s->height);
      small.rect({-50, h - 24, w + 100, 60}, ui::hex(0xffffff));  // past every edge but the top
      small.line({0, 0}, {w * 2, 0}, 4, ui::hex(0xffffff));
      out.begin(width, height);
      cl::stand_in(small, *s, out);
      CHECK(out.size() == 2);
      const float right = s == &both.hud ? 0.82f : 0.94f;
      for (const ui::Cmd& c : out.cmds()) {
        CHECK(c.clip.x >= 0.06f * float(width) - 1 && c.clip.right() <= right * float(width) + 1);
        CHECK(c.clip.y >= 0.14f * float(height) - 1 &&
              c.clip.bottom() <= 0.65f * float(height) + 1);
      }
      CHECK(std::abs(out.cmds()[0].clip.bottom() - 0.65f * float(height)) < 1);
    }
    CHECK(both.hud.width >= 320);  // a classic status bar, whole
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

TEST(the_middle_of_the_picture_is_found_on_a_small_screen) {
  const cl::PhoneScreen s = cl::phone_screens(1080, 1920).hud;
  const ui::Vec2 off = cl::middle_from(s, 1080, 1920);
  CHECK(std::abs(s.x + (float(s.width) / 2 + off.x) * s.scale - 540) < 0.01);
  CHECK(std::abs(s.y + (float(s.height) / 2 + off.y) * s.scale - 960) < 0.01);
  const cl::PhoneScreen wide = cl::phone_screens(1920, 1080).hud;
  CHECK(wide.width == 1920 && wide.height == 1080 && wide.scale == 1);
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
