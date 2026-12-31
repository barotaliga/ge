// A SEARCHLIGHT'S BEAM: the way it points now, and the sheets it is drawn as.
//
// - It sweeps along a camera's path for as long as it stands, over and over; one without a path
//   points at its aim. A broken one stays as it pointed when it broke.
// - The beam is a cone of flat sides, bright at the lamp and gone where it ends, with a sheet
//   through its middle turned to the eye and a lid at the lamp.
// - It ends where it strikes; there it leaves a disc of light, the wider the farther it went.
// - Whoever looks into it is dazzled, the more the straighter and the nearer.
//
// ge:summary A searchlight's sweep along its path, its beam's sheets, its disc of light, its dazzle
// ge:keywords rtcw return-to-castle-wolfenstein searchlight spotlight beam cone sweep dazzle
// ge:keywords rtcw_beam_way rtcw_beam_of rtcw_beam_sheets rtcw_beam_glare light-shaft client
// ge:skill render
// ge:test tests/rtcw_beams_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "shooters_edge/games/rtcw/client/rtcw_glow.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_camera_path.hpp"

namespace shooters_edge::client {

struct RtcwSceneBeam {
  int32_t entity = 0;
  float origin[3] = {}, aim[3] = {};
  std::string path;  // the camera path it sweeps along, "": none
  int32_t broken_ms = -1;
};

struct RtcwBeamWay {
  bool points = false;  // false: its aim is where it stands
  std::array<float, 3> way{};
  float spread = 90;  // degrees off its middle, each way
};

// `since_ms`: when the lamp began to sweep. `path` null: none, or it does not read.
RtcwBeamWay rtcw_beam_way(const RtcwSceneBeam& lamp, const ge::classic::RtcwCameraPath* path,
                          int32_t since_ms, int32_t now_ms);

// How far a beam is asked for; one that strikes nothing by then fades out over a longer way.
inline constexpr float kRtcwBeamTraced = 2000, kRtcwBeamLong = 4096;
// The beam leaves the lamp's glass, this far before its middle.
inline constexpr float kRtcwBeamGlass = 14;

struct RtcwBeam {
  std::array<float, 3> from{}, way{};
  float length = 0;            // to its ring's foot
  float ends = 0;              // its half width there
  float disc = 0;              // the half side of the light where it strikes, 0: it does not
  std::array<float, 3> at{};   // where the disc is pressed from
  std::array<float, 3> hit{};  // where it strikes
};

// `struck`: how far on it met something, below 0 for nothing.
RtcwBeam rtcw_beam_of(const RtcwSceneBeam& lamp, const RtcwBeamWay& aim, float struck);

struct RtcwBeamSheet {
  float corners[4][3] = {};
  float st[4][2] = {};
  uint8_t grey = 255;
  uint8_t strength[4] = {};
};
inline constexpr size_t kRtcwBeamSheets = 29;

void rtcw_beam_sheets(const RtcwBeam& beam, const RtcwGlowEye& eye,
                      std::vector<RtcwBeamSheet>* out);

// How large its glare is to an eye that looks straight into it: the larger the nearer.
float rtcw_beam_glare(const RtcwBeam& beam, const RtcwGlowEye& eye);

}  // namespace shooters_edge::client
