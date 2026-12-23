// Where the net's slices lie (render/water_net.wgsl): eight depths, each half as far again as the
// last from 35 cm, and four heights over the water. The throw and every reader share them.
//
// ge:summary The light net's slices: their depths under and heights over the water
// ge:keywords water net slices depths heights shared
// ge:skill render water
const kNetDepths = 8u;
const kNetHeights = 4u;
const kNetFirst = 0.35;     // m: the shallowest slice
const kNetGrow = 1.55;      // each deeper than the last
const kNetLow = 0.3;        // m: the lowest height
const kNetClimb = 2.2;      // each higher than the last

fn net_depth(i: f32) -> f32 {
  return kNetFirst * pow(kNetGrow, i);
}
fn net_height(i: f32) -> f32 {
  return kNetLow * pow(kNetClimb, i);
}
