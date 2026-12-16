---
title: Check Windows-only side-path files with MinGW and the vendor's fetched headers
date: 2026-12-16
scope: engine/gpu/native/d3d12_side.cpp, engine/gpu/vendor/, cmake/VendorUpscalers.cmake
concepts: [mingw, d3d12, syntax-check, vendor-upscaler, dlss, xess, windows-only]
---

- The container cannot build or run the Direct3D 12 side path, and Windows CI never turns on
  `GE_DLSS`/`GE_XESS`. Check a Windows-only file with `x86_64-w64-mingw32-g++ -std=c++20
  -fsyntax-only -DGE_GPU_NATIVE_D3D12=1 -DUNICODE -Iengine -Ibuild/debug/gen -isystem <Dawn>/include`
  plus `-isystem` the SDK's include folder, fetched by a sparse git checkout into /tmp (never the
  tree), with the tree's warnings.
- MinGW's `d3d12.h` is older than the Windows SDK's: it lacks `ID3D12PipelineLibrary` (XeSS's
  header names it) and narrows newer resource states. `-include` a one-line shim
  (`struct ID3D12PipelineLibrary;`) for the check; never add it to the source.
- Never pass `-isystem /usr/include` to find the Vulkan headers on Linux: it breaks libstdc++'s
  `#include_next <stdlib.h>`. They are found by default.
- A pin of a vendor's tag is its commit (`git rev-parse HEAD` after the fetch), not the annotated
  tag object's id: `ge_vendor_checkout` compares the commit.
