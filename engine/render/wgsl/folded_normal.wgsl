// THE FOLDED NORMAL: a unit normal in one word, two snorm16 on the octahedron, as a vertex of a morph
// figure and of a held weapon keeps it beside its position's float bits (16 bytes a vertex a frame;
// render/morph.hpp's `pack_morph_vertex`). `unfold_normal` there is the CPU twin.

fn unfold_normal(word: u32) -> vec3f {
  let f = unpack2x16snorm(word);
  var n = vec3f(f, 1.0 - abs(f.x) - abs(f.y));
  let t = max(-n.z, 0.0);
  n.x += select(t, -t, n.x >= 0.0);
  n.y += select(t, -t, n.y >= 0.0);
  return normalize(n);
}
