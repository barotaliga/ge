// Quake III Arena's TV face built: the shared templates (gen3/tv_face_impl.hpp) instantiated.
//
// ge:summary Quake III Arena's TV face: the kit's instantiated, and the lines no viewer is sent
// ge:keywords q3 tv face instantiate left-out lines
// ge:skill net replay
// ge:test tests/shooters_edge_q3_tv_face_test.cpp
#include "shooters_edge/games/q3/net/q3_tv_face.hpp"

#include "gen3/tv_face_impl.hpp"

template void ge::gen3::tv_face_start(ge::gen3::TvFace<shooters_edge::net::Q3Watched>&,
                                      const ge::gen3::TvFaceConfig&, ge::gen3::Send);
template void ge::gen3::tv_face_receive(ge::gen3::TvFace<shooters_edge::net::Q3Watched>&,
                                        const ge::net::Address&, std::span<const uint8_t>, int32_t);
template void ge::gen3::tv_face_show(ge::gen3::TvFace<shooters_edge::net::Q3Watched>&,
                                     const shooters_edge::net::Q3TvState&);
template void ge::gen3::tv_face_frame(ge::gen3::TvFace<shooters_edge::net::Q3Watched>&, int32_t);
template int ge::gen3::tv_face_viewers(const ge::gen3::TvFace<shooters_edge::net::Q3Watched>&);

namespace shooters_edge::net {

// Lines that only carry a string, which the end sends by its own means, and those that would put
// the viewer out of the face.
bool Q3Watched::left_out(std::string_view line) {
  for (const std::string_view word :
       {"cs ", "bcs0 ", "bcs1 ", "bcs2 ", "disconnect", "map_restart"})
    if (line.starts_with(word)) return true;
  return false;
}

}  // namespace shooters_edge::net
