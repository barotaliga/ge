// A Quake III figure stood in a map for a lab (gpu_q3_figure_stage.hpp).
//
// ge:summary Lab helper: the figure stage opened, the third-person eye, a frame's meshes
// ge:keywords lab q3 q3-figure figure-stage third_person_view stage_figure
// ge:skill classic bsp morph labs
#include "shooters_edge/games/q3/labs/gpu_q3_figure_stage.hpp"

#include <algorithm>
#include <cmath>
#include <string_view>
#include <utility>

#include "core/libm/libm.hpp"
#include "morph/tags.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"

namespace ge::classic::labs {

namespace ba = bsp::app;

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
                       const bsp::MaterialBook& book, const ba::PictureSource& pictures,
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

int32_t clip_named(std::string_view word) {
  static const std::pair<std::string_view, int32_t> kWords[] = {
      {"idle", kQ3LegsIdle},           {"run", kQ3LegsRun},
      {"back", kQ3LegsBack},           {"walk", kQ3LegsWalk},
      {"crouch", kQ3LegsIdleCrouched}, {"crawl", kQ3LegsWalkCrouched},
      {"swim", kQ3LegsSwim},           {"jump", kQ3LegsJump},
      {"land", kQ3LegsLand},           {"turn", kQ3LegsTurn},
      {"jumpback", kQ3LegsJumpBack},   {"landback", kQ3LegsLandBack},
      {"stand", kQ3TorsoStand},        {"stand2", kQ3TorsoStand2},
      {"gesture", kQ3TorsoGesture},    {"attack", kQ3TorsoAttack},
      {"attack2", kQ3TorsoAttack2},    {"drop", kQ3TorsoDrop},
      {"raise", kQ3TorsoRaise},        {"death1", kQ3AnimDeath1},
      {"dead1", kQ3AnimDead1},         {"death2", kQ3AnimDeath2},
      {"dead2", kQ3AnimDead2},         {"death3", kQ3AnimDeath3},
      {"dead3", kQ3AnimDead3}};
  for (const auto& [name, anim] : kWords)
    if (word == name) return anim;
  return -1;
}

void third_person_view(const std::array<float, 3>& origin, float pitch, float yaw, float range,
                       float angle, const float* known_eye, ba::MaterialView* view,
                       float eye_height, bool dead) {
  const shooter::Vec3f own_eye{origin[0], origin[1], origin[2] + eye_height};
  if (dead && known_eye != nullptr) {
    // A dead one's look is level and turned toward what killed it, which no frame says: the
    // eye stands straight behind that look, swung round by the angle, so the look is found
    // from where the eye is.
    pitch = 0;
    yaw = float(core::libm::atan2(double(known_eye[1] - origin[1]),
                                  double(known_eye[0] - origin[0])) *
                (180 / 3.14159265358979323846)) -
          (180 - angle);
  }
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

std::span<const ba::PlacedMesh> stage_figure(
    FigureStage& stage, const bsp::LightGrid& grid, const ba::MaterialLook& look,
    const std::array<float, 3>& origin, float pitch, float yaw, const ba::MaterialView& view,
    std::span<const ba::MovingLight> lights, std::span<const bsp::Fog> fogs,
    const ba::SceneEye* through, const FigureMotion* motion) {
  Q3FigureInput input;
  input.view = {pitch, yaw, 0};
  input.frame_ms = motion != nullptr ? 1 : 10;
  Q3FigurePose pose;
  // IN MOTION, a millisecond a step. A part does not take up a new clip the moment its state
  // names it: the clip begins when the frame the part was coming to has shown, up to a frame of
  // the old clip later. So the legs are given theirs at a fixed moment, a first pass finds when
  // the clip began (`begun`), and the frame is taken as long after that as the legs have played;
  // the torso, which stood on a frame that holds, is given its clip that long before the frame.
  // (A clip the part was already in is named with its restart mark, so it starts anew.)
  constexpr int32_t kStood = 1000, kGiven = 6000;
  const auto renamed = [](int32_t anim, int32_t rest) {
    return anim == rest ? anim | kQ3AnimToggle : anim;
  };
  const auto played = [&](int32_t end, int32_t torso_from, int32_t* begun) {
    Q3FigureMemory memory;
    memory.legs_yaw.angle = memory.torso_yaw.angle = yaw;
    input.torso_anim = kQ3TorsoStand;
    input.move_dir = 0;
    input.velocity = {};
    input.dead = false;
    for (input.now_ms = kStood; input.now_ms <= end; input.now_ms += input.frame_ms) {
      input.legs_anim = input.now_ms < kStood + 130 ? kQ3LegsLand : kQ3LegsIdle;
      if (motion != nullptr && input.now_ms > kGiven) {
        input.legs_anim = renamed(motion->legs_anim, kQ3LegsIdle);
        input.move_dir = motion->move_dir;
        input.velocity = motion->velocity;
        input.dead = motion->dead;
      }
      if (motion != nullptr && input.now_ms > torso_from)
        input.torso_anim = renamed(motion->torso_anim, kQ3TorsoStand);
      pose = q3_pose_figure(stage.figure.table, input, memory);
    }
    if (begun != nullptr && motion != nullptr) {
      const Q3Clip& clip = stage.figure.table.clips[size_t(motion->legs_anim)];
      *begun = memory.legs.clip_from - clip.lead_ms;
    }
  };
  if (motion == nullptr) {
    // A figure that came down from a hop looking this way, then stood for three seconds: its
    // parts are turned to the view's yaw already, and its torso follows the pitch as it does in
    // play. (One that has only ever stood keeps its torso level within its slack; the landing
    // swings the torso to the pitch, and there it stays while the view holds still.)
    played(4000, 0, nullptr);
  } else {
    int32_t begun = kGiven;
    played(kGiven + 1, kGiven + 1, &begun);
    const int32_t end = std::max(begun + motion->legs_ms, kGiven + 1);
    played(end, std::max(end - motion->torso_ms, kStood + 200), nullptr);
  }
  if (motion == nullptr) {
    // The animations held on the tables' first frame.
    pose.legs_frame = pose.legs_before = pose.torso_frame = pose.torso_before = 0;
    pose.legs_back = pose.torso_back = 0;
  }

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
      morph::tag_between(stage.figure.torso.levels[0], "tag_weapon", pose.torso_before,
                         pose.torso_frame, 1 - pose.torso_back, &tag)) {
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
