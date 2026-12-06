// engine/render/debug_views.hpp: the seven settings bound, the views cheats and r_speeds not;
// r_speeds prints once a second the frames, the mean frame, the CPU, the GPU's span and the draws,
// at 2 the dearest passes first, and at 0 nothing; the list commands print sorted rows, a word
// keeps the rows that hold it, the total last, and a list a game keeps none of has no command.
//
// ge:summary Tests for the renderer's debug views: the cvars, r_speeds and the list commands
// ge:keywords test debug-views r_showtris r_speeds imagelist modellist asset-lists
// ge:skill testing render
#include <cstdint>
#include <string>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
#include "console/cvar.hpp"
#include "render/debug_views.hpp"

namespace {

namespace gr = ge::render;
namespace cn = ge::console;

gr::FrameStats stats() {
  gr::FrameStats s;
  s.prepare_ms = 0.5;
  s.count = 3;
  s.passes[0] = {"shadows", 1.0, 0.0, 0.2, 10, 0};
  s.passes[1] = {"world", 4.0, 1.0, 0.3, 40, 2};
  s.passes[2] = {"empty", 0.0, 0.0, 0.1, 0, 0};  // drew nothing
  return s;
}

bool holds(const std::vector<std::string>& lines, std::string_view word) {
  for (const std::string& l : lines)
    if (l.find(word) != std::string::npos) return true;
  return false;
}

}  // namespace

TEST(the_views_are_cheats_and_r_speeds_is_not) {
  cn::Cvars cvars;
  gr::DebugViews v;
  gr::add_debug_view_cvars(cvars, v);
  for (const char* name : {"r_showtris", "r_shownormals", "r_drawworld", "r_nocull",
                           "r_measureoverdraw", "r_showimages"}) {
    const cn::Cvar* c = cvars.find(name);
    CHECK_MSG(c != nullptr && (c->flags & cn::kCheat) != 0, name);
  }
  const cn::Cvar* speeds = cvars.find("r_speeds");
  CHECK(speeds != nullptr && (speeds->flags & cn::kCheat) == 0);
  CHECK(v.draw_world && !v.show_tris);
  CHECK(cvars.set("r_speeds", "2", cn::Source::local) == cn::SetResult::changed);
  CHECK(v.speeds == 2);
  CHECK(cvars.set("r_showtris", "1", cn::Source::local) == cn::SetResult::cheat);
  CHECK(!v.show_tris);
}

TEST(r_speeds_prints_once_a_second_and_names_the_dearest_passes_at_two) {
  cn::Console con;
  std::vector<std::string> said;
  con.set_sink([&said](std::string_view l) { said.emplace_back(l); });
  gr::SpeedsWatch w;
  for (int i = 0; i < 99; ++i) gr::speeds_frame(w, 1, stats(), 0.010, con);
  CHECK(said.empty());  // 0.99 s: not yet
  gr::speeds_frame(w, 1, stats(), 0.010, con);
  CHECK_MSG(said.size() == 1, std::to_string(said.size()));
  CHECK_MSG(
      !said.empty() && said[0].find("100 frames, 10.00 ms each (100 fps)") != std::string::npos,
      said.empty() ? "" : said[0]);
  CHECK(holds(said, "CPU 1.10 ms") && holds(said, "GPU 5.00 ms") && holds(said, "50 draws") &&
        holds(said, "2 dispatches"));
  said.clear();
  for (int i = 0; i < 100; ++i) gr::speeds_frame(w, 2, stats(), 0.010, con);
  CHECK(said.size() == 3);  // the line, world, shadows; the empty pass left out
  CHECK(said.size() > 2 && said[1].find("world: 4.00 ms GPU") != std::string::npos &&
        said[2].find("shadows") != std::string::npos);
  said.clear();
  for (int i = 0; i < 200; ++i) gr::speeds_frame(w, 0, stats(), 0.010, con);
  CHECK(said.empty() && w.frames == 0);
}

TEST(the_lists_print_sorted_rows_filtered_with_the_total_last) {
  cn::Console con;
  std::vector<std::string> said;
  con.set_sink([&said](std::string_view l) { said.emplace_back(l); });
  gr::AssetLists lists;
  lists.images = [] {
    return std::vector<gr::AssetRow>{{"walls/brick", 2048, "32x16 rgba"},
                                     {"sky/clouds", uint64_t{3} * 1024 * 1024, "1024x1024 rgba"},
                                     {"walls/metal", 1024, ""}};
  };
  gr::add_asset_list_commands(con, lists);
  con.execute("imagelist");
  CHECK(said.size() == 4);
  CHECK(said.size() == 4 && said[0].find("sky/clouds") != std::string::npos &&
        said[1].find("walls/brick  32x16 rgba") != std::string::npos);
  CHECK_MSG(said.size() == 4 && said[3] == "3 images, 3.0 MB", said.empty() ? "" : said.back());
  said.clear();
  con.execute("imagelist walls");
  CHECK_MSG(said.size() == 3 && said[2] == "2 images named with walls, 3.0 KB",
            said.empty() ? "" : said.back());
  said.clear();
  con.execute("skinlist");  // no list kept: no command
  CHECK(!holds(said, "skins,"));
}
