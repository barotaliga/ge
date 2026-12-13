// VIRTUAL TEXTURES (M105h; render/virtual_texture.hpp): a texture far larger than memory, read
// through a page table into an atlas of the pages that are resident. A material's shader holds
// this text (`VirtualTexture::wgsl` puts its bindings at the group the material gives it) and
// calls `vt_sample(uv)` from a fragment, in uniform control flow (it takes the derivatives), or
// `vt_sample_grad(uv, ddx, ddy)` anywhere; `vt_texel(texel, mip)` reads one texel, unfiltered.
//
// Each read picks the mip its footprint asks (one texel of the mip a pixel, plus the bias), marks
// that mip's page in the feedback bits (the CPU reads them a frame or two later and streams the
// page in), and reads the page table at that page: the entry names the atlas tile of the page, or
// of its nearest resident ancestor while it is not in yet, so a read never misses. The atlas tile
// carries a border of its neighbours' texels, so the bilinear read inside it needs nothing else.
//
// ge:summary Virtual textures in WGSL: the page table read, the atlas sample and the feedback bits
// ge:keywords virtual-texture vt_sample page-table atlas feedback streaming mip residency
// ge:keywords vt_sample_grad vt_texel texel-fetch
// ge:skill render

struct VtParams {
  size: vec2f,             // the virtual texture's mip 0, texels
  page: f32,               // a page's texels a side, border not counted
  border: f32,             // the border's texels on each side
  atlas_inv: vec2f,        // 1 / the atlas's size, texels
  tile: f32,               // page + 2 border
  lod_bias: f32,
  mips: u32,
  wrap: u32,               // 1: the uv repeats; 0: clamped to the edge
  _pad0: u32,
  _pad1: u32,
  bits_at: array<vec4u, 4>,  // where each mip's feedback bits start (up to 16 mips)
  pages_x: array<vec4u, 4>,  // each mip's pages across
  pages_y: array<vec4u, 4>,  // each mip's pages down
}

@group(1) @binding(0) var<uniform> vt: VtParams;
@group(1) @binding(1) var vt_table: texture_2d<u32>;
@group(1) @binding(2) var vt_atlas: texture_2d<f32>;
@group(1) @binding(3) var vt_sampler: sampler;
@group(1) @binding(4) var<storage, read_write> vt_feedback: array<atomic<u32>>;

fn vt_at(a: array<vec4u, 4>, i: u32) -> u32 {
  return a[i >> 2u][i & 3u];
}

// The mip a read with these derivatives (of the uv) asks: one texel of it to the pixel.
fn vt_lod(ddx: vec2f, ddy: vec2f) -> f32 {
  let dx = ddx * vt.size;
  let dy = ddy * vt.size;
  let rho = max(dot(dx, dx), dot(dy, dy));
  return clamp(0.5 * log2(max(rho, 1e-12)) + vt.lod_bias, 0.0, f32(vt.mips - 1u));
}

fn vt_sample_grad(uv_in: vec2f, ddx: vec2f, ddy: vec2f) -> vec4f {
  let uv = select(clamp(uv_in, vec2f(0.0), vec2f(1.0)), fract(uv_in), vt.wrap == 1u);
  let mip = u32(floor(vt_lod(ddx, ddy)));
  let pages = vec2u(vt_at(vt.pages_x, mip), vt_at(vt.pages_y, mip));
  let msize = max(vec2f(vec2u(vt.size) >> vec2u(mip)), vec2f(1.0));
  let pg = min(vec2u(uv * msize / vt.page), pages - 1u);

  let bit = vt_at(vt.bits_at, mip) + pg.y * pages.x + pg.x;
  atomicOr(&vt_feedback[bit >> 5u], 1u << (bit & 31u));

  // The entry: the tile (10 bits each way) and the mip of the page it holds (5 bits).
  let e = textureLoad(vt_table, vec2i(pg), i32(mip)).r;
  let emip = (e >> 20u) & 31u;
  let esize = max(vec2f(vec2u(vt.size) >> vec2u(emip)), vec2f(1.0));
  let t = uv * esize;
  let epages = vec2f(f32(vt_at(vt.pages_x, emip)), f32(vt_at(vt.pages_y, emip)));
  let epg = min(floor(t / vt.page), epages - 1.0);
  let local = clamp(t - epg * vt.page, vec2f(0.0), vec2f(vt.page));
  let tile = vec2f(f32(e & 1023u), f32((e >> 10u) & 1023u));
  let at = tile * vt.tile + vt.border + local;
  return textureSampleLevel(vt_atlas, vt_sampler, at * vt.atlas_inv, 0.0);
}

fn vt_sample(uv: vec2f) -> vec4f {
  return vt_sample_grad(uv, dpdx(uv), dpdy(uv));
}

// One texel of `mip` (its texel coordinates, wrapped or clamped as the texture is), unfiltered:
// for a shader that reads its texture texel by texel. Marks that mip's page like a sample does;
// while the page is not in, the texel under it in the nearest resident ancestor is read.
fn vt_texel(texel_in: vec2u, mip_in: u32) -> vec4f {
  let mip = min(mip_in, vt.mips - 1u);
  let msize = max(vec2u(vt.size) >> vec2u(mip), vec2u(1u));
  let texel = select(min(texel_in, msize - 1u), texel_in % msize, vt.wrap == 1u);
  let pages = vec2u(vt_at(vt.pages_x, mip), vt_at(vt.pages_y, mip));
  let page = u32(vt.page);
  let pg = min(texel / page, pages - 1u);

  let bit = vt_at(vt.bits_at, mip) + pg.y * pages.x + pg.x;
  atomicOr(&vt_feedback[bit >> 5u], 1u << (bit & 31u));

  let e = textureLoad(vt_table, vec2i(pg), i32(mip)).r;
  let emip = max((e >> 20u) & 31u, mip);
  let t = texel >> vec2u(emip - mip);  // the same place, a coarser mip's texel
  let epages = vec2u(vt_at(vt.pages_x, emip), vt_at(vt.pages_y, emip));
  let epg = min(t / page, epages - 1u);
  let local = min(t - epg * page, vec2u(page - 1u));
  let tile = vec2u(e & 1023u, (e >> 10u) & 1023u);
  let at = tile * u32(vt.tile) + u32(vt.border) + local;
  return textureLoad(vt_atlas, vec2i(at), 0);
}
