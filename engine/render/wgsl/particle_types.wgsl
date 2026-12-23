// A particle's slot and the pool's parameters (render/particles.hpp's `Particle` and the
// params block), shared by the flight and the draw.

struct Particle {
  p: vec3f,
  age: f32,
  v: vec3f,
  life: f32,
  size: f32,
  drag: f32,
  fall: f32,
  streak: f32,
  albedo: f32,
  opacity: f32,
  kelvin: f32,
  cool_s: f32,
  tint: vec3f,  // vec3f's 16-byte alignment: before `grow`
  grow: f32,
  floor_y: f32,  // its own floor (world y, m), where it hops by `bounce` and comes to rest
  bounce: f32,
  hops: f32,  // the hops it has made (render/particles.hpp's max_hops)
  swirl: f32,  // m/s: the eddies of the air it rides (`eddy`), 0 none
  accel: vec3f,  // m/s²: its own acceleration on top of gravity's share
  glow: f32,
}

const kFloorRest = 0.35;   // m/s: slower than this down, it lies still
const kFloorSlide = 0.55;  // its way along the floor kept at a hop

const kMaxHops = 2.0;

// THE AIR'S EDDIES round a particle (render/particles.cpp's `eddy`, its twin): three crossed
// travelling waves under a metre long, each axis's from the other two's coordinates (little net
// spreading or gathering), turning a few times a second, phased by the particle's own size and
// life so no two ride the same air. Times `swirl`, the air's own speed the particle tends to.
fn eddy(p: Particle) -> vec3f {
  let ph = fract(p.size * 613.0 + p.life * 89.0) * 6.2831853;
  let a = p.p * 4.0 + vec3f(ph, ph * 1.7, ph * 2.3);
  let t = p.age * 1.6;
  return vec3f(sin(a.y * 1.3 + t * 2.7) + 0.5 * sin(a.z * 2.9 + t * 4.1),
               0.6 * sin(a.z * 1.1 + t * 2.3) + 0.3 * sin(a.x * 3.1 + t * 5.3),
               sin(a.x * 1.7 + t * 3.1) + 0.5 * sin(a.y * 2.3 + t * 3.7)) *
         p.swirl;
}

// Twice, a third of them three times: its own, off its size and life (render/particles.cpp's).
fn max_hops(p: Particle) -> f32 {
  return select(kMaxHops, kMaxHops + 1.0, fract(p.size * 977.0 + p.life * 131.0) > 0.66);
}

// Its own floor: a hop back up at `bounce` of its speed while it comes down fast and has hops
// left, else at rest.
fn on_floor(q: Particle) -> Particle {
  var p = q;
  if (p.p.y >= p.floor_y || p.v.y >= 0.0) {
    return p;
  }
  p.p.y = p.floor_y;
  if (-p.v.y * p.bounce > kFloorRest && p.hops < max_hops(p)) {
    p.v = vec3f(p.v.x * kFloorSlide, -p.v.y * p.bounce, p.v.z * kFloorSlide);
    p.hops += 1.0;
  } else {
    p.v = vec3f(0.0);
    p.age = max(p.age, p.life * 0.7);
  }
  return p;
}

struct ParticleParams {
  step: vec4f,  // x: this frame's step, s; y: the near plane, m; z: the soft depth, m
  info: vec4u,  // x: slots; y: the shape (ParticleShape); z: 1 added to what is behind;
                // w: the first slot the sim steps
  air: vec4f,   // xyz: the air's velocity, m/s, which a particle's drag pulls it toward
  glow: vec4f,  // x: a perfect radiator's luminance at the table's last row times the
                // emissivity, cd/m^2; y: how many `lights`
  seen_vp: mat4x4f,   // the camera the depth target was drawn by: its eye-relative world -> clip
  seen_inv: mat4x4f,  // and back
  seen_eye: vec4f,    // xyz: its eye, world m; w: 1 when the pool meets what it drew
  table: array<vec4f, 64>,  // render/blackbody.hpp's rows
  lights: array<vec4f, 16>,  // this frame's lights on the puffs (wgsl/gas_lights.wgsl), two a light
}

const kGravity = 9.81;
