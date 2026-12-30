// THE ROOM A MIRROR SHOWS (app/power_skins.hpp's "powers.room"): the picture shrunk sixteen times,
// each of its points the mean of what it covers, so black fluid and a film's sheen mirror the room
// as shapes of light and never as the grain of a wall.
//
// ge:summary The frame's picture shrunk sixteen times for the powers' mirrors to read
// ge:keywords powers power-room mirror reflection blurred-picture downsample r_powerups
// ge:skill shooter render
@group(0) @binding(0) var room_from: texture_2d<f32>;

@vertex
fn room_vs(@builtin(vertex_index) i: u32) -> @builtin(position) vec4f {
  return vec4f(vec2f(f32((i << 1u) & 2u), f32(i & 2u)) * 2.0 - 1.0, 0.0, 1.0);
}

@fragment
fn room_fs(@builtin(position) at: vec4f) -> @location(0) vec4f {
  let most = vec2i(textureDimensions(room_from)) - 1;
  let corner = vec2i(at.xy) * 16;
  var sum = vec3f(0.0);
  var weight = 0.0;
  // Every fourth point of every second row, each row two over from the last: 32 of its 256.
  for (var i = 0; i < 32; i++) {
    let row = i / 4;
    let at_ = corner + vec2i((i % 4) * 4 + (row % 2) * 2, row * 2);
    let c = textureLoad(room_from, min(at_, most), 0).rgb;
    // A lamp's own point counts for less than it is bright, or it would flicker as it crosses.
    let w = 1.0 / (1.0 + 0.05 * dot(c, vec3f(0.2126, 0.7152, 0.0722)));
    sum += c * w;
    weight += w;
  }
  return vec4f(sum / weight, 1.0);
}
