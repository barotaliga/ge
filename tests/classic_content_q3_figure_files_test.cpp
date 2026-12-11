// A Quake III figure opened from a game's files
// (shooters_edge/classic/content/q3_figure_files.hpp), on the fixture figure
// (q3_figure_fixture.hpp): the names tried, the parts and their levels, the all-or-nothing rule and
// the default figure; a team game's team folders and team figure; an ask as one line.
//
// ge:summary Tests: a Quake III figure's files found, opened whole or not at all, the default
// ge:keywords test q3 q3-figure open_q3_figure open_q3_model skin-file-names default-figure lod
// ge:skill classic morph
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "check.hpp"
#include "morph/tags.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/q3_figure_files.hpp"
#include "shooters_edge/classic/content/q3_figure_fixture.hpp"
#include "shooters_edge/q3/defs/q3_defs.hpp"
#include "vfs/zip.hpp"

namespace {

namespace ct = ge::classic::content;
using Files = std::vector<std::pair<std::string, std::vector<uint8_t>>>;

ct::SearchPath mounted(const Files& files) {
  ct::SearchPath path;
  std::string error;
  CHECK_MSG(ct::add_archive(path, "pak0.pk3", ge::vfs::write_stored_zip(files), error), error);
  return path;
}

void drop(Files& files, const std::string& name) {
  std::erase_if(files, [&](const auto& file) { return file.first == name; });
}

void rename(Files& files, const std::string& from, const std::string& to) {
  for (auto& file : files) {
    if (file.first == from) file.first = to;
  }
}

// A team figure laid out as a mission pack lays one: blue skins for the body in the folder of the
// blue side's default team, the head among the shared heads.
Files team_figure() {
  Files files = ct::q3_figure_fixture("james");
  const std::string body = "models/players/james/", heads = "models/players/heads/james/";
  rename(files, body + "lower_default.skin", body + "Pagans/lower_blue.skin");
  rename(files, body + "upper_default.skin", body + "Pagans/upper_blue.skin");
  rename(files, body + "head.md3", heads + "james.md3");
  rename(files, body + "head_default.skin", heads + "head_blue.skin");
  rename(files, body + "icon_default.tga", heads + "icon_blue.tga");
  return files;
}

TEST(a_parts_files_are_looked_for_in_a_set_order) {
  ct::Q3FigureAsk ask;
  ask.model = "visor";
  ask.skin = "gorre";
  const std::vector<std::string> alone = ct::q3_skin_file_names(ask, "lower");
  CHECK(alone ==
        (std::vector<std::string>{"models/players/visor/lower_gorre_default.skin",
                                  "models/players/visor/lower_gorre.skin",
                                  "models/players/characters/visor/lower_gorre_default.skin",
                                  "models/players/characters/visor/lower_gorre.skin"}));
  // A team game ends a name in the side's colour, with the skin's name or without it.
  ask.side = ct::Q3Side::blue;
  const std::vector<std::string> sided = ct::q3_skin_file_names(ask, "upper");
  CHECK(sided.size() == 4 && sided[0] == "models/players/visor/upper_gorre_blue.skin" &&
        sided[1] == "models/players/visor/upper_blue.skin");

  // The head is the body's unless another is asked for; a plain name is looked for beside a
  // body, then among the shared heads.
  ask.side = ct::Q3Side::none;
  ask.head_skin = "blue";
  const std::vector<std::string> own = ct::q3_head_file_names(ask, "head", "skin");
  CHECK(own == (std::vector<std::string>{"models/players/visor/blue/head_default.skin",
                                         "models/players/visor/head_blue.skin",
                                         "models/players/heads/visor/blue/head_default.skin",
                                         "models/players/heads/visor/head_blue.skin"}));
  // A starred name is a shared head and nothing else.
  ask.head_model = "*doom";
  ask.side = ct::Q3Side::red;
  const std::vector<std::string> shared = ct::q3_head_file_names(ask, "icon", "tga");
  CHECK(shared == (std::vector<std::string>{"models/players/heads/doom/blue/icon_red.tga",
                                            "models/players/heads/doom/icon_red.tga"}));
}

TEST(a_team_game_looks_in_the_teams_own_folder_first) {
  ct::Q3FigureAsk ask;
  ask.model = "james";
  ask.side = ct::Q3Side::red;
  ask.team = "Stroggs";
  const std::vector<std::string> body = ct::q3_skin_file_names(ask, "lower");
  CHECK(body.size() == 8);
  CHECK(std::vector<std::string>(body.begin(), body.begin() + 4) ==
        (std::vector<std::string>{"models/players/james/Stroggs/lower_default_red.skin",
                                  "models/players/james/Stroggs/lower_red.skin",
                                  "models/players/james/lower_default_red.skin",
                                  "models/players/james/lower_red.skin"}));
  CHECK(body[4] == "models/players/characters/james/Stroggs/lower_default_red.skin");
  ask.head_model = "*james";
  const std::vector<std::string> head = ct::q3_head_file_names(ask, "head", "skin");
  CHECK(head ==
        (std::vector<std::string>{"models/players/heads/james/default/Stroggs/head_red.skin",
                                  "models/players/heads/james/Stroggs/head_red.skin",
                                  "models/players/heads/james/default/head_red.skin",
                                  "models/players/heads/james/head_red.skin"}));
}

TEST(a_team_whose_folder_lacks_a_skin_is_dressed_as_its_sides_default_team) {
  Files files = ct::q3_figure_fixture("sarge");
  const Files james = team_figure();
  files.insert(files.end(), james.begin(), james.end());
  const ct::SearchPath path = mounted(files);
  ct::Q3FigureAsk ask;
  ask.model = "james";
  ask.head_model = "*james";
  ask.side = ct::Q3Side::blue;
  ask.team = "Crusaders";
  ct::Q3FigureFiles figure;
  std::string error;
  bool stood_in = true;
  CHECK_MSG(ct::open_q3_figure_or_default(path, ask, figure, &stood_in, error), error);
  CHECK(!stood_in);
  CHECK(figure.icon == "models/players/heads/james/icon_blue.tga");

  // A figure the files lack, in a team game: the team figure stands in, in the skin asked for.
  ask.model = "visor";
  ask.head_model = "visor";
  CHECK_MSG(ct::open_q3_figure_or_default(path, ask, figure, &stood_in, error), error);
  CHECK(stood_in);
  CHECK(figure.legs_skin.pairs[0].material == "models/players/james/legs.tga");
  // Every figure for itself, sarge stands in.
  ask.side = ct::Q3Side::none;
  ask.team.clear();
  CHECK_MSG(ct::open_q3_figure_or_default(path, ask, figure, &stood_in, error), error);
  CHECK(stood_in);
  CHECK(figure.legs_skin.pairs[0].material == "models/players/sarge/legs.tga");
}

TEST(a_figure_ask_reads_back_from_its_line) {
  ct::Q3FigureAsk ask;
  CHECK(ct::q3_figure_key(ask) == "sarge/default");
  ask.model = "james";
  ask.skin = "default";
  ask.head_model = "*james";
  ask.side = ct::Q3Side::blue;
  ask.team = "Pagans";
  const std::string key = ct::q3_figure_key(ask);
  CHECK(key == "james/default|*james/default|blue|Pagans");
  const ct::Q3FigureAsk back = ct::q3_figure_ask_of(key);
  CHECK(back.model == "james" && back.skin == "default" && back.head_model == "*james" &&
        back.head_skin == "default" && back.side == ct::Q3Side::blue && back.team == "Pagans");
  // The short line: the head the body's own, in the body's skin.
  const ct::Q3FigureAsk shortened = ct::q3_figure_ask_of("visor/gorre");
  CHECK(shortened.model == "visor" && shortened.skin == "gorre" && shortened.head_model.empty() &&
        shortened.head_skin == "gorre" && shortened.side == ct::Q3Side::none);
  CHECK(ct::q3_figure_key(ct::q3_figure_ask_of("visor")) == "visor/default");
}

TEST(a_figure_opens_whole_from_its_files) {
  const ct::SearchPath files = mounted(ct::q3_figure_fixture("sarge", true));
  ct::Q3FigureFiles figure;
  std::string error;
  CHECK_MSG(ct::open_q3_figure(files, {}, figure, error), error);
  // The legs came with a coarser level, the others at full detail alone.
  CHECK(figure.legs.levels.size() == 2 && figure.torso.levels.size() == 1 &&
        figure.head.levels.size() == 1);
  CHECK(figure.legs.levels[0].frames.size() == size_t(ct::kFixtureLegsFrames));
  CHECK(figure.torso.levels[0].frames.size() == size_t(ct::kFixtureTorsoFrames));
  CHECK(ge::morph::tag_index(figure.legs.levels[0], "tag_torso") == 0);
  CHECK(ge::morph::tag_index(figure.torso.levels[0], "tag_weapon") == 2);
  CHECK(!figure.flag_clips);
  // Each part's skin pairs its one surface with a picture; the tags' lines pair nothing.
  CHECK(figure.legs_skin.pairs.size() == 1 && figure.legs_skin.pairs[0].surface == "l_legs" &&
        figure.legs_skin.pairs[0].material == "models/players/sarge/legs.tga");
  CHECK(figure.torso_skin.pairs.size() == 1 && figure.head_skin.pairs.size() == 1);
  CHECK(figure.icon == "models/players/sarge/icon_default.tga");
  // The table: the legs' clips renumbered to start where the torso's do.
  CHECK(figure.table.clips[ge::classic::kQ3TorsoGesture].first == 12);
  CHECK(figure.table.clips[ge::classic::kQ3LegsWalkCrouched].first == 12);
  CHECK(figure.table.clips[ge::classic::kQ3LegsIdle].count == ct::kFixtureClipFrames);
}

TEST(a_figure_missing_a_file_is_not_opened_and_the_default_stands_in) {
  Files other = ct::q3_figure_fixture("visor");
  Files all = ct::q3_figure_fixture("sarge");
  for (const char* gone :
       {"models/players/visor/upper.md3", "models/players/visor/lower_default.skin",
        "models/players/visor/animation.cfg", "models/players/visor/icon_default.tga"}) {
    Files holed = other;
    drop(holed, gone);
    Files both = all;
    both.insert(both.end(), holed.begin(), holed.end());
    const ct::SearchPath files = mounted(both);
    ct::Q3FigureAsk ask;
    ask.model = "visor";
    ct::Q3FigureFiles figure;
    std::string error;
    CHECK_MSG(!ct::open_q3_figure(files, ask, figure, error), gone);
    CHECK(!error.empty());
    bool stood_in = false;
    CHECK_MSG(ct::open_q3_figure_or_default(files, ask, figure, &stood_in, error), error);
    CHECK(stood_in);
    CHECK(figure.legs_skin.pairs[0].material == "models/players/sarge/legs.tga");
  }
  // Whole, it opens as asked.
  Files both = all;
  both.insert(both.end(), other.begin(), other.end());
  const ct::SearchPath files = mounted(both);
  ct::Q3FigureAsk ask;
  ask.model = "visor";
  ct::Q3FigureFiles figure;
  std::string error;
  bool stood_in = true;
  CHECK_MSG(ct::open_q3_figure_or_default(files, ask, figure, &stood_in, error), error);
  CHECK(!stood_in);
  CHECK(figure.legs_skin.pairs[0].material == "models/players/visor/legs.tga");
  // With no default either, the refusal says both.
  const ct::SearchPath bare = mounted({{"readme.txt", {'x'}}});
  CHECK(!ct::open_q3_figure_or_default(bare, ask, figure, &stood_in, error));
  CHECK(error.find("visor") != std::string::npos && error.find("sarge") != std::string::npos);
}

TEST(a_model_opens_with_the_coarser_levels_the_files_hold_in_a_row) {
  Files files = ct::q3_figure_fixture("sarge", true);
  // A second coarser level with the first missing is not reached.
  Files gapped = files;
  for (const auto& file : files) {
    if (file.first == "models/players/sarge/lower_1.md3") {
      gapped.emplace_back("models/players/sarge/upper_2.md3", file.second);
    }
  }
  const ct::SearchPath path = mounted(gapped);
  ct::Q3Model model;
  std::string error;
  CHECK(ct::open_q3_model(path, "models/players/sarge/lower.md3", model, error));
  CHECK(model.levels.size() == 2);
  CHECK(ct::open_q3_model(path, "models/players/sarge/upper.md3", model, error));
  CHECK(model.levels.size() == 1);
  CHECK(!ct::open_q3_model(path, "models/players/sarge/none.md3", model, error));
  CHECK(error.empty() && model.levels.empty());
}

}  // namespace
