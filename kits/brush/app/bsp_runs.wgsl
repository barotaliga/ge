// THE SOFTWARE LOOK'S RUNS (bsp_draw.cpp, after each face numbers' pass): each pixel's face number
// beside where that face's run of pixels on the row starts, so a fragment reads where its spans
// count from in one load instead of walking left along the row (bsp.wgsl's `soft_knots`). A run
// starts at the row's first pixel and wherever the number changes.
//
// A workgroup a row, each of its kThreads invocations a piece of the row: a piece finds its own
// starts, the pieces' last starts are carried right by a running maximum (a start only grows along
// the row), and a pixel whose run began in an earlier piece takes the carried one.
//
// Only the box of pixels in `part` is worked out (a see-through layer's faces lie in a corner of the
// screen): every face of the pass lies whole in it, so its runs start there as they do on the row.
//
// ge:summary The software look's runs: each pixel's face number and where its face's run on the row starts
// ge:keywords bsp software look face numbers runs spans row start compute scan
// ge:skill brush render

@group(0) @binding(0) var numbers: texture_2d<f32>;
@group(0) @binding(1) var runs: texture_storage_2d<rg32float, write>;
@group(0) @binding(2) var<uniform> part: vec4i;  // x0, y0, x1, y1, the last two outside

const kThreads = 64u;
var<workgroup> carried: array<i32, kThreads>;

// The face number left of pixel `x` of row `y` (-1 at the box's first pixel, never a number: so a
// run starts there).
fn before(x: i32, y: i32) -> f32 {
  return select(-1.0, textureLoad(numbers, vec2i(max(x - 1, 0), y), 0).r, x > part.x);
}

@compute @workgroup_size(64)
fn cs_runs(@builtin(workgroup_id) group: vec3u, @builtin(local_invocation_index) t: u32) {
  let y = part.y + i32(group.x);
  let piece = (part.z - part.x + i32(kThreads) - 1) / i32(kThreads);
  let a = min(part.x + i32(t) * piece, part.z);
  let b = min(a + piece, part.z);
  // The piece's last start (-1: none in it, its runs began before it).
  var last = -1;
  if (a < b) {
    var n = textureLoad(numbers, vec2i(b - 1, y), 0).r;
    for (var x = b - 1; x >= a; x--) {
      let left = before(x, y);
      if (n != left) {
        last = x;
        break;
      }
      n = left;
    }
  }
  carried[t] = last;
  workgroupBarrier();
  for (var step = 1u; step < kThreads; step <<= 1u) {
    var v = carried[t];
    if (t >= step) {
      v = max(v, carried[t - step]);
    }
    workgroupBarrier();
    carried[t] = v;
    workgroupBarrier();
  }
  // The start carried in from the pieces before this one (the row is whole in this group, so its
  // first piece always holds the box's first pixel's start).
  var first = select(-1, carried[max(t, 1u) - 1u], t > 0u);
  var left = before(a, y);
  for (var x = a; x < b; x++) {
    let n = textureLoad(numbers, vec2i(x, y), 0).r;
    if (n != left) {
      first = x;
    }
    left = n;
    textureStore(runs, vec2i(x, y), vec4f(n, f32(first), 0.0, 0.0));
  }
}
