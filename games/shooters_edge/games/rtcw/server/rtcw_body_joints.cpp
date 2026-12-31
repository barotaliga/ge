// Where a character's joints are on the server (rtcw_body_joints.hpp).
//
// ge:summary Characters' figures loaded and stepped on the server, their joints put in the world
// ge:keywords rtcw body-joints rtcw_joints_frame rtcw_joints_wear
// ge:keywords tag_head pose potential-visibility
// ge:skill shooter assets
// ge:test tests/rtcw_body_joints_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_body_joints.hpp"

#include <algorithm>
#include <span>
#include <utility>

#include "shooters_edge/games/rtcw/defs/rtcw_player_entity.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_pick.hpp"

namespace shooters_edge::server {

namespace {

constexpr std::array<std::string_view, kRtcwJoints> kTags{
    "tag_head",     "tag_chest",   "tag_torso",    "tag_groin",
    "tag_armright", "tag_armleft", "tag_legright", "tag_legleft"};

// The figure of `skin` and `head`: one already read when it has the same body, else a new one.
std::shared_ptr<const RtcwJointFigure> figure_of(RtcwGame& game, std::string_view skin,
                                                 std::string_view head) {
  constexpr auto kInstead = gc::RtcwFigureFallback::kSinglePlayer;
  RtcwBodyAnims& anims = game.anims;
  if (anims.files.read == nullptr) return nullptr;
  const size_t cut = skin.find('/');
  const std::string_view model = skin.substr(0, cut);
  const std::string_view variant = cut < skin.size() ? skin.substr(cut + 1) : "default";
  // A body is megabytes: it is looked for and read at one go.
  std::string body_path;
  std::vector<uint8_t> body;
  const auto find = [&](const std::string& path, std::vector<uint8_t>& store) {
    if (path == body_path) return std::span<const uint8_t>(body);
    std::string bytes;
    if (!anims.files.read(anims.files.ctx, path, bytes)) return std::span<const uint8_t>{};
    const bool is_body = path.ends_with(".mds");
    if (is_body) body_path = path;
    std::vector<uint8_t>& into = is_body ? body : store;
    into.assign(bytes.begin(), bytes.end());
    return std::span<const uint8_t>(into);
  };
  gc::RtcwFigureLookup look = gc::rtcw_figure_lookup(find);
  look.model = [&joints = game.joints, there = look.model](std::string_view path) {
    if (std::ranges::find(joints.there, path) != joints.there.end()) return true;
    if (!there(path)) return false;
    joints.there.emplace_back(path);
    return true;
  };
  const auto fault = [&](const std::string& why) {
    anims.faults.push_back("models/players/" + std::string(skin) + ": " + why);
    return nullptr;
  };
  std::string why;
  gc::RtcwFigureFiles files;
  if (!gc::open_rtcw_figure(look, model, variant, head, kInstead, anims.release, &files, &why))
    return fault(why);
  if (!files.skeletal) return nullptr;
  for (const auto& known : game.joints.figures)
    if (known->files.model == files.model && known->files.legs_model == files.legs_model)
      return known;
  auto fresh = std::make_shared<RtcwJointFigure>();
  if (!gc::load_rtcw_figure(find, model, variant, head, kInstead, anims.release, fresh.get(), &why))
    return fault(why);
  game.joints.figures.push_back(fresh);
  return fresh;
}

// Where the player looks from: his eyes, or the level's cameras while he watches one.
std::vector<sh::Vec3f> eyes_of(const RtcwGame& game) {
  if ((game.ents[0].s.flags & gc::kRtcwFlagViewingCamera) == 0) return {rtcw_eye(game.clients[0])};
  std::vector<sh::Vec3f> eyes;
  for (const RtcwEnt& e : game.ents)
    if (e.r.linked && (e.r.sv_flags & kRtcwSvPortal) != 0)
      eyes.push_back({e.s.origin2[0], e.s.origin2[1], e.s.origin2[2]});
  return eyes;
}

// Whether the body `e` may be seen by one of `eyes`; the dead count as seen always.
bool shown(const RtcwGame& game, const std::vector<sh::Vec3f>& eyes, const RtcwEnt& e) {
  if (!e.r.linked || e.s.type != gc::kRtcwTypePlayer) return false;
  return (e.s.flags & gc::kRtcwFlagDead) != 0 || std::ranges::any_of(eyes, [&](sh::Vec3f eye) {
           return rtcw_sees_box(game.sight, eye, e.r.absmin, e.r.absmax);
         });
}

// The body stepped to the frame's time, its joints put where it stands.
void pose(const RtcwGame& game, const RtcwEnt& e, RtcwJointBody& body) {
  const gc::RtcwPlayerState& ps = game.clients[static_cast<size_t>(e.s.number)];
  const float origin[3] = {e.r.origin.x, e.r.origin.y, e.r.origin.z};
  const gc::RtcwFigureTold told = gc::rtcw_figure_told(e.s, origin, ps.view_angles, false);
  gc::RtcwFigurePose now;
  gc::step_rtcw_motion(body.motion, told, *body.figure, game.level_time, [] { return 0; }, &now);
  const std::vector<gc::RtcwJointAt> joints = gc::rtcw_figure_joints(*body.figure, now, kTags);
  std::ranges::copy(joints, body.at.begin());
  for (gc::RtcwJointAt& joint : body.at)
    for (size_t i = 0; i < 3; ++i) joint.at[i] += origin[i];
  body.known = body.at[static_cast<size_t>(RtcwJoint::kHead)].has;
}

}  // namespace

void rtcw_joints_wear(RtcwGame& game, int32_t slot, std::string_view skin, std::string_view head) {
  if (slot < 0 || static_cast<size_t>(slot) >= kRtcwJointBodies) return;
  RtcwJointBody& body = game.joints.bodies[static_cast<size_t>(slot)];
  body = {};
  body.skin = skin;
  body.head = head;
  if (skin.empty()) return;
  for (const RtcwJointBody& other : game.joints.bodies)
    if (&other != &body && other.skin == skin && other.head == head) {
      body.figure = other.figure;
      return;
    }
  body.figure = figure_of(game, skin, head);
}

void rtcw_joints_frame(RtcwGame& game) {
  constexpr int32_t kLastFrame = 0x2;
  if (game.space == nullptr || game.ents.empty()) return;
  const std::vector<sh::Vec3f> eyes = eyes_of(game);
  for (size_t slot = 1; slot < kRtcwJointBodies; ++slot) {
    RtcwJointBody& body = game.joints.bodies[slot];
    if (body.figure == nullptr) continue;
    const RtcwEnt& e = game.ents[slot];
    if (!shown(game, eyes, e)) {
      body.known = false;
      body.motion = {};  // met again, its clips and turns begin where they are
      continue;
    }
    // On its clip's last frame, and where it was posed last: the pose holds.
    const bool ended = (e.s.flags & kLastFrame) != 0;
    const std::array<float, 3> here{e.r.origin.x, e.r.origin.y, e.r.origin.z};
    if (body.known && ended && std::ranges::equal(here, body.motion.at)) continue;
    pose(game, e, body);
  }
}

const gc::RtcwJointAt* rtcw_joint(const RtcwGame& game, int32_t slot, RtcwJoint joint) {
  if (slot < 0 || static_cast<size_t>(slot) >= kRtcwJointBodies) return nullptr;
  const RtcwJointBody& body = game.joints.bodies[static_cast<size_t>(slot)];
  const gc::RtcwJointAt& at = body.at[static_cast<size_t>(joint)];
  return body.known && at.has ? &at : nullptr;
}

sh::Vec3f rtcw_joint_up(const gc::RtcwJointAt& joint, float up) {
  const std::array<float, 3>& way = joint.axes[2];
  return {joint.at[0] + way[0] * up, joint.at[1] + way[1] * up, joint.at[2] + way[2] * up};
}

int32_t rtcw_joint_struck(const RtcwGame& game, int32_t slot, sh::Vec3f at) {
  int32_t nearest = 0;
  float best = 0;
  for (size_t n = 0; n < kRtcwJoints; ++n) {
    const gc::RtcwJointAt* joint = rtcw_joint(game, slot, static_cast<RtcwJoint>(n));
    if (joint == nullptr) continue;
    const float far = sh::length(at - rtcw_joint_up(*joint, 0));
    if (nearest != 0 && far >= best) continue;
    nearest = static_cast<int32_t>(n) + 1;
    best = far;
  }
  return nearest;
}

}  // namespace shooters_edge::server
