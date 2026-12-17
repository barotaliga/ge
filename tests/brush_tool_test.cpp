// The brush tool (kits/brush/tool.hpp): `info` counts a fixture map, `ents` lists its entity
// blocks (or one class's, or those near a point), `liquids` and `slice` survey it, `check` reads
// every map on a search path and names a damaged one, `trace` answers a file of sweeps and point
// queries by the map's rules or the rules named, `picture` gives each picture file's size and
// hash or why it will not read, a map kept inside its map pack answers like a loose one, and a
// usage mistake exits 2 with what to do.
//
// ge:summary Test: the brush tool's info, ents and check answers, a refusal named, usage errors
// ge:keywords test brush tool info ents check search-path json usage near liquids slice trace rules
// ge:keywords picture jpeg hash map-pack
// ge:skill brush testing
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "brush/tool.hpp"
#include "brush/trace.hpp"
#include "brush/write.hpp"
#include "check.hpp"
#include "golden.hpp"
#include "temp_dir.hpp"
#include "vfs/pak.hpp"
#include "vfs/zip.hpp"

namespace br = ge::brush;
namespace fs = std::filesystem;

namespace {

std::vector<uint8_t> fixture_map() {
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK(br::write_bsp(br::sample_fixture(), br::Family::v29, &bytes, &error));
  return bytes;
}

void put(const fs::path& p, const std::vector<uint8_t>& b) {
  fs::create_directories(p.parent_path());
  std::ofstream(p, std::ios::binary)
      .write(reinterpret_cast<const char*>(b.data()), std::streamsize(b.size()));
}

int run(const std::vector<std::string>& words, std::string* out) {
  std::vector<const char*> argv = {"brush"};
  for (const std::string& w : words) argv.push_back(w.c_str());
  std::ostringstream o;
  const int code = br::bsp_main(int(argv.size()), argv.data(), o);
  *out = o.str();
  return code;
}

bool has(const std::string& s, const std::string& part) {
  return s.find(part) != std::string::npos;
}

}  // namespace

TEST(info_and_ents_answer_for_a_file_and_a_search_path) {
  const fs::path root = fs::temp_directory_path() / "ge_brush_tool_test";
  ge::test::clear_dir(root);
  const std::vector<uint8_t> map = fixture_map();
  put(root / "one.bsp", map);
  std::vector<uint8_t> pak;
  std::string error;
  CHECK(ge::vfs::write_pak({{"maps/one.bsp", map}}, &pak, &error));
  put(root / "base" / "pak0.pak", pak);

  std::string out;
  CHECK(run({"info", (root / "one.bsp").string()}, &out) == 0);
  CHECK(has(out, "\"ok\":true") && has(out, "\"family\":\"29\"") && has(out, "\"clip_nodes\":"));
  CHECK(run({"info", "MAPS\\One.bsp", "--root=" + root.string(), "--game=base"}, &out) == 0);
  CHECK(has(out, "\"ok\":true"));
  CHECK(run({"ents", (root / "one.bsp").string()}, &out) == 0);
  CHECK(has(out, "\"classname\":\"worldspawn\""));
  CHECK(run({"ents", (root / "one.bsp").string(), "--class=none"}, &out) == 0);
  CHECK(has(out, "\"entities\":[]"));
  CHECK(run({"check", "--root=" + root.string(), "--game=base"}, &out) == 0);
  CHECK(has(out, "\"read\":1") && has(out, "\"refused\":0"));
}

TEST(a_map_inside_its_map_pack_answers_info_ents_and_check) {
  const fs::path root = fs::temp_directory_path() / "ge_brush_tool_test_pack";
  ge::test::clear_dir(root);
  // maps/two.pk3 beside where maps/two.bsp would be, holding the map; nothing else mounts it.
  put(root / "base" / "maps" / "two.pk3",
      ge::vfs::write_stored_zip({{"maps/two.bsp", fixture_map()}}));
  const std::string at = "--root=" + root.string();
  std::string out;
  CHECK_MSG(run({"info", "two", at, "--game=base"}, &out) == 0 && has(out, "\"ok\":true"), out);
  CHECK(run({"ents", "maps/Two.bsp", at, "--game=base"}, &out) == 0);
  CHECK(has(out, "\"classname\":\"worldspawn\""));
  CHECK(run({"check", at, "--game=base"}, &out) == 0);
  CHECK_MSG(has(out, "\"read\":1") && has(out, "\"pack\":\"maps/two.pk3\""), out);
  ge::test::clear_dir(root);
}

TEST(check_names_a_damaged_map_and_usage_mistakes_exit_2) {
  const fs::path root = fs::temp_directory_path() / "ge_brush_tool_test_bad";
  ge::test::clear_dir(root);
  std::vector<uint8_t> bad = fixture_map();
  bad.resize(bad.size() / 2);
  std::vector<uint8_t> pak;
  std::string error;
  CHECK(
      ge::vfs::write_pak({{"maps/good.bsp", fixture_map()}, {"maps/bad.bsp", bad}}, &pak, &error));
  put(root / "base" / "pak0.pak", pak);
  std::string out;
  CHECK(run({"check", "--root=" + root.string(), "--game=base"}, &out) == 1);
  CHECK(has(out, "\"read\":1") && has(out, "\"refused\":1") && has(out, "maps/bad.bsp"));
  CHECK(run({"help"}, &out) == 0 && has(out, "check"));
  CHECK(run({}, &out) == 2);
  CHECK(run({"spin"}, &out) == 2 && has(out, "unknown command"));
  CHECK(run({"check"}, &out) == 2);
  CHECK(run({"info", "x.bsp", "--bogus"}, &out) == 2);
  CHECK(run({"info", (root / "missing.bsp").string()}, &out) == 1 && has(out, "cannot open"));
}

TEST(ents_near_a_point_liquids_and_a_slice_answer) {
  const fs::path root = fs::temp_directory_path() / "ge_brush_tool_test_map";
  ge::test::clear_dir(root);
  put(root / "one.bsp", fixture_map());
  const std::string map = (root / "one.bsp").string();
  std::string out;
  // The first light hangs at (256, 192, 200); the player starts below it at (256, 192, 24).
  CHECK(run({"ents", map, "--near=256,192,200", "--radius=8"}, &out) == 0);
  CHECK(has(out, "\"radius\":8") && has(out, "\"distance\":0") && has(out, "\"light\""));
  CHECK(!has(out, "info_player_start") && !has(out, "worldspawn"));
  CHECK(run({"ents", map, "--near=256,192,200", "--radius=500"}, &out) == 0);
  CHECK(has(out, "info_player_start") && out.find("\"light\"") < out.find("info_player_start"));
  CHECK(run({"ents", map, "--class=info_*"}, &out) == 0 && has(out, "info_player_start"));
  CHECK(!has(out, "\"light\""));
  CHECK(run({"liquids", map, "--deepest"}, &out) == 0);
  CHECK(has(out, "\"liquids\":[]") && has(out, "no leaf holds"));
  CHECK(run({"slice", map, "--z=64", "--step=32"}, &out) == 0);
  CHECK(has(out, "\"plane\":\"z=64\"") && has(out, "\"grid\":[") && has(out, "#") &&
        has(out, "..."));
  // A window round a point: a fine step fits, the grid starts at the window's corner.
  CHECK(run({"slice", map, "--z=64", "--step=8", "--near=256,192,64", "--radius=64"}, &out) == 0);
  CHECK(has(out, "\"first_column\":196") && has(out, "\"hull\":0"));
  CHECK(run({"slice", map, "--z=64", "--step=1"}, &out) == 1 && has(out, "--step"));
  // The player's clip hull: the walls grown by the box, so more of the plane is solid.
  const auto solid = [](const std::string& o) {
    return std::count(o.begin() + static_cast<std::ptrdiff_t>(o.find("\"grid\"")), o.end(), '#');
  };
  std::string hull;
  CHECK(run({"slice", map, "--z=64", "--step=8"}, &out) == 0);
  CHECK(run({"slice", map, "--z=64", "--step=8", "--hull=1"}, &hull) == 0);
  CHECK(has(hull, "\"hull\":1") && solid(hull) > solid(out));
  CHECK(run({"slice", map, "--z=64", "--hull=5"}, &out) == 2 && has(out, "--hull"));
  CHECK(run({"slice", map}, &out) == 2 && has(out, "--x="));
  CHECK(run({"slice", map, "--z=99999"}, &out) == 1 && has(out, "outside"));
  CHECK(run({"slice", map, "--x=1", "--y=2"}, &out) == 2);
  CHECK(run({"ents", map, "--near=1,2"}, &out) == 2 && has(out, "x,y,z"));
  CHECK(run({"help"}, &out) == 0 && has(out, "liquids") && has(out, "slice"));
}

// `trace`: a floor under a box, asked as a file of queries; the answers are the tracer's, by the
// map's own rules and by the other game's.
TEST(trace_answers_a_file_of_queries_by_the_rules_named) {
  const fs::path root = fs::temp_directory_path() / "ge_brush_tool_test_trace";
  ge::test::clear_dir(root);
  br::BrushWorld w;
  w.models.resize(1);
  const float lo[3] = {-256, -256, -16}, hi[3] = {256, 256, 0};
  const float lo2[3] = {-256, -256, 200}, hi2[3] = {256, 256, 216};
  w.models[0].push_back(br::box_brush(lo, hi));
  w.models[0].push_back(br::box_brush(lo2, hi2));
  w.patches.resize(1);
  br::WorldPatch arch;
  for (int j = 0; j < 3; ++j) {
    const float y = -100 + float(j) * 100;
    arch.points.insert(arch.points.end(), {86, y, 0, 150, y, 96, 214, y, 0});
  }
  w.patches[0].push_back(arch);
  std::vector<uint8_t> map;
  std::string error;
  CHECK_MSG(br::write_brush_world(w, &map, &error, br::Family::v46), error);
  put(root / "floor.bsp", map);
  // A box falling from 100 to 0 with the mask 1 through model 0; the contents under the floor.
  const auto word = [](float f) {
    uint32_t u;
    std::memcpy(&u, &f, 4);
    char b[16];
    std::snprintf(b, sizeof b, " %08x", u);
    return std::string(b);
  };
  std::string cases = "# a comment\nT";
  for (float f : {0.f, 0.f, 100.f, 0.f, 0.f, 0.f, -15.f, -15.f, -24.f, 15.f, 15.f, 32.f})
    cases += word(f);
  cases += " 00000001 00000000\nC";
  for (float f : {0.f, 0.f, -8.f}) cases += word(f);
  cases += " 00000000\n";
  { std::ofstream(root / "cases.txt") << cases; }
  const std::string in = "--cases=" + (root / "cases.txt").string();
  const auto answers = [&](const std::string& name) {
    std::ifstream f(root / name);
    std::vector<std::string> lines;
    for (std::string l; std::getline(f, l);) lines.push_back(l);
    return lines;
  };
  std::string out;
  CHECK(run({"trace", (root / "floor.bsp").string(), in, "--out=" + (root / "q3.txt").string()},
            &out) == 0);
  CHECK(has(out, "\"ok\":true") && has(out, "\"rules\":\"q3\"") && has(out, "\"sweeps\":1"));
  CHECK(has(out, "\"hits\":1") && has(out, "\"points\":1") && has(out, "\"patches\":1"));
  const std::vector<std::string> q3 = answers("q3.txt");
  CHECK(q3.size() == 2);
  if (q3.size() != 2) return;
  // Not all solid, not start solid, fraction (76 − 1/8) / 100, and the floor's contents.
  CHECK(has(q3[0], "| 0 0" + word(float((76.0 - 0.125) / 100.0))) && has(q3[1], "| 00000001"));
  CHECK(run({"trace", (root / "floor.bsp").string(), in, "--rules=q2",
             "--out=" + (root / "q2.txt").string()},
            &out) == 0);
  CHECK(has(out, "\"rules\":\"q2\""));
  const std::vector<std::string> q2 = answers("q2.txt");
  CHECK(q2.size() == 2 && q2[0] != q3[0] && q2[1] == q3[1]);
  // The patches' solids.
  CHECK(run({"trace", (root / "floor.bsp").string(), "--patches",
             "--out=" + (root / "p.txt").string()},
            &out) == 0);
  const std::vector<std::string> p = answers("p.txt");
  CHECK(p.size() > 3 && p[0][0] == 'P' && p[1][0] == 'p' && p.back()[0] == 'f');
  // A query that is not one, a missing file and a missing flag say what to do.
  { std::ofstream(root / "bad.txt") << "T 00000000\n"; }
  CHECK(run({"trace", (root / "floor.bsp").string(), "--cases=" + (root / "bad.txt").string(),
             "--out=" + (root / "x.txt").string()},
            &out) == 1);
  CHECK(has(out, "line 1") && has(out, "next:"));
  CHECK(run({"trace", (root / "floor.bsp").string(), in}, &out) == 2);
  CHECK(run({"trace", (root / "floor.bsp").string(), in, "--rules=q9", "--out=x"}, &out) == 2);
  ge::test::clear_dir(root);
}

TEST(picture_answers_each_file_with_its_size_and_hash_or_the_reason) {
  const fs::path root = fs::temp_directory_path() / "ge_brush_tool_test_picture";
  ge::test::clear_dir(root);
  std::string hash;
  for (const auto& row : ge::test::golden_words("tests/golden/brush_jpeg.txt")) {
    const std::string raw = ge::test::unhex(row[1]);
    put(root / (row[0] + ".jpg"), {raw.begin(), raw.end()});
    if (row[0] == "full_chroma") hash = row[4];
  }
  std::string out;
  CHECK(run({"picture", (root / "full_chroma.jpg").string(), (root / "progressive.jpg").string(),
             (root / "absent.jpg").string()},
            &out) == 0);
  CHECK_MSG(has(out, "\"read\":1,\"refused\":2") && has(out, "\"width\":8,\"height\":8") &&
                has(out, hash) && has(out, "progressive") && has(out, "cannot be opened"),
            out);

  const fs::path list = root / "list.txt";
  CHECK(run({"picture", (root / "grey.jpg").string(), "--out=" + list.string()}, &out) == 0);
  CHECK_MSG(has(out, "\"read\":1,\"refused\":0"), out);
  std::ifstream in(list);
  std::string line;
  std::getline(in, line);
  CHECK_MSG(has(line, "grey.jpg 5 3 "), line);

  CHECK(run({"picture"}, &out) == 2);
  CHECK_MSG(has(out, "next:"), out);
  ge::test::clear_dir(root);
}

TEST(material_reads_scripts_and_answers_counts_one_material_or_every_text) {
  const fs::path root = fs::temp_directory_path() / "ge_brush_tool_test_material";
  ge::test::clear_dir(root);
  const std::string script =
      "textures/t/wall\n{\n\t{\n\t\tmap $lightmap\n\t\trgbGen identity\n\t}\n\t{\n"
      "\t\tmap textures/t/wall.tga\n\t\tblendFunc GL_DST_COLOR GL_ZERO\n\t\trgbGen identity\n"
      "\t}\n}\ntextures/t/gone\n{\n\t{\n\t\tmap textures/t/none.tga\n\t}\n}\n"
      "textures/t/odd\n{\n\twobble 3\n}\n";
  put(root / "walls.shader", {script.begin(), script.end()});
  const std::string held = "textures/t/wall.jpg\n";
  put(root / "pictures.txt", {held.begin(), held.end()});
  const std::string file = (root / "walls.shader").string();
  const std::string pictures = "--pictures=" + (root / "pictures.txt").string();

  // The counts, and each refused material's reason: a picture the list lacks, an unknown word.
  std::string out;
  CHECK(run({"material", file, pictures}, &out) == 0);
  CHECK_MSG(has(out, "\"scripts\":1,\"definitions\":3,\"materials\":3") &&
                has(out, "\"refused\":2") && has(out, "textures/t/none.tga") &&
                has(out, "wobble") && has(out, "scripts/walls.shader:"),
            out);
  // With no list every picture is taken to be there.
  CHECK(run({"material", file}, &out) == 0);
  CHECK_MSG(has(out, "\"refused\":1"), out);

  // One material by name, as text: its two stages joined into one pass, or kept apart.
  CHECK(run({"material", file, pictures, "--name=Textures/T/Wall"}, &out) == 0);
  CHECK_MSG(has(out, "\"refused\":false") && has(out, "passes 1; combine modulate"), out);
  CHECK(run({"material", file, pictures, "--name=textures/t/wall", "--no-join"}, &out) == 0);
  CHECK_MSG(has(out, "passes 2; combine none"), out);
  CHECK(run({"material", file, "--name=textures/t/nowhere"}, &out) == 1);
  CHECK_MSG(has(out, "next:"), out);

  // Every material's text to a file, sorted by name.
  const fs::path text = root / "book.txt";
  CHECK(run({"material", file, pictures, "--out=" + text.string()}, &out) == 0);
  CHECK_MSG(has(out, "\"out\":"), out);
  std::ifstream in(text);
  std::string line;
  std::getline(in, line);
  CHECK_MSG(has(line, "material textures/t/gone [scripts/walls.shader:"), line);
  std::getline(in, line);
  CHECK_MSG(has(line, "  refused: "), line);

  CHECK(run({"material"}, &out) == 2);
  CHECK(run({"material", (root / "absent.shader").string()}, &out) == 1);
  CHECK_MSG(has(out, "next:"), out);
  ge::test::clear_dir(root);
}
