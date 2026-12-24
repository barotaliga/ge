// A game's materials from its files (games/shooters_edge/classic/content/materials.hpp): the
// scripts of two zips read in the order the game lists them, so the zip searched first defines a
// material both open with (and the one searched last a material both define further down); a
// picture counted on under a `.tga` name the zip keeps as a JPEG; a material whose picture is in no
// zip refused; a video that plays (its file starts as a video does) and one that does not; a game
// with no script at all.
//
// ge:summary Tests the content layer's material book: listing order, pictures, videos, no script
// ge:keywords test classic content open_materials material_files listing-order has_picture
// ge:keywords has_video shader-scripts
// ge:skill classic brush testing
#include <string>
#include <utility>
#include <vector>

#include "brush/material.hpp"
#include "check.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/materials.hpp"
#include "vfs/zip.hpp"

namespace ct = ge::classic::content;
namespace br = ge::brush;

namespace {

std::vector<uint8_t> bytes_of(const std::string& s) { return {s.begin(), s.end()}; }

const char* const kUnder = R"(
textures/t/twice
{
	{
		map textures/t/wall.tga
	}
}
textures/t/late
{
	{
		map textures/t/wall.tga
	}
}
textures/t/wall
{
	{
		map $lightmap
		rgbGen identity
	}
	{
		map textures/t/wall.tga
		blendFunc GL_DST_COLOR GL_ZERO
		rgbGen identity
	}
}
textures/t/gone
{
	{
		map textures/t/none.tga
	}
}
textures/t/screen
{
	{
		videoMap intro.roq
	}
}
textures/t/dark
{
	{
		videoMap fake.roq
	}
}
)";

const char* const kOver = R"(
textures/t/twice
{
	cull none
	{
		map textures/t/wall.tga
	}
}
textures/t/first
{
	{
		map textures/t/wall.tga
	}
}
textures/t/late
{
	cull none
	{
		map textures/t/wall.tga
	}
}
)";

// Two zips, `over` searched before `under`.
ct::SearchPath make_files() {
  ct::SearchPath files;
  std::string error;
  CHECK_MSG(ct::add_archive(files, "pak0.pk3",
                            ge::vfs::write_stored_zip({{"scripts/under.shader", bytes_of(kUnder)},
                                                       {"textures/t/wall.jpg", bytes_of("j")},
                                                       {"video/intro.roq", {0x84, 0x10, 0, 0}},
                                                       {"video/fake.roq", bytes_of("fake")}}),
                            error),
            error);
  CHECK_MSG(
      ct::add_archive(files, "pak1.pk3",
                      ge::vfs::write_stored_zip({{"scripts/over.shader", bytes_of(kOver)}}), error),
      error);
  return files;
}

}  // namespace

TEST(the_scripts_are_read_in_the_order_the_game_lists_them) {
  const ct::SearchPath files = make_files();
  const ct::MaterialSet set = ct::open_materials(files);
  CHECK(set.scripts == (std::vector<std::string>{"scripts/over.shader", "scripts/under.shader"}));
  CHECK(set.book.files == 2);
  // Both scripts open with it: the script listed first, the zip searched first, defines it.
  const br::Material* twice = set.book.find("textures/t/twice");
  CHECK(twice != nullptr);
  if (twice != nullptr) {
    CHECK_MSG(!twice->refused(), twice->fault);
    CHECK(twice->cull == br::Cull::none);
    CHECK(twice->file == "scripts/over.shader");
  }
  // Both define it further down: there the script listed LAST wins, as the game reads them.
  const br::Material* late = set.book.find("textures/t/late");
  CHECK(late != nullptr);
  if (late != nullptr) {
    CHECK(late->cull != br::Cull::none);
    CHECK(late->file == "scripts/under.shader");
  }
  CHECK(set.book.shadowed == 2);
  CHECK(set.book.find("textures/t/first") != nullptr);
  CHECK(set.book.find("textures/t/nowhere") == nullptr);
}

// Classic remix: another game's files under the played game's. Read as one text the lower pack's
// later definition would win, and its brace left open would hide what follows.
TEST(another_games_scripts_only_add_to_the_played_games) {
  ct::SearchPath files;
  std::string error;
  const std::string guest =
      "textures/t/theirs { { map textures/t/wall.tga } }\n"
      "textures/t/late { cull none { map textures/t/wall.tga } }\n"
      "textures/t/open { { map textures/t/wall.tga }\n";
  CHECK_MSG(ct::add_archive(files, "pak0.pk3",
                            ge::vfs::write_stored_zip({{"scripts/guest.shader", bytes_of(guest)},
                                                       {"textures/t/wall.jpg", bytes_of("j")}}),
                            error),
            error);
  const std::string own =
      "textures/t/first { { map textures/t/wall.tga } }\n"
      "textures/t/late { { map textures/t/wall.tga } }\n"
      "textures/t/sky { surfaceparm sky { map textures/t/wall.tga } }\n";
  CHECK_MSG(
      ct::add_archive(files, "pak1.pk3",
                      ge::vfs::write_stored_zip({{"scripts/own.shader", bytes_of(own)}}), error),
      error);
  CHECK(ct::open_materials(files).book.find("textures/t/sky") == nullptr);  // one text
  files.guest_sources = 1;
  const ct::MaterialSet set = ct::open_materials(files);
  CHECK(set.scripts == (std::vector<std::string>{"scripts/own.shader", "scripts/guest.shader"}));
  CHECK(set.book.files == 2 && set.book.shadowed == 1);
  for (const char* name : {"textures/t/first", "textures/t/late", "textures/t/sky"}) {
    const br::Material* m = set.book.find(name);
    CHECK_MSG(m != nullptr && !m->refused() && m->file == "scripts/own.shader", name);
  }
  const br::Material* theirs = set.book.find("textures/t/theirs");
  CHECK(theirs != nullptr && theirs->file == "scripts/guest.shader");
}

// Two games of one family share script names: each game's own copy is read, by its own rules.
TEST(another_games_script_of_a_name_both_have_is_read_by_its_own_rules) {
  ct::SearchPath files;
  std::string error;
  CHECK_MSG(ct::add_archive(
                files, "pak0.pk3",
                ge::vfs::write_stored_zip(
                    {{"scripts/sky.shader", bytes_of("textures/t/lava { { map $whiteimage } }\n"
                                                     "textures/t/both { cull none\n"
                                                     "{ map $whiteimage } }\n")}}),
                error),
            error);
  CHECK_MSG(
      ct::add_archive(
          files, "pak1.pk3",
          ge::vfs::write_stored_zip(
              {{"scripts/sky.shader", bytes_of("shadow { nofog { map $whiteimage } }\n"
                                               "textures/t/both { { map $whiteimage } }\n")}}),
          error),
      error);
  files.guest_sources = 1;
  br::MaterialOptions own, theirs;
  own.rules = br::MaterialRules::rtcw_multi;
  const ct::MaterialSet set = ct::open_materials(files, own, {}, &theirs);
  CHECK(set.book.files == 2 && set.scripts.size() == 2);
  const br::Material* lava = set.book.find("textures/t/lava");
  CHECK(lava != nullptr && !lava->refused());
  const br::Material* both = set.book.find("textures/t/both");
  CHECK(both != nullptr && both->cull != br::Cull::none);  // the played game's
  const br::Material* shadow = set.book.find("shadow");
  CHECK_MSG(shadow != nullptr && !shadow->refused(), shadow != nullptr ? shadow->fault : "");
  // By the other game's rules the played game's own word is refused.
  const ct::MaterialSet wrong = ct::open_materials(files, theirs);
  const br::Material* refused = wrong.book.find("shadow");
  CHECK(refused != nullptr && refused->refused());
}

TEST(a_script_counts_on_the_pictures_and_videos_the_files_hold) {
  const ct::SearchPath files = make_files();
  const ct::MaterialSet set = ct::open_materials(files);
  // The wall's picture is named .tga and kept as a JPEG: there. Its two stages are one.
  const br::Material* wall = set.book.find("textures/t/wall");
  CHECK(wall != nullptr);
  if (wall != nullptr) {
    CHECK_MSG(!wall->refused(), wall->fault);
    CHECK(wall->passes == 1 && wall->combine == br::Combine::modulate);
    CHECK(wall->stages[0].layers[0].frames[0].name == "textures/t/wall.tga");
    CHECK(wall->stages[0].layers[1].frames[0].kind == br::PictureKind::lightmap);
  }
  // A picture in no zip refuses the material, saying which.
  const br::Material* gone = set.book.find("textures/t/gone");
  CHECK(gone != nullptr);
  if (gone != nullptr) {
    CHECK(gone->refused());
    CHECK(gone->fault.find("textures/t/none.tga") != std::string::npos);
  }
  // A video that starts as one plays; a file that does not leaves its stage with no picture.
  const br::Material* screen = set.book.find("textures/t/screen");
  CHECK(screen != nullptr);
  if (screen != nullptr) {
    CHECK_MSG(!screen->refused(), screen->fault);
    CHECK(screen->drawn() == 1);
    CHECK(screen->stages[0].layers[0].frames[0].kind == br::PictureKind::video);
  }
  const br::Material* dark = set.book.find("textures/t/dark");
  CHECK(dark != nullptr);
  if (dark != nullptr) CHECK(!dark->refused() && dark->drawn() == 0);

  const br::MaterialFiles has = ct::material_files(files);
  CHECK(has.has_picture("textures/t/wall.tga") && has.has_picture("TEXTURES/T/WALL.JPG"));
  CHECK(!has.has_picture("textures/t/wall") && !has.has_picture("textures/t/wall.pcx"));
  CHECK(has.has_video("intro.roq") && has.has_video("video/intro.roq"));
  CHECK(!has.has_video("fake.roq") && !has.has_video("none.roq"));
}

TEST(a_game_with_no_script_has_an_empty_book) {
  ct::SearchPath files;
  std::string error;
  CHECK_MSG(ct::add_archive(files, "pak0.pk3",
                            ge::vfs::write_stored_zip({{"readme.txt", bytes_of("hi")}}), error),
            error);
  const ct::MaterialSet set = ct::open_materials(files);
  CHECK(set.scripts.empty() && set.book.materials().empty());
  CHECK(set.book.find("textures/t/wall") == nullptr);
}

TEST(each_content_row_names_its_material_rules) {
  const ct::Profile* rtcw = ct::find_profile("rtcw");
  const ct::Profile* q3 = ct::find_profile("q3");
  CHECK(rtcw != nullptr && q3 != nullptr);
  if (rtcw == nullptr || q3 == nullptr) return;
  CHECK(ct::material_rules_of(*rtcw, false) == br::MaterialRules::rtcw_single);
  CHECK(ct::material_rules_of(*rtcw, true) == br::MaterialRules::rtcw_multi);
  CHECK(ct::material_rules_of(*q3, true) == br::MaterialRules::q3);
  CHECK(ct::material_rules_of(ct::q1_profile(), false) == br::MaterialRules::q3);
  // A map's own name says which program's rules: `mp_` after any folder, in any case.
  CHECK(ct::multiplayer_map("mp_beach"));
  CHECK(ct::multiplayer_map("maps/MP_Beach.bsp"));
  CHECK(!ct::multiplayer_map("escape1"));
  CHECK(!ct::multiplayer_map("maps/escape_mp"));
  CHECK(!ct::multiplayer_map("mp"));
  CHECK(ct::material_rules_of_map(*rtcw, "maps/mp_beach.bsp") == br::MaterialRules::rtcw_multi);
  CHECK(ct::material_rules_of_map(*rtcw, "escape1") == br::MaterialRules::rtcw_single);
  CHECK(ct::material_rules_of_map(*q3, "mp_beach") == br::MaterialRules::q3);
}
