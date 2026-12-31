// GRAPHICS MEMORY LET GO AT ONCE ON A PAGE. A `wgpu::` handle frees what it names when the last one
// goes: Dawn counts them, and a bind group counts its textures and buffers too. A page has no such
// count. The browser frees a texture when its garbage collector finds the small script object that
// stands for it, and nothing tells the collector that the object holds a hundred megabytes: a match
// that changed maps every minute kept every map's pictures until the browser's GPU process died.
//
// So the web build counts as Dawn does, over the browser's own objects. The binding tells of each
// handle that went (`emwgpuDelete`, wrapped at the link: engine/gpu/module.cmake); a view holds its
// texture, a bind group its views and buffers. A texture or buffer nothing holds is destroyed: at
// once when no commands are being recorded, else when the encoders that were open as it went have
// been submitted or dropped, since a frame may have recorded a draw from it. Work already submitted
// is the browser's to finish: `destroy` waits for it. The canvas's own texture is never counted.
//
// ge:summary The web build destroys a texture or buffer when its last handle, view and group go
// ge:keywords web gpu-memory leak destroy release garbage-collector refcount texture buffer
// ge:keywords bind-group map-change emdawnwebgpu device-lost out-of-memory
// ge:skill gpu
// ge:test tests/gpu_release_test.cpp
#ifdef __EMSCRIPTEN__
#include "gpu/web_release.hpp"

#include <emscripten/em_js.h>

EM_JS_DEPS(ge_web_release, "$WebGPU");

// clang-format off
EM_JS(void, ge_web_release_install, (), {
  const device = GPUDevice.prototype;
  if (device.geRelease) return;
  // `open`: the encoders not yet submitted, oldest first. `gone`: what nothing holds, each with the
  // number of the last encoder made before it went. An object's `geUses` is how many hold it.
  const s = device.geRelease = {open: new Set(), gone: [], made: 0};
  s.sweep = () => {
    const [oldest] = s.open;
    let n = 0;
    while (n < s.gone.length && !(oldest && oldest.at <= s.gone[n].at)) s.gone[n++].what.destroy();
    if (n) s.gone.splice(0, n);
  };
  s.drop = (o) => {
    if (!o.geUses || --o.geUses) return;
    if (o.geHolds) o.geHolds.forEach(s.drop);
    else s.gone.push({what: o, at: s.made});
  };
  // A handle went.
  s.release = (o) => {
    if (o.geOpen) s.open.delete(o.geOpen);
    s.drop(o);
    if (s.gone.length) s.sweep();
  };
  const holds = (o, held) => {
    o.geUses = 1;
    o.geHolds = held.filter((h) => h.geUses);
    o.geHolds.forEach((h) => h.geUses++);
    return o;
  };
  const wrap = (proto, name, make) => {
    const was = proto[name];
    proto[name] = function(...a) { return make(this, was.apply(this, a), a[0]); };
  };
  const counted = (self, o) => { o.geUses = 1; return o; };
  wrap(device, "createTexture", counted);
  wrap(device, "createBuffer", counted);
  wrap(GPUTexture.prototype, "createView", (texture, view) => holds(view, [texture]));
  wrap(device, "createBindGroup", (self, group, desc) =>
      holds(group, desc["entries"].map((e) => e["resource"]["buffer"] || e["resource"])));
  wrap(device, "createCommandEncoder", (self, encoder) => {
    encoder.geOpen = {at: ++s.made};
    s.open.add(encoder.geOpen);
    return encoder;
  });
  // The commands stand for the encoder from here: its handle may go before they are submitted.
  wrap(GPUCommandEncoder.prototype, "finish", (encoder, commands) => {
    commands.geOpen = encoder.geOpen;
    encoder.geOpen = null;
    return commands;
  });
  wrap(GPUQueue.prototype, "submit", (queue, none, commands) => {
    for (const c of commands) s.open.delete(c.geOpen);
    if (s.gone.length) s.sweep();
  });
});

EM_JS(void, ge_web_release_gone, (void* handle), {
  const s = globalThis.GPUDevice?.prototype.geRelease;
  const o = s && WebGPU.Internals.jsObjects[handle];
  if (o) s.release(o);
});
// clang-format on

extern "C" {
void __real_emwgpuDelete(void* handle);
void __wrap_emwgpuDelete(void* handle) {
  ge_web_release_gone(handle);
  __real_emwgpuDelete(handle);
}
}

namespace ge::gpu {

void web_release_install() { ge_web_release_install(); }

}  // namespace ge::gpu
#endif
