// One step of a sheet's pictures (every layer, render/wgsl/water_sheet_types.wgsl) down their mip
// chains: the mean of four.
//
// ge:summary A water sheet picture halved: the mean of four texels
// ge:keywords water sheet mip box compute
// ge:skill render water
@group(0) @binding(0) var src: texture_2d_array<f32>;
@group(0) @binding(1) var dst: texture_storage_2d_array<rgba16float, write>;

@compute @workgroup_size(8, 8)
fn cs_main(@builtin(global_invocation_id) id: vec3u) {
  let c = vec2i(id.xy) * 2;
  let l = id.z;
  textureStore(dst, id.xy, l,
               0.25 * (textureLoad(src, c, l, 0) + textureLoad(src, c + vec2i(1, 0), l, 0) +
                       textureLoad(src, c + vec2i(0, 1), l, 0) +
                       textureLoad(src, c + vec2i(1, 1), l, 0)));
}
