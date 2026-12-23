// The pipeline (games/shooters_edge/classicenhance/pipeline.hpp, cache.hpp, lightmaps.hpp) on a
// fixture pack made here: two fixture maps of the brush plugin's writer, a palette, a looping 8-bit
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
// ge:keywords test classicenhance pipeline cache stages rerun skip force lightmaps textures sounds
// ge:keywords models sprites replaced glb pictures wad remade-sounds remaster left-alone
// ge:keywords full-colour q3 pk3 files_textures read-in-place
// ge:skill classicenhance testing
#include <algorithm>
#include <atomic>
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
#include "brush/read.hpp"
#include "brush/rebake.hpp"
#include "brush/wal.hpp"
#include "brush/write.hpp"
#include "check.hpp"
#include "lab/png.hpp"
#include "morph/write.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classic/enhance/cache.hpp"
#include "shooters_edge/classic/enhance/cached.hpp"
#include "shooters_edge/classicenhance/lightmaps.hpp"
#include "shooters_edge/classicenhance/pipeline.hpp"
#include "shooters_edge/classicenhance/progress.hpp"
#include "shooters_edge/classicenhance/sound.hpp"
#include "shooters_edge/classicenhance/upscaler.hpp"
#include "shooters_edge/q3/defs/q3_set_fixture.hpp"
#include "temp_dir.hpp"
#include "vfs/pak.hpp"
#include "vfs/wad.hpp"
#include "vfs/zip.hpp"

namespace ce = ge::classicenhance;
using ce::Stage;
namespace fs = std::filesystem;

namespace {

std::vector<uint8_t> fixture_pack() {
  std::vector<uint8_t> pal(768);
  for (size_t i = 0; i < pal.size(); i++) pal[i] = uint8_t((i * 37) >> 3);
  std::vector<uint8_t> map;
  std::string error;
  CHECK_MSG(ge::brush::write_bsp(ge::brush::sample_fixture(), ge::brush::Family::v29, &map, &error),
            error);
  // A tone at the classic 11 025 Hz, 8 bits, looping from its 1000th sample.
  ce::Pcm tone;
  tone.rate = 11025;
  tone.loop_start = 1000;
  for (int i = 0; i < 4000; i++) tone.samples.push_back(float((i % 50) - 25) / 50.0f);
  // The status bar's pictures: a 4x2 picture with a see-through pixel, the font sheet with one,
  // and a lump of another kind the stage leaves alone.
  ge::vfs::IndexedPicture bar;
  bar.width = 4, bar.height = 2, bar.indices = {1, 2, 255, 4, 5, 6, 7, 8};
  std::vector<uint8_t> sheet(size_t{128} * 128, 9);
  sheet[0] = 0;
  std::vector<uint8_t> wad;
  CHECK_MSG(ge::vfs::write_wad({{"SBAR", ge::vfs::kPictureLump, ge::vfs::write_picture(bar)},
                                {"CONCHARS", ge::vfs::kRawLump, sheet},
                                {"PALETTE", 0x40, pal}},
                               &wad, &error),
            error);
  std::vector<uint8_t> out;
  CHECK_MSG(ge::vfs::write_pak(
                {{"gfx/palette.lmp", pal},
                 {"gfx.wad", wad},
                 {"gfx/ranking.lmp", ge::vfs::write_picture(bar)},
                 {"gfx/colormap.lmp", std::vector<uint8_t>(16385, 3)},
                 {"maps/b_hall.bsp", map},
                 {"maps/a_copy.bsp", map},
                 {"sound/ambience/hum1.wav", ce::write_wav(tone)},
                 {"progs/thing.mdl", ge::morph::write_model(ge::morph::sample_model())},
                 {"progs/s_light.spr", ge::morph::write_sprite(ge::morph::sample_sprite())}},
                &out, &error),
            error);
  return out;
}

// The run's result for one stage.
const ce::StageResult& of(const ce::RunReport& report, ce::Stage stage) {
  return report.stages.at(size_t(stage));
}

// Whether the run found every stage up to date (the redrawn walls only when asked for).
bool all_current(const ce::RunReport& report) {
  for (const ce::StageResult& r : report.stages)
    if (r.ran || (r.note != "up to date" && r.stage != ce::Stage::redrawn)) return false;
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

  const fs::path root = fs::temp_directory_path() / "shooters_edge_classicenhance_pipeline";
  ge::test::clear_dir(root);
  ce::RunOptions opts;
  opts.textures.scale = 2;
  opts.sounds.extend = 0;  // keep the fixture quick
  opts.lightmaps.samples = 8;
  opts.lightmaps.bounces = 1;
  ce::RunReport report;
  CHECK_MSG(ce::run_pipeline(src, root, opts, &report, &error), error);
  const fs::path dir = ge::classic::pack_dir(root, sha);
  CHECK(report.dir == dir);
  // Every stage but the redrawn walls, which today's upscalers never ask for.
  CHECK(ran_only(report, {Stage::pack, Stage::textures, Stage::lightmaps, Stage::sounds,
                          Stage::models, Stage::pictures}));
  for (const ce::StageResult& r : report.stages) CHECK(r.files > 0 || !r.ran);
  CHECK(fs::file_size(dir / "pack" / "pak0.pak") == src.pack.size());
  CHECK(read_text(dir / "NOTICE.txt").find("do not share") != std::string::npos);
  CHECK(read_text(dir / "source.txt").find(sha) != std::string::npos);
  // Each map's light rebaked, with its bounce, for every vertex of the map.
  for (const char* m : {"a_copy", "b_hall"}) {
    std::ifstream f(dir / "lightmaps" / (std::string(m) + ".gerb"), std::ios::binary);
    const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(f)),
                                     std::istreambuf_iterator<char>());
    ge::brush::Rebaked baked;
    CHECK_MSG(ge::brush::read_rebaked(bytes, &baked, &error), error);
    CHECK(!baked.lm.empty() && baked.bounce.size() == baked.rgb9e5.size() && baked.width > 0);
  }

  // The sound at 48 kHz, its loop start carried to the new rate, named in the index.
  ce::Pcm hum;
  {
    std::ifstream f(dir / "sounds" / "ambience" / "hum1.wav", std::ios::binary);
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
    const auto big = ge::lab::read_png((dir / "pictures" / "enhanced" / "sbar.png").string());
    CHECK(big.has_value() && big->width == 8 && big->height == 4);
    if (big && big->rgba.size() == 128) CHECK(big->rgba[3] == 255 && big->rgba[4 * 4 + 3] < 128);
    CHECK(fs::exists(dir / "pictures" / "enhanced" / "conchars.png") &&
          fs::exists(dir / "pictures" / "enhanced" / "gfx" / "ranking.png"));
  }

  // Every drawn texture of the fixture once, its maps beside it, named in the index.
  std::vector<ce::PackTexture> textures;
  ge::classic::Palette pal;
  CHECK_MSG(ce::pack_textures(src.pack, &pal, &textures, &error), error);
  CHECK(!textures.empty());
  const std::string index = read_text(dir / "textures" / "index.txt");
  for (const ce::PackTexture& t : textures) {
    CHECK(t.map == "a_copy");  // the first map, by path, that carries it
    const fs::path at = dir / "textures" / ge::classic::safe_name(t.name);
    CHECK(fs::exists(at / "albedo.png"));
    CHECK(index.find(t.name + " ") != std::string::npos);
  }

  // A rerun skips every stage; a new scale reruns the textures, the rebake that reads their
  // colours and the pictures upscaled at it; --force reruns all.
  CHECK(ce::run_pipeline(src, root, opts, &report, &error));
  CHECK(all_current(report));
  // The upscaler that draws the walls apart (r_upscaler 2) runs its own stage and no other, into
  // its own folder and record; back to the default, everything is still current.
  const std::string enhanced = read_text(dir / "textures" / "index.txt");
  opts.upscaler = 2;
  CHECK_MSG(ce::run_pipeline(src, root, opts, &report, &error), error);
  CHECK(ran_only(report, {Stage::redrawn}));
  CHECK(fs::exists(dir / "textures-blueprint" / "index.txt"));
  CHECK(!ge::classic::recorded_key(dir, "textures-blueprint").empty());
  CHECK(read_text(dir / "textures" / "index.txt") == enhanced);
  CHECK(ce::run_pipeline(src, root, opts, &report, &error) && ran_only(report, {}));
  opts.upscaler = ge::classic::kDefaultUpscaler;
  CHECK(ce::run_pipeline(src, root, opts, &report, &error) && ran_only(report, {}));
  // A glow an earlier run left beside a texture that no longer glows (a glow range since
  // changed) is removed by the rerun, so it is never read and drawn again.
  std::vector<fs::path> stale;
  for (const ce::PackTexture& t : textures) {
    const fs::path at = dir / "textures" / ge::classic::safe_name(t.name);
    if (fs::exists(at / "emissive.png")) continue;
    std::ofstream(at / "emissive.png") << "stale";
    stale.push_back(at / "emissive.png");
  }
  CHECK(!stale.empty());
  opts.textures.scale = 3;
  CHECK(ce::run_pipeline(src, root, opts, &report, &error));
  CHECK(ran_only(report, {Stage::textures, Stage::lightmaps, Stage::pictures}));
  for (const fs::path& p : stale) CHECK_MSG(!fs::exists(p), p.string());
  opts.force = true;
  opts.only = {ce::Stage::lightmaps};
  CHECK(ce::run_pipeline(src, root, opts, &report, &error));
  CHECK(ran_only(report, {Stage::lightmaps}));
  CHECK(ge::classic::read_records(dir).size() == 7);
  ge::test::clear_dir(root);
}

TEST(pipeline_refuses_an_unopened_source) {
  ce::Source src;
  src.pack = {1, 2, 3};
  ce::RunReport report;
  std::string error;
  const fs::path root = fs::temp_directory_path() / "shooters_edge_classicenhance_unverified";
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
  const fs::path root = fs::temp_directory_path() / "shooters_edge_classicenhance_reports";
  ge::test::clear_dir(root);

  // Every stage starts and finishes in order, the textures with a picture before and after.
  std::vector<ce::Progress> seen;
  int pictures = 0;
  ce::RunOptions opts;
  opts.textures.scale = 2;
  opts.sounds.extend = 0;
  opts.upscaler = 2;  // the redrawn walls' stage too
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
  std::atomic<bool> stop{false};
  opts.cancel = &stop;
  seen.clear();
  opts.progress = [&](const ce::Progress& p) {
    if (p.stage == ce::Stage::textures && p.kind == ce::Progress::Kind::item) stop.store(true);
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
  opts.cancel = nullptr;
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
  quick.textures.scale = 2;
  quick.sounds.extend = 0;
  CHECK(job.start(src, root, quick));
  while (job.running()) std::this_thread::sleep_for(std::chrono::milliseconds(5));
  const ce::BoardView v = job.view();
  CHECK_MSG(v.finished && !v.failed, v.error);
  CHECK(job.report().stages.size() == std::size(ce::kStages));
  ge::test::clear_dir(root);
}

TEST(the_job_upscales_by_the_cache_s_weights_when_they_are_there) {
  ce::Source src;
  src.path = "fixture";
  src.pack = fixture_pack();
  std::string error;
  CHECK_MSG(ce::verify_pack(&src, &error, {}), error);
  const fs::path root = fs::temp_directory_path() / "shooters_edge_classicenhance_cached_network";
  ge::test::clear_dir(root);
  // The job's run: the textures alone (one of them), at 4x.
  const auto textures_note = [&](const std::string& sha) {
    ce::EnhanceJob job;
    ce::RunOptions opts;
    opts.only = {ce::Stage::pack, ce::Stage::textures};
    opts.texture_limit = 1;  // one texture shows which upscaler ran
    opts.cached_network = sha;
    CHECK(job.start(src, root, opts));
    while (job.running()) std::this_thread::sleep_for(std::chrono::milliseconds(5));
    const ce::BoardView v = job.view();
    CHECK_MSG(v.finished && !v.failed, v.error);
    for (const ce::StageResult& r : job.report().stages)
      if (r.stage == ce::Stage::textures) return r.note;
    return std::string();
  };
  // No weights in the cache: the kernel, nothing fetched.
  std::string note = textures_note(std::string(ce::kUpscalerWeights.sha256));
  CHECK_MSG(note.find("by the kernel") != std::string::npos, note);
  CHECK(!fs::exists(ce::cached_weights(root)));
  // The weights asked for in the cache: the network, and the stage baked again by it.
  const std::vector<uint8_t> bytes = ce::write_safetensors(ce::seeded_upscaler_weights(7));
  fs::create_directories(ce::cached_weights(root).parent_path());
  std::ofstream(ce::cached_weights(root), std::ios::binary)
      .write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
  const std::string sha = ge::assets::sha256_hex(bytes);
  note = textures_note(sha);
  CHECK_MSG(note.find("by the trained network on the cpu") != std::string::npos, note);
  // Other weights than the ones asked for: the kernel again.
  note = textures_note(std::string(ce::kUpscalerWeights.sha256));
  CHECK_MSG(note.find("by the kernel") != std::string::npos, note);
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
  const fs::path root = fs::temp_directory_path() / "shooters_edge_classicenhance_remade";
  ge::test::clear_dir(root);
  ce::RunOptions opts;
  opts.textures.scale = 2;
  opts.sounds.extend = 0;
  opts.lightmaps.samples = 8;
  opts.lightmaps.bounces = 1;
  opts.sounds.extend = 0;  // keep the fixture quick
  ce::RunReport report;
  CHECK_MSG(ce::run_pipeline(src, root, opts, &report, &error), error);
  CHECK(report.stages.size() == std::size(ce::kStages));
  const fs::path dir = report.dir;
  for (const ce::StageResult& r : report.stages) {
    if (r.stage == Stage::redrawn) continue;  // the default upscaler has no walls of its own
    const bool left = r.stage == ce::Stage::sounds;
    CHECK_MSG(r.ran && (left ? r.files == 0 && r.note.find("left as the packs hold them") == 0
                             : r.files > 0),
              std::string(ce::stage_name(r.stage)) + ": " + r.note);
  }
  CHECK(!fs::exists(dir / "sounds"));
  // The models and the textures enhanced as for any pack: the textures at the asked scale.
  CHECK(fs::exists(dir / "models" / "thing.glb") && fs::exists(dir / "replaced.txt"));
  std::vector<ce::PackTexture> textures;
  ge::classic::Palette pal;
  CHECK_MSG(ce::pack_textures(src.pack, &pal, &textures, &error), error);
  CHECK(!textures.empty());
  for (const ce::PackTexture& t : textures) {
    const auto albedo = ge::lab::read_png(
        (dir / "textures" / ge::classic::safe_name(t.name) / "albedo.png").string());
    CHECK_MSG(albedo && albedo->width == 2 * t.width && albedo->height == 2 * t.height, t.name);
  }
  // A rerun skips every stage, the left one too.
  CHECK(ce::run_pipeline(src, root, opts, &report, &error));
  CHECK(all_current(report));
  ge::test::clear_dir(root);
}

TEST(pack_textures_reads_a_map_that_keeps_its_textures_outside_by_their_files_and_marks) {
  // Quake II's form: a version-38 map naming its textures, each texture's own file in the pack.
  ge::brush::Fixture fx = ge::brush::yard_fixture();
  ge::brush::FixtureRoom pool;
  pool.name = "pool";
  pool.min[0] = 192, pool.min[1] = 560, pool.min[2] = -24;
  pool.max[0] = 448, pool.max[1] = 880, pool.max[2] = 0;
  pool.floor = "*slime", pool.wall = "metal_panel", pool.ceiling = "sky1";
  fx.rooms.push_back(pool);
  std::vector<uint8_t> map_file;
  std::string error;
  CHECK_MSG(ge::brush::write_bsp(fx, ge::brush::Family::v38, &map_file, &error), error);
  ge::brush::Map map;
  CHECK_MSG(ge::brush::read_bsp(map_file, &map, &error), error);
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
  for (const ge::brush::Texture& t : map.textures) {
    if (missing.empty() && !t.sky && t.liquid == ge::brush::Liquid::none) {
      missing = t.name;
      continue;
    }
    ge::brush::WalHead head;
    head.name = t.name;
    files.push_back({ge::brush::wal_path(t.name),
                     ge::brush::write_wal(head, 16, 8, std::vector<uint8_t>(128, index++))});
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
  const fs::path game = fs::temp_directory_path() / "shooters_edge_classicenhance_q3_install";
  const fs::path root = fs::temp_directory_path() / "shooters_edge_classicenhance_q3_cache";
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
  opts.textures.scale = 2;
  opts.lightmaps.samples = 8;
  opts.lightmaps.bounces = 1;
  opts.sounds.extend = 0;  // keep the fixture quick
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
    ge::brush::Rebaked baked;
    CHECK_MSG(ge::brush::read_rebaked(bytes, &baked, &error), error);
    CHECK(baked.width > 0 && !baked.lm.empty() && baked.bounce.size() == baked.rgb9e5.size());
  }
  // The sound at 48 kHz under its own path; the file that is no sound left as it is.
  CHECK_MSG(of(report, Stage::sounds).ran && of(report, Stage::sounds).files == 2,
            of(report, Stage::sounds).note);
  CHECK(of(report, Stage::sounds).note.find("1 that do not read") != std::string::npos);
  {
    std::ifstream f(report.dir / "sounds" / "world" / "deep" / "hum.wav", std::ios::binary);
    const std::vector<uint8_t> bytes{std::istreambuf_iterator<char>(f), {}};
    ce::Pcm got;
    CHECK_MSG(ce::read_wav(bytes, &got, &error), error);
    CHECK(got.rate == 48000);
  }
  // The model's skin enhanced the textures' way, under the skins' folder by its path.
  CHECK_MSG(of(report, Stage::models).ran &&
                of(report, Stage::models).note.find(" model skins at ") != std::string::npos,
            of(report, Stage::models).note);
  {
    const fs::path at =
        report.dir / "skins" / ge::classic::safe_name("models/players/fixture/body");
    const auto albedo = ge::lab::read_png((at / "albedo.png").string());
    CHECK(albedo.has_value() && albedo->width == 16 * opts.models.skin_scale);
    CHECK(read_text(report.dir / "skins" / "index.txt").find("models/players/fixture/body ") !=
          std::string::npos);
    // An opaque skin has no alpha of its own; one that blends by its alpha keeps it, upscaled.
    CHECK(!fs::exists(at / "alpha.png"));
    const auto alpha =
        ge::lab::read_png((report.dir / "skins" /
                           ge::classic::safe_name("models/players/fixture/shine") / "alpha.png")
                              .string());
    CHECK(alpha.has_value() && alpha->width == 8 * opts.models.skin_scale);
  }
  // The 2D pictures at the textures' scale, their soft alpha kept, read back by name; the one
  // that does not read left out.
  CHECK_MSG(
      of(report, Stage::pictures).ran && of(report, Stage::pictures).note.find("2 pictures") == 0,
      of(report, Stage::pictures).note);
  CHECK(of(report, Stage::pictures).note.find("1 that do not read") != std::string::npos);
  {
    ge::assets::Image sheet;
    CHECK(ge::classic::cached_picture(report.dir, "gfx/2d/bigchars", 32, 32, &sheet) == 2);
    bool partial = false;
    for (size_t i = 3; i < sheet.rgba.size(); i += 4)
      partial = partial || (sheet.rgba[i] > 0 && sheet.rgba[i] < 255);
    CHECK(partial);
    ge::assets::Image cross;
    CHECK(ge::classic::cached_picture(report.dir, "gfx/2d/crosshaira", 8, 8, &cross) == 2);
    CHECK(!fs::exists(report.dir / "pictures" / "enhanced" / "gfx" / "2d" / "broken.png"));
  }
  // The game finds this cache by its own search path, as it finds every game's.
  CHECK(ge::classic::content_cache(*src.files, root) == report.dir);
  // The packs stay in the install: nothing of theirs is copied into the cache.
  CHECK(!fs::exists(report.dir / "pack"));
  CHECK(read_text(report.dir / "source.txt").find(src.pack_sha256) != std::string::npos);
  const std::string index = read_text(report.dir / "textures" / "index.txt");
  for (const ce::PackTexture& t : textures) {
    const fs::path at = report.dir / "textures" / ge::classic::safe_name(t.name);
    const auto albedo = ge::lab::read_png((at / "albedo.png").string());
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
  const fs::path game = fs::temp_directory_path() / "shooters_edge_classicenhance_two_install";
  const fs::path root = fs::temp_directory_path() / "shooters_edge_classicenhance_two_cache";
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
  CHECK(versus.size() == 5);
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
  opts.only = {ce::Stage::textures, ce::Stage::lightmaps, ce::Stage::sounds};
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
  CHECK(fs::exists(report.dir / "sounds" / "multiplayer" / "horn.wav"));
  CHECK(fs::exists(report.dir / "sounds" / "world" / "hum.wav"));
  // What the two hold different files by: the second's own in its folder, nothing else there.
  const fs::path own = ge::classic::program_dir(report.dir, true);
  CHECK(!fs::exists(own / "sounds" / "world" / "hum.wav"));
  CHECK(!fs::exists(own / "textures" / ge::classic::safe_name("textures/fixture/floor")));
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
  const fs::path cache = fs::temp_directory_path() / "shooters_edge_classicenhance_lights_46";
  ge::test::clear_dir(cache);
  // The light picture's enhanced albedo in the cache: pure red.
  {
    ge::lab::Picture red{2, 2, std::vector<uint8_t>(16, 0)};
    for (size_t i = 0; i < 16; i += 4) red.rgba[i] = 255, red.rgba[i + 3] = 255;
    const fs::path at =
        cache / "textures" / ge::classic::safe_name("textures/sfx/red") / "albedo.png";
    fs::create_directories(at.parent_path());
    CHECK(ge::lab::write_png(at.string(), red));
  }
  const ge::brush::ScriptFile script{
      "scripts/t.shader",
      "textures/base/lamp\n{\nq3map_surfacelight 400\nq3map_lightimage textures/sfx/red.tga\n"
      "{ map $whiteimage }\n}\n"
      "textures/base/blue\n{\nq3map_surfacelight 100\n{ map $whiteimage }\n}\n"
      "textures/skies/sky\n{\nsurfaceparm sky\nq3map_sun 1 1 1 80 0 90\n{ map $whiteimage }\n}\n"};
  const ge::brush::MaterialBook book = ge::brush::read_materials({&script, 1});
  ge::brush::Map map;
  map.family = ge::brush::Family::v46;
  for (const char* name :
       {"textures/base/lamp", "textures/base/blue", "textures/skies/sky", "textures/base/wall"}) {
    ge::brush::Texture t;
    t.name = name;
    map.textures.push_back(t);
  }
  for (uint32_t t = 0; t < 3; t++) {
    for (int i = 0; i < 3; i++) {
      ge::brush::Vertex v;
      v.pos[0] = float(t * 100 + (i == 1 ? 32 : 0));
      v.pos[1] = float(i == 2 ? 32 : 0);
      v.nrm[2] = 1;
      map.indices.push_back(uint32_t(map.vertices.size()));
      map.vertices.push_back(v);
    }
    ge::brush::Surface s;
    s.texture = t;
    s.first = t * 3;
    s.count = 3;
    map.surfaces.push_back(s);
  }
  const ge::brush::Map46Lights lit = ce::lights_46(map, book, ce::picture_means(cache, nullptr));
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
