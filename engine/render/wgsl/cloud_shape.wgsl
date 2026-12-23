// THE SHAPE OF A CLOUD LAYER at a point (render/cloud_dome.cpp): the same density whether it is
// marched into the layer's dome or straight along the eye's rays. Needs frame.wgsl's `CloudRows`,
// and of its own group: `march`, the layer's frozen numbers, `shapes`, the 128^3 noise
// (cloud_shapes.wgsl), and `columns`, the layer's map of its columns (cloud_map.wgsl).
//
// A layer is a FORM, a number over 0 inside the cloud and under it outside, that falls about 1 over
// half a cell. How full the column is over the point (the map's) less how much of a column a
// point that high asks for (`rises`) makes a mound with a flat base (a heap) or a lens (a
// sheet); the billows at two sizes push its skin in and out, more toward the top, into the lumps of a
// cauliflower; and the density climbs over a skin's depth inside it. Being a distance of a kind,
// the form also says how far a ray may step through clear air without missing the cloud.
// Ice (`form.z`) is strands: folded noise drawn out along the wind, hooked by the wind's shear with
// height, inside the same mound of its column.

struct MarchLayer {
  // the eye the dome is seen from (world, m); w: the layer's index (its slice of `columns`)
  eye: vec4f,
  // unit direction toward the key light; w: the dome's texels a side
  light: vec4f,
  // the shapes' tile: the eye's place across the wind (tiles), how far they have boiled up
  // (tiles), one over the tile (1/m), the eye's place along the wind less the drift (tiles)
  carry: vec4f,
  // the slice of the dome written, its first group of rows this frame, the groups of rows in all
  // and the step between two groups made one after the other
  tile: vec4u,
  // the layer's rows of the frame block, as they stood at the key
  rows: array<vec4f, 6>,
}

// The layer being marched: set from the pass's own uniform before anything here is called.
var<private> march: MarchLayer;

fn march_rows() -> CloudRows {
  return CloudRows(march.rows[0], march.rows[1], march.rows[2], march.rows[3], march.rows[4],
                   march.rows[5]);
}

// The Earth's radius the layers curve with, m.
const kEarthM = 6.36e6;

// How far along a ray leaving height `y0` (m) at the vertical slope `up` the shell at height `y` is
// first crossed, the ground's curve taken: a layer comes down to meet a level ray. Under 0: never.
fn shell_distance(y0: f32, up: f32, y: f32) -> f32 {
  let rise = y - y0;
  let toward = sign(rise);
  let under = up * up + 2.0 * rise / kEarthM;
  if (under < 0.0 || (rise < 0.0 && up > 0.0)) {
    return -1.0;
  }
  return 2.0 * abs(rise) / max(toward * up + sqrt(under), 1e-6);
}

// The height (m) of the point `t` along that ray.
fn shell_height(y0: f32, up: f32, t: f32) -> f32 {
  return y0 + t * up + t * t * (1.0 - up * up) / (2.0 * kEarthM);
}

// ── The map of a layer's columns round the key's eye ──
// Finest at the eye and coarser away, as the layer is seen: kMapNear times finer at the middle
// than evenly spread over kMapReach.
const kMapReach = 140000.0;
const kMapNear = 24.0;

fn map_uv(rel: vec2f) -> vec2f {
  let a = abs(rel) / kMapReach;
  let f = a * (1.0 + kMapNear) / (1.0 + kMapNear * a);
  return 0.5 + 0.5 * sign(rel) * f;
}

fn map_rel(uv: vec2f) -> vec2f {
  let s = uv * 2.0 - 1.0;
  let f = min(abs(s), vec2f(0.9999));
  return sign(s) * kMapReach * f / (1.0 + kMapNear - kMapNear * f);
}

struct Shape {
  form: f32,     // over 0 inside, under it outside
  sigma: f32,    // the extinction, 1/m
  body: f32,     // the form before its lumps: high in a crease of the skin, low on a bulge
}

// How much of a column a point at the share `h` of the slab's depth asks for before it is cloud:
// a heap's flat base and rounding top, a sheet's lens about its middle.
fn rises(h: f32, heap: f32) -> f32 {
  let top = 0.04 + 0.96 * pow(h, 1.35);
  let lens = 0.9 * pow(abs(2.0 * h - 1.0), 1.6);
  return mix(lens, top, heap);
}

// The layer `l` at `rel` (m from the key's eye, xz) and the share `h` (0..1) of its slab; `lod` the
// noise's mip; `fine` false leaves the small lumps out (the light's far reads).
fn cloud_shape(l: CloudRows, rel: vec2f, h: f32, lod: f32, fine: bool) -> Shape {
  var out: Shape;
  out.form = -1.0;
  out.sigma = 0.0;
  out.body = 0.0;
  if (h <= 0.0 || h >= 1.0) {
    out.form = -0.1;
    return out;
  }
  let col = textureSampleLevel(columns, linear_clamp, map_uv(rel), i32(march.eye.w), 0.0);
  let heap = l.look.y;
  let bite = l.form.y;
  let ice = l.form.z;
  // The form before its lumps: no lump reaches past `most`.
  let most = 0.95 * bite;
  let full = mix(col.r, sqrt(col.r), heap);
  var body = full * 1.12 - 0.1 - rises(h, heap);
  var veil = 0.0;  // how far into the anvil: ice, soft and smooth where the tower boils
  if (l.form.x > 0.0) {
    veil = l.form.x * smoothstep(0.6, 0.78, h);
    // AN ANVIL: near the top the wide column (the map's blue) in place of the core's, thin and
    // flat, its base hanging lower toward the core.
    let flat_top = 1.0 - smoothstep(0.02, 0.1 + 0.1 * col.b, abs(h - 0.86));
    body = max(body, (col.b * 1.3 - 0.15) * flat_top * l.form.x - (1.0 - flat_top));
  }
  if (body < -most) {
    out.form = body + 0.5 * most;
    return out;
  }
  let across = rel.x * l.wind.x - rel.y * l.wind.y;
  let along = (rel.x * l.wind.y + rel.y * l.wind.x) * l.look.x;
  let deep = (h * (l.shape.y - l.shape.x)) * march.carry.z;
  var q = vec3f(across * march.carry.z + march.carry.x, deep - march.carry.y,
                along * march.carry.z + march.carry.w);
  if (ice > 0.0) {
    return ice_shape(l, q, h, col, body, lod);
  }
  // Bent before it is read, so no lump is round and none lines up with the next.
  let bend = textureSampleLevel(shapes, linear_repeat, q * 0.5 + vec3f(0.31, 0.17, 0.73), lod).ga - 0.5;
  q += vec3f(bend.x, 0.35 * (bend.x + bend.y), bend.y) * 0.16;
  if (l.form.w > 0.0 && heap < 0.5) {
    // RIPPLES: a patched sheet rides on waves of the air, rows of it across the wind and a weaker
    // set athwart them, whole waves to the tile so its wrap never shows. They come and go.
    let waves = max(round(1.7 * l.shape.w / march.carry.z), 1.0);
    let bent = (bend.x + bend.y) * 5.0;
    let rows = cos(2.0 * PI * (q.z * waves + bent)) +
               0.7 * cos(2.0 * PI * (q.x * waves + round(waves * 0.25) * q.z - bent * 0.7));
    body += (rows * 0.5 - 0.3) * smoothstep(0.3, 0.55, 0.5 + bend.x * 1.5) * l.form.w;
  }
  var dense = 1.0;
  if (heap < 0.5 && l.form.w <= 0.0) {
    // FOLDS: a whole lid hangs in long soft rolls across the wind, thicker and lower where it sags.
    let roll = textureSampleLevel(shapes, linear_repeat,
                                  vec3f(q.x * 1.6 + bend.x, 0.3, q.z * 4.0 + bend.y * 1.5), lod).g - 0.5;
    body += roll * 1.8 * (1.0 - h);
    dense = clamp(1.0 + 2.4 * roll, 0.25, 2.2);
  }
  let big = textureSampleLevel(shapes, linear_repeat, q, lod).r;
  // The lumps grow from the base up: a heap's base is flat, its top boils.
  let boil = bite * mix(1.0, mix(0.35, 1.15, smoothstep(0.0, 0.45, h)), heap) * (1.0 - 0.3 * veil);
  var form = body + (big - 0.52) * 1.5 * boil;
  if (fine && form > -0.3 * boil && form < 0.55) {
    let q2 = q * 3.0 + vec3f(0.13, 0.57, 0.39);
    let small = textureSampleLevel(shapes, linear_repeat, q2, lod + 1.6);
    form += (small.r - 0.55) * 0.85 * boil * (1.0 - 0.4 * veil);
    let q3 = q * 9.0 + vec3f(bend.x, 0.21, bend.y) * 0.7;
    let tiny = textureSampleLevel(shapes, linear_repeat, q3, lod + 3.2);
    // The smallest: torn, not round.
    form += (tiny.g - 0.5) * 0.4 * boil * (1.0 - veil);
  }
  out.form = form;
  out.body = body;
  if (!fine) {
    // Read far apart, the cloud's skin is taken as wide as the reads are: no step of the light's
    // way that just misses or just meets it draws a line across the shade.
    out.sigma = smoothstep(-0.3, 0.6, form) * l.look.z * col.g * dense;
    return out;
  }
  if (form <= 0.0) {
    return out;
  }
  out.form = form * (1.0 - 0.85 * veil);
  let skin = clamp(out.form * mix(3.0, 6.0, heap), 0.0, 1.0);
  let foot = mix(1.0, smoothstep(0.0, 0.05, h), heap);
  out.sigma = skin * foot * l.look.z * col.g * dense;
  return out;
}

fn ice_shape(l: CloudRows, at: vec3f, h: f32, col: vec4f, body: f32, lod: f32) -> Shape {
  var out: Shape;
  out.form = body;
  out.sigma = 0.0;
  out.body = 0.0;
  // The hairs fall as they grow: lower ice trails behind, so a strand hooks.
  var q = vec3f(at.x, 0.0, at.z);
  q.z += (1.0 - h) * (1.0 - h) * 0.22;
  let bend = textureSampleLevel(shapes, linear_repeat, q * vec3f(0.5, 1.0, 0.5) + vec3f(0.3, 0.2, 0.7), lod).ga - 0.5;
  let bend2 = textureSampleLevel(shapes, linear_repeat, q * vec3f(2.0, 1.0, 1.0) + vec3f(0.8, 0.6, 0.1), lod).ga - 0.5;
  q.x += 0.55 * bend.x + 0.12 * bend2.x;
  q.z += 0.4 * bend.y;
  let comb = l.form.z;
  let s1 = textureSampleLevel(shapes, linear_repeat, vec3f(q.x * 2.0, 0.13 + 0.1 * h, q.z * mix(1.6, 0.4, comb)), lod + 0.8).b;
  let s2 = textureSampleLevel(shapes, linear_repeat, vec3f(q.x * 7.0 + s1 * 0.12, 0.61, q.z * mix(5.0, 0.9, comb)), lod + 2.2).b;
  let s3 = textureSampleLevel(shapes, linear_repeat, vec3f(q.x * 19.0, 0.37, q.z * mix(12.0, 2.0, comb)), lod + 3.6).g;
  let soft = textureSampleLevel(shapes, linear_repeat, q * 1.0 + vec3f(0.5, 0.4, 0.9), lod).g;
  let strands = s1 * 0.55 + s2 * 0.35 + (s3 - 0.5) * 0.35;
  let hair = smoothstep(0.42, 0.95, strands * mix(0.75, 1.25, soft));
  let sheet = mix(0.5, 1.0, soft);
  let cover = clamp(col.r * 1.4 - 0.08, 0.0, 1.0) * (1.0 - pow(abs(2.0 * h - 1.0), 2.0));
  out.sigma = cover * cover * mix(sheet, hair * hair * 1.6 + 0.06 * sheet, comb) * l.look.z * col.g;
  return out;
}

// ── The dome: every direction a layer is seen in, on a square ──
// The horizon at the edges (a little under it, kDomeDip rad), overhead (or, from over the layer,
// straight down) in the middle, finer toward the horizon where cloud is far and small.
const kDomeDip = 0.02;
const kDomeBend = 0.7;

// `down`: -1 for a layer under the eye.
fn dome_uv(d: vec3f, down: f32) -> vec2f {
  let e = asin(clamp(d.y * down, -1.0, 1.0));
  let t = clamp((e + kDomeDip) / (0.5 * PI + kDomeDip), 0.0, 1.0);
  let r = 1.0 - pow(t, kDomeBend);
  return 0.5 + 0.5 * r * d.xz / max(max(abs(d.x), abs(d.z)), 1e-6);
}

fn dome_dir(uv: vec2f, down: f32) -> vec3f {
  let s = uv * 2.0 - 1.0;
  let r = clamp(max(abs(s.x), abs(s.y)), 1e-5, 1.0);
  let e = pow(1.0 - r, 1.0 / kDomeBend) * (0.5 * PI + kDomeDip) - kDomeDip;
  return vec3f(normalize(s) * cos(e), sin(e) * down).xzy;
}
