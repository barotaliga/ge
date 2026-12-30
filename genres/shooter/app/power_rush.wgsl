// THE RUSH (power_skins.wgsl's kHaste, included by it): one so fast that the air burns on him. What
// goes first glows white as a thing falling out of the sky, the air stands off it in a thin bright
// bow, and the fire is torn back off him in long threads. An item tears round on itself.
//
// - `wind_at`: which way a point goes, m/s; `rush_point`, `rush_flame`: the bow and the torn fire.
// - `rush_body`: the body's colour, its fore side glowing.
//
// ge:summary Haste's look: a glowing fore side, a bow of burning air and fire torn back in threads
// ge:keywords powerup haste speed re-entry plasma bow-shock streaks slipstream scout
// ge:skill render shooter
// ge:test tests/shooter_power_skins_test.cpp

const kRushLayers = 9.0;  // app/power_skins.cpp's sheer layers of this kind

// The way it goes there (length 1) and how fast it seems to, 0..1. One who stands still leans
// into it all the same, where he looks.
fn wind_at(b: Body, p: vec3f) -> vec4f {
  if (b.worn < 0.5) {
    let r = p - b.centre;
    let round_ = vec3f(-r.z, 0.0, r.x);
    return vec4f(round_ / max(length(round_), 1e-3), 0.6);
  }
  let speed = length(b.going);
  let go = smoothstep(0.6, 3.0, speed);
  let w = mix(ahead_of(b), b.going / max(speed, 1e-3), go);
  return vec4f(normalize(w + vec3f(0.0, 1e-3, 0.0)), 0.45 + 0.55 * smoothstep(1.0, 10.0, speed));
}

// Threads of air along the way it goes at `p`: long that way, thin across, and running back.
fn threads(b: Body, p: vec3f, w: vec3f, fast: f32, fine_: f32) -> f32 {
  let q = p / b.radius;
  let along = dot(q, w);
  let across = q - w * along;
  return air_noise(across * fine_ + w * (along * 0.16 - powers.time * (1.4 + fast)) + 0.5).r;
}

fn rush_body(b: Body, in: SkinOut, paint: vec3f, lit: f32, to_eye: vec3f) -> vec3f {
  let n = normalize(in.normal);
  let w = wind_at(b, in.home);
  let fore = clamp(dot(n, w.xyz) * 0.9 + 0.1, 0.0, 1.0);
  let run = threads(b, in.home - b.centre, w.xyz, w.w, 1.6);
  // He glows as iron does out of the fire: most where he meets the air, fine lines of it running
  // back from there, and he is burnt black behind.
  let fine_run = threads(b, in.home - b.centre, w.xyz, w.w, 4.6);
  var heat = clamp(pow(fore, 2.6) * (0.62 + 0.40 * w.w) * (0.55 + 1.0 * fine_run), 0.0, 1.0);
  if (b.worn > 1.5) {
    // The weapon in hand shows him none of its front: the glow eats its way back from the muzzle.
    let ahead = dot(in.home - b.centre, w.xyz) / b.radius;
    heat = 0.9 * smoothstep(0.25, 1.35, ahead + (fine_run - 0.5) * 3.2);
  }
  let streak = smoothstep(0.60, 0.74, run) * (1.0 - fore);
  let edge = pow(1.0 - faced(b, n, to_eye), 3.0);
  let soot = vec3f(dot(paint, kLuma)) * vec3f(0.24, 0.21, 0.20);
  return mix(paint * 0.4, soot, 0.85) +
         (b.rgb * (heat * 0.85 + streak * 0.35 + edge * 0.35) + b.hot * (heat * heat * heat * 1.3 + edge * edge * 0.35)) * lit;
}

// Layer 0 is the bow before him, the rest the fire torn back, each farther than the last.
fn rush_out(layer: u32) -> f32 { return f32(layer) / (kRushLayers - 1.0); }

fn rush_point(b: Body, p: Point, layer: u32) -> vec3f {
  let w = wind_at(b, p.at);
  let r = b.radius;
  if (layer == 0u) {
    return p.at + (w.xyz * 0.085 + p.normal * 0.035) * r * b.amount;
  }
  let s = rush_out(layer);
  let wag = air_noise(vec3f(p.at.y * 0.9 / r, s * 0.6 - powers.time * 1.1, 0.2)).rg - 0.5;
  let long = r * select(0.75, 0.55 + 0.85 * w.w, b.worn > 0.5) * select(1.0, 0.3, b.worn > 1.5);
  var at = p.at - w.xyz * (s * s * 0.65 + s * 0.35) * long * b.amount + p.normal * (0.006 + 0.05 * s * r) +
           vec3f(wag.x, wag.y, -wag.x) * (0.22 * s * r * select(1.0, 0.25, b.worn > 1.5));
  if (b.worn < 0.5) {
    at = b.centre + turned(p.at - b.centre, s * 1.5) * vec3f(1.0 + s * 0.4, 1.0, 1.0 + s * 0.4) + p.normal * 0.004;
  }
  return at;
}

fn rush_flame(b: Body, in: SkinOut, lit: f32, to_eye: vec3f) -> vec4f {
  let n = normalize(in.normal);
  let w = wind_at(b, in.home);
  let into = dot(n, w.xyz);
  if (in.layer == 0u) {
    // Before the weapon in hand it would stand as a second weapon.
    if (b.worn > 1.5) {
      return vec4f(0.0);
    }
    let rim = pow(1.0 - abs(dot(n, to_eye)), 3.0);
    let run = threads(b, in.home - b.centre, w.xyz, w.w, 1.1);
    let a = smoothstep(0.15, 0.75, into) * (0.015 + 0.7 * rim) * (0.5 + run) * b.amount * fine(b);
    return vec4f((b.rgb * 0.75 + b.hot * 0.25) * (a * lit), a * 0.15);
  }
  let s = rush_out(in.layer);
  // By where it stands, so that one thread runs on through every layer.
  var run = threads(b, in.at - b.centre, w.xyz, w.w, select(2.3, 5.5, b.worn > 1.5));
  if (b.worn < 0.5) {
    run = air_noise(vec3f((in.home.y - b.centre.y) / b.radius * 2.6, atan2(in.home.z - b.centre.z, in.home.x - b.centre.x) * 0.16 - powers.time * 0.9, length(in.home.xz - b.centre.xz) / b.radius * 1.3)).r;
  }
  // Off his lee and his sides; before him it would only hide him.
  let lee = smoothstep(0.35, -0.25, into);
  let least = 0.47 + 0.16 * s;
  let body = smoothstep(least, least + 0.07, run) * lee;
  let left = 1.0 - s;
  // Thin where a layer turns its edge to the eye: its outline would show as a second man.
  let face_on = smoothstep(0.08, 0.60, abs(dot(n, to_eye)));
  let a = body * face_on * b.amount * fine(b) * (0.22 + 0.55 * left * left);
  let c = mix(b.rgb * vec3f(1.0, 0.30 + 0.70 * left, 0.2 + 0.8 * left), b.hot, left * left * left * 0.8) * (0.55 + 0.85 * left);
  return vec4f(c * (a * lit), a * 0.30);
}
