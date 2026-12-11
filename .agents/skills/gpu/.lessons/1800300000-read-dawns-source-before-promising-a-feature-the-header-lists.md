---
title: Read Dawn's source before promising a feature its header lists; HDR is a float swap chain plus the layer
date: 2026-12-11
scope: engine/gpu/modern.cpp, engine/gpu/surface.cpp, engine/gpu/device.cpp, engine/platform/window.cpp, engine/render/post.wgsl
concepts: [hdr, edr, scrgb, rgba16float, surface-color-management, resource-table, allow-unsafe-apis, modern-features, native-side-path]
---

- `webgpu.h` lists features Dawn native refuses: `SurfaceColorManagement` is in the header but
  `Surface.cpp` answers "unsupported" (pinned and upstream main), and the Vulkan swap chain is
  forced to sRGB non-linear. Grep the backend's source for the feature's name before writing a
  row or a verdict that leans on it.
- HDR without it: a 16-bit float (`RGBA16Float`) swap chain where the surface's caps list it
  (Metal and Direct3D 12), the window's layer put in extended linear sRGB with EDR wanted by the
  platform layer (Dawn's Metal swap chain never touches the layer's colour space), and on
  Windows the compositor reads a float flip-model swap chain as scRGB (1 = 80 nits). SDL3's window
  properties give the display's headroom and SDR white each frame.
- On a float target every pass that wrote encoded 8-bit colour must write linear light at the
  SDR white: the post pass, the 2D pass (decode premultiplied colour: rgb / a, decode, times a),
  and the readback (decode half floats, divide by the white, encode to sRGB) so screenshots stay
  the SDR picture.
- The experimental sampling resource table (bindless) is listed by the adapter only with the
  `allow_unsafe_apis` toggle chained on the adapter request; lavapipe then lists it, so bindless
  can be tested in the container.
- One table answers every modern feature (`gpu/modern.hpp`): yes, at the window, not built, not
  here, each with the reason a player reads, the setting and the row; `gpu_features` prints it and
  the `gpu-modern` lab digests the reference machines' verdicts (this machine's are measured).
- A resource-table index must be the same across a draw: on lavapipe a slot taken from the pixel's
  position read slot 0's texture for every pixel (Tint emits no NonUniform decoration). Pass the
  slot as a draw's or an instance's value (`@interpolate(flat)` from `instance_index`), and test
  each slot in its own draw (`gpu_texture_table_test`).
