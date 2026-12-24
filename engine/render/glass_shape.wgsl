// WHERE A PANE'S MIRROR ENDS (render/glass.hpp, docs/rendering.md § Glass): the level's bare
// triangles, each turned over the pane's plane and seen from the frame's own eye, so what a pane
// mirrors lies at the pixels the pane covers, its depth the length of the mirrored way. No colour is
// drawn: the kept rooms have it.
//
//   vs_pane    a pane itself, its plane's number into the stencil
//   vs_turned  the level, where the stencil holds that number, and last the faces its sky is shown
//              on: where one is nearest the stencil says so, whatever of the level lies behind it
struct View {
  view_proj: mat4x4f,  // the frame's: from places relative to its eye
  eye: vec4f,
}
struct Turn {
  plane: vec4f,  // dot(p, xyz) = w
}
struct Way {
  // A moving part's place: its rows, world m.
  x: vec4f,
  y: vec4f,
  z: vec4f,
}

@group(0) @binding(0) var<uniform> view: View;
@group(0) @binding(1) var<storage, read> ways: array<Way>;
@group(1) @binding(0) var<uniform> turn: Turn;

struct Turned {
  @builtin(position) position: vec4f,
  @location(0) before: f32,  // m before the pane; what lies behind it is not in its mirror
}

@vertex
fn vs_pane(@location(0) at: vec3f) -> @builtin(position) vec4f {
  return view.view_proj * vec4f(at - view.eye.xyz, 1.0);
}

@vertex
fn vs_turned(@location(0) at: vec3f, @builtin(instance_index) k: u32) -> Turned {
  let w = ways[k];
  let p = vec4f(at, 1.0);
  let world = vec3f(dot(p, w.x), dot(p, w.y), dot(p, w.z));
  var out: Turned;
  out.before = dot(world, turn.plane.xyz) - turn.plane.w;
  let rel = world - view.eye.xyz - 2.0 * out.before * turn.plane.xyz;
  out.position = view.view_proj * vec4f(rel, 1.0);
  return out;
}

@fragment
fn fs_before(in: Turned) {
  if (in.before < 0.0) {
    discard;
  }
}
