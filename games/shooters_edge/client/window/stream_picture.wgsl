// The shown frame made a stream's picture (client/window/stream_picture.hpp): shrunk or stretched to the
// stream's size with black bars where the shapes differ, each pixel the average of what it covers,
// an HDR frame brought down to an ordinary screen's range.
//
// ge:summary The shown frame scaled to a live stream's size, letterboxed, HDR clamped to sRGB
// ge:keywords stream live picture scale letterbox box-filter hdr srgb broadcast
// ge:skill render replay
// ge:test tests/shooters_edge_window_stream_test.cpp

struct Stream {
  fit: vec4f,  // the picture within the target, px: x, y, width, height
  how: vec4f,  // x: taps a side; y: an HDR frame's SDR white (0: an ordinary frame)
}

@group(0) @binding(0) var<uniform> stream: Stream;
@group(0) @binding(1) var shown: texture_2d<f32>;
@group(0) @binding(2) var smooth_sampler: sampler;

@vertex
fn vs_main(@builtin(vertex_index) i: u32) -> @builtin(position) vec4f {
  let corner = vec2f(f32((i << 1u) & 2u), f32(i & 2u));
  return vec4f(corner * 2.0 - 1.0, 0.0, 1.0);
}

fn encoded(c: vec3f) -> vec3f {
  let v = clamp(c, vec3f(0.0), vec3f(1.0));
  return select(1.055 * pow(v, vec3f(1.0 / 2.4)) - 0.055, v * 12.92, v <= vec3f(0.0031308));
}

@fragment
fn fs_main(@builtin(position) at: vec4f) -> @location(0) vec4f {
  let p = at.xy - stream.fit.xy;
  if (any(p < vec2f(0.0)) || any(p > stream.fit.zw)) {
    return vec4f(0.0, 0.0, 0.0, 1.0);
  }
  let taps = i32(stream.how.x);
  var sum = vec3f(0.0);
  for (var y = 0; y < taps; y++) {
    for (var x = 0; x < taps; x++) {
      let within = (vec2f(f32(x), f32(y)) + 0.5) / stream.how.x - 0.5;
      sum += textureSampleLevel(shown, smooth_sampler, (p + within) / stream.fit.zw, 0.0).rgb;
    }
  }
  let mean = sum / (stream.how.x * stream.how.x);
  if (stream.how.y > 0.0) {
    return vec4f(encoded(mean / stream.how.y), 1.0);
  }
  return vec4f(mean, 1.0);
}
