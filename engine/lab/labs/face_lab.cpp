// LAB `face`: A FACE THAT IS ONLY PAINT, BENT (engine/face). Every ready expression on one head,
// seen close from a little to the side, and the same head's parts moved one at a time; then the cut
// it is bent by, over the head's own few triangles. With no `--model` it is the made-up head
// (face/sample.hpp); `--model` takes a .glb, whose face `--marks` says where it is (a file in the
// form of face/marks.hpp, its first line or the one `--name` names), which is how a game's own
// figures are marked: change a number, run, look. `--do` draws one's own mix instead: words joined
// by +, each with a strength after a colon ("smile:0.6+lid:0.3"). CPU pictures, so in the digest.
//
// ge:summary Lab: a model's painted face in every expression and part, and the cut it bends by
// ge:keywords lab face expression smile squint mouth eyelid brow marks model close-up wireframe
// ge:skill labs movie
// ge:test tests/face_test.cpp
#include <algorithm>
#include <charconv>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "assets/gltf.hpp"
#include "face/face.hpp"
#include "face/marks.hpp"
#include "face/sample.hpp"
#include "lab/lab.hpp"
#include "lab/model_view.hpp"

namespace {

namespace a = ge::assets;
namespace gf = ge::face;
namespace gl = ge::lab;

struct Head {
  a::Model model;
  gl::Shape shape;
  gf::Marks marks;
  std::string name;
};

// The made-up head, a model as a file would have it.
Head made_up() {
  Head h;
  const gf::SampleHead s = gf::make_sample_head(-1);
  a::Image paint{s.width, s.height, {}};
  for (size_t i = 0; i < s.rgb.size(); i += 3)
    paint.rgba.insert(paint.rgba.end(), {s.rgb[i], s.rgb[i + 1], s.rgb[i + 2], 255});
  h.model.images.push_back(std::move(paint));
  h.model.materials.push_back({.name = "head", .texture = 0});
  h.shape.pos = s.positions, h.shape.nrm = s.normals, h.shape.uv = s.uv, h.shape.idx = s.indices;
  h.shape.part.assign(s.positions.size() / 3, 0), h.shape.top = h.shape.part;
  h.marks = s.marks, h.name = "the made-up head";
  return h;
}

// The bent face as a shape the view draws: the skin with the model's paint, the mouth's inside in
// its own colours.
gl::Shape bent(const Head& h, const gf::Face& f, const gf::Expression& e, a::Model& model) {
  gf::Patch b;
  gf::bend(f, e, b);
  const auto t = gf::turned(f, h.shape.pos);
  gl::Shape o;
  gf::pose(t, b.at, h.shape.pos, h.shape.nrm, o.pos, o.nrm);
  o.uv = b.uv, o.idx = b.indices;
  for (const gf::Landing& l : b.at) o.part.push_back(h.shape.part[l.of[0]]);
  std::vector<float> in, in_normals;
  gf::pose(t, b.inside, h.shape.pos, h.shape.nrm, in, in_normals);
  const auto base = static_cast<uint32_t>(o.part.size());
  const size_t paints = model.materials.size();
  for (size_t c = 0; c < b.inside.size(); c++) {
    a::Material m;
    for (size_t k = 0; k < 3; k++) {
      const float x = static_cast<float>(b.inside_rgb[c * 3 + k]) / 255;
      m.rgb[k] = x * x;
    }
    size_t is = paints;
    while (is < model.materials.size() && !std::equal(m.rgb, m.rgb + 3, model.materials[is].rgb))
      is++;
    if (is == model.materials.size()) model.materials.push_back(m);
    o.part.push_back(static_cast<uint8_t>(std::min<size_t>(is, 255)));
  }
  o.uv.resize(o.part.size() * 2), o.top.assign(o.part.size(), 0);
  o.pos.insert(o.pos.end(), in.begin(), in.end());
  o.nrm.insert(o.nrm.end(), in_normals.begin(), in_normals.end());
  for (const uint32_t i : b.inside_indices) o.idx.push_back(base + i);
  return o;
}

// "smile:0.6+lid:0.3"; false on a word that is none.
bool mixed(std::string_view text, gf::Expression& e, std::string& wrong) {
  while (!text.empty()) {
    std::string_view word = text.substr(0, text.find('+'));
    text.remove_prefix(std::min(word.size() + 1, text.size()));
    double k = 1;
    if (const size_t c = word.find(':'); c != word.npos) {
      const std::string_view n = word.substr(c + 1);
      if (std::from_chars(n.data(), n.data() + n.size(), k).ptr != n.data() + n.size())
        return wrong = word, false;
      word = word.substr(0, c);
    }
    // "left lid", "right brow": one side of a part there are two of.
    const int only = word.starts_with("left ") ? 0 : word.starts_with("right ") ? 1 : -1;
    const std::string_view asked = word;
    if (only >= 0) word.remove_prefix(word.find(' ') + 1);
    if (const gf::Named* n = gf::expression(word); n && only < 0) {
      e = gf::add(e, n->full, k);
      continue;
    }
    const auto parts = gf::parts();
    const auto p =
        std::find_if(parts.begin(), parts.end(), [&](const gf::Part& q) { return q.name == word; });
    if (p == parts.end() || (only >= 0 && !p->pair)) return wrong = asked, false;
    for (int i = 0; double* d = p->of(e, i); i++)
      if (only < 0 || i == only) *d += k;
  }
  e = gf::held(e);
  return true;
}

struct Look {
  std::string name;
  gf::Expression e;
};

void run(gl::Lab& lab) {
  const int size = static_cast<int>(lab.arg_num("size"));
  if (size < 64 || size > 800)
    return lab.fail("--size must be 64..800", "next: rerun with --size=300.");
  Head h;
  if (const std::string& path = lab.arg("model"); path.empty()) {
    h = made_up();
  } else {
    a::LoadResult r = a::load_gltf_file(path, {.keep_textures = true});
    if (!r.ok) return lab.fail(r.error, "next: give a .glb with --model=<file>.");
    h.model = std::move(r.model), h.shape = gl::shape_at(h.model, -1, 0), h.name = path;
    std::ifstream file(lab.arg("marks"));
    const std::string text{std::istreambuf_iterator<char>(file), {}};
    std::vector<gf::FrontMarks> lines;
    std::string error;
    if (!gf::read_marks(text, lines, error))
      return lab.fail(error, "next: correct that line (engine/face/marks.hpp has the form).");
    const std::string& name = lab.arg("name");
    const auto line = std::find_if(lines.begin(), lines.end(), [&](const gf::FrontMarks& m) {
      return name.empty() || m.name == name;
    });
    if (line == lines.end())
      return lab.fail(
          "no marks for the model in \"" + lab.arg("marks") + "\"",
          "next: write a line `face <name> eyes ... mouth ... chin ...` (the form is in "
          "engine/face/marks.hpp) and give the file with --marks.");
    // A loaded model's left is -x (engine/core/math.hpp).
    if (!gf::lay_marks({h.shape.pos, h.shape.uv, h.shape.idx}, {.left = {-1, 0, 0}}, *line, h.marks,
                       error))
      return lab.fail(error, "next: look at the model's front with `models --model`.");
  }
  gf::Face f;
  std::string error;
  if (!gf::make_face({h.shape.pos, h.shape.uv, h.shape.idx}, h.marks, f, error))
    return lab.fail(error, "next: correct the marks.");
  const size_t triangles = h.shape.idx.size() / 3;
  lab.metric("model-triangles", static_cast<double>(triangles), "count");
  lab.metric("cut-triangles", static_cast<double>(f.rest.triangle.size()), "count");
  lab.metric("worn-pieces", static_cast<double>(f.pieces.size()), "count");

  const auto sheet = [&](const std::vector<Look>& looks, int across, bool wire) {
    const int rows = (static_cast<int>(looks.size()) + across - 1) / across;
    gl::Picture p = gl::create_picture(size * across, (size + 18) * rows, {20, 20, 24});
    for (size_t i = 0; i < looks.size(); i++) {
      a::Model model = h.model;
      const gl::Shape o = bent(h, f, looks[i].e, model);
      const float middle[3] = {static_cast<float>(f.middle.x),
                               static_cast<float>(f.middle.y - 0.45 * f.unit),
                               static_cast<float>(f.middle.z - 0.5 * f.unit)};
      gl::ViewStyle style{.wire = wire, .wound = true, .floor = false, .background = {60, 66, 78}};
      const int x = static_cast<int>(i) % across * size;
      const int row = static_cast<int>(i) / across, y = row * (size + 18);
      gl::draw_shape(p, x, y + 18, size - 3, size, gl::close_cam(middle, 1.75 * f.unit, 18, 3),
                     model, o, style);
      gl::draw_text(p, x + 6, y + 5, looks[i].name, {255, 255, 255});
    }
    return p;
  };
  gl::Shot shot;
  shot.inputs = {{"model", h.name}};
  if (const std::string& own = lab.arg("do"); !own.empty()) {
    gf::Expression e;
    std::string wrong;
    if (!mixed(own, e, wrong)) {
      std::string all;
      for (const gf::Named& n : gf::expressions()) all += std::string(n.name) + ", ";
      for (const gf::Part& p : gf::parts()) all += std::string(p.name) + ", ";
      all.resize(all.size() - 2);
      return lab.fail("--do: \"" + wrong + "\" is no expression or part",
                      "next: use " + all + ", joined by +, a strength after a colon.");
    }
    shot.id = "own", shot.title = "AT REST, AND " + own;
    shot.caption = "The head as painted, and with the mix asked for.";
    shot.look_for = "The paint moves with the shape; nothing tears.";
    lab.shot(shot, sheet({{"at rest", {}}, {own, e}}, 2, false));
    return;
  }
  std::vector<Look> looks{{"at rest", {}}};
  for (const gf::Named& n : gf::expressions()) looks.push_back({std::string(n.name), n.full});
  shot.id = "expressions", shot.title = "EVERY READY EXPRESSION";
  shot.caption =
      "One painted head, each expression at its full strength, from a little to his side.";
  shot.look_for =
      "Each is told from its name at a glance; the lids are skin, not white; eyes opened wide have "
      "whites; an open mouth has "
      "teeth "
      "in it; what is worn goes along whole; no crack at the side of the head.";
  lab.shot(shot, sheet(looks, 4, false));

  looks.clear();
  for (const gf::Part& p : gf::parts()) {
    Look l{std::string(p.name), {}};
    for (int i = 0; double* d = p.of(l.e, i); i++) *d = i == 0 || !p.pair ? 1 : 0;
    looks.push_back(std::move(l));
  }
  shot.id = "parts", shot.title = "EVERY PART ALONE";
  shot.caption = "Each part all the way, those there are two of on his left side only.";
  shot.look_for = "Only the named part moves, and the other side of his face is still.";
  lab.shot(shot, sheet(looks, 4, false));

  shot.id = "cut", shot.title = "THE CUT";
  shot.caption = "The triangles the face is bent by, fine where it moves, at rest and grinning.";
  shot.look_for = "Small round the eyes and the mouth, the model's own elsewhere.";
  lab.shot(shot, sheet({{"at rest", {}}, {"grin", gf::expression("grin")->full}}, 2, true));
}

const gl::LabSpec kSpec = {
    "face",
    gl::LabKind::picture,
    "engine",
    "engine/face: expressions on a painted head",
    "movie",
    "Does a face that is only painted on a few triangles smile, squint and open its mouth whole?",
    {{"model", "", "a .glb whose head to bend, instead of the made-up one"},
     {"marks", "", "the file that says where the model's eyes, mouth and chin are"},
     {"name", "", "which of the file's lines; empty: the first"},
     {"do", "", "one mix instead of them all: smile:0.6+lid:0.3"},
     {"size", "300", "a head's picture, pixels"}},
    "--size=120",
    run,
};
GE_LAB(kSpec);

}  // namespace
