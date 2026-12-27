// THE LIVING LIGHT ON A FIGURE (relight/body.hpp, render/relight.hpp's RelightFigure): the same lamps
// that light the wall behind it, shaded at the pixel, with its own parts and the other figures
// before each of them, and the room's light from six ways. Include after wgsl/relight.wgsl.
//
// ge:summary Living light on a figure's pixel: its lamps by height, own shadow, the room from six
// ge:summary ways
// ge:keywords relight relight_body figure-light ambient-cube player item self-shadow wgsl library
// ge:skill render

// The room's light on a face turned toward `w`, blended between the three ways it leans to.
fn relight_room(b: RelightBody, w: vec3f) -> vec3f {
  let q = w * w;
  let x = select(b.cube[1].rgb, b.cube[0].rgb, w.x >= 0.0);
  let y = select(b.cube[3].rgb, b.cube[2].rgb, w.y >= 0.0);
  let z = select(b.cube[5].rgb, b.cube[4].rgb, w.z >= 0.0);
  return x * q.x + y * q.y + z * q.z;
}

// A pixel's noise, 0..1, from its place on the screen.
fn relight_turn(px: vec2f) -> f32 {
  return fract(52.9829189 * fract(dot(px, vec2f(0.06711056, 0.00583715))));
}

// The lamps on figure `k` at the world point `at`: `face` the smooth surface's normal there, `n` the
// fine one, `v` toward the eye, `turn` a pixel's noise 0..1. The triangle's own normal comes off the
// screen: a figure's number is the draw's, so the four pixels the slopes are taken over are on one.
@diagnostic(off, derivative_uniformity)
fn relight_body_lamps(k: u32, s: Surface, at: vec3f, face: vec3f, n: vec3f, v: vec3f,
                      turn: f32) -> RelightSum {
  var sum: RelightSum;  // none
  let plane = cross(dpdx(at), dpdy(at));
  let b = relight.bodies[k];
  let high = clamp((at.y - b.place.x) * b.place.y, -1.0, 1.0);
  for (var i = 0u; i < 4u; i++) {
    let who = b.lamps[i];
    if (who == 0xffffu) {
      continue;
    }
    let three = unpack4x8unorm(b.seen[i]);
    var seen = mix(three.y, select(three.z, three.x, high < 0.0), abs(high));
    var l: RelightLamp;
    if (who < relight.info.z) {
      l = relight_lamps[who];
      seen *= b.place.z;
    } else {
      l = relight.guests[(who - relight.info.z) & 15u];
    }
    if (b.place.w > 0.0) {  // no figure stands before it; the doors, past bit 16, still do
      l.shades &= 0xffff0000u;
    }
    if (seen > 0.004) {
      relight_lamp(&sum, l, seen, s, at, face, plane, n, v, turn);
    }
  }
  return sum;
}

// All the light on a plain skin.
fn relight_body(k: u32, s: Surface, at: vec3f, n: vec3f, v: vec3f, turn: f32) -> RelightSum {
  var sum = relight_body_lamps(k, s, at, n, n, v, turn);
  let b = relight.bodies[k];
  let env = env_brdf(surface_f0(s), s.rough, max(dot(n, v), 1e-4));
  sum.diffuse += relight_room(b, n) * (1.0 - s.metal) * (1.0 - env);
  sum.specular += relight_room(b, reflect(-v, n)) * env;
  return relight_eye_to(sum, 1.0);
}
