// THE LIGHT AND THE AIR OF THINGS HIGH AND FAR (a cloud, an airliner's trail): what the sun or the
// moon still gives kilometres up and tens of kilometres off, over that place's own horizon, and
// what the air between does to it. Requires frame.wgsl.

// A key light's colour at height `y` over a point `along` (m) toward it from the eye: the light
// through the air there, over that place's own horizon, the sun's disc sinking through it.
fn light_there(moon: bool, y: f32, d: vec3f, dist: f32) -> vec3f {
  let to = select(frame.night_sun, frame.moon, moon);
  let r = radius_at(y);
  let up = (r * to.y + dist * 1e-3 * dot(d, to.xyz)) / (r + 1e-3 * dist * max(d.y, 0.0));
  let edge = -sqrt(max(1.0 - (kGroundRadius / r) * (kGroundRadius / r), 0.0));
  let disc = smoothstep(edge - 0.003, edge + 0.006, up);
  return transmittance_to_top(transmittance_lut, linear_clamp, r, max(up, edge + 1e-4)) *
         (to.w * frame.weather.x * disc);
}

// The air before a cloud `dist` m off: what it hides of `light`, and the sky's own light it puts
// there, the share of the whole ray's air that lies before the cloud.
fn through_air(light: vec3f, cover: f32, d: vec3f, dist: f32) -> vec3f {
  return through_air_of(light, cover, d, dist, sky_luminance(d), whole_air(d));
}

// What of a light out of the sky the whole air along `d` lets to the eye.
fn whole_air(d: vec3f) -> vec3f {
  let r0 = kGroundRadius + max(frame.eye.w, 0.0);
  return max(transmittance_to_top(transmittance_lut, linear_clamp, r0, max(d.y, 0.0005)), vec3f(1e-5));
}

// The same with the sky's light along `d` and `whole_air(d)` at hand, for a ray through several clouds.
fn through_air_of(light: vec3f, cover: f32, d: vec3f, dist: f32, sky: vec3f, whole: vec3f) -> vec3f {
  let r0 = kGroundRadius + max(frame.eye.w, 0.0);
  let mu = max(d.y, -0.01);
  let km = dist * 1e-3;
  let r1 = sqrt(r0 * r0 + km * km + 2.0 * r0 * mu * km);
  let mu1 = (r0 * mu + km) / r1;
  let past = max(transmittance_to_top(transmittance_lut, linear_clamp, r1, mu1), vec3f(1e-5));
  let before = clamp(whole / past, vec3f(0.0), vec3f(1.0));
  let share = clamp((1.0 - before) / max(1.0 - whole, vec3f(1e-4)), vec3f(0.0), vec3f(1.0));
  var c = light * before + sky * share * cover;
  if (frame.weather.z > 0.0) {
    c = mix(veil_luminance() * cover, c, exp(-frame.weather.z * dist));
  }
  return c;
}
