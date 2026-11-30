// THE ROOM ROUND THE EYE (render/room_probe.hpp): `probe_along(probe, s, q, r, reach)`, what the
// cube of the world seen from the eye shows along the ray `r` from the point `q` (relative to the
// eye, which is the cube's centre): rgb the colour there, a the share it counts for (1 where the
// march met a surface or, past `reach`, where the cube shows one along `r`; 0 where the cube is
// the 1-texel blank (off) or shows only sky). The march takes kProbeSteps steps growing with the
// square of the way, a hit where the point lies at or past the distance the cube keeps in its
// direction, then halves four times down onto it. A ray that passes behind a nearer surface (as
// the eye sees it) goes on: the eye's cube cannot see what is behind, and what the ray meets
// further on is likelier than the near surface's own colour, which is kept only if nothing is.
//
// ge:summary WGSL library: the reflected ray marched through the room's cube seen from the eye
// ge:keywords room-probe probe_along reflection-probe cube-probe reflection fallback wgsl library
// ge:skill render
// ge:test tests/render_room_probe_test.cpp

const kProbeSteps = 20;

fn probe_along(probe: texture_cube<f32>, s: sampler, q: vec3f, r: vec3f, reach: f32) -> vec4f {
  if (textureDimensions(probe).x < 2u) {
    return vec4f(0.0);
  }
  var last = 0.0;
  var behind = vec4f(0.0);
  for (var i = 1; i <= kProbeSteps; i++) {
    let f = f32(i) / f32(kProbeSteps);
    let t = max(reach * f * f, last + 0.02);
    let x = q + r * t;
    let d = length(x);
    let seen = textureSampleLevel(probe, s, x, 0.0).a;
    if (seen > 0.0 && d >= seen) {
      if (d - seen > max(0.3, 1.5 * (t - last))) {
        // Behind a nearer surface: kept only if the march meets nothing further on.
        if (behind.a == 0.0) {
          behind = vec4f(textureSampleLevel(probe, s, x, 0.0).rgb, 1.0);
        }
      } else {
        var a = last;
        var b = t;
        for (var h = 0; h < 4; h++) {
          let mid = 0.5 * (a + b);
          let xm = q + r * mid;
          let sm = textureSampleLevel(probe, s, xm, 0.0).a;
          if (sm > 0.0 && length(xm) >= sm) {
            b = mid;
          } else {
            a = mid;
          }
        }
        return vec4f(textureSampleLevel(probe, s, q + r * b, 0.0).rgb, 1.0);
      }
    }
    last = t;
  }
  if (behind.a > 0.0) {
    return behind;
  }
  // Past the reach: what the cube shows along the ray itself, as far off as a probe's own sky.
  let c = textureSampleLevel(probe, s, r, 0.0);
  return vec4f(c.rgb, select(0.0, 1.0, c.a > 0.0));
}
