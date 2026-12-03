// A Quake III figure stood in a map for a lab (gpu_q3_figure_stage.hpp).
//
// ge:summary Lab helper: the figure stage opened, the third-person eye, a frame's meshes
// ge:keywords lab q3 q3-figure figure-stage third_person_view stage_figure
// ge:skill classic brush morph labs
#include "shooters_edge/labs/gpu_q3_figure_stage.hpp"

#include <algorithm>
#include <cmath>

#include "core/libm/libm.hpp"
#include "morph/tags.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/q3/defs/q3_defs.hpp"

namespace ge::classic::labs {

namespace ba = brush::app;

namespace {

constexpr float kEyeHeight = 26;  // a standing figure's eye over its origin

}  // namespace

ba::MeshRoom FigureStage::room() const {
  ba::MeshRoom room;
  for (const content::Q3Model* model :
       {&figure.legs, &figure.torso, &figure.head, &held, &barrel}) {
    uint32_t surfaces = 0, vertices = 0, indices = 0;
    for (const morph::Model& level : model->levels) {
      surfaces = std::max(surfaces, uint32_t(level.surfaces.size()));
      vertices = std::max(vertices, level.vertex_count());
      indices = std::max(indices, uint32_t(level.indices.size()));
    }
    // A shell draws the model once more, and a view through a portal or a mirror may draw
    // each at a level of detail of its own.
    const bool own = model == &held || model == &barrel;
    const uint32_t times = (own ? held_shell : shell) >= 0 ? 4 : 2;
    room.meshes += surfaces * times;
    room.vertices += vertices * times;
    room.indices += indices * times;
  }
  return room;
}

bool open_figure_stage(const content::SearchPath& files, std::string_view name,
                       const std::string& held, ba::MaterialScene& scene,
                       const brush::MaterialBook& book, const ba::PictureSource& pictures,
                       FigureStage& out, std::string& error, std::string_view shell,
                       std::string_view held_shell) {
  if (!shell.empty()) out.shell = int32_t(ba::add_entity_material(scene, book, pictures, shell));
  if (!held_shell.empty())
    out.held_shell = int32_t(ba::add_entity_material(scene, book, pictures, held_shell));
  content::Q3FigureAsk ask;
  const size_t slash = name.find('/');
  ask.model = std::string(name.substr(0, slash));
  if (slash != std::string_view::npos)
    ask.skin = ask.head_skin = std::string(name.substr(slash + 1));
  if (!content::open_q3_figure_or_default(files, ask, out.figure, &out.stood_in, error)) {
    return false;
  }
  out.look = app::q3_figure_look(scene, book, pictures, out.figure);
  if (!held.empty()) {
    std::string why;
    if (content::open_q3_model(files, held, out.held, why)) {
      out.held_look = app::q3_model_look(scene, book, pictures, out.held, nullptr);
      const std::string barrel = held.substr(0, held.rfind('.')) + "_barrel.md3";
      if (content::open_q3_model(files, barrel, out.barrel, why)) {
        out.barrel_look = app::q3_model_look(scene, book, pictures, out.barrel, nullptr);
      }
    }
  }
  return true;
}

void third_person_view(const std::array<float, 3>& origin, float pitch, float yaw, float range,
                       float angle, const float* known_eye, ba::MaterialView* view) {
  const shooter::Vec3f own_eye{origin[0], origin[1], origin[2] + kEyeHeight};
  // What the eye looks at: far ahead of the figure, its look held to 45 degrees down.
  const shooter::ViewAxes toward = shooter::angle_vectors({std::min(pitch, 45.0f), yaw, 0});
  float focus[3] = {own_eye.x + 512 * toward.forward.x, own_eye.y + 512 * toward.forward.y,
                    own_eye.z + 512 * toward.forward.z};
  if (known_eye != nullptr) {
    for (int k = 0; k < 3; ++k) view->eye[k] = known_eye[k];
  } else {
    // Back along half the figure's pitch, swung round it.
    const shooter::ViewAxes back = shooter::angle_vectors({pitch * 0.5f, yaw, 0});
    const double turn = double(angle) / 180.0 * 3.14159265358979323846;
    const float along = float(core::libm::cos(turn)), across = float(core::libm::sin(turn));
    view->eye[0] = own_eye.x - range * along * back.forward.x - range * across * back.right.x;
    view->eye[1] = own_eye.y - range * along * back.forward.y - range * across * back.right.y;
    view->eye[2] = own_eye.z + 8 - range * along * back.forward.z - range * across * back.right.z;
  }
  for (int k = 0; k < 3; ++k) focus[k] -= view->eye[k];
  float level = float(std::sqrt(double(focus[0] * focus[0] + focus[1] * focus[1])));
  if (level < 1) level = 1;
  view->pitch =
      float(-180 / 3.14159265358979323846 * core::libm::atan2(double(focus[2]), double(level)));
  view->yaw = yaw - angle;
  view->roll = 0;
}

std::span<const ba::PlacedMesh> stage_figure(FigureStage& stage, const brush::LightGrid& grid,
                                             const ba::MaterialLook& look,
                                             const std::array<float, 3>& origin, float pitch,
                                             float yaw, const ba::MaterialView& view,
                                             std::span<const ba::MovingLight> lights,
                                             std::span<const brush::Fog> fogs,
                                             const ba::SceneEye* through) {
  // A figure that came down from a hop looking this way, then stood for three seconds: its parts
  // are turned to the view's yaw already, and its torso follows the pitch as it does in play.
  // (One that has only ever stood keeps its torso level within its slack; the landing swings
  // the torso to the pitch, and there it stays while the view holds still.)
  Q3FigureMemory memory;
  memory.legs_yaw.angle = memory.torso_yaw.angle = yaw;
  Q3FigureInput input;
  input.view = {pitch, yaw, 0};
  input.frame_ms = 10;
  Q3FigurePose pose;
  for (input.now_ms = 1000; input.now_ms <= 4000; input.now_ms += input.frame_ms) {
    input.legs_anim = input.now_ms < 1130 ? kQ3LegsLand : kQ3LegsIdle;
    pose = q3_pose_figure(stage.figure.table, input, memory);
  }
  // The animations held on the tables' first frame.
  pose.legs_frame = pose.legs_before = pose.torso_frame = pose.torso_before = 0;
  pose.legs_back = pose.torso_back = 0;

  stage.list.clear();
  stage.list.lights = lights;
  stage.list.fogs = fogs;
  app::Q3FigureOnFrame on;
  on.eye = ba::eye_of(view);
  on.fov_y = view.fov_y;
  on.through = through;
  on.shell = stage.shell;
  const Q3FigurePlaces at =
      app::add_q3_figure(stage.list, grid, look, stage.figure, stage.look, pose, origin, on);
  const content::Q3Model* parts[3] = {&stage.figure.legs, &stage.figure.torso, &stage.figure.head};
  const morph::TagPose* places[3] = {&at.legs, &at.torso, &at.head};
  for (int p = 0; p < 3; ++p) {
    stage.levels[p] = app::q3_detail_level(*parts[p], 0, places[p]->origin, on.eye, on.fov_y);
    stage.through_levels[p] =
        through == nullptr
            ? -1
            : app::q3_detail_level(*parts[p], 0, places[p]->origin, *through, on.fov_y);
  }

  // What it holds hangs on the torso's tag, its barrel on its own; both lit where the figure is.
  morph::TagPose tag;
  if (!stage.held.levels.empty() &&
      morph::tag_between(stage.figure.torso.levels[0], "tag_weapon", 0, 0, 1, &tag)) {
    app::Q3ModelOnFrame gun;
    gun.model = &stage.held;
    gun.look = &stage.held_look;
    gun.place = morph::hung_on(at.torso, tag);
    gun.lit_at = origin;
    app::add_q3_model_by_eye(stage.list, grid, look, gun, on);
    if (stage.held_shell >= 0) {
      app::Q3ModelOnFrame over = gun;
      over.material = stage.held_shell;
      app::add_q3_model_by_eye(stage.list, grid, look, over, on);
    }
    if (!stage.barrel.levels.empty() &&
        morph::tag_between(stage.held.levels[0], "tag_barrel", 0, 0, 1, &tag)) {
      app::Q3ModelOnFrame barrel;
      barrel.model = &stage.barrel;
      barrel.look = &stage.barrel_look;
      // A barrel long at rest has coasted round a turn and a quarter from where it started.
      const shooter::ViewAxes rolled = shooter::angle_vectors({0, 0, 450});
      morph::TagPose own;
      own.axis = {{{rolled.forward.x, rolled.forward.y, rolled.forward.z},
                   {-rolled.right.x, -rolled.right.y, -rolled.right.z},
                   {rolled.up.x, rolled.up.y, rolled.up.z}}};
      barrel.place = morph::hung_on(gun.place, tag, own);
      barrel.lit_at = origin;
      app::add_q3_model_by_eye(stage.list, grid, look, barrel, on);
      if (stage.held_shell >= 0) {
        barrel.material = stage.held_shell;
        app::add_q3_model_by_eye(stage.list, grid, look, barrel, on);
      }
    }
  }
  return stage.list.placed();
}

}  // namespace ge::classic::labs
