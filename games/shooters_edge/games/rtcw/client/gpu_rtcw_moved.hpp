// WOLFENSTEIN'S FIGURES WITH THEIR FACES AND LIMBS MOVED by a film (RtcwSceneFigure::moved,
// client/figures/moved_face.hpp): done on the posed meshes, so what is drawn of a figure, its
// shadow and what plays over it all follow.
//
//   if (told.moved != nullptr) open_mouth(fig.figure, *told.moved, pose);   // before it is posed
//   pose_rtcw_figure(fig.figure, pose, &posed);
//   if (told.moved != nullptr) moved_.wear({told.entity, &fig.figure, bones}, *told.moved, posed);
//
// - **The mouth.** Most of the campaign's heads have frames of their own in which they speak, with
//   the jaw down and the teeth apart: a mouth is opened by those, and the face's other moves go
//   over them. A head of one frame has its jaw moved with the rest.
// - **The head** is replaced by its finer self only while something in its face moves.
// - **A limb** takes what hangs on it along; the weapon goes as the right hand does.
//
// ge:summary Wears a film's expression and bent limbs on a posed Wolfenstein figure's meshes
// ge:keywords rtcw rtcw-moved moved-face head jaw talk limbs film face expression open_mouth wear
// ge:skill shooter movie
// ge:test tests/rtcw_moved_test.cpp
#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

#include "shooters_edge/client/figures/moved_face.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_figure_pose.hpp"

namespace shooters_edge::client {

// The head's frames of `pose` where `moved` has the mouth, and no blink of its own over a face
// that moves.
void open_mouth(const ge::classic::RtcwFigure& figure, const MovedBody& moved,
                ge::classic::RtcwFigurePose& pose);

// The picture of what no head has paint for (eye balls, lashes: `inside_picture`), as a material.
inline constexpr const char* kRtcwInside = "*inside";
// Whether `moved` bends the body, for which its bones are needed.
inline bool moves_body(const MovedBody& moved) { return moved.arms_hang || !moved.limbs.empty(); }

class RtcwMoved {
 public:
  // What a picture's finer heads add to it at the most: `kFaces` of them, those nearest the eye.
  // Past that many a head keeps its own face.
  static constexpr uint32_t kFaces = 6, kVertices = 20000, kIndices = 92000;
  struct Near {
    float away = 0;  // from the eye
    int32_t entity = 0;
  };
  void begin(std::vector<Near> faces);  // everyone's whose face a film moves now

  struct Figure {
    int32_t entity = 0;
    const ge::classic::RtcwFigure* look = nullptr;
    const Makeup* bones = nullptr;  // null: its limbs stay
  };
  void wear(const Figure& figure, const MovedBody& moved, ge::classic::RtcwPosedFigure& posed);

 private:
  // A head file's face, cut once.
  struct Head {
    std::shared_ptr<const ge::face::Face> face;  // null: none is marked, or it does not fit
    struct Surface {
      std::string name;
      std::vector<uint32_t> corners;  // of the face's patch
      std::vector<float> st;
      std::vector<uint32_t> indices;  // into `corners`
      // (`corners`: of what lies inside the mouth, which is not cut but carried, kNear a vertex.)
    };
    std::vector<Surface> surfaces;
  };
  static constexpr size_t kNear = 4;  // corners that carry a tooth
  static void tie_inside(const ge::face::Face& face, std::span<const float> skin,
                         std::span<const float> at, Head::Surface& to);
  void carry_inside(const Head::Surface& s, const ge::face::Face& face, const WornFace& worn,
                    ge::classic::RtcwMesh& mesh) const;
  const Head& head_of(const ge::classic::RtcwFigure& look);
  void wear_head(int32_t entity, const Head& head, const ge::face::Expression& on,
                 ge::classic::RtcwPosedFigure& posed);

  std::map<std::string, Head, std::less<>> heads_;  // by file
  std::unordered_map<int32_t, WornFace> worn_;      // by entity
  std::vector<Near> faces_;                         // of this picture, kFaces at the most
  std::vector<float> at_, normals_;                 // scratch
};

}  // namespace shooters_edge::client
