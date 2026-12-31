// LAB `se-item-judge`: ARE OUR ARMOUR, HEALTH AND WEAPONS THEIR OWN WORK? The sheets the judge of
// an original asset compares on (the original-assets skill, step 6): each file of a game that one
// of ours stands in for (classic/own_items.hpp's rows), out of the player's packs, and ours, drawn
// the same way by the CPU model view: one camera, one even light, one scale (the bar at a row's
// left is ten map units), the existing one in the upper row and ours in the lower.
//
//   labs se-item-judge --base=<install> --content=q2 --items=vitals --out=<scratch>
//
// `--items=weapons`: our weapons as they lie on the floor, their ammunition's boxes and what they
// throw (classic/own_weapons.hpp), each beside the game's file it stands in for, held ones too.
//
// - `<item>-<file>`: from the front, 45, its right, the back, above and below; then as outlines.
// - `small`: every one at the size a player sees it across a room, shown larger.
// - `pictures`: our pictures flat (marks and letters are looked for here).
//
// A part whose material is a script and no picture is drawn in plain grey, and its sheet's caption
// says so: its shape is judged here, its colours by the judge in the pack's scripts and pictures.
//
// ONLY THE JUDGE LOOKS AT THESE. They show the existing assets, so whoever designs ours never opens
// them, and they are never committed or published. Without `--base` ours is drawn in both rows:
// that is how the lab itself is worked on.
//
// ge:summary Lab: the games' own armour and health and ours drawn alike, for an asset's judge
// ge:keywords lab se-item-judge original-assets judge resemblance likeness pickup armour health
// ge:keywords silhouette side-by-side compare own-items vitals private one-scale
// ge:skill original-assets labs
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <optional>
#include <string>
#include <vector>

#include "assets/model.hpp"
#include "assets/pcx.hpp"
#include "core/libm/libm.hpp"
#include "lab/lab.hpp"
#include "lab/model_view.hpp"
#include "lab/raster.hpp"
#include "morph/smooth.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classic/own_items.hpp"
#include "shooters_edge/classic/own_weapons.hpp"
#include "shooters_edge/client/content/files.hpp"

namespace {

namespace gl = ge::lab;
namespace as = ge::assets;
namespace br = ge::bsp;
namespace cc = ge::classic::content;
namespace cl = ge::classic;
namespace mo = ge::morph;
namespace client = shooters_edge::client;

constexpr int kLabel = 14, kCell = 230;
constexpr float kM = float(1 / cl::kOwnItemUnitsAMetre);
const gl::Rgba kGround{150, 152, 156}, kInk{20, 20, 24};

// One item: its triangles in the model view's space (metres, the front along +z) and what it wears.
struct Thing {
  std::string name;
  gl::Shape shape;
  as::Model look;
};

int wear(as::Model& m, std::optional<as::Image> picture, float light) {
  as::Material mat;
  mat.name = "part";
  mat.texture = picture ? int(m.images.size()) : -1;
  for (float& c : mat.rgb) c = picture ? light : 0.35f * light;
  if (picture) m.images.push_back(std::move(*picture));
  m.materials.push_back(std::move(mat));
  return int(m.materials.size()) - 1;
}

void add_vertex(gl::Shape& s, const float* p, const float* n, float u, float v, int part) {
  s.pos.insert(s.pos.end(), {-p[1] * kM, p[2] * kM, p[0] * kM});
  s.nrm.insert(s.nrm.end(), {-n[1], n[2], n[0]});
  s.uv.insert(s.uv.end(), {u, v});
  s.part.push_back(uint8_t(part));
  s.top.push_back(0);
}

// `m`'s first frame added to `t`, each vertex in the material `part_of` gives it.
void add_morph(Thing& t, const mo::Model& m, const std::vector<float>& normals,
               const std::vector<uint8_t>& part_of) {
  const auto base = uint32_t(t.shape.part.size());
  for (size_t v = 0; v < m.vertex_count(); v++)
    add_vertex(t.shape, &m.frames[0].positions[v * 3], &normals[v * 3], m.st[v * 2],
               m.st[v * 2 + 1], part_of[v]);
  for (size_t i = 0; i + 2 < m.indices.size(); i += 3)
    for (const size_t k : {size_t{0}, size_t{2}, size_t{1}})
      t.shape.idx.push_back(base + m.indices[i + k]);
}

struct Files {
  client::SearchPath path;
  std::vector<uint8_t> palette;
};

// The game's one palette: a table of its own, or the one a picture of the pack carries.
std::vector<uint8_t> game_palette(const client::SearchPath& path) {
  std::vector<uint8_t> store;
  const auto table = client::find_file(path, "gfx/palette.lmp", store);
  if (!table.empty()) return {table.begin(), table.end()};
  constexpr const char* kCarrier = "pics/colormap.pcx";
  as::IndexedImage img;
  std::string error;
  const auto bytes = client::find_file(path, kCarrier, store);
  if (bytes.empty() || !as::decode_pcx(bytes, kCarrier, &img, &error)) return {};
  return img.palette;
}

as::Image coloured(const std::vector<uint8_t>& indices, int w, int h, const Files& f) {
  as::Image out{w, h, {}};
  for (const uint8_t i : indices) {
    const size_t c = size_t{i} * 3;
    const bool known = c + 2 < f.palette.size();
    out.rgba.insert(out.rgba.end(), {known ? f.palette[c] : i, known ? f.palette[c + 1] : i,
                                     known ? f.palette[c + 2] : i, 255});
  }
  return out;
}

bool add_existing(Thing& t, const Files& f, const std::string& path, int skin, float light,
                  std::string& error) {
  cc::OpenedModel m;
  if (!cc::open_model(f.path, path, m, error)) return false;
  if (m.form == cc::ModelForm::morph) {
    std::vector<uint8_t> part(m.morph.vertex_count(), 0);
    if (!m.morph.surfaces.empty()) {
      for (const mo::Surface& s : m.morph.surfaces) {
        std::optional<as::Image> pic;
        if (!s.materials.empty()) pic = cc::open_picture(f.path, s.materials[0]);
        const int at = wear(t.look, std::move(pic), light);
        std::fill_n(part.begin() + s.first_vertex, s.vertex_count, uint8_t(at));
      }
    } else {
      std::optional<as::Image> pic;
      if (size_t(skin) < m.morph.skins.size() && !m.morph.skins[size_t(skin)].indices.empty()) {
        const mo::Skin& s = m.morph.skins[size_t(skin)];
        pic = coloured(s.indices, s.width, s.height, f);
      } else if (size_t(skin) < m.morph.skin_paths.size()) {
        // An indexed skin is drawn in the game's palette, whatever its file carries.
        const std::string& name = m.morph.skin_paths[size_t(skin)];
        std::vector<uint8_t> store;
        as::IndexedImage img;
        std::string fault;
        const auto bytes = client::find_file(f.path, name, store);
        if (name.ends_with(".pcx") && !bytes.empty() && as::decode_pcx(bytes, name, &img, &fault))
          pic = coloured(img.indices, img.width, img.height, f);
        else
          pic = cc::open_picture(f.path, name);
      }
      std::fill(part.begin(), part.end(), uint8_t(wear(t.look, std::move(pic), light)));
    }
    add_morph(t, m.morph, mo::frame_normals(m.morph, m.morph.frames[0]), part);
    return true;
  }
  if (m.form != cc::ModelForm::brush) return false;
  for (const br::Surface& s : m.brush.surfaces) {
    const br::Texture& tex = m.brush.textures[s.texture];
    std::optional<as::Image> pic;
    if (!tex.indexed.empty()) pic = coloured(tex.indexed, int(tex.width), int(tex.height), f);
    const int at = wear(t.look, std::move(pic), light);
    for (uint32_t i = 0; i + 2 < s.count; i += 3) {
      const br::Vertex* v[3];
      for (uint32_t k = 0; k < 3; k++) v[k] = &m.brush.vertices[m.brush.indices[s.first + i + k]];
      float a[3], b[3];
      for (int c = 0; c < 3; c++)
        a[c] = v[1]->pos[c] - v[0]->pos[c], b[c] = v[2]->pos[c] - v[0]->pos[c];
      float n[3] = {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2],
                    a[0] * b[1] - a[1] * b[0]};
      const float len = std::max(std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]), 1e-6f);
      for (float& c : n) c /= len;
      for (const uint32_t k : {0u, 2u, 1u}) {
        t.shape.idx.push_back(uint32_t(t.shape.part.size()));
        const bool texels = m.brush.st_texels;
        const float wide = texels ? float(std::max(tex.width, 1u)) : 1;
        const float high = texels ? float(std::max(tex.height, 1u)) : 1;
        add_vertex(t.shape, v[k]->pos, n, v[k]->st[0] / wide, v[k]->st[1] / high, at);
      }
    }
  }
  return true;
}

// Set down on the ground with its middle over the origin; how far it reaches from there.
double settle(gl::Shape& s) {
  float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f};
  for (const uint32_t v : s.idx)
    for (size_t c = 0; c < 3; c++) {
      lo[c] = std::min(lo[c], s.pos[size_t{v} * 3 + c]);
      hi[c] = std::max(hi[c], s.pos[size_t{v} * 3 + c]);
    }
  for (size_t v = 0; v < s.part.size(); v++) {
    s.pos[v * 3] -= (lo[0] + hi[0]) / 2;
    s.pos[v * 3 + 1] -= lo[1];
    s.pos[v * 3 + 2] -= (lo[2] + hi[2]) / 2;
  }
  return double(std::max({hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2]})) / 2;
}

struct Pair {
  std::string id;
  std::array<Thing, 2> two;
  double reach = 0;
  bool grey = false;  // the existing one is drawn without its colours
};

void draw(gl::Picture& pic, int x, int y, int size, const Pair& p, const Thing& t, double azimuth,
          double elevation, bool black) {
  const float to[3] = {0, float(p.reach * 0.9), 0};
  gl::ViewStyle style;
  style.floor = false;
  style.background = kGround;
  style.baked = black;
  as::Model dark;
  if (black) {
    dark.materials.resize(t.look.materials.size());
    for (as::Material& m : dark.materials)
      for (float& c : m.rgb) c = 0;
  }
  gl::draw_shape(pic, x, y, size, size, gl::close_cam(to, p.reach * 1.35, azimuth, elevation, 12),
                 black ? dark : t.look, t.shape, style);
}

void sheet(gl::Lab& lab, const Pair& p) {
  if (!lab.wants(p.id)) return;
  constexpr std::array<std::array<double, 2>, 7> kSides = {
      {{0, 8}, {45, 20}, {90, 8}, {180, 8}, {225, 20}, {0, 75}, {45, -35}}};
  gl::Picture pic = gl::create_picture(int(kSides.size()) * kCell, 4 * (kCell + kLabel), kGround);
  for (int row = 0; row < 4; row++) {
    const Thing& t = p.two[size_t(row % 2)];
    const int y = row * (kCell + kLabel);
    gl::fill_rect(pic, 0, y, pic.width, kLabel, {225, 226, 230});
    gl::draw_text(pic, 4, y + 3, t.name + (row > 1 ? ", outline" : ""), kInk);
    for (size_t c = 0; c < kSides.size(); c++)
      draw(pic, int(c) * kCell, y + kLabel, kCell, p, t, kSides[c][0], kSides[c][1], row > 1);
    const double view = 2 * p.reach * 1.35;  // metres a cell is high
    const int bar = int(std::lround(10 * double(kM) / view * kCell));
    gl::fill_rect(pic, 2, y + kLabel + kCell - 6 - bar, 2, bar, kInk);
  }
  lab.shot(
      {p.id,
       p.id + ": EXISTING ABOVE, OURS BELOW",
       std::string("From the front, 45, its right, the back, 225, above and below; in black.") +
           (p.grey ? " EXISTING in grey: read its colours in the pack's scripts." : ""),
       "silhouette, proportions, colours, features, marks",
       {}},
      pic);
}

void small(gl::Lab& lab, const std::vector<Pair>& pairs) {
  if (!lab.wants("small") || pairs.empty()) return;
  constexpr int kSeen = 30, kShown = 150;
  gl::Picture pic = gl::create_picture(int(pairs.size()) * kShown, 2 * (kShown + kLabel), kGround);
  for (int row = 0; row < 2; row++) {
    gl::fill_rect(pic, 0, row * (kShown + kLabel), pic.width, kLabel, {225, 226, 230});
    gl::draw_text(pic, 4, row * (kShown + kLabel) + 3, row == 0 ? "existing" : "ours", kInk);
    for (size_t i = 0; i < pairs.size(); i++) {
      gl::Picture cell = gl::create_picture(kSeen, kSeen, kGround);
      draw(cell, 0, 0, kSeen, pairs[i], pairs[i].two[size_t(row)], 35, 15, false);
      gl::blit(pic, gl::resized(cell, kShown, kShown), int(i) * kShown,
               row * (kShown + kLabel) + kLabel);
    }
  }
  lab.shot({"small",
            "ACROSS A ROOM: EXISTING ABOVE, OURS BELOW",
            "Each 30 pixels tall, enlarged.",
            "whether one would be taken for the other",
            {}},
           pic);
}

// The games' files our weapons, boxes and missiles stand in for, and which of ours does; a barrel
// or another part kept in a file of its own is drawn with its body.
struct ArmRow {
  std::string_view file, item, part = {};
};
constexpr ArmRow kArms[] = {
    {"progs/missile.mdl", "shot_rocket"},
    {"progs/grenade.mdl", "shot_bomb"},
    {"progs/spike.mdl", "shot_nail"},
    {"progs/s_spike.mdl", "shot_spike"},
    {"models/weapons/v_blast/tris.md2", "pistol"},
    {"models/weapons/g_machn/tris.md2", "machine_gun"},
    {"models/weapons/v_machn/tris.md2", "machine_gun"},
    {"models/weapons/g_chain/tris.md2", "minigun"},
    {"models/weapons/v_chain/tris.md2", "minigun"},
    {"models/weapons/g_hyperb/tris.md2", "plasma_rifle"},
    {"models/weapons/v_hyperb/tris.md2", "plasma_rifle"},
    {"models/weapons/g_rail/tris.md2", "railgun"},
    {"models/weapons/v_rail/tris.md2", "railgun"},
    {"models/weapons/g_bfg/tris.md2", "room_clearer"},
    {"models/weapons/v_bfg/tris.md2", "room_clearer"},
    {"models/weapons/v_handgr/tris.md2", "hand_grenade"},
    {"models/items/ammo/bullets/medium/tris.md2", "bullets_small"},
    {"models/items/ammo/slugs/medium/tris.md2", "slugs_small"},
    {"models/items/ammo/grenades/medium/tris.md2", "bombs_small"},
    {"models/objects/rocket/tris.md2", "shot_rocket"},
    {"models/objects/grenade/tris.md2", "shot_bomb"},
    {"models/objects/grenade2/tris.md2", "shot_grenade"},
    {"models/weapons2/gauntlet/gauntlet.md3", "power_saw",
     "models/weapons2/gauntlet/gauntlet_barrel.md3"},
    {"models/weapons2/machinegun/machinegun.md3", "machine_gun",
     "models/weapons2/machinegun/machinegun_barrel.md3"},
    {"models/weapons2/plasma/plasma.md3", "plasma_rifle"},
    {"models/weapons2/railgun/railgun.md3", "railgun"},
    {"models/weapons2/bfg/bfg.md3", "room_clearer", "models/weapons2/bfg/bfg_barrel.md3"},
    {"models/powerups/ammo/machinegunam.md3", "bullets_large"},
    {"models/powerups/ammo/railgunam.md3", "slugs_large"},
    {"models/ammo/rocket/rocket.md3", "shot_rocket"},
    {"models/ammo/grenade1.md3", "shot_bomb"},
    // The mission packs' (link a pack's files into the base folder as its last).
    {"progs/g_laserg.mdl", "ricochet_gun"},
    {"progs/g_prox.mdl", "mine_launcher"},
    {"progs/proxbomb.mdl", "shot_mine"},
    {"maps/b_lnail0.bsp", "brands_small"},
    {"maps/b_mrock0.bsp", "clusters_small"},
    {"maps/b_plas0.bsp", "pulses_small"},
    {"models/weapons/g_boom/tris.md2", "ricochet_gun"},
    {"models/weapons/g_shotx/tris.md2", "pulse_cannon"},
    {"models/weapons/g_plaunch/tris.md2", "mine_launcher"},
    {"models/weapons/g_dist/tris.md2", "pulse_cannon"},
    {"models/objects/ammo/tris.md2", "pulses_small"},
    {"models/ammo/am_disr/tris.md2", "pulses_small"},
    {"models/ammo/am_prox/tris.md2", "mines_small"},
    {"models/ammo/am_tesl/tris.md2", "charges_small"},
    {"models/weapons/g_prox/tris.md2", "shot_mine"},
    {"models/weapons/z_trap/tris.md2", "shot_charge"},
    {"models/weapons/g_tesla/tris.md2", "shot_charge"},
    {"models/weapons/proxmine/proxmine.md3", "mine_launcher"},
    {"models/weaphits/proxmine.md3", "shot_mine"},
    {"models/powerups/ammo/proxmineam.md3", "mines_large"},
    // Return to Castle Wolfenstein's.
    {"models/weapons2/knife/knife.mdc", "axe"},
    {"models/weapons2/luger/luger.mdc", "pistol"},
    {"models/weapons2/colt/colt.mdc", "heavy_pistol"},
    {"models/weapons2/mp40/mp40.mdc", "machine_gun"},
    {"models/weapons2/thompson/thompson.mdc", "submachine_gun"},
    {"models/weapons2/sten/sten.mdc", "silent_gun"},
    {"models/weapons2/fg42/fg42.mdc", "automatic_rifle"},
    {"models/weapons2/mauser/mauser.mdc", "scoped_rifle"},
    {"models/weapons2/garand/garand.mdc", "night_rifle"},
    {"models/weapons2/panzerfaust/pf.mdc", "rocket_launcher"},
    {"models/weapons2/venom/pu_venom.mdc", "minigun"},
    {"models/weapons2/flamethrower/pu_flamethrower.mdc", "flamethrower"},
    {"models/weapons2/tesla/pu_tesla.mdc", "lightning_gun"},
    {"models/weapons2/grenade/grenade.mdc", "hand_grenade"},
    {"models/weapons2/grenade/pineapple.mdc", "iron_grenade"},
    {"models/weapons2/dynamite/dynamite.mdc", "planted_charge"},
    {"models/powerups/ammo/am9mm_s.mdc", "bullets_small"},
    {"models/powerups/ammo/am9mm_l.mdc", "bullets_large"},
    {"models/powerups/ammo/am45cal_s.mdc", "heavy_small"},
    {"models/powerups/ammo/am45cal_l.mdc", "heavy_large"},
    {"models/powerups/ammo/am792mm_s.mdc", "rifle_small"},
    {"models/powerups/ammo/am792mm_l.mdc", "rifle_large"},
    {"models/powerups/ammo/am30cal_s.mdc", "slugs_small"},
    {"models/powerups/ammo/am30cal_l.mdc", "slugs_large"},
    {"models/powerups/ammo/am127mm.mdc", "belts_small"},
    {"models/powerups/ammo/amcell.mdc", "cells_small"},
    {"models/powerups/ammo/amfuel.mdc", "fuel_small"},
    {"models/powerups/ammo/ampf.mdc", "rockets_small"},
    {"models/powerups/ammo/amgren_bag.mdc", "bombs_small"},
    {"models/powerups/ammo/amgrenus_bag.mdc", "bombs_large"},
    {"models/powerups/ammo/dynamite.mdc", "charges_small"},
    {"models/ammo/rocket/rocket.mdc", "shot_rocket"},
};

// One of ours as it was built, in the model view's space, wearing its picture.
bool add_arm(Thing& t, const cl::OwnWeapons& own, std::string_view name, float light) {
  mo::Model m;
  size_t sheet = 0;
  if (!cl::own_weapon_named(own, name, cl::OwnPlace::flying, 0, m, sheet)) return false;
  const int part = wear(t.look, own.sheets[sheet].picture.whole.image, light);
  add_morph(t, m, mo::frame_normals(m, m.frames[0]),
            std::vector<uint8_t>(m.vertex_count(), uint8_t(part)));
  return true;
}

// The pairs of kArms the game's files hold (every one of ours without them).
std::vector<Pair> arm_pairs(gl::Lab& lab, const cl::OwnWeapons& own, const Files* files,
                            float light) {
  std::vector<Pair> pairs;
  for (const ArmRow& row : kArms) {
    Pair p;
    Thing &theirs = p.two[0], &ours = p.two[1];
    ours.name = "ours: " + std::string(row.item);
    theirs.name = "existing: " + std::string(row.file);
    if (!add_arm(ours, own, row.item, light)) {
      lab.note(std::string(row.item) + ": our set has no weapon of that name");
      continue;
    }
    if (files == nullptr) {
      theirs.shape = ours.shape, theirs.look = ours.look;
    } else {
      std::string error;
      if (!add_existing(theirs, *files, std::string(row.file), 0, light, error)) continue;
      if (!row.part.empty()) add_existing(theirs, *files, std::string(row.part), 0, light, error);
    }
    p.reach = std::max(settle(theirs.shape), settle(ours.shape));
    std::string file(row.file);
    std::replace(file.begin(), file.end(), '/', '-');
    p.id = std::string(row.item) + "-" + file.substr(0, file.find('.'));
    pairs.push_back(std::move(p));
  }
  return pairs;
}

void show_pairs(gl::Lab& lab, const std::vector<Pair>& pairs) {
  lab.metric("items-compared", double(pairs.size()), "count");
  for (const Pair& p : pairs) sheet(lab, p);
  small(lab, pairs);
}

void show_pictures(gl::Lab& lab, const std::vector<const as::Image*>& pictures) {
  if (!lab.wants("pictures")) return;
  gl::Picture pic = gl::create_picture(int(pictures.size()) * 1024, 1024, kGround);
  for (size_t i = 0; i < pictures.size(); i++) {
    const as::Image& im = *pictures[i];
    gl::blit(pic, gl::resized({im.width, im.height, im.rgba}, 1024, 1024), int(i) * 1024, 0);
  }
  lab.shot({"pictures", "OUR PICTURES, FLAT", "Ours alone.", "marks, letters, crosses", {}}, pic);
}

void run(gl::Lab& lab) {
  std::string error;
  const bool arms = lab.arg("items") == "weapons";
  const cl::OwnWeapons* weapons = arms ? cl::own_weapons(&error, true) : nullptr;
  const cl::OwnItems* own = arms ? nullptr : cl::own_items(lab.arg("items"), &error, true);
  if (own == nullptr && weapons == nullptr) {
    lab.fail("se-item-judge: " + (error.empty() ? "no set of items of that name" : error),
             "Pass --items=vitals, powers, gear, spoils or weapons. Skill: original-assets.");
    return;
  }
  const float light = float(lab.arg_num("light"));
  const std::string base = lab.arg("base");
  const cc::Profile* content = cc::find_profile(lab.arg("content"));
  Files files;
  if (!base.empty()) {
    if (content == nullptr ||
        !cc::open_game_dir(base, std::string(content->base_dir), files.path, error, *content)) {
      lab.fail("se-item-judge: " + (content == nullptr ? "no game of that id" : error),
               "Pass --base=<install> and --content=q1, q2, q3 or rtcw. Skill: original-assets.");
      return;
    }
    files.palette = game_palette(files.path);
  }
  if (weapons != nullptr) {
    show_pairs(lab, arm_pairs(lab, *weapons, base.empty() ? nullptr : &files, light));
    std::vector<const as::Image*> pictures;
    pictures.reserve(weapons->sheets.size());
    for (const cl::OwnSheet& sheet : weapons->sheets)
      pictures.push_back(&sheet.picture.whole.image);
    show_pictures(lab, pictures);
    return;
  }
  std::vector<Pair> pairs;
  for (const cl::OwnItemRow& row : cl::own_item_rows()) {
    const cl::OwnItem* item = own->find(row.item);
    if (item == nullptr) continue;
    Pair p;
    std::string file(row.path);
    Thing& ours = p.two[1];
    ours.name = "ours: " + std::string(row.item);
    const int part = wear(ours.look, own->pictures[item->picture].whole.image, light);
    add_morph(ours, item->body, item->normals,
              std::vector<uint8_t>(item->body.vertex_count(), uint8_t(part)));
    Thing& theirs = p.two[0];
    theirs.name = "existing: " + file + " " + std::to_string(row.skin);
    if (base.empty()) {
      theirs.shape = ours.shape, theirs.look = ours.look;
    } else {
      error.clear();
      if (!add_existing(theirs, files, file, row.skin, light, error)) {
        if (!error.empty()) lab.note(error.insert(0, file + ": "));
        continue;  // another game's file
      }
      // The third family's health is a mark inside a ball of its own file.
      const size_t mark = file.find("_cross.md3");
      if (mark != std::string::npos)
        add_existing(theirs, files, file.substr(0, mark) + "_sphere.md3", 0, light, error);
      // And its powers have a ring round them.
      if (file.find("/instant/") != std::string::npos)
        add_existing(theirs, files, file.substr(0, file.rfind('.')) + "_ring.md3", 0, light, error);
    }
    const auto& worn = theirs.look.materials;
    p.grey = std::any_of(worn.begin(), worn.end(), [](const auto& m) { return m.texture < 0; });
    p.reach = std::max(settle(theirs.shape), settle(ours.shape));
    std::replace(file.begin(), file.end(), '/', '-');
    p.id = std::string(row.item) + "-" + file.substr(0, file.find('.'));
    pairs.push_back(std::move(p));
  }
  show_pairs(lab, pairs);
  std::vector<const as::Image*> pictures;
  pictures.reserve(own->pictures.size());
  for (const auto& picture : own->pictures) pictures.push_back(&picture.whole.image);
  show_pictures(lab, pictures);
}

const gl::LabSpec kSpec{
    "se-item-judge",
    gl::LabKind::picture,
    "game:shooters_edge",
    "games/shooters_edge/content/models/{vitals,powers,gear,spoils} (items of our own) beside the "
    "games' own",
    "original-assets",
    "Is anything in our armour, health, powers or weapons taken from a game's own? (For the judge "
    "alone.)",
    {{"base", "", "an install (the folder holding the game's own); empty: ours in both rows"},
     {"content", "q1", "whose files: q1, q2 or q3"},
     {"items", "vitals",
      "our set: vitals, powers or gear (content/models/<set>), or weapons (their floor forms)"},
     {"light", "1.6", "how much brighter than its picture each is drawn"}},
    "off",  // no smoke run: private pictures for a judge; the items' own test holds their numbers
    run,
};
GE_LAB(kSpec);

}  // namespace
