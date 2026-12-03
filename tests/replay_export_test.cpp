// The replay export (engine/replay/export.hpp) over a sample game's writer: a replay file gives a
// demo a player, or the one player asked for by name in any case or by number; a file of several
// levels and a series' entries each give their own set, named by place, map and player; the
// game's other format is picked by its extension and its approximations are passed on; names are
// made of safe characters and never shared; a level or a view that fails alone is left out and
// said, and the rest still exports; a player in no level, a file no linked game takes and bytes
// that are neither a replay file nor a series are refused with the reason.
//
// ge:summary Tests: replay export's cut by entry, level and player, its names, skips and refusals
// ge:keywords test replay-export export_demos export_name export_word series level player
// ge:skill replay testing
#include <string>
#include <vector>

#include "check.hpp"
#include "replay/export.hpp"
#include "replay_sample_format.hpp"

namespace gr = ge::replay;

namespace {

const gr::DemoFormat kFormats[] = {sample::kFormat};

gr::ExportAsk ask(std::string stem = "demo", std::string player = "", std::string extension = "",
                  bool plan = false) {
  gr::ExportAsk a;
  a.stem = std::move(stem);
  a.player = std::move(player);
  a.extension = std::move(extension);
  a.plan = plan;
  return a;
}

std::string text(const gr::ExportFile& f) { return {f.bytes.begin(), f.bytes.end()}; }

}  // namespace

TEST(a_replay_file_gives_one_demo_a_player) {
  const std::vector<uint8_t> g = sample::ged("dm2", "Razor,Sly Fox,");
  gr::ExportResult r;
  std::string error;
  CHECK_MSG(gr::export_demos(g, ask("final", "", "", false), kFormats, r, error), error);
  CHECK(r.levels == 1);
  CHECK(r.files.size() == 3);
  CHECK(r.skipped.empty());
  if (r.files.size() != 3) return;
  CHECK(r.files[0].name == "final-dm2-razor.smp");
  CHECK(r.files[1].name == "final-dm2-sly_fox.smp");
  CHECK(r.files[2].name == "final-dm2-player2.smp");
  CHECK(text(r.files[1]) == "dm2 level 0 player 1 as smp");
  CHECK(r.files[1].map == "dm2");
  CHECK(r.files[1].player.name == "Sly Fox");
  CHECK(r.files[0].approximated.empty());
}

TEST(one_player_is_asked_for_by_name_in_any_case_or_by_number) {
  const std::vector<uint8_t> g = sample::ged("dm2", "Razor,Sly Fox,");
  gr::ExportResult r;
  std::string error;
  CHECK_MSG(gr::export_demos(g, ask("f", "sly fox", "", false), kFormats, r, error), error);
  CHECK(r.files.size() == 1);
  if (!r.files.empty()) CHECK(r.files[0].player.id == 1);
  CHECK_MSG(gr::export_demos(g, ask("f", "2", "", false), kFormats, r, error), error);
  CHECK(r.files.size() == 1);
  if (!r.files.empty()) CHECK(r.files[0].name == "f-dm2-player2.smp");
}

TEST(a_file_of_several_levels_gives_a_set_a_level) {
  const std::vector<uint8_t> g = sample::ged("dm2,dm3,dm2", "a,b");
  gr::ExportResult r;
  std::string error;
  CHECK_MSG(gr::export_demos(g, ask("night", "", "", false), kFormats, r, error), error);
  CHECK(r.levels == 3);
  CHECK(r.files.size() == 6);
  if (r.files.size() != 6) return;
  CHECK(r.files[0].name == "night-01-dm2-a.smp");
  CHECK(r.files[3].name == "night-02-dm3-b.smp");
  CHECK(r.files[4].name == "night-03-dm2-a.smp");
  // The game is told the level by its place, since its clock may restart at each.
  CHECK(text(r.files[4]) == "dm2 level 2 player 0 as smp");
  CHECK(r.files[4].level == 2);
}

TEST(a_series_gives_a_set_an_entry_in_play_order) {
  const std::vector<uint8_t> a = sample::ged("dm2", "a,b"), b = sample::ged("dm3,dm4", "a,c");
  std::vector<uint8_t> s;
  gr::series_begin(s, {});
  std::string error;
  CHECK_MSG(gr::series_add(s, "first", a, error), error);
  CHECK_MSG(gr::series_add(s, "second", b, error), error);
  gr::ExportResult r;
  CHECK_MSG(gr::export_demos(s, ask("cf", "", "", false), kFormats, r, error), error);
  CHECK(r.levels == 3);
  CHECK(r.files.size() == 6);
  if (r.files.size() != 6) return;
  CHECK(r.files[0].name == "cf-01-dm2-a.smp");
  CHECK(r.files[0].entry == "first");
  CHECK(r.files[2].name == "cf-02-01-dm3-a.smp");
  CHECK(r.files[5].name == "cf-02-02-dm4-c.smp");
  CHECK(r.files[5].entry == "second");
  // One player: the entries he is not in are said, the rest export.
  CHECK_MSG(gr::export_demos(s, ask("cf", "c", "", false), kFormats, r, error), error);
  CHECK(r.files.size() == 2);
  CHECK(r.skipped.size() == 1);
  if (!r.skipped.empty()) CHECK(r.skipped[0] == "entry 1 (first) on dm2: 'c' is not in it");
}

TEST(another_format_is_picked_by_extension_and_its_approximations_passed_on) {
  const std::vector<uint8_t> g = sample::ged("dm2", "a");
  gr::ExportResult r;
  std::string error;
  CHECK_MSG(gr::export_demos(g, ask("f", "", "solo", false), kFormats, r, error), error);
  CHECK(r.files.size() == 1);
  if (r.files.empty()) return;
  CHECK(r.files[0].name == "f-dm2-a.solo");
  CHECK(text(r.files[0]) == "dm2 level 0 player 0 as solo");
  CHECK(r.files[0].approximated.size() == 1);
  CHECK(!gr::export_demos(g, ask("f", "", "avi", false), kFormats, r, error));
  CHECK(error == "the file: it cannot be written as .avi; its formats: .smp .solo");
}

TEST(a_plan_names_the_files_and_writes_none) {
  const std::vector<uint8_t> g = sample::ged("dm2,broken", "a");
  gr::ExportResult r;
  std::string error;
  CHECK_MSG(gr::export_demos(g, ask("f", "", "", true), kFormats, r, error), error);
  CHECK(r.files.size() == 2);
  for (const gr::ExportFile& f : r.files) CHECK(f.bytes.empty());
  if (r.files.size() == 2) CHECK(r.files[1].name == "f-02-broken-a.smp");
}

TEST(names_are_safe_and_never_shared) {
  CHECK(gr::export_word("  ^1Sly--FOX!! ") == "1sly_fox");
  CHECK(gr::export_word("../../etc") == "etc");
  CHECK(gr::export_word("***").empty());
  CHECK(gr::export_name("m", 0, 0, "maps/DM2.bsp", {4, ""}, "dem") == "m-maps_dm2_bsp-player4.dem");
  CHECK(gr::export_name("m", 3, 12, "", {0, "x"}, "") == "m-03-12-level-x");
  // Two players whose names come out alike.
  const std::vector<uint8_t> g = sample::ged("dm2", "Sly Fox,sly-fox,SLY FOX");
  gr::ExportResult r;
  std::string error;
  CHECK_MSG(gr::export_demos(g, ask("f", "", "", false), kFormats, r, error), error);
  CHECK(r.files.size() == 3);
  if (r.files.size() != 3) return;
  CHECK(r.files[0].name == "f-dm2-sly_fox.smp");
  CHECK(r.files[1].name == "f-dm2-sly_fox-2.smp");
  CHECK(r.files[2].name == "f-dm2-sly_fox-3.smp");
}

TEST(a_view_that_fails_alone_is_left_out_and_the_rest_exports) {
  const std::vector<uint8_t> g = sample::ged("dm2,broken,dm4", "a");
  gr::ExportResult r;
  std::string error;
  CHECK_MSG(gr::export_demos(g, ask("f", "", "", false), kFormats, r, error), error);
  CHECK(r.files.size() == 2);
  CHECK(r.skipped.size() == 1);
  if (!r.skipped.empty())
    CHECK(r.skipped[0] == "the file, level 2 on broken, a: the level's first frame is damaged");
}

TEST(what_cannot_be_exported_at_all_is_refused_with_the_reason) {
  gr::ExportResult r;
  std::string error;
  const std::vector<uint8_t> g = sample::ged("dm2", "a,b");
  CHECK(!gr::export_demos(g, ask("demo", "zed", "", false), kFormats, r, error));
  CHECK(error == "no level holds a player 'zed'; the players are: a b");
  const std::vector<uint8_t> other = sample::ged("dm2", "a", "chess");
  CHECK(!gr::export_demos(other, ask(), kFormats, r, error));
  CHECK(error == "the file: no linked game writes demos for it (its game: 'chess')");
  CHECK(!gr::export_demos(g, ask(), {}, r, error));
  const std::vector<uint8_t> junk = {'n', 'o', 'p', 'e'};
  CHECK(!gr::export_demos(junk, ask(), kFormats, r, error));
  CHECK(error == "neither a replay file (.ged) nor a demo series (.geds)");
  // A series with one entry of another game: that entry is said, the others export.
  std::vector<uint8_t> s;
  gr::series_begin(s, {});
  CHECK_MSG(gr::series_add(s, "ours", g, error), error);
  CHECK_MSG(gr::series_add(s, "theirs", other, error), error);
  CHECK_MSG(gr::export_demos(s, ask(), kFormats, r, error), error);
  CHECK(r.files.size() == 2);
  CHECK(r.skipped.size() == 1);
}
