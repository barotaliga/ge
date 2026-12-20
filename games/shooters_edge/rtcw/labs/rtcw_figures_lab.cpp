// LAB `rtcw-figures`: Return to Castle Wolfenstein's characters loaded from the game's own packs
// through the kit's readers (rtcw_figure_load.hpp) and posed on a clip of their own table
// (rtcw_figure_pose.hpp): how many of the characters the packs ship load, and a sheet of a few of
// them drawn on the CPU, each surface textured with the picture its skin names, seen from the
// front and a quarter round.
//
// `--content` is the game's base folder (its `.pk3` files, read in name order, the other
// program's packs left out: `mp_` ones for the campaign, `sp_` ones for multiplayer); with none,
// a small skeletal figure made here (a pelvis, a spine, a head on its tag and a belt on its own),
// so the smoke run needs no packs. `--release` picks the program (sp, mp), `--figures` the
// characters drawn (`model/skin`, comma separated; empty: the release's sheet), `--clip` the clip
// they play (a name of their tables; empty: each one's standing clip) and `--ms` how far
// into it. Under the multiplayer program the campaign's characters in the shared pack are counted
// too, and a table only the campaign's reader takes (a priority column) does not load there, as
// in the game. The packs stay on the player's own disk: the report names files and counts.
//
// ge:summary Lab: Return to Castle Wolfenstein's characters loaded from the packs and posed
// ge:keywords lab rtcw figure character load pose skeletal mds mdc sheet textured
// ge:skill classic labs
// ge:test tests/rtcw_figure_pose_test.cpp
#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <vector>

#include "assets/model.hpp"
#include "assets/tga.hpp"
#include "brush/jpeg.hpp"
#include "lab/lab.hpp"
#include "lab/model_view.hpp"
#include "lab/raster.hpp"
#include "morph/bone_model.hpp"
#include "morph/write.hpp"
#include "shooters_edge/rtcw/defs/rtcw_figure_load.hpp"
#include "shooters_edge/rtcw/defs/rtcw_figure_pose.hpp"
#include "vfs/zip.hpp"

namespace {

namespace cl = ge::classic;
namespace lab = ge::lab;
namespace mo = ge::morph;
namespace fs = std::filesystem;

using Files = std::map<std::string, std::vector<uint8_t>>;

constexpr double kUnitM = 0.0254;  // a model unit, metres
constexpr int kPanelW = 220, kPanelH = 300, kColumns = 6;

std::string lower(std::string s) {
  for (char& c : s) c = char(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
  return s;
}

bool starts(const std::string& s, const std::string& head) { return s.rfind(head, 0) == 0; }

bool ends(const std::string& s, const std::string& end) {
  return s.size() >= end.size() && s.compare(s.size() - end.size(), end.size(), end) == 0;
}

ge::gen3::LodFind finder(const Files& files) {
  return [&files](const std::string& name, std::vector<uint8_t>&) -> std::span<const uint8_t> {
    const auto it = files.find(lower(name));
    return it == files.end() ? std::span<const uint8_t>() : std::span<const uint8_t>(it->second);
  };
}

// Every file under `models/` of the release's packs, by lower-case path, a later pack's over an
// earlier one's.
bool load_packs(lab::Lab& l, const std::string& dir, cl::RtcwRelease release, Files& files) {
  std::vector<fs::path> packs;
  std::error_code ec;
  for (const auto& e : fs::directory_iterator(dir, ec)) {
    const std::string name = lower(e.path().filename().string());
    if (!e.is_regular_file() || !ends(name, ".pk3")) continue;
    if (starts(name, release == cl::RtcwRelease::kSingle ? "mp_" : "sp_")) continue;
    packs.push_back(e.path());
  }
  std::sort(packs.begin(), packs.end());
  if (packs.empty()) {
    l.fail("rtcw-figures: no .pk3 in " + dir, "next: point --content at the game's base folder");
    return false;
  }
  for (const fs::path& p : packs) {
    std::ifstream in(p, std::ios::binary);
    std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)),
                               std::istreambuf_iterator<char>());
    ge::vfs::Zip zip;
    std::string error;
    if (bytes.empty() || !ge::vfs::read_zip(bytes, &zip, &error)) {
      l.fail("rtcw-figures: " + p.string() + " does not read as a zip: " + error,
             "next: check the pack is whole");
      return false;
    }
    for (const ge::vfs::ZipEntry& e : zip.entries) {
      const std::string path = lower(e.name);
      if (!starts(path, "models/")) continue;
      std::vector<uint8_t> file;
      if (ge::vfs::zip_unpack(bytes, e, &file, &error)) files[path] = std::move(file);
    }
  }
  return true;
}

// The fixture: a skeletal guard with a head on the spine's tag and a belt on the pelvis's.
mo::Model triangle(float size, const char* surface) {
  mo::Model m;
  m.st = {0, 0, 1, 0, 0, 1};
  m.indices = {0, 1, 2};
  m.source_vertex = {0, 1, 2};
  mo::Frame f;
  f.positions = {0, -size, 0, 0, size, 0, 0, 0, size * 2};
  m.frames = {f};
  mo::Surface s;
  s.name = surface;
  s.vertex_count = s.index_count = 3;
  m.surfaces = {s};
  return m;
}

void fixture(Files& files) {
  mo::BoneModel b;
  b.bones = {{"pelvis", -1, 0, 0, false}, {"spine", 0, 1, 30, false}};
  for (int f = 0; f < 2; f++) {
    mo::BoneModel::Frame fr;
    fr.root = {0, 0, 20};
    fr.radius = 40;
    fr.bones.resize(2);
    for (auto& bf : fr.bones) bf.toward = {-90, 0};
    fr.bones[1].angles = {0, f == 1 ? 30.0f : 0.0f, 0};
    b.frames.push_back(fr);
  }
  mo::BoneModel::Surface s;
  s.name = "u_body";
  s.fewest_vertices = 4;
  const float at[4][3] = {{0, -10, -40}, {0, 10, -40}, {0, 10, 0}, {0, -10, 0}};
  for (const auto& o : at) {
    mo::BoneModel::Vertex v;
    v.normal = {1, 0, 0};
    v.st = {o[1] < 0 ? 0.0f : 1.0f, o[2] < 0 ? 1.0f : 0.0f};  // the picture once over the body
    v.first_weight = uint32_t(s.weights.size());
    v.weight_count = 1;
    s.weights.push_back({1, 1, {o[0], o[1], o[2]}});
    s.vertices.push_back(v);
  }
  s.indices = {0, 1, 2, 0, 2, 3};
  s.collapse = {0, 0, 1, 2};
  s.bone_refs = {0, 1};
  b.surfaces = {s};
  b.tags = {{"tag_head", 1}, {"tag_bright", 0}};
  const std::string dir = "models/players/guard/";
  const auto text = [](const std::string& t) { return std::vector<uint8_t>(t.begin(), t.end()); };
  files[dir + "body.mds"] = mo::write_bone_model(b);
  files[dir + "body_default.skin"] = text("u_body," + dir + "body.tga\nmd3_beltr,belt.md3\n");
  files[dir + "head_default.skin"] = text("h_head,head.tga\n");
  ge::assets::Image check;  // the body's picture: 4 x 4 squares of two greens, so uv shows
  check.width = 4;
  check.height = 4;
  for (int y = 0; y < 4; ++y)
    for (int x = 0; x < 4; ++x)
      for (uint8_t c : (x + y) % 2 ? std::array<uint8_t, 4>{60, 110, 60, 255}
                                   : std::array<uint8_t, 4>{150, 190, 120, 255})
        check.rgba.push_back(c);
  files[dir + "body.tga"] = ge::assets::encode_tga(check);
  files[dir + "head.mdc"] = mo::write_model3(triangle(6, "h_head"));
  files[dir + "belt.md3"] = mo::write_model3(triangle(3, "belt"));
  files[dir + "wolfanim.cfg"] =
      text("VERSION 2\nSKELETAL\nSTARTANIMS\nstand 0 2 2 4 0\nENDANIMS\n");
}

// The characters the packs ship: model and body skin, a skin each `body_` (or `lower_`) file.
std::vector<std::pair<std::string, std::string>> shipped(const Files& files) {
  std::set<std::pair<std::string, std::string>> out;
  for (const auto& [path, bytes] : files) {
    if (!starts(path, "models/players/") || !ends(path, ".skin")) continue;
    const std::string rest = path.substr(15);
    const size_t slash = rest.find('/');
    if (slash == std::string::npos) continue;
    const std::string model = rest.substr(0, slash), file = rest.substr(slash + 1);
    for (const std::string head : {"body_", "lower_"})
      if (starts(file, head) && file.find('/') == std::string::npos)
        out.insert({model, file.substr(head.size(), file.size() - head.size() - 5)});
  }
  return {out.begin(), out.end()};
}

// The head skin a character is shown with: its own skin's, else the default, else the first the
// folder ships (the casts name theirs; the files carry no default for some).
std::string head_for(const Files& files, const std::string& model, const std::string& skin) {
  const std::string dir = "models/players/" + model + "/head_";
  if (files.count(dir + skin + ".skin")) return skin;
  if (files.count(dir + "default.skin")) return "default";
  const auto it = files.lower_bound(dir);
  if (it != files.end() && starts(it->first, dir) && ends(it->first, ".skin"))
    return it->first.substr(dir.size(), it->first.size() - dir.size() - 5);
  return "default";
}

// The picture a material names (its `.tga`, else its `.jpg`); none when the packs give neither.
// Models name theirs with either slash (the multiplayer helmets with backslashes).
std::optional<ge::assets::Image> picture(const Files& files, const std::string& material) {
  std::string stem = lower(material);
  std::replace(stem.begin(), stem.end(), '\\', '/');
  if (ends(stem, ".tga") || ends(stem, ".jpg")) stem.resize(stem.size() - 4);
  std::optional<ge::assets::Image> image;
  if (auto it = files.find(stem + ".tga"); it != files.end())
    image = ge::assets::decode_tga(it->second);
  if (!image)
    if (auto it = files.find(stem + ".jpg"); it != files.end())
      image = ge::brush::decode_jpeg(it->second);
  if (image && image->rgba.empty()) image.reset();
  return image;
}

// A posed figure as the model view's shape (x ahead, z up in the figure; the view's y up and z
// toward its front, so the figure faces the eye at azimuth 0), with a material a surface.
void to_shape(const Files& files, const cl::RtcwPosedFigure& posed, lab::Shape* shape,
              ge::assets::Model* model) {
  *shape = {};
  *model = {};
  std::map<std::string, uint8_t> index;
  for (const cl::RtcwMesh& m : posed.meshes) {
    auto it = index.find(m.material);
    if (it == index.end()) {
      if (model->materials.size() >= 255) continue;
      ge::assets::Material mat;
      mat.name = m.material;
      if (std::optional<ge::assets::Image> image = picture(files, m.material)) {
        mat.texture = int32_t(model->images.size());
        model->images.push_back(std::move(*image));
      } else {
        for (float& c : mat.rgb) c = 0.4f;  // grey where the packs give no picture
      }
      it = index.emplace(m.material, uint8_t(model->materials.size())).first;
      model->materials.push_back(mat);
    }
    const uint32_t base = uint32_t(shape->pos.size() / 3);
    for (size_t v = 0; v + 2 < m.positions.size(); v += 3) {
      const float* p = &m.positions[v];
      const float* n = &m.normals[v];
      for (float c : {p[1], p[2], p[0]}) shape->pos.push_back(float(c * kUnitM));
      for (float c : {n[1], n[2], n[0]}) shape->nrm.push_back(c);
      shape->part.push_back(it->second);
      shape->top.push_back(0);
    }
    for (size_t v = 0; v + 1 < m.st.size(); v += 2) {
      shape->uv.push_back(m.st[v]);
      shape->uv.push_back(m.st[v + 1]);
    }
    for (uint32_t i : m.indices) shape->idx.push_back(base + i);
  }
}

// The clip a figure is shown standing on: its first `stand` clip, else its first `idle`, `relaxed`
// or `alert` one, else its first that is not a death, a fall or a jump.
int first_stand(const cl::RtcwFigure& f) {
  for (const char* head : {"stand", "idle", "relaxed", "alert"})
    for (size_t i = 0; i < f.table.clips.size(); ++i)
      if (starts(f.table.clips[i].name, head)) return int(i);
  for (size_t i = 0; i < f.table.clips.size(); ++i) {
    const std::string& n = f.table.clips[i].name;
    if (n.find("death") == std::string::npos && n.find("dead") == std::string::npos &&
        n.find("jump") == std::string::npos && n.find("fall") == std::string::npos)
      return int(i);
  }
  return f.table.clips.empty() ? -1 : 0;
}

std::vector<std::string> split(const std::string& s) {
  std::vector<std::string> out;
  size_t at = 0;
  while (at <= s.size()) {
    const size_t comma = std::min(s.find(',', at), s.size());
    if (comma > at) out.push_back(s.substr(at, comma - at));
    at = comma + 1;
  }
  return out;
}

void run(lab::Lab& l) {
  const bool mp = l.arg("release") == "mp";
  const cl::RtcwRelease release = mp ? cl::RtcwRelease::kMulti : cl::RtcwRelease::kSingle;
  const cl::RtcwFigureFallback fallback =
      mp ? cl::RtcwFigureFallback::kTeam : cl::RtcwFigureFallback::kSinglePlayer;
  Files files;
  const std::string content = l.arg("content");
  if (content.empty()) {
    fixture(files);
  } else if (!load_packs(l, content, release, files)) {
    return;
  }
  const ge::gen3::LodFind find = finder(files);

  // Every shipped character loaded.
  const auto all = shipped(files);
  int loaded = 0, fell_back = 0, skeletal = 0, accessories = 0;
  lab::LabTable failed{"Characters that did not load", {"model/skin", "why"}, {}};
  for (const auto& [model, skin] : all) {
    cl::RtcwFigure fig;
    std::string why;
    if (!cl::load_rtcw_figure(find, model, skin, head_for(files, model, skin), fallback, release,
                              &fig, &why)) {
      std::string name = model;
      name.append("/").append(skin);
      failed.rows.push_back({name, why});
      continue;
    }
    ++loaded;
    if (fig.files.model != model || fig.files.skin != skin) ++fell_back;
    if (fig.files.skeletal) ++skeletal;
    for (const cl::RtcwHung& h : fig.acc) accessories += h.model.levels.empty() ? 0 : 1;
  }
  l.metric("characters", double(all.size()), "count");
  l.metric("loaded", double(loaded), "count");
  l.metric("fell-back", double(fell_back), "count");
  l.metric("skeletal", double(skeletal), "count");
  l.metric("accessories-hung", double(accessories), "count");
  if (!failed.rows.empty()) l.table(failed);

  // The sheet.
  std::vector<std::string> names = split(l.arg("figures"));
  if (names.empty()) {
    if (content.empty()) {
      names = {"guard/default"};
    } else if (mp) {
      names = {"multi/bluesoldier1",      "multi/bluemedic1",         "multi/blueengineer1",
               "multi/bluelieutenant1",   "multi_axis/redsoldier1",   "multi_axis/redmedic1",
               "multi_axis/redengineer1", "multi_axis/redlieutenant1"};
    } else {
      names = {"bj2/default",          "infantryss/default", "eliteguard/default",
               "blackguard/default",   "officerss/default",  "venom/default",
               "zombie/default",       "loper/default",      "supersoldier/default",
               "protosoldier/default", "heinrich/default",   "beast/default"};
    }
  }
  const int rows = int((names.size() + kColumns - 1) / kColumns);
  const int columns = int(std::min<size_t>(names.size(), kColumns));
  lab::Picture sheet = lab::create_picture(columns * kPanelW, rows * 2 * kPanelH, {24, 26, 32});
  lab::LabTable drawn{
      "Characters drawn", {"model/skin", "clip", "frames", "meshes", "triangles"}, {}};
  const std::string clip_name = lower(l.arg("clip"));
  const int32_t ms = int32_t(l.arg_num("ms"));
  for (size_t i = 0; i < names.size(); ++i) {
    const size_t slash = names[i].find('/');
    const std::string model = names[i].substr(0, slash);
    const std::string skin = slash == std::string::npos ? "default" : names[i].substr(slash + 1);
    cl::RtcwFigure fig;
    std::string why;
    if (!cl::load_rtcw_figure(find, model, skin, head_for(files, model, skin), fallback, release,
                              &fig, &why)) {
      l.note("not drawn: " + names[i] + ": " + why);
      continue;
    }
    cl::RtcwFigurePose pose;
    pose.legs_clip = pose.torso_clip =
        clip_name.empty() ? first_stand(fig) : cl::rtcw_clip_index(fig.table, clip_name);
    pose.legs_ms = pose.torso_ms = ms;
    cl::RtcwPosedFigure posed;
    cl::pose_rtcw_figure(fig, pose, &posed);
    lab::Shape shape;
    ge::assets::Model look;
    to_shape(files, posed, &shape, &look);
    size_t triangles = shape.idx.size() / 3;
    const ge::assets::Box box = lab::shape_box(shape);
    lab::ViewStyle style;
    const int x0 = int(i % kColumns) * kPanelW, y0 = int(i / kColumns) * 2 * kPanelH;
    for (int view = 0; view < 2; ++view) {
      const lab::ViewCam cam =
          lab::orbit_cam(box, view == 0 ? 0 : 35, 8, 30, 0.9, double(kPanelW) / kPanelH);
      lab::draw_shape(sheet, x0, y0 + view * kPanelH, kPanelW, kPanelH, cam, look, shape, style,
                      box.min[1]);
    }
    lab::draw_text(sheet, x0 + 4, y0 + 4, names[i], {230, 230, 230});
    const std::string clip = pose.legs_clip >= 0 && pose.legs_clip < int(fig.table.clips.size())
                                 ? fig.table.clips[size_t(pose.legs_clip)].name
                                 : "(frame 0)";
    const mo::FramePair at = pose.legs_clip >= 0 && pose.legs_clip < int(fig.table.clips.size())
                                 ? cl::rtcw_clip_frames(fig.table.clips[size_t(pose.legs_clip)], ms)
                                 : mo::FramePair{};
    drawn.rows.push_back({names[i], clip, std::to_string(at.from) + "-" + std::to_string(at.to),
                          std::to_string(posed.meshes.size()), std::to_string(triangles)});
  }
  l.table(drawn);
  l.shot(
      {"sheet",
       mp ? "RTCW MULTIPLAYER CHARACTERS" : "RTCW CHARACTERS",
       "Characters loaded from the packs through the kit's readers and posed on a clip of "
       "their own tables: each surface textured with its skin's picture, from the front (top) and "
       "35 degrees round (bottom).",
       "heads on necks, belts and packs on their hips and backs, bodies standing on the floor "
       "line, no surface flung away from the body",
       {{"release", mp ? "mp" : "sp"},
        {"clip", clip_name.empty() ? "standing" : clip_name},
        {"ms", std::to_string(ms)},
        {"content", content.empty() ? "fixture" : "packs"}}},
      sheet);
  if (!content.empty() && loaded == 0)
    l.fail("rtcw-figures: no character loaded", "next: read the table of failures");
}

const lab::LabSpec kSpec{
    "rtcw-figures",
    lab::LabKind::picture,
    "game:shooters_edge",
    "games/shooters_edge/rtcw/defs/rtcw_figure_load, rtcw_figure_pose (characters through the "
    "kit's skin, compressed and skeletal model readers)",
    "classic",
    "Do Return to Castle Wolfenstein's characters load from the packs and stand posed, every "
    "part hung where it belongs?",
    {
        {"content", "", "the game's base folder of .pk3 files (none: a fixture figure)"},
        {"release", "sp", "sp or mp: whose packs and default character"},
        {"figures", "", "model/skin list drawn (empty: the release's sheet)"},
        {"clip", "", "the clip played (empty: each figure's standing clip)"},
        {"ms", "400", "how far into the clip, ms"},
    },
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
