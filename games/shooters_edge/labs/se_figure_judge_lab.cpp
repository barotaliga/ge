// LAB `se-figure-judge`: IS OUR PLAYER FIGURE ITS OWN WORK? The sheets the judge of an original
// asset compares on (the original-assets skill, step 6): the game's own figure out of the player's
// packs and one of ours (`--figure`), drawn the same way by the CPU model view: one camera, one
// even light, the same dyes, one scale for every whole figure (the bar at a row's left is a metre),
// the existing one in the upper rows and ours in the lower ones, each cell with its frame's number.
//
//   labs se-figure-judge --game=<base>/id1 --figure=warden --out=<scratch>
//
// - `stands`: both stands from five sides, in colour and as black silhouettes.
// - `clip-<family>`: every family of frames, up to nine of its frames, from two sides.
// - `falls-front`, `falls-side`, `falls-above`: every death at five shares of its length side by
// side, so a pose
//   under another death's name is found; `swings` and `hits` put the axe's and the pains' and
//   shots' frames together the same way.
// - `bare`: the body without what it carries, large, from four sides; `close`: head, trunk, legs.
// - `held-gun`, `held-axe`: what the hands hold, alone and large, each laid along its own length.
// - `far`: as a player sees it across a room (40 pixels tall, shown larger), in the colours asked
//   for, in a second pair of dyes and in grey, which tells a forced colour from a chosen one.
// - `skins`: both pictures flat.
//
// ONLY THE JUDGE LOOKS AT THESE. They show the existing asset, so whoever designs ours never opens
// them, and they are never committed or published. Without `--game` ours is drawn in both rows:
// that is how the lab itself is worked on.
//
// ge:summary Lab: the game's own player figure and ours drawn alike, for the judge of an original
// ge:keywords lab se-figure-judge original-assets judge resemblance likeness figure warden
// ge:keywords silhouette side-by-side compare clips deaths held skin private one-scale far-view
// ge:skill original-assets labs
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <span>
#include <string>
#include <vector>

#include "assets/model.hpp"
#include "core/libm/libm.hpp"
#include "lab/lab.hpp"
#include "lab/model_view.hpp"
#include "lab/raster.hpp"
#include "morph/read.hpp"
#include "morph/smooth.hpp"
#include "shooters_edge/classic/figure_art.hpp"
#include "shooters_edge/classic/own_figure.hpp"
#include "shooters_edge/client/content/files.hpp"

namespace {

namespace gl = ge::lab;
namespace as = ge::assets;
namespace cl = ge::classic;
namespace mo = ge::morph;
namespace client = shooters_edge::client;

constexpr int kLabel = 14;  // the band a row's name is written in, px
const gl::Rgba kGround{150, 152, 156}, kInk{20, 20, 24};

// One of the two: its frames, and its picture on a material of the model view's.
struct Figure {
  std::string name;
  const mo::Model* model = nullptr;
  as::Model look;   // its picture under the light asked for
  as::Model other;  // the same in the second pair of dyes
  as::Model black;  // nothing but its outline
  cl::FigureParts parts;
};

Figure dressed(std::string name, const mo::Model& model, as::Image picture, as::Image other,
               float light) {
  Figure f;
  f.name = std::move(name);
  f.model = &model;
  as::Material m;
  m.name = "skin";
  m.texture = 0;
  for (float& c : m.rgb) c = light;
  f.look.materials = {m};
  f.other.materials = {m};
  f.look.images.push_back(std::move(picture));
  f.other.images.push_back(std::move(other));
  as::Material dark;
  dark.name = "outline";
  for (float& c : dark.rgb) c = 0;
  f.black.materials = {dark};
  return f;
}

// Frame `frame` in the model view's space: metres, the front along +z, the soles as they stand.
// `piece` >= 0 keeps only the triangles of that piece (what a hand holds), kBare all but those two.
constexpr int kWhole = -1, kBare = -2;
gl::Shape shape_of(const Figure& f, size_t frame, int piece = kWhole) {
  const mo::Model& m = *f.model;
  const std::vector<float>& p = m.frames[std::min(frame, m.frames.size() - 1)].positions;
  const std::vector<float> n = mo::frame_normals(m, m.frames[std::min(frame, m.frames.size() - 1)]);
  gl::Shape s;
  constexpr float kM = float(1 / cl::kOwnUnitsAMetre);
  for (size_t v = 0; v < m.vertex_count(); v++) {
    s.pos.insert(s.pos.end(), {-p[v * 3 + 1] * kM, p[v * 3 + 2] * kM, p[v * 3] * kM});
    s.nrm.insert(s.nrm.end(), {-n[v * 3 + 1], n[v * 3 + 2], n[v * 3]});
    s.uv.insert(s.uv.end(), {m.st[v * 2], m.st[v * 2 + 1]});
    s.part.push_back(0);
    s.top.push_back(0);
  }
  for (size_t t = 0; t + 2 < m.indices.size(); t += 3) {
    const int of = f.parts.piece_of.empty() ? 0 : f.parts.piece_of[m.indices[t]];
    if (piece >= 0 && of != piece) continue;
    if (piece == kBare && (of == f.parts.gun || of == f.parts.axe)) continue;
    // The axes' change of hand turns every triangle over.
    s.idx.insert(s.idx.end(), {m.indices[t], m.indices[t + 2], m.indices[t + 1]});
  }
  return s;
}

// The box round the vertices a shape's triangles use.
as::Box used_box(const gl::Shape& s) {
  as::Box b;
  for (int c = 0; c < 3; c++) b.min[c] = 1e9f, b.max[c] = -1e9f;
  for (const uint32_t v : s.idx)
    for (size_t c = 0; c < 3; c++) {
      b.min[c] = std::min(b.min[c], s.pos[size_t{v} * 3 + c]);
      b.max[c] = std::max(b.max[c], s.pos[size_t{v} * 3 + c]);
    }
  return b;
}
void grow(as::Box& b, const as::Box& o) {
  for (int c = 0; c < 3; c++) {
    b.min[c] = std::min(b.min[c], o.min[c]);
    b.max[c] = std::max(b.max[c], o.max[c]);
  }
}

// THE ONE SCALE: every whole figure is drawn by this camera, a long lens at one distance, so
// many pixels a metre whatever the frame. It looks at a point over the soles' height.
constexpr double kHalfM = 1.08, kLens = 8;
constexpr float kSoles = -24 / float(cl::kOwnUnitsAMetre);
gl::ViewCam scale_cam(const as::Box& round, double azimuth, double elevation) {
  as::Box at = round;
  at.min[1] = at.max[1] = kSoles + (elevation > 60 ? 0.3f : elevation > 20 ? 0.7f : 0.92f);
  float to[3];
  for (int c = 0; c < 3; c++) to[c] = (at.min[c] + at.max[c]) / 2;
  gl::ViewCam cam = gl::close_cam(to, 1, azimuth, elevation, kLens);
  // From where the lens's half height at the point looked at is kHalfM.
  const double away = kHalfM / ge::core::libm::tan(kLens / 2 * 3.14159265358979 / 180);
  double way[3], len = 0;
  for (int c = 0; c < 3; c++) way[c] = cam.eye[c] - cam.target[c], len += way[c] * way[c];
  for (int c = 0; c < 3; c++) cam.eye[c] = cam.target[c] + way[c] * away / std::sqrt(len);
  return cam;
}
as::Box both_boxes(std::span<const Figure> two, size_t frame) {
  as::Box b = used_box(shape_of(two[0], frame));
  grow(b, used_box(shape_of(two[1], frame)));
  return b;
}

// A sheet of rows, each with its name over it.
struct Sheet {
  gl::Picture pic;
  int w, h, row = 0;
  Sheet(size_t rows, size_t columns, int w_, int h_)
      : pic(gl::create_picture(std::max(int(columns) * w_, 760), int(rows) * (h_ + kLabel),
                               kGround)),
        w(w_),
        h(h_) {}
  void name(const std::string& text) {
    gl::fill_rect(pic, 0, row * (h + kLabel), pic.width, kLabel, {225, 226, 230});
    gl::draw_text(pic, 4, row * (h + kLabel) + 3, text, kInk);
  }
  void draw(size_t column, const gl::ViewCam& cam, const as::Model& look, const gl::Shape& s,
            bool flat = false) {
    gl::ViewStyle style;
    style.floor = false;
    style.baked = flat;
    style.background = kGround;
    gl::draw_shape(pic, int(column) * w, row * (h + kLabel) + kLabel, w, h, cam, look, s, style);
  }
  // A frame's number (as the game counts them) in the corner of its cell.
  void number(size_t column, size_t frame) {
    gl::draw_text(pic, int(column) * w + 6, row * (h + kLabel) + kLabel + 4, std::to_string(frame),
                  kInk);
  }
  // A metre at the one scale, at the row's left.
  void metre() {
    const int tall = int(std::lround(h / (2 * kHalfM)));
    gl::fill_rect(pic, 2, (row + 1) * (h + kLabel) - 6 - tall, 2, tall, kInk);
  }
};

struct Range {
  std::string_view name;
  size_t first = 0, count = 0;
};
std::vector<Range> families() {
  std::vector<Range> out;
  size_t at = 0;
  for (const cl::FrameFamily& f : cl::kOwnFamilies) {
    out.push_back({f.name, at, size_t(f.count)});
    at += size_t(f.count);
  }
  return out;
}

void show(gl::Lab& lab, const std::string& id, const std::string& what, const std::string& look_for,
          const gl::Picture& pic) {
  std::string title = id;
  for (char& c : title) c = char(std::toupper(static_cast<unsigned char>(c)));
  lab.shot({id, title + ": EXISTING ABOVE, OURS BELOW", what, look_for, {}}, pic);
}

void stands(gl::Lab& lab, std::span<const Figure> two) {
  constexpr std::array<double, 5> kSides = {0, 45, 90, 180, 270};
  for (const Range& r : families()) {
    if (r.name != "stand" && r.name != "axstnd") continue;
    const std::string id = "stands-" + std::string(r.name);
    if (!lab.wants(id)) continue;
    Sheet sheet(4, kSides.size(), 260, 330);
    const as::Box box = both_boxes(two, r.first);
    for (const bool black : {false, true})
      for (const Figure& f : two) {
        sheet.name(f.name + (black ? ", outline" : ""));
        for (size_t c = 0; c < kSides.size(); c++)
          sheet.draw(c, scale_cam(box, kSides[c], 4), black ? f.black : f.look,
                     shape_of(f, r.first), black);
        sheet.metre();
        sheet.row++;
      }
    show(lab, id, "From the front, 45, its right, the back and its left, then in black.",
         "silhouette, proportions, colours, features", sheet.pic);
  }
}

void clips(gl::Lab& lab, std::span<const Figure> two) {
  for (const Range& r : families()) {
    const std::string id = "clip-" + std::string(r.name);
    if (!lab.wants(id)) continue;
    const size_t shown = std::min<size_t>(r.count, 9);
    Sheet sheet(4, shown, 250, 230);
    const auto frame = [&](size_t c) {
      return r.first + (shown < 2 ? 0 : (c * (r.count - 1) + (shown - 1) / 2) / (shown - 1));
    };
    as::Box box = both_boxes(two, r.first);
    for (size_t c = 0; c < shown; c++) grow(box, both_boxes(two, frame(c)));
    for (const double side : {35.0, 90.0})
      for (const Figure& f : two) {
        sheet.name(f.name + (side < 90 ? ", from the front and its right" : ", from its right"));
        for (size_t c = 0; c < shown; c++) {
          sheet.draw(c, scale_cam(box, side, 8), f.look, shape_of(f, frame(c)));
          sheet.number(c, frame(c));
        }
        sheet.metre();
        sheet.row++;
      }
    show(lab, id, "Frames of the family in order, its last one at the right.",
         "the poses and their order, against every clip of its kind", sheet.pic);
  }
}

// Every family `names` picks, a column each, at the same shares of its length: a clip of ours that
// is another's of theirs shows whatever it is called.
void together(gl::Lab& lab, std::span<const Figure> two, const std::string& id, double side,
              double above, std::span<const std::string_view> names,
              std::span<const double> shares) {
  if (!lab.wants(id)) return;
  Sheet sheet(shares.size() * 2, names.size(), 250, 210);
  std::string columns;
  for (const std::string_view n : names) columns += (columns.empty() ? "" : ", ") + std::string(n);
  for (const double share : shares)
    for (const Figure& f : two) {
      sheet.name(f.name + ", " + std::to_string(int(share * 100)) + "%: " + columns);
      for (size_t c = 0; c < names.size(); c++)
        for (const Range& r : families()) {
          if (r.name != names[c]) continue;
          const size_t frame = r.first + size_t(std::lround(double(r.count - 1) * share));
          sheet.draw(c, scale_cam(both_boxes(two, frame), side, above), f.look, shape_of(f, frame));
          sheet.number(c, frame);
        }
      sheet.metre();
      sheet.row++;
    }
  show(lab, id, "A family a column, each pair of rows the same share of its length.",
       "one of ours that is another's of theirs, whatever the name", sheet.pic);
}
void all_together(gl::Lab& lab, std::span<const Figure> two) {
  constexpr std::array<std::string_view, 6> kFalls = {"axdeth", "deatha", "deathb",
                                                      "deathc", "deathd", "deathe"};
  constexpr std::array<std::string_view, 4> kSwings = {"axatt", "axattb", "axattc", "axattd"};
  constexpr std::array<std::string_view, 6> kHits = {"pain",    "axpain",  "shotatt",
                                                     "rockatt", "nailatt", "light"};
  constexpr std::array<double, 5> kFive = {0.12, 0.3, 0.5, 0.7, 1};
  constexpr std::array<double, 4> kFour = {0, 0.34, 0.67, 1};
  together(lab, two, "falls-front", 35, 25, kFalls, kFive);
  together(lab, two, "falls-side", 90, 12, kFalls, kFive);
  together(lab, two, "falls-above", 0, 80, kFalls, kFive);
  together(lab, two, "swings", 60, 8, kSwings, kFour);
  together(lab, two, "hits", 60, 8, kHits, kFour);
}

void bare(gl::Lab& lab, std::span<const Figure> two) {
  if (!lab.wants("bare")) return;
  constexpr std::array<double, 4> kSides = {20, 110, 200, 290};
  constexpr size_t kStand = 12;
  Sheet sheet(2, kSides.size(), 480, 560);
  const as::Box box = both_boxes(two, kStand);
  for (const Figure& f : two) {
    sheet.name(f.name + ", without what it carries");
    for (size_t c = 0; c < kSides.size(); c++)
      sheet.draw(c, scale_cam(box, kSides[c], 5), f.look, shape_of(f, kStand, kBare));
    sheet.metre();
    sheet.row++;
  }
  show(lab, "bare", "The body alone from four sides.",
       "features, materials, marks and letters the arms and weapons hide", sheet.pic);
}

void far(gl::Lab& lab, std::span<const Figure> two) {
  if (!lab.wants("far")) return;
  // A figure of 2 m in 40 pixels, then every pixel five wide.
  constexpr std::array<double, 4> kSides = {0, 90, 180, 40};
  constexpr int kW = 64, kH = 44, kTimes = 5;
  constexpr std::array<const char*, 3> kHow = {"as dyed", "in other dyes", "in grey"};
  Sheet sheet(6, kSides.size(), kW * kTimes, kH * kTimes);
  for (size_t how = 0; how < kHow.size(); how++)
    for (const Figure& f : two) {
      sheet.name(f.name + ", across a room, " + kHow[how] + ": stand, stand, stand, run");
      gl::Picture small = gl::create_picture(kW * int(kSides.size()), kH, kGround);
      for (size_t c = 0; c < kSides.size(); c++) {
        const size_t frame = c == 3 ? 7 : 12;
        gl::ViewStyle style;
        style.floor = false;
        style.background = kGround;
        gl::draw_shape(small, int(c) * kW, 0, kW, kH,
                       scale_cam(both_boxes(two, frame), kSides[c], 5), how == 1 ? f.other : f.look,
                       shape_of(f, frame), style);
      }
      if (how == 2)
        for (size_t i = 0; i + 3 < small.rgba.size(); i += 4) {
          const int g =
              (small.rgba[i] * 54 + small.rgba[i + 1] * 183 + small.rgba[i + 2] * 19) / 256;
          small.rgba[i] = small.rgba[i + 1] = small.rgba[i + 2] = uint8_t(g);
        }
      gl::blit(sheet.pic, gl::resized(small, small.width * kTimes, small.height * kTimes), 0,
               sheet.row * (sheet.h + kLabel) + kLabel);
      sheet.row++;
    }
  show(lab, "far", "Forty pixels tall, each pixel drawn five wide.",
       "what is left of the likeness at the size it is seen", sheet.pic);
}

// A held thing laid along its own length: its longest way to +z, the way most of it sticks out to
// the side of that up. Both rows then show the same side of theirs.
void lay_along(gl::Shape& s) {
  std::array<double, 3> mid{}, z{0, 0, 1}, y{0, 1, 0};
  std::vector<std::array<double, 3>> p;
  p.reserve(s.idx.size());
  for (const uint32_t v : s.idx)
    p.push_back({s.pos[size_t{v} * 3], s.pos[size_t{v} * 3 + 1], s.pos[size_t{v} * 3 + 2]});
  if (p.empty()) return;
  for (const auto& q : p)
    for (size_t c = 0; c < 3; c++) mid[c] += q[c] / double(p.size());
  const auto dot = [](const auto& a, const auto& b) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
  };
  const auto unit = [&](std::array<double, 3> a) {
    const double len = std::sqrt(std::max(dot(a, a), 1e-12));
    return std::array<double, 3>{a[0] / len, a[1] / len, a[2] / len};
  };
  // The longest way by power iteration on the spread, from the way the figure faces.
  for (int i = 0; i < 40; i++) {
    std::array<double, 3> next{};
    for (const auto& q : p) {
      const std::array<double, 3> d{q[0] - mid[0], q[1] - mid[1], q[2] - mid[2]};
      const double k = dot(d, z);
      for (size_t c = 0; c < 3; c++) next[c] += d[c] * k;
    }
    z = unit(next);
  }
  if (z[1] + z[2] < 0) z = {-z[0], -z[1], -z[2]};
  // Up: the world's, or the way the figure faces for a thing held upright.
  if (std::abs(z[1]) > 0.7) y = {0, 0, 1};
  const double k = dot(y, z);
  y = unit({y[0] - z[0] * k, y[1] - z[1] * k, y[2] - z[2] * k});
  const std::array<double, 3> x{y[1] * z[2] - y[2] * z[1], y[2] * z[0] - y[0] * z[2],
                                y[0] * z[1] - y[1] * z[0]};
  const auto turned = [&](float* q, bool moved) {
    std::array<double, 3> d{q[0], q[1], q[2]};
    if (moved)
      for (size_t c = 0; c < 3; c++) d[c] -= mid[c];
    q[0] = float(dot(d, x)), q[1] = float(dot(d, y)), q[2] = float(dot(d, z));
  };
  for (size_t v = 0; v * 3 < s.pos.size(); v++)
    turned(&s.pos[v * 3], true), turned(&s.nrm[v * 3], false);
}

void close(gl::Lab& lab, std::span<const Figure> two) {
  if (!lab.wants("close")) return;
  constexpr size_t kStand = 12;
  Sheet sheet(4, 3, 460, 380);
  for (const double side : {15.0, 195.0})
    for (const Figure& f : two) {
      sheet.name(f.name + (side < 90 ? ", front: head, trunk, legs" : ", back: head, trunk, legs"));
      const gl::Shape s = shape_of(f, kStand);
      const as::Box b = used_box(s);
      const float tall = b.max[1] - b.min[1];
      constexpr std::array<std::array<double, 2>, 3> kBands = {
          {{0.86, 0.15}, {0.62, 0.2}, {0.24, 0.26}}};
      for (size_t c = 0; c < kBands.size(); c++) {
        const float at[3] = {0, b.min[1] + float(kBands[c][0]) * tall, 0};
        sheet.draw(c, gl::close_cam(at, kBands[c][1] * double(tall), side, 5), f.look, s);
      }
      sheet.row++;
    }
  show(lab, "close", "The stand's first frame close up.", "features, materials, marks and letters",
       sheet.pic);
}

void held(gl::Lab& lab, std::span<const Figure> two) {
  for (const bool axe : {false, true}) {
    const std::string id = axe ? "held-axe" : "held-gun";
    if (!lab.wants(id)) continue;
    constexpr std::array<double, 4> kSides = {90, 270, 180, 45};
    Sheet sheet(2, kSides.size(), 400, 340);
    for (const Figure& f : two) {
      const int piece = axe ? f.parts.axe : f.parts.gun;
      sheet.name(f.name + (piece < 0 ? ": not found as a piece" : ""));
      if (piece >= 0) {
        gl::Shape s = shape_of(f, axe ? 17 : 12, piece);
        lay_along(s);
        for (size_t c = 0; c < kSides.size(); c++)
          sheet.draw(c, gl::orbit_cam(used_box(s), kSides[c], 15, 25), f.look, s);
      }
      sheet.row++;
    }
    show(lab, id,
         "What the hands hold, alone, laid along its length: one side, the other, its end and 45.",
         "the shape and the paint, each on its own", sheet.pic);
  }
}

void skins(gl::Lab& lab, std::span<const Figure> two) {
  if (!lab.wants("skins")) return;
  Sheet sheet(1, 2, 700, 700);
  sheet.name(two[0].name + " (left), " + two[1].name + " (right), as painted");
  for (size_t c = 0; c < 2; c++) {
    const as::Image& im = two[c].look.images[0];
    const double k = std::min(700.0 / im.width, 700.0 / im.height);
    const gl::Picture small =
        gl::resized({im.width, im.height, im.rgba}, int(im.width * k), int(im.height * k));
    gl::blit(sheet.pic, small, int(c) * 700, kLabel);
  }
  show(lab, "skins", "Both pictures flat.", "marks, letters, painted motifs", sheet.pic);
}

void run(gl::Lab& lab) {
  std::string error;
  const std::string name = lab.arg("figure");
  const cl::OwnFigure* own = cl::own_figure(name, &error);
  if (own == nullptr) {
    lab.fail("se-figure-judge: " + (error.empty() ? "no figure \"" + name + "\"" : error),
             "Pass --figure=<a folder of content/players>. Skill: original-assets.");
    return;
  }
  const std::vector<double> dye = lab.arg_nums("dye");
  const int top = !dye.empty() ? int(dye[0]) : 1, bottom = dye.size() > 1 ? int(dye[1]) : 6;
  const float light = float(lab.arg_num("light"));
  constexpr int kOtherTop = 13, kOtherBottom = 12;  // blue over yellow
  std::vector<uint8_t> palette;
  mo::Model theirs;
  as::Image skin, skin2;
  const std::string folder = lab.arg("game");
  if (!folder.empty()) {
    const size_t cut = folder.find_last_of('/');
    client::SearchPath files;
    if (!client::open_game_dir(cut == std::string::npos ? "." : folder.substr(0, cut),
                               cut == std::string::npos ? folder : folder.substr(cut + 1), files,
                               error)) {
      lab.fail("se-figure-judge: " + error,
               "Pass --game=<base>/<game folder>. Skill: original-assets.");
      return;
    }
    std::vector<uint8_t> a, b;
    const std::span<const uint8_t> pal = client::find_file(files, "gfx/palette.lmp", a);
    palette.assign(pal.begin(), pal.end());
    const std::span<const uint8_t> file = client::find_file(files, "progs/player.mdl", b);
    if (palette.size() < 768 || !mo::read_model(file, "progs/player.mdl", &theirs, &error) ||
        theirs.skins.empty() || theirs.frames.size() < size_t(cl::own_frame_count())) {
      lab.fail("se-figure-judge: the packs have no whole progs/player.mdl " + error,
               "Pass a --game folder with the full packs. Skill: original-assets.");
      return;
    }
    const mo::Skin& s = theirs.skins[0];
    const auto worn = [&](int shirt, int pants) {
      as::Image out{s.width, s.height, {}};
      for (const uint8_t i : s.indices) {
        const size_t c = size_t(cl::translate(i, shirt, pants)) * 3;
        out.rgba.insert(out.rgba.end(), {palette[c], palette[c + 1], palette[c + 2], 255});
      }
      return out;
    };
    skin = worn(top, bottom), skin2 = worn(kOtherTop, kOtherBottom);
  }
  const as::Image ours{own->picture.width, own->picture.height,
                       cl::dyed_picture(*own, palette, top, bottom)};
  const as::Image ours2{own->picture.width, own->picture.height,
                        cl::dyed_picture(*own, palette, kOtherTop, kOtherBottom)};
  const bool real = !folder.empty();
  std::array<Figure, 2> two = {
      dressed(real ? "existing" : "ours (no --game)", real ? theirs : own->body, real ? skin : ours,
              real ? skin2 : ours2, light),
      dressed("ours", own->body, ours, ours2, light)};
  two[1].parts = own->parts;
  if (!real) two[0].parts = own->parts;
  if (real && !cl::figure_parts(theirs, two[0].parts)) two[0].parts.gun = two[0].parts.axe = -1;
  lab.metric("figures-drawn", real ? 2 : 1, "count");
  stands(lab, two);
  clips(lab, two);
  all_together(lab, two);
  bare(lab, two);
  close(lab, two);
  far(lab, two);
  held(lab, two);
  skins(lab, two);
}

const gl::LabSpec kSpec{
    "se-figure-judge",
    gl::LabKind::picture,
    "game:shooters_edge",
    "games/shooters_edge/content/players (a figure of our own) beside the game's own",
    "original-assets",
    "Is anything in our player figure taken from the game's own? (For the judge alone.)",
    {{"game", "", "a game folder of packs (<base>/<folder>); empty: ours in both rows"},
     {"figure", "warden", "our figure, a folder of content/players"},
     {"dye", "1,6", "the shirt's and the pants' colour rows both wear"},
     {"light", "2.2", "how much brighter than its picture each is drawn"}},
    "off",  // no smoke run: private pictures for a judge; the figure's own test holds its numbers
    run,
};
GE_LAB(kSpec);

}  // namespace
