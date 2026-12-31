// Return to Castle Wolfenstein's posed models on the labs' CPU view (rtcw_lab_shape.hpp).
//
// ge:summary Return to Castle Wolfenstein labs' shape: posed meshes with their packs' pictures
// ge:keywords rtcw lab shape posed meshes model-view textured
// ge:skill labs classic
#include "shooters_edge/games/rtcw/labs/rtcw_lab_shape.hpp"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <utility>

#include "shooters_edge/classic/content/open.hpp"

namespace shooters_edge::labs {

void rtcw_lab_shape(const ge::classic::content::SearchPath& files,
                    const std::vector<ge::classic::RtcwMesh>& meshes, ge::lab::Shape* shape,
                    ge::assets::Model* look) {
  *shape = {};
  *look = {};
  std::map<std::string, uint8_t> index;
  for (const ge::classic::RtcwMesh& m : meshes) {
    auto it = index.find(m.material);
    if (it == index.end()) {
      if (look->materials.size() >= 255) continue;
      ge::assets::Material mat;
      mat.name = m.material;
      if (std::optional<ge::assets::Image> image =
              ge::classic::content::open_picture(files, m.material)) {
        mat.texture = int32_t(look->images.size());
        look->images.push_back(std::move(*image));
      } else {
        for (float& c : mat.rgb) c = 0.4f;
      }
      it = index.emplace(m.material, uint8_t(look->materials.size())).first;
      look->materials.push_back(mat);
    }
    const uint32_t base = uint32_t(shape->pos.size() / 3);
    for (size_t v = 0; v + 2 < m.positions.size(); v += 3) {
      const float* p = &m.positions[v];
      const float* n = &m.normals[v];
      for (float c : {-p[1], p[2], p[0]}) shape->pos.push_back(float(c * kRtcwUnitM));
      for (float c : {-n[1], n[2], n[0]}) shape->nrm.push_back(c);
      shape->part.push_back(it->second);
      shape->top.push_back(0);
    }
    shape->uv.insert(shape->uv.end(), m.st.begin(), m.st.end());
    for (uint32_t i : m.indices) shape->idx.push_back(base + i);
  }
}

}  // namespace shooters_edge::labs
