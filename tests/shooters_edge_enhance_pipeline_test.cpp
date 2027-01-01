// The pipeline (games/shooters_edge/enhance/pipeline.hpp, cache.hpp, lightmaps.hpp) on a
// fixture pack made here: two fixture maps of the bsp plugin's writer, a palette, a looping 8-bit
// sound, the morph plugin's fixture model and sprite, a wad with a picture, the font sheet and a
// lump that is neither, and a picture under gfx/ with the colour map beside it. Every stage writes
// what its header says into a temporary cache; a rerun skips every stage; a changed option reruns
// only the textures; --force reruns all; `only` runs the one asked; and a source that was never
// verified is refused before anything is written; every stage reports its start, its items and its
// end, a cancel stops the stage running, a rerun resumes it from its journal, and the job runs on
// its thread. A release whose sounds are remade keeps them as the packs hold them, every other
// stage run as for any pack. A full-colour game's install (Quake III Arena's fixture set as its
// first pack) is read in place: its maps' pictures enhanced, the other stages left for later.
//
// ge:summary Tests the pipeline's stages, cache layout, reruns and refusals on a fixture pack
// ge:keywords test enhance pipeline cache stages rerun skip force lightmaps textures sounds
// ge:keywords models sprites replaced glb pictures wad remade-sounds remaster left-alone
// ge:keywords full-colour q3 pk3 files_textures read-in-place
// ge:skill enhance testing
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <string>
#include <thread>
#include <vector>

#include "assets/gltf.hpp"
#include "assets/pcx.hpp"
#include "assets/sha256.hpp"
#include "assets/tga.hpp"
#include "bsp/read.hpp"
#include "bsp/rebake.hpp"
#include "bsp/wal.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "core/side_work.hpp"
#include "lab/png.hpp"
#include "morph/write.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classic/enhance/cache.hpp"
#include "shooters_edge/classic/enhance/cached.hpp"
#include "shooters_edge/classic/enhance/layout.hpp"
#include "shooters_edge/enhance/lightmaps.hpp"
#include "shooters_edge/enhance/pipeline.hpp"
#include "shooters_edge/enhance/progress.hpp"
#include "shooters_edge/enhance/sound.hpp"
#include "shooters_edge/games/q3/defs/q3_set_fixture.hpp"
#include "shooters_edge_fixture_pack.hpp"
#include "shooters_edge_quick_drawer.hpp"
#include "temp_dir.hpp"
#include "vfs/pak.hpp"
#include "vfs/wad.hpp"
#include "vfs/zip.hpp"

namespace ce = ge::enhance;
using ce::Stage;
namespace fs = std::filesystem;
using ge::test::fixture_pack;

namespace {

// The run's result for one stage.
const ce::StageResult& of(const ce::RunReport& report, ce::Stage stage) {
  return report.stages.at(size_t(stage));
}

// Whether the run found every stage up to date.
bool all_current(const ce::RunReport& report) {
  for (const ce::StageResult& r : report.stages)
    if (r.ran || r.note != "up to date") return false;
  return report.stages.size() == std::size(ce::kStages);
}

// Whether `report`'s run ran exactly the stages of `asked`.
bool ran_only(const ce::RunReport& report, std::initializer_list<ce::Stage> asked) {
  for (const ce::StageResult& r : report.stages)
    if (r.ran != (std::find(asked.begin(), asked.end(), r.stage) != asked.end())) return false;
  return report.stages.size() == std::size(ce::kStages);
}

std::string read_text(const fs::path& p) {
  std::ifstream f(p);
  return {std::istreambuf_iterator<char>(f), {}};
}

}  // namespace

TEST(pipeline_writes_every_stage_and_skips_what_is_current) {
  ce::Source src;
  src.path = "fixture";
  src.pack = fixture_pack();
  const std::string sha = ge::assets::sha256_hex(src.pack);
  const ce::KnownFile known[] = {{sha.c_str(), uint32_t(src.pack.size()), "the fixture pack"}};
  std::string error;
  CHECK_MSG(ce::verify_pack(&src, &error, known), error);

  const fs::path root = fs::temp_directory_path() / "shooters_edge_enhance_pipeline";
  ge::test::clear_dir(root);
  ce::RunOptions opts;
  opts.textures.draw = ge::test::quick_drawer;
  opts.textures.scale = 2;
  opts.sounds.extend = 0;  // keep the fixture quick
  opts.lightmaps.samples = 8;
  opts.lightmaps.bounces = 1;
  const fs::path dir = ge::classic::pack_dir(root, sha);
  // What an earlier version made and nothing reads any more goes.
  fs::create_directories(dir / "textures-blueprint" / "wall");
  CHECK(ge::classic::write_record(dir, "textures-blueprint", "old"));
  ce::RunReport report;
  CHECK_MSG(ce::run_pipeline(src, root, opts, &report, &error), error);
  CHECK(!fs::exists(dir / "textures-blueprint"));
  CHECK(ge::classic::recorded_key(dir, "textures-blueprint").empty());
  CHECK(report.dir == dir);
  CHECK(report.stages.size() == std::size(ce::kStages));
  for (const ce::StageResult& r : report.stages) CHECK(r.ran && r.files > 0);
  CHECK(fs::file_size(dir / "pack" / "pak0.pak") == src.pack.size());
  CHECK(read_text(dir / "NOTICE.txt").find("keep the folder on") != std::string::npos);
  CHECK(read_text(dir / "source.txt").find(sha) != std::string::npos);
  // Each map's light rebaked, with its bounce, for every vertex of the map.
  for (const char* m : {"a_copy", "b_hall"}) {
    std::ifstream f(dir / "lightmaps" / (std::string(m) + ".gerb"), std::ios::binary);
    const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(f)),
                                     std::istreambuf_iterator<char>());
    ge::bsp::Rebaked baked;
    CHECK_MSG(ge::bsp::read_rebaked(bytes, &baked, &error), error);
    CHECK(!baked.lm.empty() && baked.bounce.size() == baked.rgb9e5.size() && baked.width > 0);
  }

  // The sound at 48 kHz, its loop start carried to the new rate, named in the index.
  ce::Pcm hum;
  {
    std::ifstream f(dir / ge::classic::sound_file("ambience/hum1.wav"), std::ios::binary);
    const std::vector<uint8_t> bytes{std::istreambuf_iterator<char>(f), {}};
    CHECK_MSG(ce::read_wav(bytes, &hum, &error), error);
  }
  CHECK(hum.rate == 48000 && hum.loop_start == 4354);
  CHECK(read_text(dir / "sounds" / "index.txt").find("ambience/hum1.wav ") != std::string::npos);
  // The model as a glTF any loader reads, the sprite's frames, and what the engine draws instead.
  const ge::assets::LoadResult thing =
      ge::assets::load_gltf_file((dir / "models" / "thing.glb").string());
  CHECK_MSG(thing.ok, thing.error);
  CHECK(fs::exists(dir / "sprites" / "s_light" / "00.png") &&
        fs::exists(dir / "sprites" / "s_light" / "02.png"));
  const std::string models = read_text(dir / "models" / "index.txt");
  CHECK(models.find("model thing progs/thing.mdl ") != std::string::npos);
  CHECK(models.find("sprite s_light progs/s_light.spr ") != std::string::npos);
  CHECK(read_text(dir / "replaced.txt").find("progs/s_light.spr flare yes") != std::string::npos);

  // The wad's picture and font sheet and the gfx/ picture, in the palette's colours, the
  // see-through index clear; the colour map and the other lump left out.
  const std::string pictures = read_text(dir / "pictures" / "index.txt");
  CHECK(pictures.find("sbar 4 2 255 gfx.wad") != std::string::npos);
  CHECK(pictures.find("conchars 128 128 0 gfx.wad") != std::string::npos);
  CHECK(pictures.find("gfx/ranking 4 2 255 gfx/ranking.lmp") != std::string::npos);
  CHECK(pictures.find("colormap") == std::string::npos &&
        pictures.find("palette") == std::string::npos);
  {
    const auto read = ge::lab::read_png((dir / "pictures" / "sbar.png").string());
    CHECK(read.has_value());
    const ge::lab::Picture png = read.value_or(ge::lab::Picture{});
    CHECK(png.width == 4 && png.height == 2);
    if (png.rgba.size() == 32) {
      CHECK(png.rgba[0] == uint8_t((3 * 37) >> 3) && png.rgba[3] == 255);  // index 1's red
      CHECK(png.rgba[11] == 0);                                            // index 255
    }
    CHECK(fs::exists(dir / "pictures" / "gfx" / "ranking.png"));
    // And each enhanced at the textures' scale, the see-through index still clear.
    const auto big = ge::lab::read_png((dir / ge::classic::picture_file("sbar")).string());
    CHECK(big.has_value() && big->width == 8 && big->height == 4);
    if (big && big->rgba.size() == 128) CHECK(big->rgba[3] == 255 && big->rgba[4 * 4 + 3] < 128);
    CHECK(fs::exists(dir / "upscaled/textures/charsets/conchars.png") &&
          fs::exists(dir / "upscaled/gfx/ranking.png"));
  }

  // Every drawn texture of the fixture once, its maps beside it, named in the index.
  std::vector<ce::PackTexture> textures;
  ge::classic::Palette pal;
  CHECK_MSG(ce::pack_textures(src.pack, &pal, &textures, &error), error);
  CHECK(!textures.empty());
  const std::string index = read_text(dir / "textures" / "index.txt");
  for (const ce::PackTexture& t : textures) {
    CHECK(t.map == "a_copy");  // the first map, by path, that carries it
    const fs::path file = ge::classic::texture_file(t.name);
    CHECK(fs::exists(dir / file));
    CHECK(index.find(t.name + " " + file.generic_string() + " ") != std::string::npos);
    CHECK(t.marks.sky || fs::exists(dir / ge::classic::relief_file(file)));
    if (!t.marks.sky || t.width != 2 * t.height) continue;
    // A sky once more as its two layers, the clouds in front seen through where they are not.
    const auto front =
        ge::lab::read_png((dir / ge::classic::texture_file(t.name + "_alpha")).string());
    const auto back =
        ge::lab::read_png((dir / ge::classic::texture_file(t.name + "_solid")).string());
    CHECK(front && back && front->width == 2 * t.height && back->width == front->width);
    CHECK(back && back->rgba[3] == 255);
  }

  // A rerun skips every stage; a new scale reruns the textures, the rebake that reads their
  // colours and the pictures drawn at it; --force reruns all.
  CHECK(ce::run_pipeline(src, root, opts, &report, &error));
  CHECK(all_current(report));
  // A glow an earlier run left beside a texture that no longer glows (a glow range since
  // changed) is removed by the rerun, so it is never read and drawn again.
  std::vector<fs::path> stale;
  for (const ce::PackTexture& t : textures) {
    const fs::path glow = dir / ge::classic::luma_file(ge::classic::texture_file(t.name));
    if (fs::exists(glow)) continue;
    std::ofstream(glow) << "stale";
    stale.push_back(glow);
  }
  CHECK(!stale.empty());
  opts.textures.scale = 4;
  CHECK(ce::run_pipeline(src, root, opts, &report, &error));
  CHECK(ran_only(report, {Stage::textures, Stage::lightmaps, Stage::pictures}));
  for (const fs::path& p : stale) CHECK_MSG(!fs::exists(p), p.string());
  opts.force = true;
  opts.only = {ce::Stage::lightmaps};
  CHECK(ce::run_pipeline(src, root, opts, &report, &error));
  CHECK(ran_only(report, {Stage::lightmaps}));
  CHECK(ge::classic::read_records(dir).size() == 6);
  ge::test::clear_dir(root);
}

TEST(pipeline_refuses_an_unopened_source) {
  ce::Source src;
  src.pack = {1, 2, 3};
  ce::RunReport report;
  std::string error;
  const fs::path root = fs::temp_directory_path() / "shooters_edge_enhance_unverified";
  ge::test::clear_dir(root);
  CHECK(!ce::run_pipeline(src, root, {}, &report, &error));
  CHECK(!fs::exists(root));
  CHECK(ge::classic::safe_name("*Water0") == "liq_water0" &&
        ge::classic::safe_name("+0Slip") == "anim_0slip");
  CHECK(ge::classic::safe_name("a/b c") == "a_b_c");
}

TEST(pipeline_reports_every_stage_and_stops_when_cancelled) {
  ce::Source src;
  src.path = "fixture";
  src.pack = fixture_pack();
  const std::string sha = ge::assets::sha256_hex(src.pack);
  const ce::KnownFile known[] = {{sha.c_str(), uint32_t(src.pack.size()), "the fixture pack"}};
  std::string error;
  CHECK_MSG(ce::verify_pack(&src, &error, known), error);
  const fs::path root = fs::temp_directory_path() / "shooters_edge_enhance_reports";
  ge::test::clear_dir(root);

  // Every stage starts and finishes in order, the textures with a picture before and after.
  std::vector<ce::Progress> seen;
  int pictures = 0;
  ce::RunOptions opts;
  opts.textures.draw = ge::test::quick_drawer;
  opts.textures.scale = 2;
  opts.sounds.extend = 0;
  opts.progress = [&](const ce::Progress& p) {
    if (p.before && p.after && p.after->width == 2 * p.before->width) pictures++;
    seen.push_back(p);
    seen.back().before = seen.back().after = nullptr;
  };
  ce::RunReport report;
  CHECK_MSG(ce::run_pipeline(src, root, opts, &report, &error), error);
  size_t at = 0;
  for (const ce::Stage s : ce::kStages) {
    while (at < seen.size() && seen[at].stage != s) at++;
    CHECK(at < seen.size() && seen[at].kind == ce::Progress::Kind::started);
    const uint32_t total = at < seen.size() ? seen[at].total : 0;
    uint32_t items = 0;
    for (at++; at < seen.size() && seen[at].kind == ce::Progress::Kind::item; at++) items++;
    CHECK_MSG(at < seen.size() && seen[at].kind == ce::Progress::Kind::finished &&
                  seen[at].stage == s && items == total,
              std::string(ce::stage_name(s)) + ": " + std::to_string(items) + " items of " +
                  std::to_string(total));
  }
  CHECK(pictures > 0);
  // A rerun reports every stage up to date.
  seen.clear();
  CHECK(ce::run_pipeline(src, root, opts, &report, &error));
  CHECK(seen.size() == std::size(ce::kStages));
  for (const ce::Progress& p : seen) CHECK(p.kind == ce::Progress::Kind::skipped);

  // Cancelled on the first texture of a fresh cache: the stage fails as cancelled and nothing
  // after it runs.
  ge::test::clear_dir(root);
  ge::core::SideJob stop;
  opts.leg = stop.leg();
  seen.clear();
  opts.progress = [&](const ce::Progress& p) {
    if (p.stage == ce::Stage::textures && p.kind == ce::Progress::Kind::item) stop.give_up();
    seen.push_back(p);
  };
  CHECK(!ce::run_pipeline(src, root, opts, &report, &error));
  CHECK(error.find("cancelled") != std::string::npos);
  CHECK(seen.back().kind == ce::Progress::Kind::failed && seen.back().stage == ce::Stage::textures);

  // Run again with the same options: the textures stage resumes from its journal, keeping the
  // texture the cut-off run finished, and writes the index an uncut run wrote.
  const fs::path dir = ge::classic::pack_dir(root, sha);
  CHECK(fs::exists(dir / "textures.partial"));
  CHECK(read_text(dir / "textures.partial").starts_with("key "));
  opts.leg = {};
  opts.progress = nullptr;
  CHECK_MSG(ce::run_pipeline(src, root, opts, &report, &error), error);
  bool resumed = false;
  for (const ce::StageResult& r : report.stages) {
    if (r.stage == ce::Stage::textures) {
      resumed = r.ran && r.note.find("1 kept from a run cut off before") != std::string::npos;
    }
  }
  CHECK_MSG(resumed, "the textures stage should resume one texture");
  const std::string resumed_index = read_text(dir / "textures" / "index.txt");
  CHECK(!fs::exists(dir / "textures.partial"));
  opts.force = true;
  CHECK_MSG(ce::run_pipeline(src, root, opts, &report, &error), error);
  CHECK(read_text(dir / "textures" / "index.txt") == resumed_index);
  opts.force = false;

  // The job runs it on its own thread and its board ends ready.
  ge::test::clear_dir(root);
  ce::EnhanceJob job;
  ce::RunOptions quick;
  quick.textures.draw = ge::test::quick_drawer;
  quick.textures.scale = 2;
  quick.sounds.extend = 0;
  CHECK(job.start(src, root, quick));
  while (job.running()) std::this_thread::sleep_for(std::chrono::milliseconds(5));
  const ce::BoardView v = job.view();
  CHECK_MSG(v.finished && !v.failed, v.error);
  CHECK(job.report().stages.size() == std::size(ce::kStages));
  ge::test::clear_dir(root);
}

TEST(what_is_waited_for_is_made_alone_and_the_rest_goes_on_from_it) {
  ce::Source src;
  src.path = "fixture";
  src.pack = fixture_pack();
  const std::string sha = ge::assets::sha256_hex(src.pack);
  const ce::KnownFile known[] = {{sha.c_str(), uint32_t(src.pack.size()), "the fixture pack"}};
  std::string error;
  CHECK_MSG(ce::verify_pack(&src, &error, known), error);
  const fs::path root = fs::temp_directory_path() / "shooters_edge_enhance_alone";
  ge::test::clear_dir(root);
  ce::RunOptions opts;
  opts.textures.draw = ge::test::quick_drawer;
  opts.textures.scale = 2;
  opts.only = {ce::Stage::pack, ce::Stage::textures, ce::Stage::models};
  ce::RunReport report;
  CHECK_MSG(ce::run_pipeline(src, root / "whole", opts, &report, &error), error);

  opts.sooner = [](const std::string& folder) { return folder == "models/thing"; };
  opts.only_sooner = true;
  CHECK_MSG(ce::run_pipeline(src, root / "parts", opts, &report, &error), error);
  const fs::path whole = ge::classic::pack_dir(root / "whole", sha),
                 parts = ge::classic::pack_dir(root / "parts", sha);
  CHECK(fs::exists(parts / ge::classic::skin_file("thing", 0)) &&
        fs::exists(parts / "models.partial"));
  CHECK(!fs::exists(parts / "sprites") && !fs::exists(parts / "models/index.txt"));
  CHECK(!fs::exists(parts / "textures/index.txt"));
  CHECK(ge::classic::recorded_key(parts, "textures").empty());
  CHECK(ge::classic::recorded_key(parts, "models").empty());

  opts.only_sooner = false;
  CHECK_MSG(ce::run_pipeline(src, root / "parts", opts, &report, &error), error);
  CHECK(report.stages.size() == std::size(ce::kStages));
  for (const ce::StageResult& r : report.stages)
    if (r.stage == ce::Stage::models)
      CHECK_MSG(r.note.find("1 kept from a run cut off before") != std::string::npos, r.note);
  for (const char* file : {"textures/index.txt", "models/index.txt", "replaced.txt"})
    CHECK(read_text(parts / file) == read_text(whole / file));
  CHECK(!fs::exists(parts / "models.partial") && !fs::exists(parts / "textures.partial"));
  ge::test::clear_dir(root);
}

TEST(a_run_given_up_inside_a_map_s_light_ends_there_and_keeps_no_file_of_it) {
  ce::Source src;
  src.path = "fixture";
  src.pack = fixture_pack();
  std::string error;
  CHECK_MSG(ce::verify_pack(&src, &error, {}), error);
  const fs::path root = fs::temp_directory_path() / "shooters_edge_enhance_given_up";
  ge::test::clear_dir(root);
  ge::core::SideJob job;
  uint32_t items = 0;
  ce::RunOptions opts;
  opts.only = {ce::Stage::lightmaps};
  opts.lightmaps.samples = 4096;  // minutes of work, were it left alone
  opts.lightmaps.bounces = 4;
  opts.leg = job.leg();
  opts.progress = [&](const ce::Progress& p) { items += p.kind == ce::Progress::Kind::item; };
  // Someone watches the bar and gives up once the first map's light has moved it: the bar is of the
  // one stage asked for.
  std::thread watcher([&job] {
    while (job.share() <= 1e-4) std::this_thread::sleep_for(std::chrono::milliseconds(1));
    job.give_up();
  });
  ce::RunReport report;
  CHECK(!ce::run_pipeline(src, root, opts, &report, &error));
  watcher.join();
  CHECK_MSG(error.find("cancelled") != std::string::npos, error);
  CHECK(items == 0);
  CHECK(job.share() < 1);
  for (const auto& file : fs::recursive_directory_iterator(root))
    CHECK_MSG(file.path().extension() != ".gerb", file.path().string());
  ge::test::clear_dir(root);
}

TEST(pipeline_leaves_a_release_with_remade_sounds_its_sounds_and_enhances_the_rest) {
  ce::Source src;
  src.path = "fixture";
  src.pack = fixture_pack();
  std::string error;
  CHECK_MSG(ce::verify_pack(&src, &error, {}), error);
  // The packs' files are a release whose sounds are remade (its rows are not what this test is
  // about).
  const ce::KnownSet remade{"fixture-remade", "the fixture's remade release", {}, true};
  src.set = &remade;
  const fs::path root = fs::temp_directory_path() / "shooters_edge_enhance_remade";
  ge::test::clear_dir(root);
  ce::RunOptions opts;
  opts.textures.draw = ge::test::quick_drawer;
  opts.textures.scale = 2;
  opts.sounds.extend = 0;
  opts.lightmaps.samples = 8;
  opts.lightmaps.bounces = 1;
  ce::RunReport report;
  CHECK_MSG(ce::run_pipeline(src, root, opts, &report, &error), error);
  CHECK(report.stages.size() == std::size(ce::kStages));
  const fs::path dir = report.dir;
  for (const ce::StageResult& r : report.stages) {
    const bool left = r.stage == ce::Stage::sounds;
    CHECK_MSG(r.ran && (left ? r.files == 0 && r.note.find("left as the packs hold them") == 0
                             : r.files > 0),
              std::string(ce::stage_name(r.stage)) + ": " + r.note);
  }
  CHECK(!fs::exists(dir / "sounds") && !fs::exists(dir / ge::classic::kDropIn / "sound"));
  // The models and the textures enhanced as for any pack: the textures at the asked scale.
  CHECK(fs::exists(dir / "models" / "thing.glb") && fs::exists(dir / "replaced.txt"));
  std::vector<ce::PackTexture> textures;
  ge::classic::Palette pal;
  CHECK_MSG(ce::pack_textures(src.pack, &pal, &textures, &error), error);
  CHECK(!textures.empty());
  for (const ce::PackTexture& t : textures) {
    const auto albedo = ge::lab::read_png((dir / ge::classic::texture_file(t.name)).string());
    CHECK_MSG(albedo && albedo->width == 2 * t.width && albedo->height == 2 * t.height, t.name);
  }
  // A rerun skips every stage, the left one too.
  CHECK(ce::run_pipeline(src, root, opts, &report, &error));
  CHECK(all_current(report));
  ge::test::clear_dir(root);
}

TEST(pack_textures_reads_a_map_that_keeps_its_textures_outside_by_their_files_and_marks) {
  // Quake II's form: a version-38 map naming its textures, each texture's own file in the pack.
  ge::bsp::Fixture fx = ge::bsp::yard_fixture();
  ge::bsp::FixtureRoom pool;
  pool.name = "pool";
  pool.min[0] = 192, pool.min[1] = 560, pool.min[2] = -24;
  pool.max[0] = 448, pool.max[1] = 880, pool.max[2] = 0;
  pool.floor = "*slime", pool.wall = "metal_panel", pool.ceiling = "sky1";
  fx.rooms.push_back(pool);
  std::vector<uint8_t> map_file;
  std::string error;
  CHECK_MSG(ge::bsp::write_bsp(fx, ge::bsp::Family::v38, &map_file, &error), error);
  ge::bsp::Map map;
  CHECK_MSG(ge::bsp::read_bsp(map_file, &map, &error), error);
  const ge::classic::content::Profile& q2 = *ge::classic::content::find_profile("q2");
  ge::assets::IndexedImage pcx;
  pcx.width = 8, pcx.height = 8;
  pcx.indices.assign(64, 1);
  pcx.palette.resize(768);
  for (size_t i = 0; i < pcx.palette.size(); i++) pcx.palette[i] = uint8_t(i * 7);
  std::vector<std::pair<std::string, std::vector<uint8_t>>> files = {
      {std::string(q2.palette), ge::assets::encode_pcx(pcx)}, {"maps/yard.bsp", map_file}};
  // Every texture's file but one wall's, each 16 x 8 of its own index.
  std::string missing;
  uint8_t index = 10;
  for (const ge::bsp::Texture& t : map.textures) {
    if (missing.empty() && !t.sky && t.liquid == ge::bsp::Liquid::none) {
      missing = t.name;
      continue;
    }
    ge::bsp::WalHead head;
    head.name = t.name;
    files.push_back({ge::bsp::wal_path(t.name),
                     ge::bsp::write_wal(head, 16, 8, std::vector<uint8_t>(128, index++))});
  }
  std::vector<uint8_t> pack;
  CHECK_MSG(ge::vfs::write_pak(files, &pack, &error), error);
  std::vector<ce::PackTexture> textures;
  ge::classic::Palette pal;
  CHECK_MSG(ce::pack_textures(pack, &pal, &textures, &error, q2), error);
  // Each drawn texture once with its file's pixels; the sky (the sky box is drawn there) and the
  // one with no file left out; the liquid told by the map's mark, not its name.
  CHECK(textures.size() + 2 == map.textures.size());
  bool liquid = false;
  for (const ce::PackTexture& t : textures) {
    CHECK(t.name != missing && !t.marks.sky);
    CHECK(t.map == "yard" && t.width == 16 && t.height == 8 && t.indexed.size() == 128);
    if (t.name.find("slime") != std::string::npos) {
      liquid = t.marks.liquid;
      CHECK(ce::material_of(t.name, t.marks, q2.words) == ce::Material::liquid);
    }
    if (t.name.find("metal_panel") != std::string::npos) {
      CHECK(ce::material_of(t.name, t.marks, q2.words) == ce::Material::metal);
    }
  }
  CHECK(liquid);
}

TEST(pipeline_bakes_a_full_colour_install_read_in_place) {
  const fs::path game = fs::temp_directory_path() / "shooters_edge_enhance_q3_install";
  const fs::path root = fs::temp_directory_path() / "shooters_edge_enhance_q3_cache";
  ge::test::clear_dir(game);
  ge::test::clear_dir(root);
  std::string error;
  auto files = ge::classic::content::q3_set_fixture(error);
  CHECK_MSG(!files.empty(), error);
  // A sound two folders down at the game's 22 050 Hz, and a file named like one that is not.
  {
    ce::Pcm hum;
    hum.rate = 22050;
    for (int i = 0; i < 4000; i++) hum.samples.push_back(float((i % 50) - 25) / 50.0f);
    files.push_back({"sound/world/deep/hum.wav", ce::write_wav(hum)});
    files.push_back({"sound/misc/notes.wav", {'n', 'o', 't', 'e', 's'}});
  }
  // A model's skin, a glyph sheet with soft edges, a crosshair, and a picture that does not read.
  const auto picture = [](int w, int h, bool soft) {
    ge::assets::Image img{w, h, std::vector<uint8_t>(size_t(w) * size_t(h) * 4)};
    for (int y = 0; y < h; y++) {
      for (int x = 0; x < w; x++) {
        uint8_t* p = &img.rgba[(size_t(y) * size_t(w) + size_t(x)) * 4];
        p[0] = uint8_t(40 + 7 * x);
        p[1] = uint8_t(60 + 5 * y);
        p[2] = 120;
        p[3] = soft ? uint8_t(64 * ((x + y) % 4)) : uint8_t(255);
      }
    }
    return img;
  };
  files.push_back(
      {"models/players/fixture/body.tga", ge::assets::encode_tga(picture(16, 16, false))});
  files.push_back(
      {"models/players/fixture/shine.tga", ge::assets::encode_tga(picture(8, 8, true))});
  files.push_back({"gfx/2d/bigchars.tga", ge::assets::encode_tga(picture(32, 32, true))});
  files.push_back({"gfx/2d/crosshaira.tga", ge::assets::encode_tga(picture(8, 8, true))});
  files.push_back({"gfx/2d/broken.tga", {'b', 'a', 'd'}});
  fs::create_directories(game / "baseq3");
  {
    const std::vector<uint8_t> zip = ge::vfs::write_stored_zip(files);
    std::ofstream(game / "baseq3" / "pak0.pk3", std::ios::binary)
        .write(reinterpret_cast<const char*>(zip.data()), std::streamsize(zip.size()));
  }
  ce::Source src;
  CHECK_MSG(ce::open_source(game.string(), &src, &error), error);
  CHECK(src.full_colour() && std::string(src.profile->id) == "q3");
  CHECK(!src.pack_sha256.empty() && !src.set_sha256.empty() && src.pack.empty());

  std::vector<ce::PackTexture> textures;
  CHECK_MSG(ce::files_textures(*src.files, *src.profile, &textures, &error), error);
  CHECK(!textures.empty());
  for (const ce::PackTexture& t : textures) {
    CHECK(t.indexed.empty() && t.map == ge::classic::content::kFixtureMap);
    CHECK(t.rgba.width == t.width && t.rgba.height == t.height && t.width > 0);
    CHECK(t.rgba.rgba.size() == size_t(t.width) * size_t(t.height) * 4);
    // The ceiling's light comes and goes (a wave over its wall): the picture is the wall alone,
    // 190 at its brightest, or a light that is out would stay lit in the enhanced copy.
    if (t.name.find("glow") != std::string::npos) CHECK(t.glow.empty() && t.rgba.rgba[0] == 190);
  }

  ce::RunOptions opts;
  opts.textures.draw = ge::test::quick_drawer;
  opts.textures.scale = 2;
  opts.lightmaps.samples = 8;
  opts.lightmaps.bounces = 1;
  ce::RunReport report;
  CHECK_MSG(ce::run_pipeline(src, root, opts, &report, &error), error);
  CHECK(report.stages.size() == std::size(ce::kStages));
  CHECK(of(report, Stage::pack).ran && of(report, Stage::textures).ran &&
        of(report, Stage::textures).files > 0);
  // The map's light rebaked over its 46 faces and patches, a place for every vertex.
  CHECK_MSG(of(report, Stage::lightmaps).ran && of(report, Stage::lightmaps).files == 1,
            of(report, Stage::lightmaps).note);
  {
    std::ifstream f(report.dir / "lightmaps" / "halls.gerb", std::ios::binary);
    const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(f)),
                                     std::istreambuf_iterator<char>());
    ge::bsp::Rebaked baked;
    CHECK_MSG(ge::bsp::read_rebaked(bytes, &baked, &error), error);
    CHECK(baked.width > 0 && !baked.lm.empty() && baked.bounce.size() == baked.rgb9e5.size());
  }
  // The sound at 48 kHz under its own path; the file that is no sound left as it is.
  CHECK_MSG(of(report, Stage::sounds).ran && of(report, Stage::sounds).files == 2,
            of(report, Stage::sounds).note);
  CHECK(of(report, Stage::sounds).note.find("1 that do not read") != std::string::npos);
  {
    std::ifstream f(report.dir / ge::classic::sound_file("world/deep/hum.wav"), std::ios::binary);
    const std::vector<uint8_t> bytes{std::istreambuf_iterator<char>(f), {}};
    ce::Pcm got;
    CHECK_MSG(ce::read_wav(bytes, &got, &error), error);
    CHECK(got.rate == 48000);
  }
  // The model's skin enhanced the textures' way, under its own path.
  CHECK_MSG(of(report, Stage::models).ran &&
                of(report, Stage::models).note.find(" model skins at ") != std::string::npos,
            of(report, Stage::models).note);
  {
    const auto albedo = ge::lab::read_png(
        (report.dir / ge::classic::painted_file("models/players/fixture/body")).string());
    CHECK(albedo.has_value() && albedo->width == 16 * opts.models.skin_scale);
    CHECK(read_text(report.dir / "skins" / "index.txt").find("models/players/fixture/body ") !=
          std::string::npos);
    // An opaque skin is solid; one that blends by its alpha keeps it, upscaled.
    const auto solid = [](const ge::lab::Picture& p) {
      for (size_t i = 3; i < p.rgba.size(); i += 4)
        if (p.rgba[i] != 255) return false;
      return true;
    };
    CHECK(albedo && solid(*albedo));
    const auto shine = ge::lab::read_png(
        (report.dir / ge::classic::painted_file("models/players/fixture/shine")).string());
    CHECK(shine.has_value() && shine->width == 8 * opts.models.skin_scale && !solid(*shine));
  }
  // The 2D pictures at the textures' scale, a small sheet of letters at twice it, their soft alpha
  // kept, read back by name; the one that does not read left out.
  CHECK_MSG(
      of(report, Stage::pictures).ran && of(report, Stage::pictures).note.find("2 pictures") == 0,
      of(report, Stage::pictures).note);
  CHECK(of(report, Stage::pictures).note.find("1 that do not read") != std::string::npos);
  {
    ge::assets::Image sheet;
    CHECK(ge::classic::cached_picture(report.dir, "gfx/2d/bigchars", 32, 32, &sheet) == 4);
    bool partial = false;
    for (size_t i = 3; i < sheet.rgba.size(); i += 4)
      partial = partial || (sheet.rgba[i] > 0 && sheet.rgba[i] < 255);
    CHECK(partial);
    ge::assets::Image cross;
    CHECK(ge::classic::cached_picture(report.dir, "gfx/2d/crosshaira", 8, 8, &cross) == 2);
    CHECK(!fs::exists(report.dir / ge::classic::picture_file("gfx/2d/broken")));
  }
  // The game finds this cache by its own search path, as it finds every game's.
  CHECK(ge::classic::content_cache(*src.files, root) == report.dir);
  // The packs stay in the install: nothing of theirs is copied into the cache.
  CHECK(!fs::exists(report.dir / "pack"));
  CHECK(read_text(report.dir / "source.txt").find(src.pack_sha256) != std::string::npos);
  const std::string index = read_text(report.dir / "textures" / "index.txt");
  for (const ce::PackTexture& t : textures) {
    const auto albedo =
        ge::lab::read_png((report.dir / ge::classic::texture_file(t.name)).string());
    CHECK_MSG(albedo.has_value(), t.name);
    if (albedo) CHECK(albedo->width == t.width * 2 && albedo->height == t.height * 2);
    CHECK(index.find(t.name + " ") != std::string::npos);
  }
  // A rerun finds every stage current.
  CHECK(ce::run_pipeline(src, root, opts, &report, &error));
  CHECK(all_current(report));
  ge::test::clear_dir(game);
  ge::test::clear_dir(root);
}

// A game of two programs that each mount their own packs: what only the second one's hold (its
// maps, their textures and light, its sounds) is enhanced beside the first's, a name both hold
// once, and one they hold different files by twice, each read back by its own program.
TEST(pipeline_bakes_the_packs_only_a_second_program_mounts) {
  const fs::path game = fs::temp_directory_path() / "shooters_edge_enhance_two_install";
  const fs::path root = fs::temp_directory_path() / "shooters_edge_enhance_two_cache";
  ge::test::clear_dir(game);
  ge::test::clear_dir(root);
  std::string error;
  const auto files = ge::classic::content::q3_set_fixture(error);
  CHECK_MSG(!files.empty(), error);
  ce::Pcm hum;
  hum.rate = 22050;
  for (int i = 0; i < 400; i++) hum.samples.push_back(float((i % 50) - 25) / 50.0f);
  auto base = files;
  auto versus = files;
  base.clear(), versus.clear();
  for (const auto& f : files) {
    base.push_back(f);
    const std::string map = "maps/" + std::string(ge::classic::content::kFixtureMap) + ".bsp";
    if (f.first == map) versus.push_back({"maps/mp_halls.bsp", f.second});
    // The second program's wall is another picture: the first's upside down in its colours.
    if (f.first == "textures/fixture/wall.tga") {
      std::vector<uint8_t> other = f.second;
      for (size_t i = 18; i < other.size(); ++i) other[i] = uint8_t(255 - other[i]);
      versus.push_back({f.first, other});
    }
  }
  ce::Pcm click = hum;
  for (float& v : click.samples) v = -v;
  base.push_back({"sound/world/hum.wav", ce::write_wav(hum)});
  versus.push_back({"sound/world/hum.wav", ce::write_wav(hum)});
  versus.push_back({"sound/multiplayer/horn.wav", ce::write_wav(hum)});
  base.push_back({"sound/world/click.wav", ce::write_wav(hum)});
  versus.push_back({"sound/world/click.wav", ce::write_wav(click)});
  // A picture of the second program's own pages.
  const ge::assets::Image flag{8, 8, std::vector<uint8_t>(size_t(8) * 8 * 4, 200)};
  versus.push_back({"ui_mp/assets/flag.tga", ge::assets::encode_tga(flag)});
  base.push_back({"icons/key.tga", ge::assets::encode_tga(flag)});
  CHECK(versus.size() == 6);
  fs::create_directories(game / "main");
  const auto pack = [&](const char* name, const auto& held) {
    const std::vector<uint8_t> zip = ge::vfs::write_stored_zip(held);
    std::ofstream(game / "main" / name, std::ios::binary)
        .write(reinterpret_cast<const char*>(zip.data()), std::streamsize(zip.size()));
  };
  pack("pak0.pk3", base);
  pack("mp_pak0.pk3", versus);
  ce::Source src;
  CHECK_MSG(ce::open_source(game.string(), &src, &error), error);
  CHECK(src.profile != nullptr && std::string(src.profile->id) == "rtcw");
  CHECK(src.second_files != nullptr);
  ce::RunOptions opts;
  opts.textures.draw = ge::test::quick_drawer;
  opts.only = {ce::Stage::textures, ce::Stage::lightmaps, ce::Stage::sounds, ce::Stage::pictures};
  opts.maps = {"halls", "mp_halls"};
  opts.textures.scale = 1;
  opts.lightmaps.samples = 4;
  opts.lightmaps.bounces = 1;
  opts.sounds.extend = 0;
  ce::RunReport report;
  CHECK_MSG(ce::run_pipeline(src, root, opts, &report, &error), error);
  CHECK(fs::exists(report.dir / "lightmaps" / "mp_halls.gerb"));
  CHECK(fs::exists(report.dir / "textures" / "index.txt"));
  for (const ce::StageResult& r : report.stages)
    if (r.stage == ce::Stage::textures) CHECK(r.files > 1);
  CHECK(fs::exists(report.dir / ge::classic::sound_file("multiplayer/horn.wav")));
  // A cache of a list of picture folders without that one gains its pictures and keeps the rest.
  const fs::path flags = report.dir / ge::classic::picture_file("ui_mp/assets/flag");
  CHECK(fs::exists(flags));
  {
    ge::classic::content::Profile shorter = *src.profile;
    shorter.more_pictures_version = 1;
    shorter.more_pictures = shorter.more_pictures.first(3);
    ce::Source before = src;
    before.profile = &shorter;
    opts.only = {ce::Stage::pictures};
    opts.force = true;
    fs::remove(flags);
    CHECK_MSG(ce::run_pipeline(before, root, opts, &report, &error), error);
    CHECK(!fs::exists(flags));
    opts.force = false;
    CHECK_MSG(ce::run_pipeline(src, root, opts, &report, &error), error);
    CHECK(fs::exists(flags));
    CHECK_MSG(of(report, Stage::pictures).note.find("1 kept") != std::string::npos,
              of(report, Stage::pictures).note);
  }
  CHECK(fs::exists(report.dir / ge::classic::sound_file("world/hum.wav")));
  // What the two hold different files by: the second's own in its folder, nothing else there.
  const fs::path own = ge::classic::program_dir(report.dir, true);
  CHECK(!fs::exists(own / ge::classic::sound_file("world/hum.wav")));
  CHECK(!fs::exists(own / ge::classic::texture_file("textures/fixture/floor")));
  CHECK(ge::classic::content_cache(*src.files, root) == report.dir);
  CHECK(ge::classic::content_cache(*src.second_files, root) == own);
  CHECK(ge::classic::recorded_key(own, "textures") ==
        ge::classic::recorded_key(report.dir, "textures"));
  const auto wall = [&](const fs::path& dir) {
    std::vector<uint8_t> rgba;
    CHECK(ge::classic::cached_texture(dir, "textures/fixture/wall", 32, 32, &rgba));
    return rgba;
  };
  const std::vector<uint8_t> first_wall = wall(report.dir), second_wall = wall(own);
  CHECK(!first_wall.empty() && first_wall != second_wall);
  std::vector<uint8_t> first_click, second_click, shared_hum;
  CHECK(ge::classic::cached_sound(report.dir, "world/click.wav", &first_click));
  CHECK(ge::classic::cached_sound(own, "World/Click.wav", &second_click));
  CHECK(!first_click.empty() && first_click != second_click);
  CHECK(ge::classic::cached_sound(own, "world/hum.wav", &shared_hum));  // the first's
  fs::remove_all(game);
  fs::remove_all(root);
}

TEST(a_46_maps_lights_come_from_its_materials_in_their_light_pictures_colour) {
  const fs::path cache = fs::temp_directory_path() / "shooters_edge_enhance_lights_46";
  ge::test::clear_dir(cache);
  // The light picture's enhanced albedo in the cache: pure red.
  {
    ge::lab::Picture red{2, 2, std::vector<uint8_t>(16, 0)};
    for (size_t i = 0; i < 16; i += 4) red.rgba[i] = 255, red.rgba[i + 3] = 255;
    const fs::path at = cache / ge::classic::texture_file("textures/sfx/red");
    fs::create_directories(at.parent_path());
    CHECK(ge::lab::write_png(at.string(), red));
  }
  const ge::bsp::ScriptFile script{
      "scripts/t.shader",
      "textures/base/lamp\n{\nq3map_surfacelight 400\nq3map_lightimage textures/sfx/red.tga\n"
      "{ map $whiteimage }\n}\n"
      "textures/base/blue\n{\nq3map_surfacelight 100\n{ map $whiteimage }\n}\n"
      "textures/skies/sky\n{\nsurfaceparm sky\nq3map_sun 1 1 1 80 0 90\n{ map $whiteimage }\n}\n"};
  const ge::bsp::MaterialBook book = ge::bsp::read_materials({&script, 1});
  ge::bsp::Map map;
  map.family = ge::bsp::Family::v46;
  for (const char* name :
       {"textures/base/lamp", "textures/base/blue", "textures/skies/sky", "textures/base/wall"}) {
    ge::bsp::Texture t;
    t.name = name;
    map.textures.push_back(t);
  }
  for (uint32_t t = 0; t < 3; t++) {
    for (int i = 0; i < 3; i++) {
      ge::bsp::Vertex v;
      v.pos[0] = float(t * 100 + (i == 1 ? 32 : 0));
      v.pos[1] = float(i == 2 ? 32 : 0);
      v.nrm[2] = 1;
      map.indices.push_back(uint32_t(map.vertices.size()));
      map.vertices.push_back(v);
    }
    ge::bsp::Surface s;
    s.texture = t;
    s.first = t * 3;
    s.count = 3;
    map.surfaces.push_back(s);
  }
  const ge::bsp::Map46Lights lit = ce::lights_46(map, book, ce::picture_means(cache, nullptr));
  // Two lit faces, one piece and a backsplash each; the sky's sun last.
  CHECK_MSG(lit.pieces == 2 && lit.backsplash == 2 && lit.lights.size() == 5,
            std::to_string(lit.lights.size()));
  // The lamp in its light picture's red; a face with no picture to be found lights white.
  const ge::bake::Light& lamp = lit.lights[0];
  CHECK(lamp.colour[0] > 0 && lamp.colour[1] == 0 && lamp.colour[2] == 0);
  const ge::bake::Light& blue = lit.lights[2];
  CHECK(blue.colour[0] > 0 && blue.colour[0] == blue.colour[1] && blue.colour[1] == blue.colour[2]);
  CHECK(lit.lights.back().kind == ge::bake::LightKind::sun);
}
