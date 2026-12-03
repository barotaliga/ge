// A Quake III figure opened from a game's files
// (shooters_edge/classic/content/q3_figure_files.hpp), on the fixture figure
// (q3_figure_fixture.hpp): the names tried, the parts and their levels, the all-or-nothing rule and
// the default figure.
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
