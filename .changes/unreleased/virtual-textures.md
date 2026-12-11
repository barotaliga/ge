---
type: Added
title: Virtual textures that stream in the pages a frame reads
---

`render::VirtualTexture` reads a texture far larger than GPU memory through a page table into an atlas of the pages in memory. Each read marks the page it wanted, and the next frames stream those pages in, coarse mips first. While a page is missing, the read uses its nearest coarser page. It is plain WGSL, so every adapter runs it, the software one included.
