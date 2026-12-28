// The cache read back by a game (games/shooters_edge/classic/enhance/cached.hpp): a texture's
// enhanced copy at a multiple of the pack's size, its glowing texels marked in alpha; a size that
// fits no multiple, a liquid's or the sky's name, and a missing file all leave the pack's own; a
// model's skins in order; its relief (normal, height, roughness) packed at the albedo's size; and a
// pack whose textures were never enhanced has no cache; with two games mounted each file finds the
// cache of the game it came from.
//
// ge:summary Tests reading the enhanced cache back: textures, glow in alpha, skins, refusals
// ge:keywords test classicenhance cache cached_texture cached_skins find_cache glow alpha
// ge:keywords cached_surface relief normal height roughness
// ge:skill classicenhance testing
#include <filesystem>
#include <fstream>
#include <span>
#include <string>
#include <vector>

#include "assets/sha256.hpp"
#include "check.hpp"
#include "lab/png.hpp"
#include "shooters_edge/classic/enhance/cache.hpp"
#include "shooters_edge/classic/enhance/cached.hpp"
#include "temp_dir.hpp"
#include "vfs/pak.hpp"
#include "vfs/search.hpp"

namespace fs = std::filesystem;

namespace {

void picture(const fs::path& path, int w, int h, uint8_t v) {
  fs::create_directories(path.parent_path());
  ge::lab::Picture p{w, h, std::vector<uint8_t>(size_t(w) * size_t(h) * 4, v)};
  for (size_t i = 3; i < p.rgba.size(); i += 4) p.rgba[i] = 255;
  CHECK(ge::lab::write_png(path.string(), p));
}

}  // namespace

TEST(a_packs_digest_is_kept_by_its_file_for_the_next_run) {
  const fs::path root = fs::temp_directory_path() / "shooters_edge_classicenhance_kept";
  ge::test::clear_dir(root);
  fs::create_directories(root);
  const fs::path file = root / "pak0.pk3";
  const std::vector<uint8_t> pack = {9, 8, 7, 6, 5};
  {
    std::ofstream out(file, std::ios::binary);
    out.write(reinterpret_cast<const char*>(pack.data()), std::streamsize(pack.size()));
  }
  const std::span<const uint8_t> packs[] = {pack};
  const std::string paths[] = {file.string()};
  const std::string real = ge::assets::sha256_hex(pack);
  const fs::path dir = ge::classic::pack_dir(root, ge::classic::set_key(std::span(&real, 1)));
  CHECK(ge::classic::write_record(dir, "textures", "k"));
  CHECK(ge::classic::find_cache(packs, paths, root) == dir);
  CHECK(fs::exists(root / "pack-digests.tsv"));
  // The kept line is what the next run reads: one that names another digest finds its cache.
  const std::string other(64, 'a');
  std::string text;
  {
    std::ifstream in(root / "pack-digests.tsv");
    std::getline(in, text);
  }
  const size_t at = text.find(real);
  CHECK(at != std::string::npos);
  text.replace(at, real.size(), other);
  {
    std::ofstream out(root / "pack-digests.tsv", std::ios::trunc);
    out << text << '\n';
  }
  const fs::path kept = ge::classic::pack_dir(root, ge::classic::set_key(std::span(&other, 1)));
  CHECK(ge::classic::write_record(kept, "textures", "k"));
  CHECK(ge::classic::find_cache(packs, paths, root) == kept);
  // A file of another size is digested again.
  const std::vector<uint8_t> grown = {9, 8, 7, 6, 5, 4};
  {
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    out.write(reinterpret_cast<const char*>(grown.data()), std::streamsize(grown.size()));
  }
  const std::span<const uint8_t> grown_packs[] = {grown};
  const std::string grown_sha = ge::assets::sha256_hex(grown);
  const fs::path grown_dir =
      ge::classic::pack_dir(root, ge::classic::set_key(std::span(&grown_sha, 1)));
  CHECK(ge::classic::write_record(grown_dir, "textures", "k"));
  CHECK(ge::classic::find_cache(grown_packs, paths, root) == grown_dir);
}

TEST(textures_and_skins_come_back_at_a_multiple_of_the_packs_size) {
  const fs::path root = fs::temp_directory_path() / "shooters_edge_classicenhance_cached";
  ge::test::clear_dir(root);
  const std::vector<uint8_t> pack = {1, 2, 3, 4};
  CHECK(ge::classic::find_cache(pack, root).empty());
  const fs::path dir = ge::classic::pack_dir(root, ge::assets::sha256_hex(pack));
  CHECK(ge::classic::write_record(dir, "textures", "k"));
  CHECK(ge::classic::find_cache(pack, root) == dir);

  picture(dir / "textures" / "wall1" / "albedo.png", 32, 16, 100);
  picture(dir / "textures" / "lamp" / "albedo.png", 16, 16, 90);
  {
    // The lamp's glow: its left half lit.
    ge::lab::Picture g{16, 16, std::vector<uint8_t>(size_t{16} * 16 * 4, 0)};
    for (int y = 0; y < 16; y++)
      for (int x = 0; x < 8; x++) g.rgba[(size_t(y) * 16 + size_t(x)) * 4] = 200;
    CHECK(ge::lab::write_png((dir / "textures" / "lamp" / "emissive.png").string(), g));
  }
  std::vector<uint8_t> rgba;
  CHECK(ge::classic::cached_texture(dir, "WALL1", 16, 8, &rgba));  // 2x, by its folder's name
  CHECK(rgba.size() == size_t{32} * 16 * 4 && rgba[0] == 100 && rgba[3] == 0);
  CHECK(ge::classic::cached_texture(dir, "lamp", 4, 4, &rgba));  // 4x
  CHECK(rgba[3] == 255 && rgba[(15 * 4) + 3] == 0);
  rgba.clear();
  CHECK(!ge::classic::cached_texture(dir, "wall1", 10, 8, &rgba) &&
        rgba.empty());  // fits no multiple
  CHECK(!ge::classic::cached_texture(dir, "none", 16, 8, &rgba));
  CHECK(!ge::classic::cached_texture(dir, "*water", 16, 8, &rgba));
  CHECK(!ge::classic::cached_texture(dir, "sky4", 16, 8, &rgba));

  // The relief: the normal's x, y, the height and the roughness in one texel, at the albedo's size.
  CHECK(!ge::classic::cached_surface(dir, "wall1", 32, 16, &rgba));  // no maps yet
  picture(dir / "textures" / "wall1" / "normal.png", 32, 16, 128);
  picture(dir / "textures" / "wall1" / "height.png", 32, 16, 200);
  CHECK(!ge::classic::cached_surface(dir, "wall1", 32, 16, &rgba));  // no roughness
  picture(dir / "textures" / "wall1" / "roughness.png", 32, 16, 190);
  CHECK(ge::classic::cached_surface(dir, "WALL1", 32, 16, &rgba));
  CHECK(rgba.size() == size_t{32} * 16 * 4 && rgba[0] == 128 && rgba[1] == 128 && rgba[2] == 200 &&
        rgba[3] == 190);
  // One file holds all four where it was made: read before the three.
  picture(dir / "textures" / "wall1" / "relief.png", 32, 16, 77);
  CHECK(ge::classic::cached_surface(dir, "wall1", 32, 16, &rgba));
  CHECK(rgba.size() == size_t{32} * 16 * 4 && rgba[0] == 77 && rgba[2] == 77);
  CHECK(!ge::classic::cached_surface(dir, "wall1", 16, 8,
                                     &rgba));  // the albedo's size, not the pack's
  CHECK(!ge::classic::cached_surface(dir, "*water", 32, 16, &rgba));

  picture(dir / "models" / "soldier" / "skin0.png", 64, 32, 10);
  picture(dir / "models" / "soldier" / "skin1.png", 64, 32, 20);
  std::vector<ge::assets::Image> skins;
  CHECK(ge::classic::cached_skins(dir, "soldier", 16, 8, &skins));
  CHECK(skins.size() == 2 && skins[1].width == 64 && skins[1].rgba[0] == 20);
  CHECK(!ge::classic::cached_skins(dir, "soldier", 15, 8, &skins));
  CHECK(!ge::classic::cached_skins(dir, "dog", 16, 8, &skins));

  // A model's picture by its path (a Quake III figure's): the albedo, its alpha the glow, with the
  // picture's own see-through beside it in alpha.png.
  {
    ge::lab::Picture a{32, 32, std::vector<uint8_t>(size_t{32} * 32 * 4, 60)};
    for (size_t i = 3; i < a.rgba.size(); i += 4) a.rgba[i] = 0;
    a.rgba[3] = 220;  // its first texel glows
    const fs::path at = dir / "skins" / ge::classic::safe_name("models/players/sarge/band");
    fs::create_directories(at);
    CHECK(ge::lab::write_png((at / "albedo.png").string(), a));
  }
  ge::assets::Image skin, glow;
  CHECK(ge::classic::cached_skin(dir, "models/players/sarge/band.tga", 16, 16, &skin, &glow) == 2);
  CHECK(skin.width == 32 && skin.rgba[0] == 60 && skin.rgba[3] == 255);  // no alpha.png: solid
  CHECK(glow.width == 32 && glow.rgba[0] == 220 && glow.rgba[4] == 0);
  picture(dir / "skins" / ge::classic::safe_name("models/players/sarge/band") / "alpha.png", 32, 32,
          30);
  CHECK(ge::classic::cached_skin(dir, "models/players/sarge/band", 16, 16, &skin) == 2);
  CHECK(skin.rgba[3] == 30);
  CHECK(ge::classic::cached_skin(dir, "models/players/sarge/band.tga", 15, 16, &skin) == 0);
  CHECK(ge::classic::cached_skin(dir, "models/players/doom/band.tga", 16, 16, &skin) == 0);
  ge::test::clear_dir(root);
}

// A map's rebake comes back only whole and made for a map of the same vertices.
TEST(a_rebake_comes_back_for_its_own_map_only) {
  const fs::path dir = fs::temp_directory_path() / "shooters_edge_classicenhance_rebake";
  ge::test::clear_dir(dir);
  ge::brush::Rebaked r;
  r.width = 2;
  r.height = 1;
  r.rgb9e5 = {1, 2};
  r.bounce = {3, 4};
  r.dir.assign(8, 128);
  r.lm = {0.25f, 0.5f, -1, -1, 0.75f, 0.5f};  // three vertices
  ge::brush::Rebaked back;
  CHECK(!ge::classic::cached_rebake(dir, "e1m1", 3, &back));  // none yet
  CHECK(ge::classic::write_whole(dir / "lightmaps" / "e1m1.gerb", ge::brush::write_rebaked(r)));
  CHECK(!ge::classic::cached_rebake(dir, "e1m1", 4, &back));  // another map's
  CHECK(back.rgb9e5.empty());
  CHECK(ge::classic::cached_rebake(dir, "e1m1", 3, &back));
  CHECK(back.bounce == r.bounce && back.lm == r.lm);
  std::vector<uint8_t> cut = ge::brush::write_rebaked(r);
  cut.pop_back();
  CHECK(ge::classic::write_whole(dir / "lightmaps" / "e1m2.gerb", cut));
  CHECK(!ge::classic::cached_rebake(dir, "e1m2", 3, &back));
  ge::test::clear_dir(dir);
}

// Classic remix: a file's enhanced copy is in the cache of the game it came from.
TEST(with_two_games_mounted_a_file_finds_its_own_games_cache) {
  namespace cl = ge::classic::content;
  const fs::path root = fs::temp_directory_path() / "shooters_edge_classicenhance_two_games";
  ge::test::clear_dir(root);
  cl::SearchPath files;
  // Mounts a pack holding `name` in `folder`, with a cache of its own made for it.
  const auto mount = [&](const std::string& folder, const std::string& name) {
    std::vector<uint8_t> pack;
    std::string error;
    CHECK_MSG(ge::vfs::write_pak({{name, {1, 2, 3}}}, &pack, &error), error);
    const std::string sha = ge::assets::sha256_hex(pack);
    const fs::path dir = ge::classic::pack_dir(root, ge::classic::set_key(std::span(&sha, 1)));
    CHECK(ge::classic::write_record(dir, "textures", "k"));
    CHECK_MSG(ge::vfs::add_archive(&files.vfs, "/" + folder + "/pak0.pak", std::move(pack), folder,
                                   &error),
              error);
    return dir;
  };
  const fs::path first = mount("id1", "maps/b_bh25.bsp");
  const fs::path second = mount("baseq2", "models/items/healing/medium/tris.md2");
  CHECK(first != second);
  ge::classic::GameCaches of_first(files, *cl::find_profile("q1"), root);
  ge::classic::GameCaches of_second(files, *cl::find_profile("q2"), root);
  for (ge::classic::GameCaches* caches : {&of_first, &of_second}) {
    CHECK(caches->of_file("maps/b_bh25.bsp") == first);
    CHECK(caches->of_file("models/items/healing/medium/tris.md2") == second);
  }
  CHECK(of_first.of_file("none.mdl") == first);  // no game's: the played one's
  CHECK(of_second.of_file("none.mdl") == second);
  ge::test::clear_dir(root);
}
