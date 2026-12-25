// THE PICTURE BEHIND A PORTAL'S WATER (render/portal_water.hpp): its colour, and its depth in the
// fourth number, copied just before the water is drawn over it, only where the water lies.
//
// ge:summary The picture and its depth copied behind a teleporter's water, only where it lies
// ge:keywords render portal teleporter water scene-copy wgsl compute cs_copy
// ge:skill render water
// ge:test tests/render_portal_water_test.cpp
@group(0) @binding(0) var<uniform> corner: vec4u;  // the first pixel, and the size
@group(0) @binding(1) var colour: texture_2d<f32>;
@group(0) @binding(2) var depth: texture_depth_2d;
@group(0) @binding(3) var kept: texture_storage_2d<rgba16float, write>;

@compute @workgroup_size(8, 8)
fn cs_copy(@builtin(global_invocation_id) id: vec3u) {
  if (any(id.xy >= corner.zw)) {
    return;
  }
  let px = corner.xy + id.xy;
  textureStore(kept, px, vec4f(textureLoad(colour, px, 0).rgb, textureLoad(depth, px, 0)));
}
