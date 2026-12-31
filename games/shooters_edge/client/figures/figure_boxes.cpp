// The frame's figures boxed for the liquids (world_models.hpp's figure_boxes and own_figure). A
// figure that stands as it stood a frame ago (an item, a barrel, a corpse: most of what lies by a
// pool) keeps its box; only what moved is posed and measured again.
//
// ge:summary The frame's figures by a liquid boxed, those at rest kept from the frame before
// ge:keywords figure_boxes own_figure figure-memo figure-box liquid resting kept
// ge:skill render shooter water
#include <algorithm>
#include <vector>

#include "shooters_edge/client/world/acid_things.hpp"
#include "shooters_edge/client/world/world_models.hpp"
#include "shooters_edge/client/world/world_models_internal.hpp"

namespace shooters_edge::client {

using namespace detail::world_models;

namespace {

// A box of its own for each piece of the fallen body `p` (one, while it is whole).
void fallen_boxes(const WorldModels& m, const Placed& p, const BodyPose& pose,
                  std::vector<FigureBox>& out) {
  constexpr int kPieceOf = 1 << 5;  // a piece's number, past every body's: its place's, its part
  static_assert(ge::ragdoll::kMostParts <= kPieceOf);
  const int32_t place = p.fallen >= 0 ? p.fallen : fallen_of(m.fallen.bodies, p.entity);
  const Fallen& b = m.fallen.bodies.bodies[size_t(place)];
  const std::vector<uint8_t>& owner = b.makeup->hide.owner;
  const std::vector<float>& at =
      m.shapes[m.fallen.pool.skin(place)].positions[size_t(pose.fallen->now.frame_a)];
  int pieces = 0;
  for (int32_t i = 0; i < b.corpse.parts; i++) pieces += b.corpse.island[size_t(i)] == i;
  thread_local std::vector<float> piece;
  for (int32_t root = 0; root < b.corpse.parts; root++) {
    if (b.corpse.island[size_t(root)] != root) continue;
    piece.clear();
    for (size_t v = 0; v < owner.size(); v++) {
      if (b.corpse.island[size_t(owner[v])] != root) continue;
      for (size_t c = 0; c < 3; c++)
        piece.push_back(at[v * 3 + c] + float(pose.fallen->now.position[c]));
    }
    FigureBox box{.entity = pieces == 1 ? p.entity : kFallenEntity + (place + 1) * kPieceOf + root};
    if (measure_figure(piece, box)) out.push_back(box);
  }
}

// The feet of the morph model `shape` is, found the first time it stands by a liquid.
const mo::Feet& feet_of(WorldModels& m, const gr::MorphModel& shape) {
  const auto which = uint32_t(&shape - m.shapes.data());
  const auto [at, fresh] = m.feet.try_emplace(which);
  if (fresh) {
    std::vector<std::span<const float>> frames(shape.positions.begin(), shape.positions.end());
    at->second = mo::find_feet(frames, mo::kEngineAxes);
  }
  return at->second;
}

// Where `p`'s feet are in `pose`, into `box` (world m).
void place_feet(WorldModels& m, const Placed& p, const BodyPose& pose, FigureBox& box) {
  static_assert(mo::kMostFeet == ge::shooter::kMostBodyFeet);
  const mo::Feet& feet = feet_of(m, *pose.shape);
  if (feet.feet.empty() || pose.held) return;
  double w[3];
  to_world(p.origin, w);
  box.stands_at = float(w[1]) + feet.ground;
  box.foot_count = int(std::min(feet.feet.size(), box.foot.size()));
  thread_local std::vector<float> world;
  for (int i = 0; i < box.foot_count; i++) {
    const mo::FootPose at = mo::foot_in(feet, size_t(i), pose.a, pose.b, pose.f, mo::kEngineAxes);
    world.clear();
    placed_in_world(m, p, true, at.at, world);
    ge::shooter::BodyFoot& foot = box.foot[size_t(i)];
    std::copy(world.begin(), world.end(), foot.at);
    foot.lift = at.lift;
  }
}

}  // namespace

void figure_boxes(WorldModels& m, std::span<const Placed> placed, const Placed* self, double time_s,
                  bool (*near)(const void* ctx, const double at[3]), const void* ctx,
                  std::vector<FigureBox>& out) {
  out.clear();
  FigureMemo& memo = m.figure_memo;
  memo.was.swap(memo.now);
  memo.now.clear();
  memo.next = 0;
  thread_local std::vector<float> body, world;
  const auto box = [&](const Placed& p) {
    if (p.modelindex <= 0 || size_t(p.modelindex) >= m.kinds.size()) return;
    if (p.warp.shown <= 0 || p.alpha <= 0) return;  // not in the world this frame
    if (p.cut) return;  // the own body seen from his eyes: the whole self is boxed
    double w[3];
    to_world(p.origin, w);
    if (!near(ctx, w)) return;
    Worn worn_skin;
    const ModelKind& k = drawn_kind(m, p, &worn_skin);
    const bool crate = k.is == ModelKind::Is::brush;
    if ((k.is != ModelKind::Is::alias && !crate) || k.effect.starts_with("fire")) return;
    BodyPose pose;
    if (crate) {  // a brush model of its own file: its one frame
      if (k.first >= m.shapes.size() || m.shapes[k.first].positions.empty()) return;
      pose.shape = &m.shapes[k.first];
      pose.a = pose.b = pose.shape->positions[0].data();
    } else if (!body_pose(m, p, k, time_s, pose)) {
      return;
    }
    if (pose.shape->indices.empty()) return;
    if (pose.fallen != nullptr) {
      fallen_boxes(m, p, pose, out);
      return;
    }
    FigureMemo::Stand stand{.entity = p.entity,
                            .kind = &k,
                            .a = pose.a,
                            .b = pose.b,
                            .f = pose.f,
                            .at = {p.origin.x, p.origin.y, p.origin.z},
                            .angles = {p.angles.x, p.angles.y, p.angles.z}};
    if (const FigureBox* kept = memo.find(stand)) {
      memo.now.push_back({stand, *kept});
      out.push_back(memo.now.back().box);
      return;
    }
    pose_points(m, p, pose, body);
    world.clear();
    placed_in_world(m, p, !crate, body, world);
    FigureBox b{.entity = p.entity, .player = k.player, .crate = crate};
    b.matter = matter_of_model(k.path);
    if (k.player) b.matter = ge::water::Matter::flesh;  // whatever his figure's file is called
    if (p.entity >= kCarriedEntity) b.matter.reset();   // in a hand: the hand's own is the body
    measure_figure(world, b, pose.shape->indices);
    if (!crate) place_feet(m, p, pose, b);
    b.placed = true;
    std::copy(w, w + 3, b.place);
    out.push_back(b);
    memo.now.push_back({stand, b});
  };
  for (const Placed& p : placed) box(p);
  if (self != nullptr) {
    box(*self);
    // The first-person player is a person whatever figure he is drawn as.
    if (!out.empty() && out.back().entity == self->entity)
      out.back().player = out.back().own_eyes = true;
  }
}

void own_figure(const Placed* self, int own, const gr::FrameView& view, bool from_above,
                bool (*near)(const void* ctx, const double at[3]), const void* ctx,
                std::vector<FigureBox>& out) {
  // The eye's player as the classic box stands round his eye: his feet 46 units under it, his
  // head 10 over, 32 across.
  constexpr double kFeetUnits = 46, kHeadUnits = 10, kHalfUnits = 16;
  constexpr int kOwnEntity = -1000;  // no entity's number
  if (from_above) return;
  if (self != nullptr) own = self->entity;
  if (own > 0 &&
      std::any_of(out.begin(), out.end(), [&](const FigureBox& b) { return b.entity == own; }))
    return;
  if (!near(ctx, view.eye)) return;
  const double u = ge::bsp::kUnitM;
  FigureBox b{.entity = own > 0 ? own : kOwnEntity, .player = true};
  b.own_eyes = true;
  b.lo[0] = float(view.eye[0] - kHalfUnits * u);
  b.hi[0] = float(view.eye[0] + kHalfUnits * u);
  b.lo[1] = float(view.eye[1] - kFeetUnits * u);
  b.hi[1] = float(view.eye[1] + kHeadUnits * u);
  b.lo[2] = float(view.eye[2] - kHalfUnits * u);
  b.hi[2] = float(view.eye[2] + kHalfUnits * u);
  b.placed = true;
  std::copy(view.eye, view.eye + 3, b.place);
  out.push_back(b);
}

}  // namespace shooters_edge::client
