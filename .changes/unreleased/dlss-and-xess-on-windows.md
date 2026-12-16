---
type: Added
title: DLSS and XeSS on Windows's Direct3D 12 side device
---

On Windows, `-DGE_DLSS=ON` now fetches DLSS's Windows library and builds its Direct3D 12 half, and the new `-DGE_XESS=ON` fetches Intel's XeSS SDK (v3.0.2, pinned; never in the tree) the same way, for MPL programs only. The Direct3D 12 side device hands a vendor's upscaler the frame's colour, depth and motion and its output (`D3D12Side::upscale`), and `render::VendorUpscale` runs on it on Windows, so the frame's upscale goes through DLSS or XeSS where the GPU has it and keeps the TAA-U resolve with the reason where not.
