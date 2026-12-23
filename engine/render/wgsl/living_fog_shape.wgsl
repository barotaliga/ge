// What the living fog's passes share: the sky's light in it by direction, and its banks.
//
// ge:summary The living fog's sky lobes read by direction and its banks' thickness at a place
// ge:keywords living-fog wgsl fog_sky octahedral sky-lobe banks thickness
// ge:skill render
const kLobeSide = 24;  // texels a lobe's side; the narrow one left, the wide one right

fn octa_uv(d: vec3f) -> vec2f {
  let p = d / (abs(d.x) + abs(d.y) + abs(d.z));
  let q = select((1.0 - abs(p.zx)) * select(vec2f(-1.0), vec2f(1.0), p.xz >= vec2f(0.0)), p.xz,
                 p.y >= 0.0);
  return q * 0.5 + 0.5;
}

fn sky_lobe(lobes: texture_2d<f32>, d: vec3f, wide: f32) -> vec3f {
  let n = f32(kLobeSide);
  let p = octa_uv(d) * (n - 1.0) + 0.5 + vec2f(wide * n, 0.0);
  return textureSampleLevel(lobes, linear_clamp, p / vec2f(2.0 * n, n), 0.0).rgb;
}

// What fog in the open sends along -d of the whole sky's light.
fn fog_sky(lobes: texture_2d<f32>, d: vec3f) -> vec3f {
  return mix(sky_lobe(lobes, d, 1.0), sky_lobe(lobes, d, 0.0), 0.6);
}

fn smooth01(t: f32) -> f32 {
  let q = clamp(t, 0.0, 1.0);
  return q * q * (3.0 - 2.0 * q);
}

// How much thicker than its mean the fog is at `p`.
fn thickness(fa: FogAir, p: vec3f) -> f32 {
  if (fa.nudge.z <= 0.0) {
    return 1.0;
  }
  let q = p * vec3f(1.0, 1.7, 1.0) * fa.bank.w + fa.bank.xyz;
  let n = 0.68 * textureSampleLevel(cloud_noise, linear_repeat, q, 0.0).r +
          0.32 * textureSampleLevel(cloud_noise, linear_repeat, q * 2.31 + 0.37, 0.0).r;
  return 1.0 + fa.nudge.z * (2.0 * smooth01((n - 0.2) / 0.6) - 1.0);
}
