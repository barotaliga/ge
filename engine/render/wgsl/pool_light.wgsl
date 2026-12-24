// THE ROOM'S LIGHT ON A LIQUID'S SURFACE (render/pool_light.hpp): the grid of light a game lays on a
// body, held in the body's own block, so every shader of the body reads it and none binds more. The
// including shader's `body` has `box` (x0, z0, x1, z1), `pool` and `pool_light`. Without a grid the
// room is the one grey share the body was given.
//
// ge:summary The room's light at a place on a liquid, off its body's grid, else one grey share
// ge:keywords pool-light room_at liquid water slime lava living-light wgsl library
// ge:skill render water

fn pool_point(i: u32, j: u32) -> vec3f {
  let k = j * u32(body.pool.x) + i;
  let v = body.pool_light[k >> 2u][k & 3u];
  let e = exp2(f32(v >> 27u) - 24.0);
  return vec3f(f32(v & 511u), f32((v >> 9u) & 511u), f32((v >> 18u) & 511u)) * e;
}

// The light on a level face at the plan place `xz`, as a white face there shows it, in shares of
// the frame's white; `grey` where the body has no grid.
fn room_at(xz: vec2f, grey: f32) -> vec3f {
  if (body.pool.z < 0.5) {
    return vec3f(grey);
  }
  let most = body.pool.xy - 1.0;
  let at = clamp((xz - body.box.xy) / max(body.box.zw - body.box.xy, vec2f(1e-3)), vec2f(0.0),
                 vec2f(1.0)) * most;
  let lo = min(floor(at), max(most - 1.0, vec2f(0.0)));
  let f = at - lo;
  let a = vec2u(lo);
  let b = vec2u(min(lo + 1.0, most));
  return mix(mix(pool_point(a.x, a.y), pool_point(b.x, a.y), f.x),
             mix(pool_point(a.x, b.y), pool_point(b.x, b.y), f.x), f.y);
}
