// A WAKE'S RING AS THE CHURN READS IT (water/wake.hpp's `Ring`, `set_water_wakes`): where and when
// a body went in, how wide its crater opened and which way it leaned. The rings' waves are the
// sheet's (render/water_sheet.wgsl).
//
// ge:summary A wake's ring and its leaning frame, as the churn over a crater reads them
// ge:keywords water wake rings crater lean churn shared
// ge:skill render water

// x, z, the moment it was set off, its volume; its source's size, its shortest wave, a body's
// crater (m across, 0: none) and its depth; its lean (x, z) and the crater drawn out along it (m),
// its life; its edge, the steepest its waves stand, the moment its crater is over, and in the first
// ring how many of them, from the first, still churn (render/water.wgsl's `churn_at`).
struct Ring {
  at: vec4f,
  more: vec4f,
  lean: vec4f,
  shape: vec4f,
}

// Where `e` (m from a ring's point) lies against its lean: along it from the drawn-out crater's
// centre and across it (water/wake.cpp's `frame_of`).
fn lean_frame(r: Ring, e: vec2f) -> vec2f {
  let share = length(r.lean.xy);
  if (share <= 0.0) {
    return vec2f(length(e), 0.0);
  }
  let u = r.lean.xy / share;
  return vec2f(dot(e, u) - 0.5 * r.lean.z, e.y * u.x - e.x * u.y);
}
