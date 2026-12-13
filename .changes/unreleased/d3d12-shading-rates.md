---
type: Added
title: Variable rate shading on the D3D12 side path
---

The native D3D12 side device shades a draw at 1, 2 or 4 pixels a side where the GPU has VRS tier 1, and at the rate an 8-bit image gives each screen tile where it has tier 2 (`D3D12Side::draw`, `make_rate_image`, `rate_tile`); a GPU without them refuses the rate with a reason and the pass keeps full rate. Pipelines are built from HLSL compiled when the device runs (`D3D12Side::pipeline`).
