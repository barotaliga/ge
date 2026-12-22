// A sheet's pictures (render/wgsl/water_sheet_types.wgsl) down their mip chains, three halvings a
// dispatch: the mean of four, each level off the one before it, kept in the workgroup on the way.
//
// ge:summary A water sheet's pictures halved three times in one dispatch: the mean of four texels
// ge:keywords water sheet mip chain box downsample workgroup compute
// ge:skill render water
// ge:test tests/render_water_sheet_test.cpp
@group(0) @binding(0) var src: texture_2d_array<f32>;
@group(0) @binding(1) var half: texture_storage_2d_array<rgba16float, write>;
@group(0) @binding(2) var quarter: texture_storage_2d_array<rgba16float, write>;
@group(0) @binding(3) var eighth: texture_storage_2d_array<rgba16float, write>;

var<workgroup> kept: array<vec4f, 64>;  // the level last made of this group's 16 x 16 texels

fn mean(at: vec2u, step: u32) -> vec4f {
  let i = at.y * 8u + at.x;
  return 0.25 * (kept[i] + kept[i + step] + kept[i + 8u * step] + kept[i + 9u * step]);
}

@compute @workgroup_size(8, 8)
fn cs_main(@builtin(global_invocation_id) id: vec3u, @builtin(local_invocation_id) at: vec3u) {
  let c = vec2i(id.xy) * 2;
  let l = id.z;
  let i = at.y * 8u + at.x;
  let a = 0.25 * (textureLoad(src, c, l, 0) + textureLoad(src, c + vec2i(1, 0), l, 0) +
                  textureLoad(src, c + vec2i(0, 1), l, 0) +
                  textureLoad(src, c + vec2i(1, 1), l, 0));
  textureStore(half, id.xy, l, a);
  kept[i] = a;
  workgroupBarrier();
  if (all(at.xy % 2u == vec2u(0u))) {
    let b = mean(at.xy, 1u);
    textureStore(quarter, id.xy / 2u, l, b);
    kept[i] = b;
  }
  workgroupBarrier();
  if (all(at.xy % 4u == vec2u(0u))) {
    textureStore(eighth, id.xy / 4u, l, mean(at.xy, 2u));
  }
}
