// THE RAFTS READ ON THE GPU (render/lava.hpp; the lake itself is water/lava_rafts.hpp): the rows a
// frame uploads, and which raft lies over a point of the tile. Read by the heat map's step
// (lava_field.wgsl) and by the surface (lava.wgsl). The includer declares `rafts` and `lake`.

struct LavaLakeRow {
  now: vec4f,    // the lake's clock (s), how far the frame is past its last step (s), rafts, blobs
  step: vec4f,   // one step (s), stamps, a raft's life (s), a plate's width (m)
}

struct RaftRow {
  at: vec4f,    // x, z (m), its radius (m), its age over its life
  turn: vec4f,  // cos and sin of its angle, its spin (rad/s), how far it has sunk (0..1)
  sink: vec4f,  // the edge that goes first (a unit vector, its own frame), its heat, its mark (0..1)
  go: vec4f,    // its velocity (m/s), its squeeze, 0
}

const kLavaTile = 51.2;     // m: water/lava_rafts.hpp's kRaftTile
const kLavaMapSide = 256.0;  // render/lava.hpp's
const kLavaSeam = 0.022;     // m: the seam between two rafts that touch, half its width

// `a - b` the short way round the tile.
fn tile_gap(a: vec2f, b: vec2f) -> vec2f {
  let d = a - b;
  return d - kLavaTile * round(d / kLavaTile);
}

struct RaftHit {
  s: f32,         // m: how far inside the raft's edge the point is (< 0 outside every raft)
  id: i32,        // its row, -1 none
  q: vec2f,       // the point in the raft's own frame, m
  out: vec2f,     // the way out over the nearest edge (a unit vector, the tile's frame)
  next: f32,      // m: the same for the raft second nearest
}

fn turned(v: vec2f, cs: vec2f) -> vec2f {
  return vec2f(v.x * cs.x + v.y * cs.y, -v.x * cs.y + v.y * cs.x);
}
fn turned_back(v: vec2f, cs: vec2f) -> vec2f {
  return vec2f(v.x * cs.x - v.y * cs.y, v.x * cs.y + v.y * cs.x);
}

// Which of the four rafts of a map's texel lies over the tile's point `p`. A raft is its round
// hull, its outline its own (a few waves by its mark), cut straight where it meets a neighbour (the
// line between them, shared by their sizes), and cut again by the melt running over it as it sinks.
fn raft_over(p: vec2f, ids: vec4f, ahead: f32) -> RaftHit {
  var best = RaftHit(-9.0, -1, vec2f(0.0), vec2f(1.0, 0.0), -9.0);
  var centre: array<vec2f, 4>;
  var radius: array<f32, 4>;
  var n = 0;
  for (var k = 0; k < 4; k++) {
    if (ids[k] < 0.0) {
      break;
    }
    let r = rafts[u32(ids[k])];
    centre[k] = tile_gap(r.at.xy + r.go.xy * ahead, p);
    radius[k] = r.at.z;
    n = k + 1;
  }
  for (var a = 0; a < n; a++) {
    let l = length(centre[a]);
    if (l > 1.3 * radius[a] + 0.25) {
      best.next = max(best.next, 1.15 * radius[a] - l);
      continue;
    }
    let row = rafts[u32(ids[a])];
    let spun = row.turn.z * ahead;
    let cs = vec2f(row.turn.x - row.turn.y * spun, row.turn.y + row.turn.x * spun);
    let q = turned(-centre[a], cs);
    let mark = row.sink.w * 40.0;
    let wave = 5.2 / max(radius[a], 0.1);
    let own = radius[a] * (1.10 + 0.09 * sin(q.x * wave + mark) + 0.09 * sin(q.y * wave * 1.3 + 1.7 * mark) +
              0.05 * sin((q.x - q.y) * wave * 2.3 + 2.9 * mark));
    var s = own - l;
    var out = -centre[a] / max(l, 1e-4);
    for (var b = 0; b < n; b++) {
      if (b == a) {
        continue;
      }
      let to = centre[b] - centre[a];
      let d = max(length(to), 1e-4);
      let dir = to / d;
      let e = d * radius[a] / (radius[a] + radius[b]) - kLavaSeam + dot(centre[a], dir);
      if (e < s) {
        s = e;
        out = dir;
      }
    }
    if (row.turn.w > 0.0) {
      let e = radius[a] * (1.15 - 2.4 * row.turn.w) - dot(q, row.sink.xy);
      if (e < s) {
        s = e;
        out = turned_back(row.sink.xy, cs);
      }
    }
    if (s > best.s) {
      best.next = max(best.next, best.s);
      best.s = s;
      best.id = i32(ids[a]);
      best.q = q;
      best.out = out;
    } else {
      best.next = max(best.next, s);
    }
  }
  return best;
}
