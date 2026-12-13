// LIGHT THROUGH A WATER SURFACE (docs/water.md § Light through the surface): a lamp over a pool
// lighting its floor, or a lamp on a pool's floor lighting the room over it, reaches the far side
// along a BENT path: straight to the surface point where Snell's law holds (n_air sin a =
// n_water sin w; Fermat's least time), then straight on at the other angle. So a swimmer's shadow
// on the floor falls nearer straight under him than a straight line from the lamp would put it,
// and a body near a lamp under water throws its shadow up into the room bent the other way.
//
// A shadow map is drawn from the lamp along straight lines, so a renderer tests the two straight
// halves of the path apart: the lamp's half from the lamp to the crossing (`cross`), and the far
// half from there to the receiver, each against what casts on its own side of the surface.
// The surface is never flat: its ripples tilt the bent half of the path, so the shadow's edges
// wobble the deeper they lie, and they focus the light into the moving web of caustics on the
// floor. The light that crosses is what Fresnel lets through at its angle (going out of the water
// nothing past the critical angle, 48.6 degrees, gets out: the lamp's light leaves through a cone,
// spread over the whole sky above) and what the water's extinction leaves over its way through it.
//
// A pool is a box on the plan and a level (`Pool`); a renderer hands its frame's pools in (at most
// kPoolsMost) and asks `through_pool` of each for a lamp at `light` and a receiver at `p` (both world
// or both camera-relative, the pools in the same frame), taking the first whose surface lies
// between them (`crosses`).
//
// ge:summary Light through a water surface: the bent path, its crossing, the lens, ripples, caustics
// ge:keywords render water refraction snell fermat shadow through-water caustics fresnel pool
// ge:keywords critical-angle extinction bent-path lens through_pool
// ge:skill render water

const kWaterIndex = 1.333;
const kPoolsMost = 8u;

// A pool: `box` its plan (x0, z0, x1, z1); `level` x its surface's height, y the water's
// extinction (1/m), z its ripples' slope (rad: 0 a still surface), w 0.
struct Pool {
  box: vec4f,
  level: vec4f,
}

// Where the path crosses the surface (`cross`, the ripples' tilt in it) and the share of the light
// a straight path's fall-off gives that gets through (`share`: 1 with no water between; it holds
// the lamp's light spread or gathered by the surface's lens, so it can pass 1).
struct Through {
  cross: vec3f,
  share: f32,
  crosses: bool,
}

// Fresnel's transmission into or out of water for a ray at `cos_air` to the normal on the air side
// (unpolarised, Schlick's form; 0.02 head on).
fn water_transmission(cos_air: f32) -> f32 {
  let m = 1.0 - clamp(cos_air, 0.0, 1.0);
  return 1.0 - (0.02 + 0.98 * m * m * m * m * m);
}

// The surface's ripples at (x, z) at `t` for a slope of `chop` rad: three crossing travelling
// waves, x, y the slope and z the curvature (the height's Laplacian, 1/m), which bends the light
// crossing it into caustics.
fn pool_ripples(xz: vec2f, t: f32, chop: f32) -> vec3f {
  let k = vec3f(9.0, 13.0, 21.0);  // rad/m: wavelengths of 70, 48 and 30 cm
  let d0 = vec2f(0.8, 0.6);
  let d1 = vec2f(-0.5, 0.87);
  let d2 = vec2f(0.17, -0.98);
  let w = sqrt(9.81 * k);
  let p = vec3f(dot(d0, xz) * k.x - w.x * t, dot(d1, xz) * k.y - w.y * t + 1.7,
                dot(d2, xz) * k.z - w.z * t + 4.1);
  // Each wave's height chop / (k sqrt 3): their slopes sum to about `chop`.
  let a = chop / (k * 1.7320508);
  let c = cos(p);
  let s = -a * k * sin(p);
  let slope = d0 * s.x + d1 * s.y + d2 * s.z;
  let curve = -dot(a * k * k, c);
  return vec3f(slope, curve);
}

// The bent path from `light` to `p` through `pool`'s surface, if it crosses it.
fn through_pool(light: vec3f, p: vec3f, pool: Pool, t: f32) -> Through {
  var out = Through(p, 1.0, false);
  let y0 = pool.level.x;
  let lamp_under = light.y < y0;
  if (lamp_under == (p.y < y0)) {
    return out;
  }
  // The end under the water must lie in the pool.
  let wet = select(p, light, lamp_under);
  if (wet.x < pool.box.x || wet.x > pool.box.z || wet.z < pool.box.y || wet.z > pool.box.w) {
    return out;
  }
  let dry = select(light, p, lamp_under);
  let ha = max(dry.y - y0, 1e-4);
  let hw = max(y0 - wet.y, 1e-4);
  let span = wet.xz - dry.xz;
  let reach = length(span);
  let u = select(vec2f(1.0, 0.0), span / reach, reach > 1e-5);
  // Where it crosses, x m from the dry end along the plan: least time, by halving.
  var lo = 0.0;
  var hi = reach;
  for (var i = 0; i < 14; i++) {
    let x = 0.5 * (lo + hi);
    let f = x / sqrt(x * x + ha * ha) - kWaterIndex * (reach - x) / sqrt((reach - x) * (reach - x) + hw * hw);
    if (f > 0.0) {
      hi = x;
    } else {
      lo = x;
    }
  }
  let x = 0.5 * (lo + hi);
  let s = vec3f(dry.x + u.x * x, y0, dry.z + u.y * x);
  let in_air = length(s - dry);
  let in_water = length(wet - s);
  // The ripples tilt the far half: the crossing that reaches `p` moves across by the slope's turn
  // of the ray times the far half's length (into the water a ray turns by 1 - 1/n of the tilt,
  // out of it by n - 1), so a shadow's edge wobbles the more the deeper it lies.
  let rip = pool_ripples(s.xz, t, pool.level.z);
  let far = select(in_water, in_air, lamp_under);
  let turn = select(1.0 - 1.0 / kWaterIndex, kWaterIndex - 1.0, lamp_under);
  let cross = s - vec3f(rip.x, 0.0, rip.y) * turn * far;
  // The surface is a lens: a lamp over the water seems n times as high to the floor, and one under
  // it 1/n as deep to the room, so its light falls off with that way's length and not the straight
  // line's: (in air + in water / n) going in, n times that coming out (the beam's own spread past
  // the surface, n^2 the solid angle). As a share of what the straight line's fall-off gives.
  let straight = length(p - light);
  let seems = (in_air + in_water / kWaterIndex) * select(1.0, kWaterIndex, lamp_under);
  let lens = clamp(straight * straight / max(seems * seems, 1e-6), 0.2, 5.0);
  // Coming out, the ripples focus it into a moving web on the ceiling, hollows gathering and domes
  // spreading it by how far on it goes (going in, the water's own pass lays the bed's caustics).
  let focus = select(1.0, clamp(1.0 - rip.z * turn * far, 0.25, 3.0), lamp_under);
  let cos_air = ha / max(in_air, 1e-4);
  out.cross = cross;
  out.crosses = true;
  out.share = water_transmission(cos_air) * exp(-pool.level.y * in_water) * lens * focus;
  return out;
}
