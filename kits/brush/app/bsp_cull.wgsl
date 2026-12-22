// THE WORLD'S CULL (bsp_cull.hpp): which of a map's faces a frame draws, on the GPU. A face (a
// CHUNK: its run of triangles, its box, its kind; a curved patch is cut into meshlets, one chunk
// each) is drawn when the eye's potentially visible set holds it, it is not a solid face turned
// away (a flat face's plane, a patch piece's normal cone) and its box meets the frustum. The drawn
// faces' triangles are compacted in the faces' own order (a scan, not an atomic append), so a
// frame's pixels never depend on the order threads ran in, and each kind's indexed draw's
// arguments written.
//
// THE SOLID FACES ARE PARTED BY THE LIGHT THAT CAN REACH THEM (bsp_cull.hpp's FaceClass), so each
// is drawn by the shortest shader that lights it right: the scan sums the classes side by side and
// lays the lit ones' runs first, each class in the faces' own order, the solid kind's own draw
// over all of them.
//
// ge:summary The world's cull: PVS, facing and frustum, compacted in order by a scan
// ge:keywords bsp cull pvs frustum compaction scan indirect draw chunk
// ge:skill brush render
#include "render/wgsl/frame.wgsl"

struct Chunk {
  lo: vec3f,
  first: u32,  // its first index in the source
  hi: vec3f,
  count: u32,  // its indices
  info: vec4u,  // x: its kind, y: 1 when `plane` is its one side, 2 when it is its normal cone
  plane: vec4f,  // a flat world face's plane (normal, minus the distance), or a cone (axis, cutoff)
};

struct Params {
  info: vec4u,  // chunks, indices in the source, facing faces only (1) | no frustum (2), 0
};

@group(1) @binding(0) var<uniform> params: Params;
@group(1) @binding(1) var<storage, read> chunks: array<Chunk>;
// Three rows of a bit a chunk: in the potentially visible set; a light of the moment's reaches it;
// the sky may.
@group(1) @binding(2) var<storage, read> pvs: array<u32>;
@group(1) @binding(3) var<storage, read> src: array<u32>;
@group(1) @binding(4) var<storage, read_write> dst: array<u32>;
// A chunk's two words in one buffer (a browser allows 8 storage buffers a stage, the frame's two
// among them): x the indices drawn (their offset, from the scan on), y 1 when it is drawn.
@group(1) @binding(5) var<storage, read_write> chunk_words: array<vec2u>;
// Fifteen kinds' and three classes' indexed draws (five words each), then the counters.
@group(1) @binding(6) var<storage, read_write> args: array<atomic<u32>>;

const kKinds = 15u;
const kDraws = 18u;  // the kinds, then the solid faces' classes: plain, sky, moment
const kStats = 90u;  // 18 x 5
const kStatPvs = 0u;
const kStatFrustum = 1u;
const kStatDrawn = 2u;
const kStatAway = 3u;

fn outside(lo: vec3f, hi: vec3f) -> bool {
  let c = 0.5 * (lo + hi);
  let e = 0.5 * (hi - lo);
  for (var k = 0; k < 5; k++) {
    let p = frame.planes[k];
    if (dot(p.xyz, c) + dot(abs(p.xyz), e) + p.w < 0.0) {
      return true;
    }
  }
  return false;
}

@compute @workgroup_size(64)
fn test(@builtin(global_invocation_id) id: vec3u) {
  let i = id.x;
  if (i >= params.info.x) {
    return;
  }
  chunk_words[i].y = 0u;
  chunk_words[i].x = 0u;
  let ch = chunks[i];
  // A flat solid face of the world seen from behind: its back is never drawn. The margin keeps a
  // face whose plane runs through the eye.
  if (ch.info.y == 1u && dot(ch.plane.xyz, frame.eye.xyz) + ch.plane.w < -1e-3) {
    atomicAdd(&args[kStats + kStatAway], 1u);
    return;
  }
  // A curved piece (a patch's meshlet) whose every triangle faces away: the cone's test round the
  // sphere about its box (render/meshlets.hpp), with the same margin.
  if (ch.info.y == 2u) {
    let to = 0.5 * (ch.lo + ch.hi) - frame.eye.xyz;
    let reach = 0.5 * length(ch.hi - ch.lo);
    if (dot(to, ch.plane.xyz) >= ch.plane.w * length(to) + reach + 1e-3) {
      atomicAdd(&args[kStats + kStatAway], 1u);
      return;
    }
  }
  // The reference (bsp_cull.hpp's `facing_only`): every face that faces the eye.
  if ((params.info.z & 1u) != 0u) {
    atomicAdd(&args[kStats + kStatDrawn], 1u);
    chunk_words[i].y = 1u;
    chunk_words[i].x = ch.count;
    return;
  }
  if ((pvs[i >> 5u] & (1u << (i & 31u))) == 0u) {
    atomicAdd(&args[kStats + kStatPvs], 1u);
    return;
  }
  let lo = ch.lo - frame.eye.xyz;
  let hi = ch.hi - frame.eye.xyz;
  if ((params.info.z & 2u) == 0u && outside(lo, hi)) {
    atomicAdd(&args[kStats + kStatFrustum], 1u);
    return;
  }
  atomicAdd(&args[kStats + kStatDrawn], 1u);
  chunk_words[i].y = 1u;
  chunk_words[i].x = ch.count;
}

// A chunk's class, as the lane its size is summed in: 1 a solid face a light of the moment's
// reaches, 2 one the sky may (and no such light), 0 every other chunk.
fn lane_of(i: u32) -> u32 {
  if (chunks[i].info.x != 0u) {
    return 0u;
  }
  let row = (params.info.x + 31u) / 32u;
  let bit = 1u << (i & 31u);
  if ((pvs[row + (i >> 5u)] & bit) != 0u) {
    return 1u;
  }
  return select(0u, 2u, (pvs[2u * row + (i >> 5u)] & bit) != 0u);
}

// THE SCAN: one workgroup. Each thread sums a block of chunks, a lane a class, the block sums are
// scanned, and each thread turns its block's sizes into offsets (in place), the lit lanes' runs
// before the rest; then each kind's draw is the run between its first chunk's offset and the next
// kind's, and each class's its lane's run.
const kThreads = 256u;
var<workgroup> sums: array<vec3u, 256>;
var<workgroup> kind_at: array<u32, 16>;  // each kind's first offset, and the end

@compute @workgroup_size(256)
fn scan(@builtin(local_invocation_index) lid: u32) {
  let n = params.info.x;
  let per = (n + kThreads - 1u) / kThreads;
  let a = min(lid * per, n);
  let b = min(a + per, n);
  var s = vec3u();
  for (var i = a; i < b; i++) {
    s[lane_of(i)] += chunk_words[i].x;
  }
  sums[lid] = s;
  workgroupBarrier();
  // Hillis-Steele over the 256 sums (inclusive), then exclusive by the thread's own.
  for (var step = 1u; step < kThreads; step <<= 1u) {
    var v = vec3u();
    if (lid >= step) {
      v = sums[lid - step];
    }
    workgroupBarrier();
    sums[lid] += v;
    workgroupBarrier();
  }
  // Where each lane's run starts: the moment's, the sky's, then every other face.
  let all = sums[kThreads - 1u];
  let base = vec3u(all.y + all.z, 0u, all.y);
  var at = base + sums[lid] - s;
  for (var i = a; i < b; i++) {
    let size = chunk_words[i].x;
    let lane = lane_of(i);
    chunk_words[i].x = at[lane];  // the chunk's offset from here on
    // A chunk that starts a kind (the chunks are sorted by kind) names where the kind starts.
    let k = chunks[i].info.x;
    var j0 = 0u;
    if (i > 0u) {
      j0 = chunks[i - 1u].info.x + 1u;
    }
    // The solid kind, the first, starts with its lit lanes.
    for (var j = j0; j <= k; j++) {
      kind_at[j] = select(at.x, 0u, j == 0u);
    }
    at[lane] += size;
  }
  storageBarrier();
  workgroupBarrier();
  if (lid == kThreads - 1u) {
    var last = 0u;
    if (n > 0u) {
      last = chunks[n - 1u].info.x + 1u;
    }
    for (var j = last; j <= kKinds; j++) {
      kind_at[j] = select(base.x + all.x, 0u, j == 0u);
    }
  }
  workgroupBarrier();
  if (lid < kDraws) {
    var first = 0u;
    var count = 0u;
    if (lid < kKinds) {
      first = kind_at[lid];
      count = kind_at[lid + 1u] - first;
    } else if (lid == kKinds) {  // the solid faces neither reaches
      first = base.x;
      count = kind_at[1] - first;
    } else if (lid == kKinds + 1u) {
      first = base.z;
      count = all.z;
    } else {
      count = all.y;
    }
    let w = lid * 5u;
    atomicStore(&args[w], count);
    atomicStore(&args[w + 1u], 1u);
    atomicStore(&args[w + 2u], first);
    atomicStore(&args[w + 3u], 0u);
    atomicStore(&args[w + 4u], 0u);
  }
}

// THE COPY: each drawn chunk's indices to its offset.
@compute @workgroup_size(64)
fn copy(@builtin(global_invocation_id) id: vec3u) {
  let i = id.x;
  if (i >= params.info.x || chunk_words[i].y == 0u) {
    return;
  }
  let ch = chunks[i];
  let to = chunk_words[i].x;
  for (var j = 0u; j < ch.count; j++) {
    dst[to + j] = src[ch.first + j];
  }
}
