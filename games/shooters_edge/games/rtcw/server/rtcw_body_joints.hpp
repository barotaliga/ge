// WHERE A RETURN TO CASTLE WOLFENSTEIN CHARACTER'S HEAD, CHEST AND LIMBS ARE, on the server: each
// character's figure is loaded with its skin, stepped from frame to frame by what every client is
// told of it (defs/rtcw_figure_motion.hpp), and its joints are kept in the world, so a blow, a
// character's own eyes and its box go by the pose a player sees.
//
//   rtcw_joints_wear(game, slot, "infantryss/default", "default");  // as the character enters
//   rtcw_joints_frame(game);                                        // when a frame is over
//   if (const gc::RtcwJointAt* head = rtcw_joint(game, slot, RtcwJoint::kHead)) ...
//
// - **Known only near the player.** A body's joints are known while the player's view may hold it
//   (the map's potential visibility from the player's eye, or from the level's camera while he
//   watches one), and for the dead always. Anywhere else `rtcw_joint` answers null and the caller
//   goes by the body's box. A figure that is not skeletal (the zombies' and the lopers' of two
//   models), or that does not read, has none either.
// - **As the last frame left it.** What a frame asks is the pose at the end of the one before, the
//   pose the player was looking at.
// - **The head's joint is where the neck ends**; its third axis runs up through the head.
//   `rtcw_joint_up` is a place along it.
// - A body lying on its clip's last frame is not posed again until it moves.
// - Figures are shared by everyone of the same body, whatever they wear: a level has a handful. A
//   save keeps the names, the clocks and the joints; the figures are read again.
//
// ge:summary A character's head, chest and limbs in the world on Return to Castle Wolfenstein's
// ge:summary server, from its figure's pose
// ge:keywords rtcw body-joints rtcw_joint rtcw_joints_frame head-tag tag_head pose skeletal hitbox
// ge:keywords headshot part-struck eye server
// ge:skill shooter assets
// ge:test tests/rtcw_body_joints_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "shooter/vec.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_figure_load.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_figure_motion.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_figure_pose.hpp"

namespace shooters_edge::server {

namespace gc = ge::classic;
namespace sh = ge::shooter;

struct RtcwGame;

// In the order an animation script's `impact_point` numbers them, from 1.
enum class RtcwJoint : uint8_t {
  kHead,
  kChest,
  kTorso,
  kGroin,
  kRightArm,
  kLeftArm,
  kRightLeg,
  kLeftLeg,
};
inline constexpr size_t kRtcwJoints = 8;
inline constexpr size_t kRtcwJointBodies = 64;

using RtcwJointFigure = gc::RtcwFigure;

// One body's: its clips' clocks, and its joints as the last frame left them.
struct RtcwJointBody {
  std::string skin, head;                         // `<model>/<skin>`, and the head's skin
  std::shared_ptr<const RtcwJointFigure> figure;  // null: it has no joints
  gc::RtcwFigureMotion motion;
  bool known = false;
  std::array<gc::RtcwJointAt, kRtcwJoints> at{};  // in the world
};

struct RtcwBodyJoints {
  std::vector<std::shared_ptr<const RtcwJointFigure>> figures;
  std::vector<std::string> there;  // model files found so far, not to be looked for again
  std::array<RtcwJointBody, kRtcwJointBodies> bodies{};  // by client slot
};

// The character in `slot` looks like `skin` with the head `head` from now on; an empty skin takes
// its joints away.
void rtcw_joints_wear(RtcwGame& game, int32_t slot, std::string_view skin, std::string_view head);

// Every character's joints as the frame that is over leaves them.
void rtcw_joints_frame(RtcwGame& game);

// A joint in the world; null when it is not known (above).
const gc::RtcwJointAt* rtcw_joint(const RtcwGame& game, int32_t slot, RtcwJoint joint);

// The place `up` along the joint's third axis.
sh::Vec3f rtcw_joint_up(const gc::RtcwJointAt& joint, float up);

// The part of the body in `slot` nearest to `at`, as an animation script's `impact_point` numbers
// it; 0 when its joints are not known.
int32_t rtcw_joint_struck(const RtcwGame& game, int32_t slot, sh::Vec3f at);

}  // namespace shooters_edge::server
