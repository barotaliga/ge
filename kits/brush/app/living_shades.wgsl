// THE GAMES' OWN THINGS SEEN FROM A LAMP (kits/brush/app/living_shades.hpp): their triangles, in
// the world already, through a pair's view into its tile.
//
// ge:summary Living shades: a thing's world triangles through a lamp's view, depth alone
// ge:keywords living-shades shade-atlas relight-pair figure-shadow depth-only
// ge:skill brush render

@group(0) @binding(0) var<storage, read> views: array<mat4x4f>;  // a pair each

@vertex
fn vs_shade(@location(0) at: vec3f, @builtin(instance_index) pair: u32) ->
    @builtin(position) vec4f {
  return views[pair] * vec4f(at, 1.0);
}
