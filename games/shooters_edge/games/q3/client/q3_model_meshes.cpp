// Quake III's figure as meshes of the classic picture (q3_model_meshes.hpp).
//
// ge:summary The Quake III figure mesh builder: the figure's look, its parts a frame, its points
// ge:keywords q3 q3-figure q3_figure_look add_q3_figure q3_figure_points shell
// ge:skill classic bsp morph render
// ge:test tests/shooters_edge_q3_model_meshes_test.cpp
#include "shooters_edge/games/q3/client/q3_model_meshes.hpp"

namespace ge::classic::app {

namespace ba = bsp::app;

Q3FigureLook q3_figure_look(ba::MaterialScene& scene, const bsp::MaterialBook& book,
                            const ba::PictureSource& pictures,
                            const content::Q3FigureFiles& figure) {
  Q3FigureLook look;
  look.legs = q3_model_look(scene, book, pictures, figure.legs, &figure.legs_skin);
  look.torso = q3_model_look(scene, book, pictures, figure.torso, &figure.torso_skin);
  look.head = q3_model_look(scene, book, pictures, figure.head, &figure.head_skin);
  return look;
}

Q3FigurePlaces add_q3_figure(Q3MeshList& list, const bsp::LightGrid& grid,
                             const ba::MaterialLook& look, const content::Q3FigureFiles& figure,
                             const Q3FigureLook& figure_look, const Q3FigurePose& pose,
                             const std::array<float, 3>& origin, const Q3FigureOnFrame& on) {
  Q3FigurePlaces at;
  if (figure.legs.levels.empty() || figure.torso.levels.empty() || figure.head.levels.empty()) {
    return at;
  }
  at = q3_place_figure(pose, figure.legs.levels[0], figure.torso.levels[0], origin);
  struct Part {
    const content::Q3Model* model;
    const Q3ModelLook* look;
    const morph::TagPose* place;
    int before, frame;
    float back;
  };
  const Part parts[3] = {{&figure.legs, &figure_look.legs, &at.legs, pose.legs_before,
                          pose.legs_frame, pose.legs_back},
                         {&figure.torso, &figure_look.torso, &at.torso, pose.torso_before,
                          pose.torso_frame, pose.torso_back},
                         {&figure.head, &figure_look.head, &at.head, 0, 0, 0}};
  for (const Part& part : parts) {
    if (on.headless && part.model == &figure.head) break;  // the head is the last part
    Q3ModelOnFrame model;
    model.model = part.model;
    model.look = part.look;
    model.before = part.before;
    model.frame = part.frame;
    model.back = part.back;
    const size_t p = size_t(&part - parts);
    model.positions = on.moved.at[p], model.directions = on.moved.directions[p];
    if (p == 2 && on.moved.head != nullptr)
      model.model = on.moved.head, model.look = on.moved.head_look;
    model.place = *part.place;
    model.lit_at = origin;
    model.shown = on.shown;
    model.clock_from = on.clock_from;
    model.material = on.material;
    model.cut = on.cut;
    add_q3_model_by_eye(list, grid, look, model, on);
    if (on.material >= 0) continue;
    for (const int32_t shell : {on.shell, on.more_shells[0], on.more_shells[1]}) {
      if (shell < 0) continue;
      model.material = shell;
      add_q3_model_by_eye(list, grid, look, model, on);
    }
  }
  return at;
}

void q3_figure_points(const content::Q3FigureFiles& figure, const Q3FigurePose& pose,
                      const std::array<float, 3>& origin, std::vector<float>& positions,
                      std::vector<uint32_t>& tris, morph::Blended& scratch) {
  positions.clear();
  tris.clear();
  if (figure.legs.levels.empty() || figure.torso.levels.empty() || figure.head.levels.empty()) {
    return;
  }
  const Q3FigurePlaces at =
      q3_place_figure(pose, figure.legs.levels[0], figure.torso.levels[0], origin);
  struct Part {
    const morph::Model* mesh;
    const morph::TagPose* place;
    int before, frame;
    float back;
  };
  const Part parts[3] = {
      {&figure.legs.levels[0], &at.legs, pose.legs_before, pose.legs_frame, pose.legs_back},
      {&figure.torso.levels[0], &at.torso, pose.torso_before, pose.torso_frame, pose.torso_back},
      {&figure.head.levels[0], &at.head, 0, 0, 0}};
  for (const Part& part : parts) {
    const morph::Model& mesh = *part.mesh;
    const auto frames = int(mesh.frames.size());
    int before = part.before, frame = part.frame;
    if (before < 0 || before >= frames || frame < 0 || frame >= frames) before = frame = 0;
    morph::blend_frames(mesh, before, frame, part.back, &scratch);
    const uint32_t base = uint32_t(positions.size() / 3);
    const uint32_t n = mesh.vertex_count();
    if (scratch.positions.size() < size_t(n) * 3) return;
    for (uint32_t v = 0; v < n; ++v) {
      const float* p = &scratch.positions[size_t(v) * 3];
      for (int k = 0; k < 3; ++k) {
        positions.push_back(part.place->origin[size_t(k)] + p[0] * part.place->axis[0][size_t(k)] +
                            p[1] * part.place->axis[1][size_t(k)] +
                            p[2] * part.place->axis[2][size_t(k)]);
      }
    }
    for (const uint32_t i : mesh.indices) tris.push_back(base + i);
  }
}

}  // namespace ge::classic::app
