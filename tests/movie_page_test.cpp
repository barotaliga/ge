// Title pages, titles, credits, transitions and a film's own fonts (engine/movie).
//
// ge:summary Tests: pages and those shown on them, titles in and out, credits, joins, own fonts
// ge:keywords test movie page title credits transition dissolve wipe font sheet fallback
// ge:skill movie
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "check.hpp"
#include "lab/png.hpp"
#include "movie/film.hpp"
#include "movie/pack.hpp"
#include "movie/practice.hpp"
#include "movie/shots.hpp"
#include "movie/words.hpp"

// The engine's own lighter font (engine/ui/font.cpp), here as a film's.
extern const unsigned char ge_ui_font_medium[];
extern const std::size_t ge_ui_font_medium_size;

namespace {

namespace mv = ge::movie;

bool planned(std::string_view text, mv::Plan& plan, std::string* says = nullptr) {
  mv::Script s;
  std::vector<mv::Problem> problems;
  const bool ok =
      mv::read_script(text, s, problems) && mv::make_plan(s, mv::practice_stage(), plan, problems);
  if (says) *says = mv::problem_text(problems);
  if (!ok && !says) std::printf("%s", mv::problem_text(problems).c_str());
  return ok;
}

int differ(const ge::lab::Picture& a, const ge::lab::Picture& b) {
  int n = 0;
  for (size_t i = 0; i < a.rgba.size(); i += 4) n += a.rgba[i] != b.rgba[i];
  return n;
}

}  // namespace

TEST(those_on_a_page_are_as_tall_as_it_says) {
  mv::Plan p;
  CHECK(
      planned("picture 2.39\nactor r figure guard at 5 5 5\npage \"a\" over gold\n"
              "  r shown at 0.75 0.4 size 0.5 turned 90 turning 10\n  wait 3\n",
              p));
  const mv::Moment m = mv::moment_at(p, 1);
  CHECK(m.page && m.actors.size() == 1 && m.camera == -1 && m.eyes == -1);
  const mv::ActorMoment& a = m.actors[0];
  // Seen in a 16:9 window whose bars leave 2.39: shares of what is left.
  const double half = std::tan(m.pose.fov_y / 2) * a.pos.z, tall = 52 * 1.1;
  const double left = (16.0 / 9) / 2.39;
  CHECK(std::abs(tall / (2 * half * left) - 0.5) < 1e-6);
  CHECK(std::abs((a.pos.y + tall / 2) / (2 * half * left) - 0.1) < 1e-6);
  CHECK(std::abs(a.pos.x / (2 * half * left * 2.39) - 0.25) < 1e-6);
  // Turned 90 it faces the picture's right, +x; a second later 10 degrees on.
  CHECK(std::abs(a.yaw - (90 - 10) * std::acos(-1.0) / 180) < 1e-6);
}

TEST(pages_need_no_map_and_scenes_after_them_find_their_camera) {
  mv::Plan p;
  CHECK(
      planned("page \"a\"\n  title \"One\" for 2\npage \"b\" with dissolve 0.5\n"
              "  title \"Two\" for 2\n",
              p));
  CHECK(p.seconds == 4 && p.pages.size() == 2 && p.joins.size() == 1);
  CHECK(
      planned("map hall\nactor r figure guard at 0 0 0\ncamera c at 9 9 9\ncamera d at 1 9 9\n"
              "scene \"s\"\n  cut to d\n  wait 1\npage \"p\"\n  wait 1\nscene \"t\"\n  wait 1\n",
              p));
  CHECK(mv::moment_at(p, 0.5).camera == 1 && mv::moment_at(p, 1.5).camera == -1);
  CHECK(mv::moment_at(p, 2.5).camera == 1 && !mv::moment_at(p, 2.5).page);
  CHECK(mv::moment_at(p, 1.5).actors.empty() && mv::moment_at(p, 2.5).actors.size() == 1);
}

TEST(someone_only_pages_show_needs_no_place) {
  mv::Plan p;
  CHECK(planned("actor r figure guard\npage \"a\"\n  r shown at 0.5 0.5 size 0.5\n  wait 1\n", p));
  CHECK(mv::moment_at(p, 0.5).actors.size() == 1);
  const std::string map = "map hall\ncamera c at 9 9 9\nactor r figure guard\n";
  CHECK(planned(map + "page \"a\"\n  r shown at 0.5 0.5\n  wait 1\nscene \"s\"\n  wait 1\n", p));
  CHECK(mv::moment_at(p, 0.5).actors.size() == 1 && mv::moment_at(p, 1.5).actors.empty());
  std::string says;
  CHECK(!planned(map + "scene \"s\"\n  r says \"Hello\"\n", p, &says));
  CHECK_MSG(says.find("say where \"r\" is") != says.npos, says);
}

TEST(a_title_comes_stays_and_goes) {
  mv::Plan p;
  CHECK(
      planned("page \"a\"\n  title \"Slowly\" at 0.5 0.5 comes sliding left 1 goes fading 1 "
              "for 4 meanwhile\n  title \"abcdefghij\" comes typing 1 for 4\n",
              p));
  const auto at = [&](double t, size_t i) { return mv::moment_at(p, t).flats[i]; };
  CHECK(at(0, 0).dx == 1 && at(2, 0).dx == 0 && at(2, 0).alpha == 1);
  CHECK(std::abs(at(3.5, 0).alpha - 0.5) < 1e-9 && at(3.5, 0).dx == 0);
  CHECK(std::abs(at(0.5, 1).letters - 0.5) < 1e-9 && at(2, 1).letters == 1);
}

TEST(transitions_run_their_time) {
  mv::Plan p;
  CHECK(
      planned("page \"a\"\n  wait 4\npage \"b\" with black 1\n  wait 4\n"
              "page \"c\" with wipe left 2\n  wait 4\npage \"d\" with flash 1\n  wait 4\n",
              p));
  CHECK(mv::moment_at(p, 3.4).fade == 0 && std::abs(mv::moment_at(p, 3.75).fade - 0.5) < 1e-9);
  CHECK(mv::moment_at(p, 4).fade == 1 && mv::moment_at(p, 4.6).fade == 0);
  const mv::Moment wipe = mv::moment_at(p, 9);
  CHECK(wipe.join.turn == mv::Turn::wipe_left && std::abs(wipe.join.share - 0.5) < 1e-9);
  CHECK(mv::moment_at(p, 10.5).join.turn == mv::Turn::cut);
  CHECK(mv::moment_at(p, 12).white == 1 && mv::moment_at(p, 13).white == 0);
}

TEST(the_next_recording_is_named_ahead) {
  mv::Plan p;
  CHECK(
      planned("demo one round.demo\ndemo two round.demo\nplayer ada \"Ada\"\n"
              "scene \"a\" from one 0 to 2\npage \"b\"\n  wait 2\nscene \"c\" from two 5 to 7\n",
              p));
  const mv::Moment m = mv::moment_at(p, 1);
  CHECK(m.next.index == 1 && m.next.at_s == 5 && std::abs(m.next_in_s - 3) < 1e-9);
  CHECK(!mv::moment_at(p, 5).next.footage);
}

TEST(a_dissolve_and_a_wipe_keep_what_was) {
  mv::Moment m;
  ge::ui::Image held = ge::ui::make_image(64, 36, {1, 1, 1, 1});
  const auto drawn = [&](mv::Turn turn, double share) {
    m.join = {turn, share};
    ge::lab::Picture p = ge::lab::create_picture(64, 36, {0, 0, 0});
    mv::draw_over(m, p, {true, nullptr, &held});
    return p;
  };
  const ge::lab::Picture half = drawn(mv::Turn::dissolve, 0.5);
  CHECK(half.rgba[0] > 60 && half.rgba[0] < 200);
  const ge::lab::Picture wipe = drawn(mv::Turn::wipe_left, 0.5);  // its edge runs to the left
  CHECK(wipe.rgba[size_t(4) * 10] == 255 && wipe.rgba[size_t(4) * 50] == 0);
  const ge::lab::Picture melt = drawn(mv::Turn::melt, 0.6);  // gone from the top, left at the foot
  const size_t foot = melt.rgba.size() - size_t(4) * 10;
  CHECK(melt.rgba[size_t(4) * 10] == 0 && melt.rgba[foot] == 255);
  CHECK(drawn(mv::Turn::melt, 0).rgba[size_t(4) * 10] == 255);
}

TEST(a_still_in_the_middle_of_a_dissolve_shows_both) {
  mv::Plan p;
  CHECK(planned(
      "page \"a\" over white\n  wait 2\npage \"b\" over black with dissolve 1\n  wait 2\n", p));
  ge::lab::Picture out;
  std::string error;
  mv::FilmHooks hooks;
  hooks.draw = [](const mv::Moment&, ge::lab::Picture&, std::string&) { return false; };
  CHECK(mv::still(p, 2.5, hooks, nullptr, 64, 36, out, error));
  CHECK(out.rgba[0] > 60 && out.rgba[0] < 200);
  CHECK(mv::still(p, 3.5, hooks, nullptr, 64, 36, out, error) && out.rgba[0] == 0);
}

TEST(fonts_of_ones_own_with_the_engines_behind) {
  mv::Script s;
  std::vector<mv::Problem> problems;
  CHECK(
      mv::read_script("font sheet letters.png\nfont poster poster.ttf\nfont theirs game\n"
                      "font gone gone.ttf\ntitles font sheet\nsubtitles font poster size 0.08\n"
                      "page \"p\" over picture wall.png\n  title \"A\"\n  picture logo.png\n",
                      s, problems));
  const std::vector<std::string> files = mv::files_of(s);
  CHECK(files.size() == 5 && files[0] == "letters.png" && files[3] == "wall.png");
  const auto read = [](const std::string& f, std::vector<uint8_t>& out) {
    if (f == "letters.png") {
      // A sheet whose every cell is a full block.
      out = ge::lab::encode_png(ge::lab::create_picture(128, 128, {255, 255, 255}));
      return true;
    }
    if (f != "poster.ttf") return false;
    out.assign(ge_ui_font_medium, ge_ui_font_medium + ge_ui_font_medium_size);
    return true;
  };
  mv::Art art;
  art.load(s, read, {});
  CHECK(art.missing().size() == 4);  // `theirs`, `gone`, the wall and the logo
  const mv::Letters sheet = art.letters("sheet"), engine;
  CHECK(sheet.advance("AAAA", 32) == 128 && engine.advance("AAAA", 32) < 100);
  // The sheet has no such letter: the engine's stands in for it alone.
  CHECK(std::abs(sheet.advance("A\xc3\xa5", 32) - 32 - engine.advance("\xc3\xa5", 32)) < 1e-3);
  CHECK(art.letters("poster").advance("Hello", 40) != engine.advance("Hello", 40));
}

TEST(credits_roll_through) {
  mv::Plan p;
  CHECK(
      planned("page \"p\"\n  credits over 10\n    \"Directed by\" \"Rook\"\n    \"\"\n"
              "    \"The end\"\n  end\n",
              p));
  CHECK(p.seconds == 10 && p.blocks[0].what->rows.size() == 3);
  const ge::lab::Picture black = ge::lab::create_picture(320, 180, {0, 0, 0});
  const auto lit = [&](double t) {
    ge::lab::Picture pic = black;
    mv::draw_over(mv::moment_at(p, t), pic);
    return differ(pic, black);
  };
  CHECK(lit(0) == 0 && lit(5) > 100 && lit(9.99) == 0);
}

TEST(what_does_not_read_says_what_may) {
  const auto says = [](std::string_view text) {
    mv::Plan p;
    std::string s;
    CHECK(!planned(text, p, &s));
    return s;
  };
  CHECK(says("page \"p\" over mauve\n  wait 1\n").find("gold") != std::string::npos);
  CHECK(says("page \"p\"\n  title \"A\" font nope\n").find("typewriter") != std::string::npos);
  CHECK(says("page \"p\" with a kiss\n  wait 1\n").find("dissolve") != std::string::npos);
  CHECK(says("page \"p\"\n").find("takes any time") != std::string::npos);
  CHECK(says("map hall\nactor r figure guard at 0 0 0\ncamera c at 9 9 9\nscene \"s\"\n"
             "  r shown at 0.5 0.5\n")
            .find("only a page") != std::string::npos);
  CHECK(says("page \"p\"\n  credits\n  wait 2\n").find("in quotes") != std::string::npos);
}

TEST(the_practice_pages_play_and_save) {
  mv::Plan p;
  std::string says;
  CHECK(planned(mv::practice_pages(), p, &says));
  CHECK(says.empty());
  int drawn = 0;
  mv::FilmHooks hooks;
  hooks.draw = [&](const mv::Moment& m, ge::lab::Picture& pic, std::string&) {
    CHECK(!m.page || !m.actors.empty());  // an empty page is not the game's to draw
    drawn++;
    pic = ge::lab::create_picture(pic.width, pic.height, {40, 90, 40});
    return true;
  };
  mv::FilmOptions o;
  o.kind = mv::FilmKind::editor;
  o.width = 160, o.height = 90, o.fps = 10;
  mv::SaveFilm film;
  std::string error;
  CHECK(film.open(p, o, hooks, error));
  while (!film.finished()) CHECK(film.next(error));
  CHECK(film.close(error) && drawn > 60 && film.memory().size() > 1000);
}
