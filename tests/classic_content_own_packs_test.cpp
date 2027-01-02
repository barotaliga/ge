// A downloaded pack looked through, put in and taken out (games/shooters_edge/classic/content/
// own_packs.hpp) against a small game written here: names told by the game's own pictures, a folder
// round everything taken off, letters under another name, what stays out (programs, settings, names
// that lead out of the folder, pictures that are none), a mod refused; the archives written read
// back by the game's own lookup, nothing overwritten, and only what was put in removed. And the
// letters and status bar pictures of any size fitted to a multiple of the game's (own_art.hpp).
//
// ge:summary Tests a downloaded pack checked, installed and removed, and pictures placed by name
// ge:keywords test own-packs check_pack install_pack remove_pack known_pictures place_of own_art
// ge:keywords unsafe-names charset
// ge:skill classic testing
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

#include "assets/tga.hpp"
#include "audio/flac.hpp"
#include "audio/wav.hpp"
#include "check.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/known_pictures.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/classic/content/own_art.hpp"
#include "shooters_edge/classic/content/own_packs.hpp"
#include "shooters_edge/classic/content/own_pictures.hpp"
#include "shooters_edge/classic/content/sound_files.hpp"
#include "temp_dir.hpp"
#include "vfs/pak.hpp"
#include "vfs/wad.hpp"
#include "vfs/zip.hpp"

namespace ct = ge::classic::content;
namespace fs = std::filesystem;

namespace {

using Bytes = std::vector<uint8_t>;
using Files = std::vector<std::pair<std::string, Bytes>>;

Bytes text(const std::string& s) { return {s.begin(), s.end()}; }
Bytes picture(int w, int h, uint8_t v = 9) {
  return ge::assets::encode_tga({w, h, Bytes(size_t(w) * size_t(h) * 4, v)}, true);
}
Bytes wav(size_t samples) {
  return ge::audio::wav_bytes(std::vector<float>(samples, 0.5f), 1, 11025);
}
void put32(Bytes& b, uint32_t v) {
  for (int i = 0; i < 4; ++i) b.push_back(uint8_t(v >> (8 * i)));
}
Bytes sized(uint32_t w, uint32_t h) {
  Bytes b;
  put32(b, w);
  put32(b, h);
  b.resize(8 + size_t(w) * h);
  return b;
}

void write(const fs::path& p, const Bytes& b) {
  fs::create_directories(p.parent_path());
  std::ofstream f(p, std::ios::binary);
  f.write(reinterpret_cast<const char*>(b.data()), static_cast<std::streamsize>(b.size()));
}
fs::path zip(const fs::path& p, const Files& files) {
  write(p, ge::vfs::write_stored_zip(files));
  return p;
}

// A map holding the one texture `name`, 64 by 64.
Bytes map_with(const std::string& name) {
  Bytes lump;
  put32(lump, 1);
  put32(lump, 8);
  for (size_t i = 0; i < 16; ++i) lump.push_back(i < name.size() ? uint8_t(name[i]) : 0);
  put32(lump, 64);
  put32(lump, 64);
  lump.resize(lump.size() + 16);
  Bytes map;
  put32(map, 29);
  for (uint32_t l = 0; l < 15; ++l) {
    put32(map, l == 2 ? 124 : 0);
    put32(map, l == 2 ? uint32_t(lump.size()) : 0);
  }
  map.insert(map.end(), lump.begin(), lump.end());
  return map;
}

struct Quake {
  fs::path root, keeps;
  ct::SearchPath files;
  const ct::Profile& game = ct::q1_profile();
  explicit Quake(const char* name) : root(fs::temp_directory_path() / name) {
    ge::test::clear_dir(root);
    keeps = root / "id1";
    Bytes wad, pak;
    std::string error;
    CHECK(ge::vfs::write_wad(
        {{"CONCHARS", 'D', Bytes(size_t{128} * 128)}, {"num_0", 'B', sized(24, 24)}}, &wad,
        &error));
    CHECK(ge::vfs::write_pak({{"gfx.wad", wad},
                              {"gfx/conback.lmp", sized(320, 200)},
                              {"maps/dm3.bsp", map_with("*lava1")},
                              {"sound/items/a.wav", wav(3)}},
                             &pak, &error));
    write(keeps / "pak0.pak", pak);
    open();
  }
  ~Quake() { ge::test::clear_dir(root); }
  void open() {
    std::string error;
    files = {};
    CHECK_MSG(ct::open_game_dir(root.string(), "id1", files, error, game), error);
  }
  ct::PackCheck check(const fs::path& source, ct::PackAsk ask = {}) {
    ct::PackCheck c;
    ask.source = source.string();
    why.clear();
    ok = ct::check_pack(files, game, ask, &c, &why);
    return c;
  }
  std::string why;
  bool ok = false;
};

std::string place(const ct::PackCheck& c, const std::string& from) {
  for (const ct::PackEntry& e : c.take)
    if (e.from == from) return e.to + (e.known ? "" : " ?");
  return "";
}

}  // namespace

TEST(a_games_own_pictures_say_where_a_loose_one_belongs) {
  Quake q("ge_own_packs_names");
  const ct::KnownPictures known = ct::known_pictures(q.files, q.game);
  CHECK(known.at("textures/#lava1").width == 64 && known.at("textures/wad/num_0").height == 24);
  CHECK(known.at("gfx/conback").width == 320 && known.contains("textures/charsets/conchars"));
  CHECK(ct::place_of(known, q.game, "num_0.png") == "textures/wad/num_0.png");
  CHECK(ct::place_of(known, q.game, "red/num_0.png") == "textures/wad/num_0.png");
  CHECK(ct::place_of(known, q.game, "conback.tga") == "gfx/conback.tga");
  CHECK(ct::place_of(known, q.game, "#lava1_luma.png") == "textures/#lava1_luma.png");
  CHECK(ct::place_of(known, q.game, "charsets/new.png") == "textures/charsets/new.png");
  CHECK(ct::place_of(known, q.game, "x/env/skyrt.tga") == "env/skyrt.tga");
  CHECK(ct::place_of(known, q.game, "dm3/#lava1.png") == "textures/dm3/#lava1.png");
}

TEST(a_picture_of_either_program_of_a_game_is_the_games) {
  const fs::path root = fs::temp_directory_path() / "ge_own_packs_two_programs";
  ge::test::clear_dir(root);
  zip(root / "main/pak0.pk3",
      {{"gfx/2d/bigchars.tga", picture(4, 4)}, {"gfx/2d/cross.tga", picture(4, 4, 1)}});
  zip(root / "main/sp_pak1.pk3", {{"textures/fort/wall.tga", picture(4, 4, 1)}});
  zip(root / "main/mp_pak0.pk3", {{"textures/beach/sand.tga", picture(4, 4)},
                                  {"textures/fort/wall.tga", picture(4, 4, 2)},
                                  {"gfx/2d/cross.tga", picture(4, 4, 2)},
                                  {"maps/mp_shore.bsp", text("map")}});
  const ct::Profile& game = *ct::find_profile("rtcw");
  ct::SearchPath played, whole;
  std::string error;
  CHECK_MSG(ct::open_game_dir(root.string(), "main", played, error, game), error);
  CHECK(!ct::known_pictures(played, game).contains("textures/beach/sand"));
  CHECK_MSG(ct::open_whole_game(root.string(), "main", whole, error, game), error);
  const ct::KnownPictures known = ct::known_pictures(whole, game);
  CHECK(known.contains("textures/beach/sand") && known.contains("gfx/2d/bigchars"));
  // A picture both programs have is the single player one's.
  CHECK(whole.other_program == 1 && played.other_program == 0);
  for (const char* both : {"textures/fort/wall.tga", "gfx/2d/cross.tga"}) {
    std::vector<uint8_t> store;
    const auto at = ct::find_file(whole, both, store);
    CHECK(Bytes(at.begin(), at.end()) == picture(4, 4, 1));
  }
}

TEST(a_pack_is_looked_through_and_only_the_games_kinds_are_taken) {
  Quake q("ge_own_packs_check");
  const fs::path at = zip(q.root / "dl" / "hud.zip", {{"My HUD/new/num_0.tga", picture(96, 96)},
                                                      {"My HUD/new/conback.tga", picture(640, 400)},
                                                      {"My HUD/new/wall.tga", picture(8, 8)},
                                                      {"My HUD/new/fake.png", text("no picture")},
                                                      {"My HUD/readme.txt", text("hello")},
                                                      {"My HUD/hud.cfg", text("quit")},
                                                      {"My HUD/run.exe", text("MZ")},
                                                      {"../../out.tga", picture(8, 8)},
                                                      {"My HUD/sound/items/a.wav", wav(4)}});
  const ct::PackCheck c = q.check(at);
  CHECK_MSG(q.ok, q.why);
  CHECK(c.take.size() == 4 && c.known == 3);
  CHECK(place(c, "my hud/new/num_0.tga") == "textures/wad/num_0.tga");
  CHECK(place(c, "my hud/new/conback.tga") == "gfx/conback.tga");
  CHECK(place(c, "my hud/new/wall.tga") == "textures/wall.tga ?");
  CHECK(place(c, "my hud/sound/items/a.wav") == "sound/items/a.wav");
  CHECK(c.left.size() == 3);  // the exe, the name leading out, the picture that is none
  CHECK(c.configs.size() == 1 && c.read_first.size() == 1);

  q.check(
      zip(q.root / "dl" / "mod.zip", {{"mod/progs.dat", text("x")}, {"mod/a.tga", picture(8, 8)}}));
  CHECK(!q.ok && q.why.find("it is a mod") != std::string::npos);
  q.check(q.root / "none.zip");
  CHECK(!q.ok);
  write(q.root / "dl" / "pack.7z", text("7z"));
  q.check(q.root / "dl" / "pack.7z");
  CHECK(!q.ok && q.why.find("unpack it") != std::string::npos);
}

TEST(letters_under_any_name_are_told_and_used_when_named) {
  Quake q("ge_own_packs_letters");
  const fs::path at =
      zip(q.root / "sets.zip", {{"red.tga", picture(256, 256)}, {"blue.tga", picture(512, 512)}});
  const ct::PackCheck c = q.check(at);
  CHECK(q.ok && c.known == 0 && c.charsets.size() == 2);
  ct::PackAsk ask;
  ask.letters = true;
  q.check(at, ask);
  CHECK(!q.ok && q.why.find("name one") != std::string::npos);
  ask.charset = "blue";
  const ct::PackCheck b = q.check(at, ask);
  CHECK(q.ok && b.take.size() == 1 && b.known == 1);
  CHECK(place(b, "blue.tga") == "textures/charsets/conchars.tga");
  // A picture by itself, and a place of its own.
  write(q.root / "dot.tga", picture(32, 32));
  ct::PackAsk as;
  as.as = "crosshairs/dot";
  CHECK(place(q.check(q.root / "dot.tga", as), "dot.tga") == "crosshairs/dot.tga");
  as.as = "../dot";
  q.check(q.root / "dot.tga", as);
  CHECK(!q.ok);
}

// Six sides of one name are a sky, not six sets of letters.
TEST(a_sky_is_told_by_its_six_sides) {
  Quake q("ge_own_packs_sky");
  std::vector<std::pair<std::string, Bytes>> sides;
  for (const char* s : {"rt", "bk", "lf", "ft", "up", "dn"})
    sides.emplace_back("Sunset/sunset_" + std::string(s) + ".tga", picture(256, 256));
  const ct::PackCheck c = q.check(zip(q.root / "sky.zip", sides));
  CHECK(q.ok && c.skies == std::vector<std::string>{"sunset"});
  CHECK(c.charsets.empty() && c.known == 6);
  CHECK(place(c, "sunset/sunset_rt.tga") == "env/sunset_rt.tga");
  sides.pop_back();  // five are no sky
  CHECK(q.check(zip(q.root / "five.zip", sides)).skies.empty());
  write(q.root / "a.opus", text("x"));
  q.check(q.root / "a.opus");
  CHECK(!q.ok && q.why.find(".flac") != std::string::npos);
}

// A pack keeps what it likes in a picture's alpha: only a wall the game itself has holes in
// (`{fence`) is open there.
TEST(a_players_wall_is_solid_whatever_its_alpha) {
  Quake q("ge_own_packs_solid");
  write(q.keeps / "textures/plat.tga", picture(128, 128, 0));
  write(q.keeps / "textures/{fence.tga", picture(128, 128, 0));
  q.open();
  for (const char* name : {"plat", "{fence"}) {
    Bytes store;
    const auto walls = ct::map_textures(q.files, "dm3", map_with(name), store, false);
    CHECK(walls.size() == 1 && walls[0].own && walls[0].rgba.size() == size_t(128) * 128 * 4);
    CHECK(walls[0].rgba[3] == (name[0] == '{' ? 0 : 255) && walls[0].rgba[0] == 0);
  }
}

TEST(a_pack_is_put_in_read_by_the_game_and_taken_out) {
  Quake q("ge_own_packs_install");
  const fs::path at = zip(q.root / "dl" / "p.zip", {{"#lava1.tga", picture(128, 128, 77)},
                                                    {"sound/items/a.wav", wav(5)},
                                                    {"env/skyrt.tga", picture(8, 8)}});
  const ct::PackCheck c = q.check(at);
  CHECK_MSG(q.ok, q.why);
  ct::AddedPack put;
  CHECK_MSG(ct::install_pack(c, q.keeps, "p", "p.zip", &put, &q.why), q.why);
  CHECK(put.files.size() == 2 && fs::exists(q.keeps / "textures/p.pk3") &&
        fs::exists(q.keeps / "zz-p.pk3"));
  q.open();
  const auto got = ct::own_picture(q.files, ct::own_places(q.files, "dm3", "*lava1"), "none");
  CHECK(got && got->image.width == 128 && got->image.rgba[0] == 77);
  Bytes store;
  CHECK(ct::find_file(q.files, "sound/items/a.wav", store).size() == wav(5).size());
  CHECK(!ct::find_file(q.files, "env/skyrt.tga", store).empty());
  CHECK(ct::where_own(q.files, "textures/#lava1.tga").kind == ct::OwnKind::packed);
  // Never over what is there.
  ct::AddedPack again;
  CHECK(!ct::install_pack(c, q.keeps, "p", "p.zip", &again, &q.why));
  CHECK(ct::added_packs(q.keeps).size() == 1);

  // One of them changed since stays; what was never put in is not touched.
  write(q.keeps / "textures/mine.pk3", text("x"));
  write(q.keeps / "zz-p.pk3", text("changed"));
  std::vector<std::string> kept;
  CHECK(!ct::remove_pack(q.keeps, "mine", &kept, &q.why));
  CHECK(ct::remove_pack(q.keeps, "p", &kept, &q.why));
  CHECK(kept.size() == 1 && !fs::exists(q.keeps / "textures/p.pk3"));
  CHECK(fs::exists(q.keeps / "zz-p.pk3") && fs::exists(q.keeps / "textures/mine.pk3"));
  CHECK(ct::added_packs(q.keeps).empty() && fs::exists(q.keeps / "pak0.pak"));
}

// One of the sound files the engine's own reader is held to (tests/golden/sound_files/).
static Bytes sample(const char* name) {
  std::ifstream in(fs::path(GE_SOURCE_DIR) / "tests/golden/sound_files" / name, std::ios::binary);
  return Bytes(std::istreambuf_iterator<char>(in), {});
}

// Sounds and tracks are kept as they come, a track goes where music is asked for, and a file with
// no folder goes to the one place its name has in the game.
TEST(sounds_and_tracks_are_kept_as_they_come) {
  Quake q("ge_own_packs_sounds");
  const std::vector<int32_t> wave(size_t{2} * 400, 1000);
  const Bytes flac = ge::audio::flac_encode(wave, 2, 22050, 16);
  const fs::path at = zip(q.root / "dl" / "s.zip", {{"a.flac", flac},
                                                    {"b.wav", wav(9)},
                                                    {"sound/items/bad.wav", text("RIFF")},
                                                    {"music/Track02.flac", flac},
                                                    {"music/track03.mp3", sample("two_tones.mp3")},
                                                    {"music/track04.ogg", text("OggS")}});
  const ct::PackCheck c = q.check(at);
  CHECK_MSG(q.ok, q.why);
  CHECK(place(c, "a.flac") == "sound/items/a.flac");
  CHECK(place(c, "music/track02.flac") == "music/track02.flac");
  CHECK(place(c, "music/track03.mp3") == "music/track03.mp3");
  CHECK(c.take.size() == 3 && c.left.size() == 3);  // no place for b, and two that are no sound
  ct::AddedPack put;
  CHECK_MSG(ct::install_pack(c, q.keeps, "s", "s.zip", &put, &q.why), q.why);
  q.open();
  Bytes store;
  CHECK(ct::find_sound(q.files, "sound/items/a.wav", store).size() == flac.size());
  CHECK(fs::file_size(q.keeps / "music/track02.flac") == flac.size());
  CHECK(fs::exists(q.keeps / "music/track03.mp3"));
  // A track the folder has under another ending is never doubled.
  ct::AddedPack again;
  CHECK(!ct::install_pack(q.check(zip(q.root / "dl" / "t.zip", {{"music/track03.flac", flac}})),
                          q.keeps, "t", "t.zip", &again, &q.why));
  std::vector<std::string> kept;
  CHECK(ct::remove_pack(q.keeps, "s", &kept, &q.why) && kept.empty());
  CHECK(!fs::exists(q.keeps / "music") && !fs::exists(q.keeps / "zz-s.pk3"));
}

TEST(a_changed_list_names_no_file_but_a_packs_own) {
  const fs::path keeps = fs::temp_directory_path() / "ge_own_packs_list";
  ge::test::clear_dir(keeps);
  write(keeps / "pak0.pak", text("abc"));
  write(keeps / "files-added.txt", text("p\tp.zip\n\t3\tpak0.pak\n\t3\t../x\n../q\tq\n"));
  std::vector<std::string> kept;
  std::string why;
  CHECK(ct::added_packs(keeps).size() == 1 && ct::added_packs(keeps)[0].files.empty());
  CHECK(ct::remove_pack(keeps, "p", &kept, &why) && fs::exists(keeps / "pak0.pak"));
  CHECK(ct::pack_name("My Pack (v2)!.zip") == "my-pack-v2-zip" && ct::pack_name("..") == "pack");
  ge::test::clear_dir(keeps);
}

TEST(a_players_picture_of_any_size_is_fitted_to_a_multiple_of_the_games) {
  CHECK(ct::art_times(1024, 128, 8) == 8 && ct::art_times(384, 128, 8) >= 2);
  CHECK(ct::art_times(4096, 128, 8) == 8 && ct::art_times(1024, 128, 4) == 4);
  CHECK(ct::art_times(100, 128, 8) == 1);
  ge::assets::Image out;
  const ge::assets::Image in{100, 90, Bytes(size_t{100} * 90 * 4, 200)};
  const uint32_t k = ct::fitted_art(in, 24, 24, 8, &out);
  CHECK(k == 4 && out.width == 96 && out.height == 96 && out.rgba[0] == 200);
}
