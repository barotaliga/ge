// engine/hub/settings_preview.hpp: whose game and which map the Settings page shows, the viewer
// kept aside with its words, the picture that stands in, and the rows alone for a game that draws
// none.
//
// ge:summary Test: the Settings page's live preview, its game and map, its viewer, its fallbacks
// ge:keywords test hub settings-page preview preview_map viewer template
// ge:skill net testing
#include "hub/settings_preview.hpp"

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "check.hpp"
#include "hub/api.hpp"
#include "hub/archive.hpp"
#include "hub/content.hpp"
#include "hub/picture_buttons.hpp"
#include "hub/settings_page.hpp"
#include "temp_dir.hpp"
#include "vfs/pak.hpp"

namespace fs = std::filesystem;
using namespace ge::hub;

namespace {

bool has(const std::string& s, std::string_view part) { return s.find(part) != std::string::npos; }

HubSpec spec() {
  HubSpec s;
  s.game = "Test Game";
  s.id = "test_game";
  HubSetting size;
  size.name = "size", size.label = "Size", size.value = "1";
  s.page_settings = {size};
  s.preview_map = [](std::string_view, std::string_view) { return "yard"; };
  return s;
}

}  // namespace

TEST(the_map_is_the_one_the_visitor_came_from_or_the_games_own) {
  const Site site;
  CHECK(preview_of(spec(), site, "/settings").map == "yard");
  CHECK(preview_of(spec(), site, "/settings?map=dm3").map == "dm3");
  CHECK(preview_of(spec(), site, "/settings?map=../dm3").map == "yard");
  HubSpec none = spec();
  none.preview_map = nullptr;
  CHECK(preview_of(none, site, "/settings?map=dm3").map.empty());
}

TEST(a_picture_links_the_settings_with_its_game_and_map) {
  CHECK(has(picture_tools(spec(), "", false, "", "two", "dm3"), "/settings?game=two&amp;map=dm3"));
  CHECK(has(picture_tools(spec(), "", false, "", "", "dm3"), "/settings?map=dm3"));
}

TEST(a_page_with_nothing_to_show_is_its_rows_alone) {
  Answer a;
  CHECK(settings_answer(spec(), "/settings", a));
  CHECK(!has(a.body, "id=\"preview\"") && has(a.body, "<div class=\"rows\">"));
  CHECK(has(a.body, "var gePreview"));  // what the rows call is there all the same
}

TEST(the_viewer_waits_aside_with_the_map_s_own_pack) {
  const fs::path dir = fs::temp_directory_path() / "ge-hub-settings-preview";
  ge::test::clear_dir(dir);
  Archive archive;
  std::string error;
  CHECK(archive_open(archive, (dir / "archive").string(), error));
  Site site;
  site.archive = &archive;
  site.viewer_dir = (dir / "viewer").string();
  fs::create_directories(site.viewer_dir);
  std::ofstream(fs::path(site.viewer_dir) / "test_game_viewer.js") << "// the viewer\n";
  const std::vector<uint8_t> map = {'B', 'S', 'P'};
  std::vector<uint8_t> pak;
  CHECK(ge::vfs::write_pak({{"maps/tower.bsp", map}, {"maps/yard.bsp", map}, {"gfx/bar.lmp", {1}}},
                           &pak, &error));
  std::ofstream(fs::path(site.viewer_dir) / "pak0.pak", std::ios::binary)
      .write(reinterpret_cast<const char*>(pak.data()), static_cast<std::streamsize>(pak.size()));
  HubSpec s = spec();
  s.map_files = [](std::string_view m, const ge::vfs::SearchPath&, std::vector<std::string>& names,
                   std::string&) {
    names = {"maps/" + std::string(m) + ".bsp"};
    return true;
  };
  Answer a;
  ContentPack pack;
  CHECK(settings_answer(s, "/settings?map=tower", a, site));
  CHECK_MSG(map_content(site, s, "tower", pack, error), error);
  const std::string words =
      "\"--preview\",\"--map=tower\",\"--pack=/" + content_path(pack.sha) + "\"";
  CHECK(has(a.body, words));
  CHECK(a.body.find("<template>") < a.body.find(words));  // nothing starts by itself
  CHECK(settings_answer(s, "/settings?map=elsewhere", a, site));
  CHECK(has(a.body, "--map=yard"));  // a map this hub has not got: the game's own
  // A game that names the preview's files has a pack of their own made; the match's stays.
  s.preview_files = [](std::string_view m, const ge::vfs::SearchPath&,
                       std::vector<std::string>& names, std::string&) {
    names = {"maps/" + std::string(m) + ".bsp", "gfx/bar.lmp"};
    return true;
  };
  ContentPack less, match;
  CHECK_MSG(map_content(site, s, "tower", less, error, "", PackUse::preview), error);
  CHECK(map_content(site, s, "tower", match, error) && match.sha == pack.sha);
  CHECK(less.sha != pack.sha && settings_answer(s, "/settings?map=tower", a, site));
  CHECK(has(a.body, "--pack=/" + content_path(less.sha)));
  ge::test::clear_dir(dir);
}
