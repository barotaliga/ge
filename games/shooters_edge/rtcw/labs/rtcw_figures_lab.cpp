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
// into it (an armed figure stands on its weapon's standing clip). `--weapons` names the weapon each
// drawn character holds (a folder of `models/weapons2/`, comma separated, one a character in order;
// `-` or a missing one: none; empty: the release's sheet's), on the torso's weapon tag with the
// item's skeletal model where the program has one, and `--flash` shows each weapon's flash. Under
// the multiplayer program the campaign's characters in the shared pack are counted too, and a table
// only the campaign's reader takes (a priority column) does not load there, as in the game. The
// packs stay on the player's own disk: the report names files and counts.
//
// ge:summary Lab: Return to Castle Wolfenstein's characters loaded from the packs and posed
// ge:keywords lab rtcw figure character load pose skeletal mds mdc sheet textured weapon flash
// ge:skill classic labs
// ge:test tests/rtcw_figure_pose_test.cpp
#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <vector>

#include "assets/model.hpp"
#include "assets/tga.hpp"
#include "brush/jpeg.hpp"
#include "core/prng.hpp"
#include "lab/lab.hpp"
#include "lab/model_view.hpp"
#include "lab/raster.hpp"
#include "morph/bone_model.hpp"
#include "morph/read.hpp"
#include "morph/write.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/load_order.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/rtcw/defs/rtcw_figure_armour.hpp"
#include "shooters_edge/rtcw/defs/rtcw_figure_head.hpp"
#include "shooters_edge/rtcw/defs/rtcw_figure_load.hpp"
#include "shooters_edge/rtcw/defs/rtcw_figure_pose.hpp"
#include "vfs/search.hpp"
#include "vfs/zip.hpp"

namespace {

namespace cl = ge::classic;
namespace lab = ge::lab;
namespace mo = ge::morph;
namespace ct = ge::classic::content;
namespace fs = std::filesystem;

// The game's files as the game itself finds them: its packs on the content layer's search path.
using Files = ct::SearchPath;

constexpr double kUnitM = 0.0254;  // a model unit, metres
constexpr int kPanelW = 220, kPanelH = 300, kColumns = 6;

std::string lower(std::string s) {
  for (char& c : s) c = char(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
  return s;
}

bool starts(const std::string& s, const std::string& head) { return s.rfind(head, 0) == 0; }

ge::gen3::LodFind finder(const Files& files) {
  return [&files](const std::string& name, std::vector<uint8_t>& store) {
    return ct::find_file(files, name, store);
  };
}

// Every file under `models/` of the release's packs, by lower-case path, a later pack's over an
// earlier one's.
bool load_packs(lab::Lab& l, const std::string& dir, bool multiplayer, Files& files) {
  const ct::Profile* rtcw = ct::find_profile("rtcw");
  const fs::path folder = fs::path(dir).lexically_normal();
  const fs::path base = folder.filename().empty() ? folder.parent_path() : folder;
  std::string error;
  if (rtcw == nullptr ||
      !ge::vfs::add_game(&files.vfs, base.parent_path().string(), base.filename().string(), &error,
                         ct::load_order_of(*rtcw, multiplayer).layout)) {
    l.fail("rtcw-figures: " + dir + " does not open as the game's folder: " + error,
           "next: point --content at the game's base folder (its .pk3 files)");
    return false;
  }
  if (ct::archive_paths(files).empty()) {
    l.fail("rtcw-figures: no .pk3 in " + dir, "next: point --content at the game's base folder");
    return false;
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

void fixture(Files& path) {
  std::map<std::string, std::vector<uint8_t>> files;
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
  b.tags = {{"tag_head", 1}, {"tag_bright", 0}, {"tag_weapon", 1}};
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
  mo::Model gun = triangle(4, "gun");  // a gun with its muzzle 8 ahead
  gun.tag_names = {"tag_flash"};
  mo::TagPose muzzle;
  muzzle.origin = {0, 0, 8};
  gun.frames[0].tags = {muzzle};
  files["models/weapons2/gun/gun.md3"] = mo::write_model3(gun);
  files["models/weapons2/gun/gun_flash.md3"] = mo::write_model3(triangle(2, "flash"));
  files[dir + "wolfanim.cfg"] =
      text("VERSION 2\nSKELETAL\nSTARTANIMS\nstand 0 2 2 4 0\nENDANIMS\n");
  std::vector<std::pair<std::string, std::vector<uint8_t>>> entries(files.begin(), files.end());
  std::string error;
  ct::add_archive(path, "fixture.pk3", ge::vfs::write_stored_zip(entries), error);
}

// The characters the packs ship: model and body skin, a skin each `body_` (or `lower_`) file.
std::vector<std::pair<std::string, std::string>> shipped(const Files& files) {
  std::vector<std::pair<std::string, std::string>> out;
  for (const std::string& model : ct::folders_in(files, "models/players/")) {
    const std::string dir = "models/players/" + model + "/";
    std::set<std::string> skins;
    for (const std::string& path : ct::files_in(files, dir, ".skin")) {
      const std::string file = path.substr(dir.size());
      for (const std::string head : {"body_", "lower_"})
        if (starts(file, head))
          skins.insert(file.substr(head.size(), file.size() - head.size() - 5));
    }
    for (const std::string& skin : skins) out.push_back({model, skin});
  }
  return out;
}

// The head skin a character is shown with: its own skin's, else the default, else the first the
// folder ships (the casts name theirs; the files carry no default for some).
std::string head_for(const Files& files, const std::string& model, const std::string& skin) {
  const std::string dir = "models/players/" + model + "/";
  std::vector<uint8_t> store;
  if (!ct::find_file(files, dir + "head_" + skin + ".skin", store).empty()) return skin;
  if (!ct::find_file(files, dir + "head_default.skin", store).empty()) return "default";
  for (const std::string& path : ct::files_in(files, dir, ".skin"))
    if (starts(path, dir + "head_"))
      return path.substr(dir.size() + 5, path.size() - dir.size() - 10);
  return "default";
}

// The picture a material names, as the game finds it (a `.tga` name read from its `.jpg` when the
// packs keep that, either slash); none when the packs give neither.
std::optional<ge::assets::Image> picture(const Files& files, const std::string& material) {
  return ct::open_picture(files, material);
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
// A table of legs and torso clips with no standing clip of its own (the loper's): its idle legs
// and standing torso; -1 when it lacks either.
int part_stand(const cl::RtcwFigure& f, bool torso) {
  for (const char* head : {"stand", "idle", "relaxed", "alert"})
    for (const cl::RtcwClip& c : f.table.clips)
      if (starts(c.name, head)) return -1;
  const int at = cl::rtcw_clip_index(f.table, torso ? "torso_stand" : "legs_idle");
  return at >= 0 && cl::rtcw_clip_index(f.table, torso ? "legs_idle" : "torso_stand") >= 0 ? at
                                                                                           : -1;
}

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

// The weapon in `folder` of `models/weapons2/` as an item names it: its third-person model and its
// skeletal figures' one (the multiplayer items'); the Venom's barrel turns on it.
cl::RtcwWeaponNames weapon_names(const std::string& folder, bool multiplayer) {
  const std::string dir = "models/weapons2/" + folder + "/";
  const std::string stem = folder == "panzerfaust" ? "pf" : folder;
  return {.third_person = dir + stem + ".md3",
          .skeletal = multiplayer ? dir + "ss_" + stem + ".md3" : std::string(),
          .spun_barrel = folder == "venom"};
}

// The clip an armed figure stands on: its table's standing clip for the weapon's kind (the Venom's
// own, else the machine gun's), else its standing clip.
int armed_stand(const cl::RtcwFigure& f, const std::string& weapon) {
  const int own =
      cl::rtcw_clip_index(f.table, weapon == "venom" ? "stand_venom" : "stand_machinegun");
  return own >= 0 ? own : first_stand(f);
}

// The armour a character's folder wears: the heavy casts' sets.
cl::RtcwArmourSet armour_of(const std::string& model) {
  if (model == "protosoldier") return cl::RtcwArmourSet::kProto;
  if (model == "supersoldier") return cl::RtcwArmourSet::kSuper;
  if (model == "heinrich") return cl::RtcwArmourSet::kHeinrich;
  return cl::RtcwArmourSet::kNone;
}

// Every model in the packs read by the kit's readers: the vertex models (`.md3`, compressed
// `.mdc`) and the skeletal ones (`.mds`), each counted, each refusal listed with why.
void every_model(lab::Lab& l, const Files& files) {
  lab::LabTable refused{"Models in the packs that did not read", {"file", "why"}, {}};
  std::map<std::string, std::array<int, 2>> kinds;  // extension: files, read
  std::vector<uint8_t> store;
  for (const ge::vfs::Listed& f : ge::vfs::list(files.vfs)) {
    const std::string name(f.name);
    const size_t dot = name.rfind('.');
    if (dot == std::string::npos) continue;
    const std::string ext = name.substr(dot + 1);
    if (ext != "md3" && ext != "mdc" && ext != "mds") continue;
    std::array<int, 2>& count = kinds[ext];
    ++count[0];
    const std::span<const uint8_t> bytes = ct::find_file(files, name, store);
    std::string why;
    bool ok = false;
    if (ext == "mds") {
      mo::BoneModel body;
      ok = mo::read_bone_model(bytes, name, &body, &why);
    } else {
      mo::Model model;
      ok = mo::read_model(bytes, name, &model, &why);
    }
    if (ok)
      ++count[1];
    else if (refused.rows.size() < 40)
      refused.rows.push_back({name, why});
  }
  lab::LabTable read{"Every model in the packs", {"kind", "files", "read"}, {}};
  int all = 0, ok = 0;
  for (const auto& [ext, count] : kinds) {
    read.rows.push_back({ext, std::to_string(count[0]), std::to_string(count[1])});
    all += count[0];
    ok += count[1];
  }
  l.table(read);
  if (!refused.rows.empty()) l.table(refused);
  l.metric("models", double(all), "count");
  l.metric("models-read", double(ok), "count");
}

// One character's face: its head frames, then talking to a made voice (above).
void faces(lab::Lab& l, const Files& files, const ge::gen3::LodFind& find, const std::string& name,
           cl::RtcwFigureFallback fallback, cl::RtcwRelease release) {
  const size_t slash = name.find('/');
  const std::string model = name.substr(0, slash);
  const std::string skin = slash == std::string::npos ? "default" : name.substr(slash + 1);
  cl::RtcwFigure fig;
  std::string why;
  if (!cl::load_rtcw_figure(find, model, skin, head_for(files, model, skin), fallback, release,
                            &fig, &why) ||
      fig.head.model.levels.empty()) {
    l.note("no face drawn: " + name + ": " + why);
    return;
  }
  const int frames = int(fig.head.model.levels[0].frames.size());
  constexpr int kFace = 110, kAcross = 8, kRowsDrawn = 3;
  lab::Picture sheet = lab::create_picture(kAcross * kFace, kRowsDrawn * kFace, {24, 26, 32});
  const auto draw_face = [&](int x, int y, const mo::FramePair& at, bool blink,
                             const std::string& label) {
    cl::RtcwFigurePose pose;
    pose.head_frames = at;
    pose.blink = blink;
    cl::RtcwPosedFigure posed;
    cl::pose_rtcw_figure(fig, pose, &posed);
    std::erase_if(posed.meshes,
                  [](const cl::RtcwMesh& m) { return m.part != "head" && m.part != "tag_mouth"; });
    lab::Shape shape;
    ge::assets::Model look;
    to_shape(files, posed, &shape, &look);
    const ge::assets::Box box = lab::shape_box(shape);
    const lab::ViewCam cam = lab::orbit_cam(box, 20, 5, 30, 0.95, 1.0);
    lab::draw_shape(sheet, x, y, kFace, kFace, cam, look, shape, lab::ViewStyle{}, box.min[1]);
    lab::draw_text(sheet, x + 3, y + 3, label, {230, 230, 230});
  };
  for (int k = 0; k < 2 * kAcross; ++k) {
    const int frame = std::min(k, frames - 1);
    draw_face((k % kAcross) * kFace, (k / kAcross) * kFace, {frame, frame, 0}, false,
              std::to_string(frame));
  }
  // Talking: a voice swelling and falling over two seconds, the face stepped every 10 ms.
  cl::RtcwHeadClock clock;
  ge::core::Rng rng = ge::core::make_rng(77);
  const auto draw = [&rng]() { return int32_t(ge::core::next(rng) * 32768.0); };
  int blinks = 0, shown = 0;
  for (int32_t now = 10; now <= 2000 && shown < kAcross; now += 10) {
    const int32_t phase = (now / 10) % 50;
    const int32_t voice = phase < 25 ? phase * 10 : (50 - phase) * 10;
    cl::RtcwHeadNow at = cl::step_rtcw_head(
        clock, {.now = now, .voice = voice, .first = fig.table.head_clips[0].first}, draw);
    at.frames.from = std::min(at.frames.from, frames - 1);
    at.frames.to = std::min(at.frames.to, frames - 1);
    blinks += at.blink ? 1 : 0;
    if (now % 250 == 0) {
      draw_face(shown * kFace, 2 * kFace, at.frames, at.blink,
                std::to_string(now) + "ms" + (at.blink ? " blink" : ""));
      ++shown;
    }
  }
  l.metric("head-frames", double(frames), "count");
  l.metric("blink-steps", double(blinks), "count");
  l.shot({"faces",
          "RTCW FACE: " + name,
          "The head's frames (top two rows: the neutral and the happy mouths, closed to wide), "
          "then the face talking to a made voice through the game's face clock, every 250 ms.",
          "mouths opening across each row, the talking strip's mouths following the voice, eyes "
          "shut where it says blink, the face never torn from its frames",
          {{"face", name}}},
         sheet);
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
  } else if (!load_packs(l, content, mp, files)) {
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
  std::vector<std::string> weapons = split(l.arg("weapons"));
  const bool sheet_default = names.empty();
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
  if (weapons.empty() && sheet_default) {
    // What each holds in the game; the creatures that draw no weapon of their own hold none.
    if (content.empty()) {
      weapons = {"gun"};
    } else if (mp) {
      weapons = {"thompson", "thompson", "thompson", "thompson", "mp40", "mp40", "mp40", "mp40"};
    } else {
      weapons = {"mp40", "mp40", "sten", "mp40", "luger", "venom"};
    }
  }
  const bool flash = l.arg("flash") == "1";
  const int32_t damage = int32_t(l.arg_num("damage"));
  int armed = 0, plated = 0, spinners = 0;
  const int rows = int((names.size() + kColumns - 1) / kColumns);
  const int columns = int(std::min<size_t>(names.size(), kColumns));
  lab::Picture sheet = lab::create_picture(columns * kPanelW, rows * 2 * kPanelH, {24, 26, 32});
  lab::LabTable drawn{
      "Characters drawn", {"model/skin", "clip", "frames", "weapon", "meshes", "triangles"}, {}};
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
    pose.legs_ms = pose.torso_ms = ms;
    pose.spinner_yaw = cl::rtcw_spinner_yaw(ms, false);
    if (!fig.spinner.levels.empty()) ++spinners;
    cl::RtcwHeldWeapon held;
    std::string weapon = i < weapons.size() ? weapons[i] : "-";
    if (weapon != "-" && !weapon.empty()) {
      std::string fault;
      if (cl::load_rtcw_weapon(find, weapon_names(weapon, mp), fig.files.skeletal, &held, &fault)) {
        pose.weapon = &held;
        pose.flash = flash;
        ++armed;
      } else {
        l.note("no weapon for " + names[i] + ": " + fault);
        weapon = "-";
      }
    }
    cl::RtcwArmour armour;
    if (armour_of(model) != cl::RtcwArmourSet::kNone &&
        cl::load_rtcw_armour(find, armour_of(model), model, &armour) > 0) {
      pose.armour = &armour;
      pose.damage = damage;
      ++plated;
    }
    pose.legs_clip = pose.torso_clip = !clip_name.empty()
                                           ? cl::rtcw_clip_index(fig.table, clip_name)
                                       : pose.weapon ? armed_stand(fig, weapon)
                                                     : first_stand(fig);
    if (clip_name.empty() && !pose.weapon && part_stand(fig, false) >= 0) {
      pose.legs_clip = part_stand(fig, false);
      pose.torso_clip = part_stand(fig, true);
    }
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
                          weapon == "-" ? std::string("-") : held.gun_path,
                          std::to_string(posed.meshes.size()), std::to_string(triangles)});
  }
  l.table(drawn);
  l.metric("armed", double(armed), "count");
  l.metric("spinners", double(spinners), "count");
  l.metric("armoured", double(plated), "count");
  l.shot(
      {"sheet",
       mp ? "RTCW MULTIPLAYER CHARACTERS" : "RTCW CHARACTERS",
       "Characters loaded from the packs through the kit's readers and posed on a clip of "
       "their own tables: each surface textured with its skin's picture, from the front (top) and "
       "35 degrees round (bottom).",
       "heads on necks, belts and packs on their hips and backs, armour plates on the heavy "
       "casts' limbs, weapons in the right hand at "
       "their own size, bodies standing on the floor line, no surface flung away from the body",
       {{"release", mp ? "mp" : "sp"},
        {"clip", clip_name.empty() ? "standing" : clip_name},
        {"ms", std::to_string(ms)},
        {"flash", flash ? "1" : "0"},
        {"damage", std::to_string(damage)},
        {"content", content.empty() ? "fixture" : "packs"}}},
      sheet);
  const std::string face = l.arg("face");
  faces(l, files, find, face.empty() ? names.front() : face, fallback, release);
  every_model(l, files);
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
        {"weapons", "", "weapon folder a character, in order (- none; empty: the sheet's)"},
        {"flash", "0", "1: each weapon's flash shown"},
        {"damage", "0", "the heavy casts' damage bits (each plate whole, cracked or broken)"},
        {"face", "", "model/skin whose face is drawn (empty: the sheet's first)"},
    },
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
