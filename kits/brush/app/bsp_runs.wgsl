// THE SOFTWARE LOOK'S RUNS (bsp_draw.cpp, after each face numbers' pass): each pixel's face number
// beside where that face's run of pixels on the row starts, so a fragment reads where its spans
// count from in one load instead of walking left along the row (bsp.wgsl's `soft_knots`). One
// invocation a row walks it left to right: a run starts at the row's first pixel and wherever the
// number changes.
//
// ge:summary The software look's runs: each pixel's face number and where its face's run on the row starts
// ge:keywords bsp software look face numbers runs spans row start compute
// ge:skill brush render

@group(0) @binding(0) var numbers: texture_2d<f32>;
@group(0) @binding(1) var runs: texture_storage_2d<rg32float, write>;

@compute @workgroup_size(64)
fn cs_runs(@builtin(global_invocation_id) id: vec3u) {
  let size = vec2i(textureDimensions(numbers));
  let y = i32(id.x);
  if (y >= size.y) {
    return;
  }
  var first = 0;
  var last = 0.0;
  for (var x = 0; x < size.x; x++) {
    let n = textureLoad(numbers, vec2i(x, y), 0).r;
    if (x == 0 || n != last) {
      first = x;
      last = n;
    }
    textureStore(runs, vec2i(x, y), vec4f(n, f32(first), 0.0, 0.0));
  }
}
