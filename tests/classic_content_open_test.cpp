// The open calls every shooter game shares (games/shooters_edge/classic/content/open.hpp), with no
// game's adapter: a map's info read off a fixture map by the content row's folder, a missing one
// refused with the player's next step; a model read by its kind (a vertex model with a picture
// standing in for its skin, a sprite, a brush model), a missing one false with no reason and an
// unknown kind named; a sound under the row's sound folder; a config never climbing out of the
// files; a map's place names; the same files opened under another game's content row read alike;
// and a full-colour picture read by the kind its name ends in out of a zip (a TGA, the JPEG
// standing behind a TGA's name, a PCX through its own palette), with a third-family model's skin
// read so.
//
// ge:summary Tests the shared open calls: map info, models by kind, sounds, configs, place names
// ge:keywords test shooter content open_model open_sound map_info find_config open_locations
// ge:keywords stand_in replacement-skin mixed-files open_picture tga jpg pcx md3
// ge:skill shooter testing
#include <string>
#include <vector>

#include "assets/image.hpp"
#include "assets/pcx.hpp"
#include "assets/tga.hpp"
#include "audio/wav.hpp"
#include "brush/write.hpp"
#include "check.hpp"
#include "golden.hpp"
#include "morph/write.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "vfs/pak.hpp"
#include "vfs/search.hpp"
#include "vfs/zip.hpp"

namespace ct = ge::classic::content;

namespace {

std::vector<uint8_t> bytes_of(const std::string& s) { return {s.begin(), s.end()}; }

// One pack holding a map, a model with a skin's stand-in, a sprite, a sound, a config and a loc.
ct::SearchPath make_files(const ge::assets::Image& skin0) {
  std::string error;
  std::vector<uint8_t> bsp, pak;
  CHECK_MSG(ge::brush::write_bsp(ge::brush::sample_fixture(), ge::brush::Family::v29, &bsp, &error),
            error);
  const std::vector<float> tone(96, 0.25f);
  CHECK(ge::vfs::write_pak(
      {{"maps/room.bsp", bsp},
       {"progs/armor.mdl", ge::morph::write_model(ge::morph::sample_model())},
       {"progs/armor.mdl_0.tga", ge::assets::encode_tga(skin0, true)},
       {"progs/s_bubble.spr", ge::morph::write_sprite(ge::morph::sample_sprite())},
       {"progs/odd.md9", {1, 2, 3}},
       {"sound/misc/tone.wav", ge::audio::wav_bytes(tone)},
       {"autoexec.cfg", bytes_of("echo hi\n")},
       {"locs/room.loc", bytes_of("0 0 0 hall\n")},
       {"maps/room.ent", bytes_of("{\n\"classname\" \"worldspawn\"\n}\n")},
       {"maps/tiny.ent", bytes_of("x")},
       {"maps/broken.ent", bytes_of("{ \"classname\"")}},
      &pak, &error));
  ct::SearchPath files;
  CHECK_MSG(ct::add_archive(files, "pak0.pak", std::move(pak), error), error);
  return files;
}

ge::assets::Image skin() {
  ge::assets::Image img{8, 4, std::vector<uint8_t>(size_t{8} * 4 * 4, 200)};
  img.rgba[3] = 0;
  return img;
}

}  // namespace

TEST(a_maps_info_is_read_by_the_content_rows_folder) {
  const ct::SearchPath files = make_files(skin());
  ct::MapInfo info;
  std::string error;
  CHECK_MSG(ct::map_info(files, ge::classic::content::q1_profile(), "room", info, error), error);
  CHECK(info.name == "room" && info.title == ge::brush::sample_fixture().message);
  CHECK(info.family == ge::brush::Family::v29 && info.textures > 0);
  CHECK(!ct::map_info(files, ge::classic::content::q1_profile(), "nowhere", info, error));
  CHECK(error.find("maps/nowhere.bsp") != std::string::npos);
  CHECK(error.find("Type \"maps\"") != std::string::npos);  // a player's next step
}

TEST(a_model_is_read_by_its_kind) {
  const ge::assets::Image skin0 = skin();
  const ct::SearchPath files = make_files(skin0);
  ct::OpenedModel m;
  std::string error;
  CHECK_MSG(ct::open_model(files, "progs/armor.mdl", m, error), error);
  CHECK(m.form == ct::ModelForm::morph && !m.skins.empty());
  CHECK(m.skins[0].width == 8 && m.skins[0].rgba == skin0.rgba);  // the stand-in, alpha kept
  CHECK_MSG(ct::open_model(files, "progs/s_bubble.spr", m, error), error);
  CHECK(m.form == ct::ModelForm::sprite && !m.sprite.frames.empty());
  CHECK_MSG(ct::open_model(files, "maps/room.bsp", m, error), error);
  CHECK(m.form == ct::ModelForm::brush && !m.brush.surfaces.empty());
  CHECK(!ct::open_model(files, "progs/missing.mdl", m, error) && error.empty());
  CHECK(!ct::open_model(files, "progs/odd.md9", m, error) &&
        error.find(".md9") != std::string::npos);
}

TEST(sounds_configs_and_places_are_read_from_the_files) {
  const ct::SearchPath files = make_files(skin());
  ge::audio::Pcm pcm;
  std::string error;
  CHECK_MSG(ct::open_sound(files, ge::classic::content::q1_profile(), "misc/tone.wav", pcm, error),
            error);
  CHECK(!ct::open_sound(files, ge::classic::content::q1_profile(), "misc/none.wav", pcm, error) &&
        error.empty());
  std::string text;
  CHECK(ct::find_config(files, "autoexec.cfg", text) && text == "echo hi\n");
  CHECK(!ct::find_config(files, "../autoexec.cfg", text));  // never out of the files
  CHECK(!ct::find_config(files, "", text));
  ge::classic::Locs locs;
  CHECK(ct::open_locations(files, "room", locs));
  CHECK(locs.points.size() == 1 && locs.points[0].name == "hall" && locs.from == "locs/room.loc");
  ge::classic::Locs none;
  CHECK(!ct::open_locations(files, "nowhere", none));
  // An entity file: the first of the list the files hold; one too small or broken stops there.
  std::string ents, said;
  std::vector<ge::brush::Entity> parsed;
  const std::string first[] = {"maps/alt/room.ent", "maps/room.ent"};
  CHECK(ct::open_entity_file(files, first, ents, parsed, said));
  CHECK(parsed.size() == 1 && said == "Loaded entity string from maps/room.ent");
  const std::string tiny[] = {"maps/tiny.ent", "maps/room.ent"};
  CHECK(!ct::open_entity_file(files, tiny, ents, parsed, said));
  CHECK_MSG(said == "Couldn't load entity string from maps/tiny.ent: File too small", said);
  const std::string broken[] = {"maps/broken.ent"};
  CHECK(!ct::open_entity_file(files, broken, ents, parsed, said) &&
        said.starts_with("Couldn't load entity string from maps/broken.ent: "));
  const std::string missing[] = {"maps/none.ent", "../maps/room.ent"};
  CHECK(!ct::open_entity_file(files, missing, ents, parsed, said) && said.empty());
}

TEST(every_games_content_row_reads_the_same_files) {
  // A map and a sound in one game's folders open under any row whose folders name them alike.
  const ct::SearchPath files = make_files(skin());
  for (const ge::classic::content::Profile& row : ge::classic::content::kProfiles) {
    if (row.maps.dir != "maps/" || row.sounds.dir != "sound/") continue;
    ct::MapInfo info;
    std::string error;
    CHECK_MSG(ct::map_info(files, row, "room", info, error), std::string(row.base_dir) + error);
    ge::audio::Pcm pcm;
    CHECK_MSG(ct::open_sound(files, row, "misc/tone.wav", pcm, error), error);
  }
}

namespace {

// The JPEG the reader's golden holds under `name` (tests/golden/brush_jpeg.txt): the file's bytes.
std::vector<uint8_t> golden_jpeg(const char* name) {
  for (const auto& row : ge::test::golden_words("tests/golden/brush_jpeg.txt")) {
    if (row[0] != name) continue;
    const std::string raw = ge::test::unhex(row[1]);
    return {raw.begin(), raw.end()};
  }
  CHECK_MSG(false, std::string("no golden row ") + name);
  return {};
}

// A zip as a full-colour game's packs are: pictures under the names its maps and models use.
ct::SearchPath make_picture_files() {
  const std::vector<uint8_t> jpeg = golden_jpeg("full_chroma");  // 8 by 8
  ge::assets::Image wall{8, 4, std::vector<uint8_t>(size_t{8} * 4 * 4, 90)};
  wall.rgba[3] = 17;  // its alpha is kept
  ge::assets::IndexedImage pal{2, 2, {0, 1, 2, 3}, std::vector<uint8_t>(768, 0)};
  pal.palette[3] = 250;  // index 1 is red
  ge::morph::Model box = ge::morph::sample_model();
  box.skins.clear();
  box.skin_paths = {"models/box/skin.tga"};
  ct::SearchPath files;
  std::string error;
  CHECK_MSG(ct::add_archive(files, "pak0.pk3",
                            ge::vfs::write_stored_zip(
                                {{"textures/a/wall.tga", ge::assets::encode_tga(wall, true)},
                                 {"textures/a/floor.jpg", jpeg},
                                 {"textures/a/both.tga", ge::assets::encode_tga(wall)},
                                 {"textures/a/both.jpg", jpeg},
                                 {"textures/a/bad.tga", bytes_of("not a picture")},
                                 {"textures/a/bad.jpg", jpeg},
                                 {"textures/a/worse.tga", bytes_of("not a picture")},
                                 {"textures/a/old.bmp", bytes_of("BM")},
                                 {"gfx/pal.pcx", ge::assets::encode_pcx(pal)},
                                 {"models/box/box.md3", ge::morph::write_model3(box)},
                                 {"models/box/skin.jpg", jpeg}}),
                            error),
            error);
  return files;
}

}  // namespace

TEST(a_full_colour_picture_is_read_by_the_kind_its_name_ends_in) {
  const ct::SearchPath files = make_picture_files();
  std::string found, why;
  // A TGA by its own name, in any letter case, and by the name with no ending.
  auto img = ct::open_picture(files, "textures/a/wall.tga", &found, &why);
  CHECK_MSG(img.has_value(), why);
  CHECK(img && img->width == 8 && img->height == 4 && img->rgba[0] == 90 && img->rgba[3] == 17);
  CHECK(found == "textures/a/wall.tga");
  CHECK(ct::open_picture(files, "TEXTURES/A/Wall.TGA").has_value());
  img = ct::open_picture(files, "textures/a/wall", &found);
  CHECK(img.has_value() && found == "textures/a/wall.tga");
  // A name ending .tga whose pack keeps a JPEG: the JPEG, opaque, at its own size.
  img = ct::open_picture(files, "textures/a/floor.tga", &found, &why);
  CHECK_MSG(img.has_value(), why);
  CHECK(img && img->width == 8 && img->height == 8 && img->rgba[3] == 255);
  CHECK(found == "textures/a/floor.jpg");
  const auto direct = ct::open_picture(files, "textures/a/floor.jpg");
  CHECK(direct.has_value() && img.has_value() && direct->rgba == img->rgba);
  // Both kept: the TGA. A TGA that does not read: the JPEG behind it.
  img = ct::open_picture(files, "textures/a/both.tga", &found);
  CHECK(img.has_value() && found == "textures/a/both.tga" && img->height == 4);
  img = ct::open_picture(files, "textures/a/bad.tga", &found);
  CHECK(img.has_value() && found == "textures/a/bad.jpg");
  // A JPEG's name never falls back to a TGA.
  CHECK(!ct::open_picture(files, "textures/a/wall.jpg", &found, &why).has_value() && why.empty());
  // A PCX through its own palette.
  img = ct::open_picture(files, "gfx/pal.pcx", &found, &why);
  CHECK_MSG(img.has_value(), why);
  CHECK(img && img->width == 2 && img->rgba[4] == 250 && img->rgba[5] == 0 && img->rgba[7] == 255);
  // Nothing there: no reason. There and unread, or of a kind not read: which file and why.
  CHECK(!ct::open_picture(files, "textures/a/none.tga", &found, &why).has_value() && why.empty());
  CHECK(!ct::open_picture(files, "textures/a/worse.tga", &found, &why).has_value());
  CHECK_MSG(why.starts_with("textures/a/worse.tga did not read: "), why);
  CHECK(!ct::open_picture(files, "textures/a/old.bmp", &found, &why).has_value());
  CHECK_MSG(why.find(".bmp") != std::string::npos, why);
}

TEST(a_third_family_models_skin_is_its_full_colour_picture) {
  const ct::SearchPath files = make_picture_files();
  ct::OpenedModel m;
  std::string error;
  CHECK_MSG(ct::open_model(files, "models/box/box.md3", m, error), error);
  CHECK(m.form == ct::ModelForm::morph && !m.morph.frames.empty());
  // Named .tga by the model, kept as a JPEG by the pack.
  CHECK(m.skins.size() == 1 && m.skins[0].width == 8 && m.skins[0].height == 8);
  // Quake III Arena's row finds a map and a sound like any other row.
  const ct::Profile* q3 = ct::find_profile("q3");
  CHECK(q3 != nullptr && q3->maps.dir == "maps/" && q3->sounds.dir == "sound/");
}

// Quake III Arena's own boxes keep in their picture's alpha where chrome shows under the paint:
// drawn alone the paint is whole. A model of another folder keeps its picture's holes.
TEST(a_third_family_games_own_model_is_painted_whole) {
  ge::morph::Model box = ge::morph::sample_model();
  box.skins.clear();
  box.skin_paths = {"models/box/skin.tga"};
  ge::assets::Image skin{4, 4, std::vector<uint8_t>(size_t{4} * 4 * 4, 90)};
  skin.rgba[3] = 17;
  for (const bool own : {true, false}) {
    ct::SearchPath files;
    std::string error;
    const std::string folder = own ? "baseq3" : "id1";
    CHECK_MSG(
        ge::vfs::add_archive(&files.vfs, "/" + folder + "/pak0.pk3",
                             ge::vfs::write_stored_zip(
                                 {{"models/box/box.md3", ge::morph::write_model3(box)},
                                  {"models/box/skin.tga", ge::assets::encode_tga(skin, true)}}),
                             folder, &error),
        error);
    ct::OpenedModel m;
    CHECK_MSG(ct::open_model(files, "models/box/box.md3", m, error), error);
    CHECK(m.skins.size() == 1 && m.skins[0].rgba[0] == 90);
    CHECK(m.skins[0].rgba[3] == (own ? 255 : 17));
  }
}
