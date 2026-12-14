---
type: Fixed
title: The browser build's engine warnings are gone, and a 32-bit Content-Length is read right
---
On 32-bit targets (the browser build), byte counts and offsets that are 64-bit everywhere now
narrow to `size_t` through one checked call, `core::to_size`, instead of silently. The hub's
Content-Length reader counted in `size_t` and shifted past its width on 32 bits; it now counts in
64 bits and refuses anything past what the machine holds. A wasm module's memory grow fails
cleanly when it would pass the host's `size_t`, and a file too big for memory is refused.
