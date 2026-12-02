---
title: The software look's mip reads the texture axes as stored, not the texels along the face
date: 2026-12-02
scope: genres/brush/app/bsp_draw.cpp, genres/brush/map.hpp, genres/brush/app/bsp.wgsl
concepts: [software-look, mip, sloped-face, texture-axes, soft-span, face-ids]
---

A sloped face's texels lie closer together along the face than its texture axes are long (the
axes are projected along a world axis), and the software renderers pick the mip from the axes'
mean length (`Surface::axes`, filled by the 29 and 38 readers). Reading the gradient in the
face's plane drew every sloped face one level too sharp: a sloped wall or ceiling that looks
crisper than the original's is this. The span drawer (`soft_span`) needs each face's run on the
row, which a fragment reads from the face numbers "bsp.ids" draws first (R32Float, since the
engine's layouts have no integer texture slot); a vertex's word in `soft_mips` holds the mip in
its low two bits and the face's number above.
