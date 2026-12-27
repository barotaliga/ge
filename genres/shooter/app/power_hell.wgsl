// HELLFIRE (power_skins.wgsl's kPact, included by it): one who has given himself to something below.
// His skin is burnt black and has grown thorns, embers breathe in its cracks, fire that needs no
// fuel climbs off him, and on the floor under him an upside-down star burns in a ring and turns.
//
// - `thorn_of`: how far the burnt hide stands off the model at a point.
// - `burnt_hide`: that hide's colour; `hell_flame`: a layer of the fire round it.
// - `vs_horns`: the horns it has grown on a carrier's head, of the same hide; `burning_eyes`.
// - `vs_sigil`, `fs_sigil`: the star on the floor.
//
// ge:summary The pentagram's hellfire: charred thorny hide, climbing flames, the burning star below
// ge:keywords powerup pentagram hellfire infernal sigil inverted-star thorns embers char flames
// ge:skill render shooter
// ge:test tests/shooter_power_skins_test.cpp

const kFlames = 7.0;  // app/power_skins.cpp's sheer layers of this kind

// The hide's own pieces, finer than what a body breaks into.
fn hide_at(b: Body, rest: vec3f) -> Piece { return piece_at(rest / (b.cell * select(0.8, 1.5, b.worn > 1.5)), b.seed); }

fn thorn_of(b: Body, rest: vec3f) -> f32 {
  let p = hide_at(b, rest);
  let point = clamp(1.0 - 1.7 * length(p.middle), 0.0, 1.0);
  return point * point * b.cell * (0.25 + 0.95 * p.luck.y * p.luck.y) * b.amount *
         select(1.0, 0.12, b.worn > 1.5);
}

// How the embers glow in it: slow breaths, each place in its own time.
fn ember_breath(q: vec3f, t: f32) -> f32 {
  let slow = air_noise(q * 1.3 + vec3f(0.0, -t * 0.16, t * 0.05)).r;
  return smoothstep(0.34, 0.78, slow + 0.12 * sin(t * 2.3));
}

// How a carrier's head lies: out to its side, up, ahead.
fn head_frame(b: Body) -> mat3x3f { return mat3x3f(side_of(b), vec3f(0.0, 1.0, 0.0), ahead_of(b)); }

// Two slanted slits in the front of his head with the fire in him behind them, 0..1.
fn burning_eyes(b: Body, home: vec3f) -> f32 {
  if (!has_head(b)) {
    return 0.0;
  }
  let q = (home - b.head) * head_frame(b);
  let e = vec2f(abs(q.x) - 0.042, q.y + 0.047 - 0.45 * (abs(q.x) - 0.042));
  let d = length(e / vec2f(0.027, 0.011));
  return smoothstep(1.25, 0.75, d) * step(0.02, q.z) * smoothstep(0.7, 1.0, b.amount);
}

fn burnt_hide(b: Body, in: SkinOut, paint: vec3f, lit: f32, to_eye: vec3f) -> vec3f {
  let t = powers.time;
  let p = hide_at(b, in.rest);
  let n = normalize(in.normal);
  let breath = ember_breath(in.rest * 2.0, t + p.luck.z);
  let grain = air_noise(in.rest * 9.0).r;
  // A crack wanders in how far it has opened, and most of them are nearly out.
  let open = smoothstep(0.3, 0.75, air_noise(in.rest * 3.1 + 0.7).r);
  let crack = exp(-p.edge * p.edge * mix(2600.0, 520.0, open * breath));
  let around = exp(-p.edge * 15.0);
  // Lit from below by what burns under it, never from above.
  let under = max(-n.y * 0.7 + 0.3, 0.0);
  let rim = pow(1.0 - clamp(dot(n, to_eye), 0.0, 1.0), 4.0);
  let coal = dot(paint, kLuma) * vec3f(0.10, 0.085, 0.08) * (0.5 + grain);
  let tip = in.lift * in.lift * in.lift;  // a horn's
  let calm = fine(b);
  let fire = b.rgb * (0.03 * under + around * breath * 0.34 * calm + rim * 0.06 + tip * 0.7) +
             mix(b.rgb, b.hot, breath * breath) * (crack * (0.10 + 1.7 * breath * breath) * mix(calm, 1.0, 0.4)) +
             b.hot * (tip * tip * 0.8 + burning_eyes(b, in.home) * 4.5);
  return coal * (1.0 - tip) + fire * lit;
}

// How far out a flame's layer stands, 0 at the skin and 1 at the last.
fn flame_out(layer: u32) -> f32 { return (f32(layer) + 1.0) / kFlames; }

fn flame_point(b: Body, p: Point, layer: u32) -> vec3f {
  let s = flame_out(layer);
  let t = powers.time;
  let r = b.radius;
  let sway = air_noise(vec3f(p.at.x + p.at.z, p.at.y * 0.5 - t * 0.5, 0.3) * 0.9).rg - 0.5;
  // Off the skin first, then up: a tongue leans to its own point.
  let up = s * s * r * (0.46 + 0.5 * max(p.normal.y + 0.4, 0.0)) * b.amount * select(1.0, 0.35, b.worn > 1.5);
  return p.at + p.normal * (0.004 + s * r * 0.075) + vec3f(sway.x * s * r * 0.22, up, sway.y * s * r * 0.22) -
         b.going * (s * 0.05);
}

fn hell_flame(b: Body, in: SkinOut, lit: f32) -> vec4f {
  let t = powers.time;
  let s = flame_out(in.layer);
  let k = 1.5 / b.radius;
  let q = in.home * k;
  // The fire goes up past the thing, whichever way it turns, its small eddies faster.
  let big = air_noise(vec3f(q.x, q.y * 0.42 - t * 0.62, q.z) * 0.62).r;
  let small = air_noise(vec3f(q.x, q.y * 0.5 - t * 1.25, q.z) * 1.7 + 0.37).r;
  let heat = big * 0.68 + small * 0.42 - 0.18 * s;
  let edge = 0.42 + 0.22 * s;
  // It stands round him and over him: before him it would only veil what he has become.
  let before = abs(dot(normalize(in.normal), normalize(in.at)));
  let body = smoothstep(edge, edge + 0.09, heat) * mix(1.0, select(0.12, 0.0, b.worn > 1.5), smoothstep(0.25, 0.8, before) * (1.0 - 0.6 * s));
  if (body < 0.01) {
    return vec4f(0.0);
  }
  let hot = clamp((heat - edge) * 3.6, 0.0, 1.0) * (1.0 - 0.75 * s);
  let c = mix(b.rgb * 0.5, mix(b.rgb * 1.6, b.hot, 0.6), hot * hot) * (0.12 + 1.7 * hot * hot);
  // Its last layers are the smoke it makes: they darken and give no light.
  let smoke = smoothstep(0.55, 1.0, s);
  let a = body * b.amount * fine(b) / (0.6 * kFlames);
  // It hides what is behind it: a fire drawn as light alone is pale before a lit wall.
  return vec4f(c * (a * 3.0 * (1.0 - smoke)) * lit, min(a * (1.5 + 0.5 * smoke), 1.0));
}

// ── The horns ──

const kHornSteps = 14u;
const kHornSides = 7u;

// Where a horn's middle is `s` of the way along it, in its head's frame (out, up, ahead): out of
// the temple, up, and in again over the brow.
fn horn_line(s: f32) -> vec3f {
  let a = -0.35 + 2.35 * s;
  return vec3f(0.55 + sin(a) * 0.95, 1.05 - cos(a), 0.15 + 0.75 * s * s) * 0.205;
}

@vertex
fn vs_horns(@builtin(vertex_index) vid: u32, @builtin(instance_index) iid: u32) -> SkinOut {
  let which = iid / kPerBody;
  let b = bodies[which];
  let quad = vid / 6u;
  let corner = array<vec2u, 6>(vec2u(0u, 0u), vec2u(1u, 0u), vec2u(1u, 1u), vec2u(0u, 0u),
                               vec2u(1u, 1u), vec2u(0u, 1u))[vid % 6u];
  let step_ = (quad / kHornSides) % kHornSteps + corner.y;
  let hand = select(-1.0, 1.0, quad >= kHornSides * kHornSteps);
  let s = f32(step_) / f32(kHornSteps);
  let a = f32(quad % kHornSides + corner.x) / f32(kHornSides) * 6.2831853;
  let line = horn_line(s);
  let along = normalize(horn_line(s + 0.02) - horn_line(s - 0.02));
  let side = normalize(cross(along, vec3f(0.0, 0.0, 1.0)));
  let around = side * cos(a) + cross(side, along) * sin(a);
  // Ringed, as a ram's.
  let thick = 0.056 * pow(1.0 - s, 0.75) * (1.0 + 0.14 * sin(s * 62.0) * (1.0 - s)) + 0.001;
  let place = head_frame(b) * mat3x3f(vec3f(hand, 0.0, 0.0), vec3f(0.0, 1.0, 0.0), vec3f(0.0, 0.0, 1.0));
  var o: SkinOut;
  o.home = b.head + place * ((line + around * thick) * b.radius * b.amount);
  o.at = o.home;
  o.rest = (line + around * thick) * b.radius + vec3f(hand * 3.0, 0.0, 0.0);
  o.normal = place * around;
  o.body = which;
  o.lift = s;
  o.position = on_screen(o.at, b);
  return o;
}

// ── The star on the floor ──

struct SigilOut {
  @builtin(position) position: vec4f,
  @location(0) q: vec2f,
  @location(1) @interpolate(flat) body: u32,
}

@vertex
fn vs_sigil(@builtin(vertex_index) vid: u32, @builtin(instance_index) iid: u32) -> SigilOut {
  let which = iid / kPerBody;
  let b = bodies[which];
  let q = array<vec2f, 6>(vec2f(-1.0, -1.0), vec2f(1.0, -1.0), vec2f(1.0, 1.0), vec2f(-1.0, -1.0),
                          vec2f(1.0, 1.0), vec2f(-1.0, 1.0))[vid];
  var o: SigilOut;
  o.q = q * 1.25;
  o.body = which;
  let r = sigil_reach(b);
  o.position = on_screen(vec3f(b.centre.x, b.feet + 0.012, b.centre.z) + vec3f(o.q.x, 0.0, o.q.y) * r, b);
  if (sigil_shown(b) <= 0.0) {
    o.position = vec4f(0.0, 0.0, -1.0, 1.0);
  }
  return o;
}

fn sigil_reach(b: Body) -> f32 { return b.radius * select(1.25, 0.95, b.worn > 0.5); }
// It lies on the floor under him and is gone when he is high over it.
fn sigil_shown(b: Body) -> f32 {
  let high = b.centre.y - b.radius - b.feet;
  return b.amount * smoothstep(0.9, 0.35, high) * select(1.0, 0.0, b.worn > 1.5);
}

fn sigil_turn(b: Body) -> f32 { return powers.time * 0.35 + f32(b.seed & 63u); }
// The star's corner `i` as it is drawn, every second one joined.
fn star_corner(i: u32, turn: f32) -> vec2f {
  let a = f32((i * 2u) % 5u) * 1.25663706 + turn;
  return vec2f(cos(a), sin(a));
}
fn to_line(p: vec2f, a: vec2f, c: vec2f) -> f32 {
  let l = c - a;
  return length(p - a - l * clamp(dot(p - a, l) / dot(l, l), 0.0, 1.0));
}

@fragment
fn fs_sigil(in: SigilOut) -> Drawn {
  let b = bodies[in.body];
  let t = powers.time;
  let q = in.q;
  let far = length(q);
  let turn = sigil_turn(b);
  let bent = q + (air_noise(vec3f(q * 1.6, t * 0.22)).rg - 0.5) * 0.045;
  var d = abs(length(bent) - 0.92);
  d = min(d, abs(length(bent) - 1.08));
  for (var i = 0u; i < 5u; i++) {
    d = min(d, to_line(bent, star_corner(i, turn) * 0.92, star_corner(i + 1u, turn) * 0.92));
  }
  // Signs between the two rings: short strokes, no two alike.
  let a = (atan2(bent.y, bent.x) - turn) / 6.2831853 * 26.0;
  let sign_ = chance3(vec3u(bitcast<u32>(i32(floor(a))), 7u, 3u));
  let stroke = vec2f((fract(a) - 0.5) * 0.24, length(bent) - 1.0);
  let lean = (sign_.x - 0.5) * 0.09;
  d = min(d, to_line(stroke, vec2f(lean, -0.045), vec2f(-lean, 0.045)) + select(0.0, 1.0, sign_.z > 0.8));
  d = min(d, to_line(stroke, vec2f(-0.03, (sign_.y - 0.5) * 0.08), vec2f(0.035, (sign_.x - 0.5) * 0.08)));
  let lick = air_noise(vec3f(q * 2.3, t * 0.55)).r;
  let burn = 0.45 + 1.1 * smoothstep(0.35, 0.75, lick);
  let core = exp(-d * d * 5200.0);
  let glow = exp(-d * 20.0) * (0.30 + 0.7 * lick);
  let inside = smoothstep(1.2, 0.3, far) * 0.05;
  let c = (b.hot * core * 1.5 * burn + b.rgb * (glow * 0.8 * burn + inside)) * white_luminance() * b.keys;
  let shown = sigil_shown(b) * smoothstep(1.25, 1.12, far);
  // The floor is scorched round every line.
  let scorch = clamp(exp(-d * 9.0) * 0.75 + 0.35 * smoothstep(1.15, 0.7, far), 0.0, 0.85);
  return drawn(c * shown, scorch * shown, 0.5 * clamp(core + glow, 0.0, 1.0) * shown);
}

// What rises from it: embers off the star's own lines, and ash off him.
fn hell_mote(b: Body, own: u32, me: vec3f) -> Flown {
  var o: Flown;
  let life = 1.1 + 1.3 * me.x;
  let clock = powers.time / life + me.y;
  let f = fract(clock);
  let luck = vec3u(own, u32(floor(clock)), b.seed + 31u);
  let r = chance3(luck + 5u);
  let s = f * life;
  var from_ = some_point(b, luck).at;
  if ((own & 1u) == 0u && sigil_shown(b) > 0.0) {
    let i = u32(r.x * 5.0);
    let turn = sigil_turn(b) - 0.35 * s;
    let on_star = mix(star_corner(i, turn), star_corner(i + 1u, turn), r.y) * (0.92 * sigil_reach(b));
    from_ = vec3f(b.centre.x + on_star.x, b.feet + 0.02, b.centre.z + on_star.y);
  }
  let curl = vec2f(sin(s * 3.1 + r.x * 6.28), cos(s * 2.6 + r.z * 6.28)) * (0.10 * s);
  let rise = 0.35 + 0.65 * me.z;
  o.at = from_ + vec3f(curl.x, s * rise + 0.12 * s * s, curl.y) * select(1.0, 0.3, b.worn > 1.5);
  o.way = vec3f(cos(s * 3.1 + r.x * 6.28) * 0.3, rise + 0.24 * s, 0.0) * 0.016;
  o.size = 0.0032 + 0.003 * r.z;
  o.light = smoothstep(0.0, 0.06, f) * (1.0 - f) * (1.0 - f) * 7.0 * (0.6 + 0.4 * sin(s * 31.0 + r.y * 40.0));
  return o;
}
