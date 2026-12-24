// ge:summary A held weapon's clip as its telling poses: picked by the blend's error, played by time
// ge:keywords held-weapon key_frames held_with_runs run_frames run_s run_end keyframes pieces
// ge:keywords fit_poses vertex-budget
// ge:skill held-weapons
// ge:test tests/shooters_edge_held_run_test.cpp
#include "shooters_edge/view/held_run.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <string>
#include <utility>

#include "assets/pose.hpp"

namespace shooters_edge::view {

namespace va = ge::assets;
namespace vm = ge::viewmodel;

namespace {

// The corners of the box round what each joint carries, at bind, and which joint that is.
struct Marks {
  std::vector<std::array<float, 3>> at;
  std::vector<size_t> joint;
};

Marks marks_of(const va::Model& model) {
  struct Box {
    std::array<float, 3> lo{}, hi{};
    bool any = false;
  };
  std::vector<Box> boxes(model.joints.size());
  for (const va::Mesh& mesh : model.meshes) {
    for (size_t v = 0; v < mesh.vertex_count(); ++v) {
      size_t heaviest = v * va::kJointsPerVertex;
      for (size_t k = heaviest; k < (v + 1) * va::kJointsPerVertex; ++k)
        if (mesh.weights[k] > mesh.weights[heaviest]) heaviest = k;
      Box& box = boxes[mesh.joints[heaviest]];
      for (size_t k = 0; k < 3; ++k) {
        const float p = mesh.positions[v * 3 + k];
        box.lo[k] = box.any ? std::min(box.lo[k], p) : p;
        box.hi[k] = box.any ? std::max(box.hi[k], p) : p;
      }
      box.any = true;
    }
  }
  Marks out;
  for (size_t j = 0; j < boxes.size(); ++j) {
    const Box& box = boxes[j];
    for (size_t corner = 0; box.any && corner < 8; ++corner) {
      out.at.push_back({(corner & 1) != 0 ? box.hi[0] : box.lo[0],
                        (corner & 2) != 0 ? box.hi[1] : box.lo[1],
                        (corner & 4) != 0 ? box.hi[2] : box.lo[2]});
      out.joint.push_back(j);
    }
  }
  return out;
}

// The frame between `a` and `b` that the blend of the two misses by most, and by how far (m).
std::pair<double, uint32_t> worst(const std::vector<float>& at, size_t marks, uint32_t a,
                                  uint32_t b) {
  std::pair<double, uint32_t> out{0, a};
  const float* first = &at[size_t{a} * marks * 3];
  const float* last = &at[size_t{b} * marks * 3];
  for (uint32_t f = a + 1; f < b; ++f) {
    const float u = static_cast<float>(f - a) / static_cast<float>(b - a);
    const float* now = &at[size_t{f} * marks * 3];
    double furthest = 0;
    for (size_t m = 0; m < marks; ++m) {
      double sum = 0;
      for (size_t k = m * 3; k < m * 3 + 3; ++k) {
        const double d = now[k] - (first[k] + (last[k] - first[k]) * u);
        sum += d * d;
      }
      furthest = std::max(furthest, sum);
    }
    furthest = std::sqrt(furthest);
    if (furthest > out.first) out = {furthest, f};
  }
  return out;
}

bool goes_on(const vm::HeldModel& m, size_t clip) {
  return clip + 1 < m.clips.size() && m.clips[clip + 1].name == kRunPiece;
}

double piece_s(const vm::HeldClip& c) {
  return c.count > 1 && c.fps > 0 ? (c.count - 1) / c.fps : 0;
}

// A pose inside a run: the one between piece `clip` and the next.
struct Inner {
  double off = 0;  // how far the blend of its neighbours leaves it, m
  size_t model = 0, clip = 0;
};

// Where piece `clip` ends, a pose the blend of its neighbours may stand for.
double blend_off(const vm::HeldModel& m, size_t clip) {
  const vm::HeldClip& before = m.clips[clip];
  const size_t at = static_cast<size_t>(before.first) + 1;
  const std::vector<float>&a = m.frames[at - 1].positions, &now = m.frames[at].positions,
        &b = m.frames[at + 1].positions;
  const double u = piece_s(before) / (piece_s(before) + piece_s(m.clips[clip + 1]));
  constexpr size_t kStep = 5;  // the vertices looked at: parts move whole, so a few of each do
  double furthest = 0;
  for (size_t v = 0; v + 3 <= now.size(); v += 3 * kStep) {
    double sum = 0;
    for (size_t k = v; k < v + 3; ++k) {
      const double d = double{now[k]} - (double{a[k]} + (double{b[k]} - double{a[k]}) * u);
      sum += d * d;
    }
    furthest = std::max(furthest, sum);
  }
  return std::sqrt(furthest);
}

// The pose where piece `clip` ends left out, that piece and the next made one.
void drop_pose(vm::HeldModel& m, size_t clip) {
  const int at = m.clips[clip].first + 1;
  const double s = piece_s(m.clips[clip]) + piece_s(m.clips[clip + 1]);
  m.clips[clip].fps = 1 / s;
  m.clips.erase(m.clips.begin() + static_cast<std::ptrdiff_t>(clip) + 1);
  m.frames.erase(m.frames.begin() + at);
  if (static_cast<size_t>(at) < m.frame_barrel.size())
    m.frame_barrel.erase(m.frame_barrel.begin() + at);
  for (vm::HeldClip& c : m.clips)
    if (c.first >= at) --c.first;
  if (m.rest > at) --m.rest;
}

}  // namespace

int fit_poses(std::span<vm::HeldModel> set, size_t bytes) {
  size_t weigh = 0;
  std::vector<Inner> inner;
  const auto look = [&](size_t model) {
    const vm::HeldModel& m = set[model];
    for (size_t c = 0; c < m.clips.size(); ++c)
      if (goes_on(m, c)) inner.push_back({blend_off(m, c), model, c});
  };
  for (size_t i = 0; i < set.size(); ++i)
    weigh += set[i].frames.size() * set[i].vertex_count() * kPoseVertexBytes;
  if (weigh <= bytes) return 0;
  for (size_t i = 0; i < set.size(); ++i) look(i);
  int dropped = 0;
  while (weigh > bytes && !inner.empty()) {
    const Inner least = *std::ranges::min_element(inner, {}, &Inner::off);
    weigh -= set[least.model].vertex_count() * kPoseVertexBytes;
    drop_pose(set[least.model], least.clip);
    ++dropped;
    std::erase_if(inner, [&](const Inner& p) { return p.model == least.model; });
    look(least.model);
  }
  return dropped;
}

std::vector<uint32_t> key_frames(const va::Model& model, const va::Clip& clip, int most) {
  if (clip.frames < 2) return {0};
  const Marks marks = marks_of(model);
  std::vector<va::Affine> global(model.joints.size()), palette(model.joints.size());
  std::vector<float> at;
  at.reserve(clip.frames * marks.at.size() * 3);
  for (uint32_t f = 0; f < clip.frames; ++f) {
    va::pose_globals(model,
                     std::span(clip.samples).subspan(f * model.joints.size(), model.joints.size()),
                     global);
    va::skin_palette(model, global, palette);
    for (size_t m = 0; m < marks.at.size(); ++m) {
      float p[3];
      va::transform_point(palette[marks.joint[m]], marks.at[m].data(), p);
      at.insert(at.end(), p, p + 3);
    }
  }
  std::vector<uint32_t> keys = {0, clip.frames - 1};
  while (static_cast<int>(keys.size()) < most) {
    std::pair<double, uint32_t> next{kKeyM, 0};
    for (size_t k = 0; k + 1 < keys.size(); ++k)
      next = std::max(next, worst(at, marks.at.size(), keys[k], keys[k + 1]));
    if (next.second == 0) break;
    keys.insert(std::ranges::lower_bound(keys, next.second), next.second);
  }
  return keys;
}

vm::HeldModel held_with_runs(va::Model& model, int (*most)(std::string_view clip)) {
  // The clips with only the frames kept, read at the rate they are stored at so that each frame is
  // taken as it is; then each one's time put back.
  std::vector<std::vector<uint32_t>> keys;
  const size_t joints = model.joints.size();
  for (va::Clip& clip : model.clips) {
    keys.push_back(key_frames(model, clip, most(clip.name)));
    std::vector<va::Trs> samples;
    for (const uint32_t f : keys.back()) {
      const auto from = clip.samples.begin() + static_cast<std::ptrdiff_t>(f * joints);
      samples.insert(samples.end(), from, from + static_cast<std::ptrdiff_t>(joints));
    }
    clip.samples = std::move(samples);
    clip.frames = static_cast<uint32_t>(keys.back().size());
  }
  vm::HeldModel out = vm::held_with_clips(model, va::kClipRateHz);
  std::vector<vm::HeldClip> pieces;
  for (size_t c = 0; c < out.clips.size(); ++c) {
    const vm::HeldClip& whole = out.clips[c];
    for (size_t k = 0; k + 1 < keys[c].size(); ++k)
      pieces.push_back({.name = k == 0 ? whole.name : std::string(kRunPiece),
                        .first = whole.first + static_cast<int>(k),
                        .count = 2,
                        .fps = double{va::kClipRateHz} / (keys[c][k + 1] - keys[c][k])});
    if (keys[c].size() < 2) pieces.push_back(whole);
  }
  out.clips = std::move(pieces);
  return out;
}

bool run_frames(const vm::HeldModel& m, int clip, double t_s, int& a, int& b, double& t) {
  if (clip < 0 || static_cast<size_t>(clip) >= m.clips.size()) return false;
  size_t c = static_cast<size_t>(clip);
  for (; goes_on(m, c) && t_s >= piece_s(m.clips[c]); ++c) t_s -= piece_s(m.clips[c]);
  vm::held_clip_frames(m, static_cast<int>(c), t_s, false, a, b, t);
  return t_s <= piece_s(m.clips[c]);
}

double run_s(const vm::HeldModel& m, int clip) {
  if (clip < 0 || static_cast<size_t>(clip) >= m.clips.size()) return 0;
  size_t c = static_cast<size_t>(clip);
  double s = piece_s(m.clips[c]);
  for (; goes_on(m, c); ++c) s += piece_s(m.clips[c + 1]);
  return s;
}

int run_end(const vm::HeldModel& m, int clip) {
  if (clip < 0 || static_cast<size_t>(clip) >= m.clips.size()) return m.rest;
  size_t c = static_cast<size_t>(clip);
  while (goes_on(m, c)) ++c;
  return m.clips[c].first + m.clips[c].count - 1;
}

}  // namespace shooters_edge::view
