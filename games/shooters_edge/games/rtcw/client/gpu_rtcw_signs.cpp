// See gpu_rtcw_signs.hpp.
//
// ge:summary Reads the pictures of players' signs and adds each frame's as meshes turned to the eye
// ge:keywords rtcw rtcw_signs head-icon voice-icon billboard placed-mesh
// ge:skill render
#include "shooters_edge/games/rtcw/client/gpu_rtcw_signs.hpp"

#include <algorithm>
#include <iterator>
#include <vector>

#include "bsp/app/material_scene.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/games/rtcw/client/gpu_rtcw_air.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_voices.hpp"

namespace shooters_edge::client {

namespace ba = ge::bsp::app;
namespace gc = ge::classic;
namespace g3 = ge::gen3;

namespace {
constexpr uint32_t kSigns = 32;
}  // namespace

ba::MeshRoom RtcwSignsDrawn::room() { return {kSigns, kSigns * 4, kSigns * 6, 0}; }

void RtcwSignsDrawn::read(const ThingsRead& r, gc::RtcwRelease release) {
  const auto keep = [this, &r](const std::string& name) {
    if (!materials_.contains(name))
      materials_[name] = ba::add_entity_material(*r.scene, *r.book, *r.pictures, name);
  };
  for (size_t n = 0; n < kRtcwSignCalls; ++n) keep(kRtcwSigns[n].picture);
  if (release == gc::RtcwRelease::kSingle) return;
  keep(kRtcwSigns[kRtcwSignDocuments].picture);
  keep("sprites/voiceChat");
  const auto open = [&r](const std::string& name, std::string& text) {
    std::vector<uint8_t> store;
    const auto bytes = gc::content::find_file(*r.files, name, store);
    text.assign(bytes.begin(), bytes.end());
    return !bytes.empty();
  };
  RtcwVoices voices;
  std::string why;  // a side whose list is missing calls nothing out
  read_rtcw_voices(open, &voices, &why);
  for (const std::vector<RtcwCalls>& side : voices.sides)
    for (const RtcwCalls& calls : side)
      for (const RtcwCall& call : calls.any)
        if (!call.sign.empty()) keep(call.sign);
}

void RtcwSignsDrawn::add(g3::MeshList& list, const RtcwScene& scene, const RtcwGlowEye& eye) const {
  size_t room = kSigns;
  const auto hang = [&](const RtcwSign& sign, const RtcwSceneFigure& body) {
    const auto material = materials_.find(sign.picture);
    if (room == 0 || material == materials_.end() || material->second == g3::kNoMaterial) return;
    --room;
    float corners[4][3];
    rtcw_sign_corners(sign, body.origin, eye, corners);
    ba::PlacedMesh mesh;
    mesh.material = material->second;
    mesh.shown = body.own ? 2 : 0;
    const g3::MeshList::Open open = list.add(mesh, 4, 6);
    put_rtcw_flat(open, 0, corners, eye);
    for (size_t v = 0; v < 4; ++v) std::ranges::fill(open.vertices[v].rgba, uint8_t{255});
  };
  for (const RtcwSceneFigure& body : scene.figures)
    if (body.carries && !body.own) hang(rtcw_documents_over(body.entity, body.moves != 0), body);
  for (const RtcwSign& sign : scene.signs) {
    const auto body = std::ranges::find(scene.figures, sign.entity, &RtcwSceneFigure::entity);
    if (body != scene.figures.end()) hang(sign, *body);
  }
}

}  // namespace shooters_edge::client
